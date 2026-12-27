#include "registry.hpp"
#include <obs-module.h> // obs_get_module_version
#include <QFileInfo>
#include <QMap>
#include <cstring>

namespace oupm {
QString kindName(Kind k)
{
	static const char *n[] = {"Sorgente", "Filtro", "Transizione", "Output", "Encoder", "Servizio"};
	return n[int(k)];
}

QString compatName(Compat c)
{
	static const char *n[] = {"Configurazione automatica", "Tramite adapter", "Solo accesso esterno",
				  "Nessuna configurazione pubblica"};
	return n[int(c)];
}

static QString str(const char *s)
{
	return s ? QString::fromUtf8(s) : QString();
}

static obs_module_t *ownerOf(Kind k, const char *id)
{
#if LIBOBS_API_MAJOR_VER >= 32
	switch (k) {
	case Kind::Output:
		return obs_output_get_module(id);
	case Kind::Encoder:
		return obs_encoder_get_module(id);
	case Kind::Service:
		return obs_service_get_module(id);
	default:
		return obs_source_get_module(id);
	}
#else
	(void)k;
	(void)id;
	return nullptr; // API assente: si usano i typeIds degli adapter
#endif
}

QVector<Plugin> discover(const AdapterManager &adapters)
{
	QMap<QString, Plugin> plugins;
	obs_enum_modules(
		[](void *param, obs_module_t *m) {
			auto &out = *static_cast<QMap<QString, Plugin> *>(param);
			Plugin p;
			p.key = QFileInfo(str(obs_get_module_file_name(m))).completeBaseName();
			p.name = str(obs_get_module_name(m));
			p.author = str(obs_get_module_author(m));
			p.description = str(obs_get_module_description(m));
			p.path = str(obs_get_module_binary_path(m));
#if LIBOBS_API_MAJOR_VER >= 32
			p.version = str(obs_get_module_version(m));
#endif
			if (p.name.isEmpty())
				p.name = p.key;
			out.insert(p.key, p);
		},
		&plugins);

	// Mai obs_get_*_properties() senza istanza: diversi plugin vanno in crash.
	auto add = [&](Kind kind, const char *id, const char *label) {
		if (!id)
			return;
		QString key;
		if (obs_module_t *m = ownerOf(kind, id))
			key = QFileInfo(str(obs_get_module_file_name(m))).completeBaseName();
		if (key.isEmpty()) {
			for (auto it = plugins.cbegin(); it != plugins.cend(); ++it) {
				const Adapter *a = adapters.find(it.key());
				if (a && a->typeIds.contains(str(id)))
					key = it.key();
			}
		}
		if (!plugins.contains(key)) {
			key = "~unassigned";
			plugins[key].key = key;
			plugins[key].name = "Componenti non attribuiti";
			plugins[key].description = "OBS non indica quale modulo li ha registrati.";
		}
		plugins[key].components << Component{kind, str(id), label ? str(label) : str(id),
						     kind <= Kind::Transition && obs_is_source_configurable(id)};
	};

	const char *id = nullptr;
	for (size_t i = 0; obs_enum_source_types(i, &id); i++) {
		if (obs_get_source_output_flags(id) & OBS_SOURCE_CAP_DISABLED)
			continue;
		bool filter = false, transition = false;
		const char *other = nullptr;
		for (size_t j = 0; obs_enum_filter_types(j, &other); j++)
			filter |= strcmp(id, other) == 0;
		for (size_t j = 0; obs_enum_transition_types(j, &other); j++)
			transition |= strcmp(id, other) == 0;
		add(filter ? Kind::Filter : transition ? Kind::Transition : Kind::Source, id,
		    obs_source_get_display_name(id));
	}
	for (size_t i = 0; obs_enum_output_types(i, &id); i++)
		add(Kind::Output, id, obs_output_get_display_name(id));
	for (size_t i = 0; obs_enum_encoder_types(i, &id); i++)
		add(Kind::Encoder, id, obs_encoder_get_display_name(id));
	for (size_t i = 0; obs_enum_service_types(i, &id); i++)
		add(Kind::Service, id, obs_service_get_display_name(id));

	QVector<Plugin> result;
	for (Plugin &p : plugins) {
		const Adapter *a = adapters.find(p.key);
		p.hasAdapter = a != nullptr;
		bool automatic = false;
		for (const auto &c : p.components)
			automatic |= c.configurable && (c.kind <= Kind::Transition);
		bool external = a && !a->actions.isEmpty();
		p.compat = automatic                       ? Compat::Automatic
			   : a && !a->properties.isEmpty() ? Compat::AdapterOnly
			   : external                      ? Compat::ExternalOnly
							   : Compat::None;
		result << p;
	}
	return result;
}

namespace {
struct Search {
	QByteArray id;
	QVector<Instance> out;
	QString owner; // sorgente che contiene il filtro in esame
};
void match(Search &c, obs_source_t *s)
{
	const char *id = obs_source_get_unversioned_id(s);
	if (c.id != obs_source_get_id(s) && (!id || c.id != id))
		return;
	OBSWeakSourceAutoRelease weak = obs_source_get_weak_source(s);
	const QString name = str(obs_source_get_name(s));
	c.out << Instance{OBSWeakSource(weak), c.owner.isEmpty() ? name : c.owner + " › " + name};
}
bool visit(void *param, obs_source_t *s)
{
	auto &c = *static_cast<Search *>(param);
	match(c, s);
	c.owner = str(obs_source_get_name(s));
	obs_source_enum_filters(
		s, [](obs_source_t *, obs_source_t *f, void *p) { match(*static_cast<Search *>(p), f); }, &c);
	c.owner.clear();
	return true;
}
} // namespace

QVector<Instance> instancesOf(const QString &typeId, const QVector<obs_source_t *> &transitions)
{
	Search search{typeId.toUtf8(), {}, {}};
	obs_enum_sources(visit, &search);
	obs_enum_scenes(visit, &search);
	for (obs_source_t *t : transitions)
		match(search, t);
	return search.out;
}
}
