#include "manager_widget.hpp"
#include "property_panel.hpp"
#include <obs-frontend-api.h>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMessageBox>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QStyle>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <climits>

namespace oupm {
static QLabel *text(const QString &s)
{
	auto *l = new QLabel(s);
	l->setTextFormat(Qt::PlainText); // nomi e descrizioni vengono da terzi
	l->setWordWrap(true);
	l->setTextInteractionFlags(Qt::TextSelectableByMouse);
	return l;
}

static QVBoxLayout *section(QVBoxLayout *parent, const QString &title)
{
	auto *head = new QToolButton;
	head->setText(title);
	head->setCheckable(true);
	head->setChecked(true);
	head->setArrowType(Qt::DownArrow);
	head->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
	head->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	auto *box = new QWidget;
	auto *layout = new QVBoxLayout(box);
	QObject::connect(head, &QToolButton::toggled, box, [=](bool open) {
		box->setVisible(open);
		head->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
	});
	parent->addWidget(head);
	parent->addWidget(box);
	return layout;
}

ManagerWidget::ManagerWidget(const QString &user, const QString &builtin, const QString &prefsPath)
	: userDir(user), builtinDir(builtin), prefsFile(prefsPath), prefs(loadPrefs(prefsPath))
{
	auto *root = new QVBoxLayout(this);
	splitter = new QSplitter;
	auto *side = new QWidget;
	auto *sl = new QVBoxLayout(side);
	sl->setContentsMargins(0, 0, 0, 0);
	search = new QLineEdit;
	search->setPlaceholderText("Cerca plugin");
	category = new QComboBox;
	category->addItem("Tutte le categorie", -1);
	for (int k = 0; k <= int(Kind::Service); k++)
		category->addItem(kindName(Kind(k)), k);
	list = new QListWidget;
	list->setObjectName("plugins");
	sl->addWidget(search);
	sl->addWidget(category);
	sl->addWidget(list);
	detail = new QScrollArea;
	detail->setWidgetResizable(true);
	splitter->addWidget(side);
	splitter->addWidget(detail);
	splitter->setStretchFactor(1, 2);
	root->addWidget(splitter, 1);

	auto *bar = new QHBoxLayout;
	applyBtn = new QPushButton("Applica");
	restoreBtn = new QPushButton("Ripristina");
	defaultsBtn = new QPushButton("Predefiniti");
	auto *reload = new QPushButton("Aggiorna");
	auto *log = new QPushButton("Errori");
	for (auto *b : {applyBtn, restoreBtn, defaultsBtn, reload, log})
		bar->addWidget(b);
	root->addLayout(bar);

	connect(search, &QLineEdit::textChanged, this, [this] { fillList(); });
	connect(category, &QComboBox::currentIndexChanged, this, [this] { fillList(); });
	connect(list, &QListWidget::itemClicked, this,
		[this](QListWidgetItem *i) { showPlugin(i->data(Qt::UserRole).toString()); });
	connect(reload, &QPushButton::clicked, this, [this] { refresh(); });
	connect(applyBtn, &QPushButton::clicked, this, [this] {
		if (panel && panel->apply())
			obs_frontend_save();
	});
	connect(restoreBtn, &QPushButton::clicked, this, [this] {
		if (panel && panel->restore())
			obs_frontend_save();
	});
	connect(defaultsBtn, &QPushButton::clicked, this, [this] {
		if (panel && QMessageBox::question(this, "OUPM", "Ripristinare i valori predefiniti?") ==
				     QMessageBox::Yes &&
		    panel->defaults())
			obs_frontend_save();
	});
	connect(log, &QPushButton::clicked, this, [this] {
		const QStringList e = errors();
		QMessageBox::information(this, "Errori di OUPM",
					 e.isEmpty() ? "Nessun errore in questa sessione." : e.join('\n'));
	});
	updateButtons();
}

void ManagerWidget::refresh()
{
	adapters.clear();
	adapters.loadDirectory(builtinDir);
	adapters.loadDirectory(userDir);
	plugins = discover(adapters);

	// "Nuovo" = non presente nella sessione precedente (non al primo avvio).
	const bool first = prefs.knownModules.isEmpty();
	QStringList known = prefs.knownModules;
	for (auto &p : plugins) {
		if (!first && !prefs.knownModules.contains(p.key) && !newOnes.contains(p.key))
			newOnes << p.key;
		p.isNew = newOnes.contains(p.key);
		if (!known.contains(p.key))
			known << p.key;
	}
	prefs.knownModules = known;
	savePrefs(prefsFile, prefs);
	fillList();
	if (!panel || !panel->dirty())
		showPlugin(prefs.lastModule);
}

void ManagerWidget::fillList()
{
	list->clear();
	const int kind = category->currentData().toInt();
	for (const auto &p : plugins) {
		bool inCategory = kind < 0;
		bool found = p.name.contains(search->text(), Qt::CaseInsensitive) ||
			     p.key.contains(search->text(), Qt::CaseInsensitive);
		for (const auto &c : p.components) {
			inCategory |= int(c.kind) == kind;
			found |= c.label.contains(search->text(), Qt::CaseInsensitive);
		}
		if (!inCategory || !found)
			continue;
		const auto icon = p.compat == Compat::Automatic ? QStyle::SP_DialogApplyButton
				  : p.compat == Compat::None    ? QStyle::SP_MessageBoxInformation
								: QStyle::SP_DialogOpenButton;
		auto *item = new QListWidgetItem(style()->standardIcon(icon),
						 p.isNew ? p.name + "  (nuovo)" : p.name, list);
		item->setData(Qt::UserRole, p.key);
		item->setToolTip(compatName(p.compat));
		if (p.key == prefs.lastModule)
			list->setCurrentItem(item);
	}
}

void ManagerWidget::showPlugin(const QString &key)
{
	panel = nullptr;
	instanceBox = nullptr;
	instances.clear();
	auto *page = new QWidget;
	auto *layout = new QVBoxLayout(page);
	layout->setAlignment(Qt::AlignTop);
	const Plugin *p = nullptr;
	for (const auto &x : plugins)
		if (x.key == key)
			p = &x;
	if (!p) {
		layout->addWidget(text("Seleziona un plugin dall'elenco."));
		detail->setWidget(page);
		updateButtons();
		return;
	}
	if (prefs.lastModule != key) {
		prefs.lastModule = key;
		savePrefs(prefsFile, prefs);
	}

	auto *title = text(p->name);
	QFont f = title->font();
	f.setPointSizeF(f.pointSizeF() * 1.4);
	f.setBold(true);
	title->setFont(f);
	layout->addWidget(title);

	auto *info = section(layout, "Informazioni");
	info->addWidget(text(QString("Identificativo: %1\nVersione: %2\nAutore: %3\nStato: caricato\n%4\nFile: %5")
				     .arg(p->key, p->version.isEmpty() ? "non disponibile" : p->version,
					  p->author.isEmpty() ? "non disponibile" : p->author,
					  p->description.isEmpty() ? "Nessuna descrizione." : p->description,
					  p->path)));
	auto *compat = section(layout, "Compatibilità");
	compat->addWidget(text(compatName(p->compat) + (p->hasAdapter ? "\nAdapter disponibile." : "")));
#if LIBOBS_API_MAJOR_VER < 32
	compat->addWidget(text("Questa versione di OBS non indica quale modulo registra i componenti: "
			       "vedi \"Componenti non attribuiti\"."));
#endif
	if (p->compat == Compat::None && LIBOBS_API_MAJOR_VER >= 32)
		compat->addWidget(text("Il plugin non espone proprietà che OUPM possa leggere. Se ha una "
				       "finestra propria, cercala nel menu Strumenti o Pannelli di OBS."));

	auto *features = section(layout, "Funzionalità");
	auto *types = new QComboBox;
	types->setObjectName("types");
	for (const auto &c : p->components) {
		const QString row = kindName(c.kind) + ": " + c.label;
		if (c.kind <= Kind::Transition)
			types->addItem(row, c.id);
		else
			features->addWidget(text(row + " (si configura nelle impostazioni di OBS)"));
	}
	if (p->components.isEmpty())
		features->addWidget(text("Nessun componente OBS registrato da questo modulo."));
	addAdapterSection(*p, features);

	if (types->count()) {
		auto *config = section(layout, "Configurazione delle istanze");
		config->addWidget(types);
		instanceBox = new QComboBox;
		instanceBox->setObjectName("instances");
		config->addWidget(instanceBox);
		auto *original = new QPushButton("Apri le proprietà originali");
		auto *filters = new QPushButton("Apri i filtri");
		config->addWidget(original);
		config->addWidget(filters);
		panel = new PropertyPanel;
		panel->changed = [this] { updateButtons(); };
		config->addWidget(panel);
		auto open = [this](bool wantFilters) {
			const int i = instanceBox ? instanceBox->currentIndex() : -1;
			if (i < 0 || i >= instances.size())
				return;
			OBSSourceAutoRelease s = obs_weak_source_get_source(instances[i].ref);
			if (!s)
				return;
			if (wantFilters)
				obs_frontend_open_source_filters(s);
			else
				obs_frontend_open_source_properties(s);
		};
		connect(original, &QPushButton::clicked, this, [=] { open(false); });
		connect(filters, &QPushButton::clicked, this, [=] { open(true); });
		connect(types, &QComboBox::currentIndexChanged, this,
			[=, this] { selectType(types->currentData().toString()); });
		connect(instanceBox, &QComboBox::activated, this, [this](int i) { selectInstance(i); });
		detail->setWidget(page);
		selectType(types->currentData().toString());
	} else {
		delete types;
		detail->setWidget(page);
	}
	updateButtons();
}

void ManagerWidget::addAdapterSection(const Plugin &p, QVBoxLayout *layout)
{
	const Adapter *a = adapters.find(p.key);
	if (!a)
		return;
	if (!a->description.isEmpty())
		layout->addWidget(text(a->description));
	for (const AdapterAction &act : a->actions) {
		auto *b = new QPushButton(act.label);
		layout->addWidget(b);
		connect(b, &QPushButton::clicked, this, [this, act] {
			if (act.type == "url") {
				QDesktopServices::openUrl(QUrl(act.target.value(0)));
			} else if (act.type == "proc") {
				calldata_t cd = {};
				if (!proc_handler_call(obs_get_proc_handler(), act.target.value(0).toUtf8(), &cd))
					report("Procedura non registrata: " + act.target.value(0));
				calldata_free(&cd);
			} else {
				auto *main = static_cast<QMainWindow *>(obs_frontend_get_main_window());
				const auto actions = main ? main->findChildren<QAction *>() : QList<QAction *>();
				for (QAction *q : actions) {
					if (act.target.contains(q->text().remove('&')) && q->isEnabled()) {
						q->trigger();
						return;
					}
				}
				report("Voce di menu non trovata: " + act.target.join(" / "));
				QMessageBox::warning(this, "OUPM", "Voce di menu non trovata: " + act.target.value(0));
			}
		});
	}
	// Proprietà globali: solo se il plugin registra davvero le procedure dichiarate.
	for (const AdapterProperty &prop : a->properties) {
		calldata_t cd = {};
		if (!proc_handler_call(obs_get_proc_handler(), prop.getProc.toUtf8(), &cd)) {
			layout->addWidget(text(prop.label + ": procedura di lettura non disponibile"));
			continue;
		}
		auto write = [this, prop](const std::function<void(calldata_t *)> &fill) {
			calldata_t out = {};
			fill(&out);
			if (!proc_handler_call(obs_get_proc_handler(), prop.setProc.toUtf8(), &out))
				report("Scrittura non riuscita: " + prop.setProc);
			calldata_free(&out);
		};
		QWidget *w = nullptr;
		if (prop.type == "bool") {
			auto *c = new QCheckBox(prop.label);
			c->setChecked(calldata_bool(&cd, "value"));
			connect(c, &QCheckBox::toggled, this,
				[write](bool v) { write([v](calldata_t *d) { calldata_set_bool(d, "value", v); }); });
			w = c;
		} else if (prop.type == "int") {
			auto *s = new QSpinBox;
			s->setPrefix(prop.label + ": ");
			s->setRange(INT_MIN, INT_MAX);
			s->setKeyboardTracking(false);
			s->setValue((int)calldata_int(&cd, "value"));
			connect(s, &QSpinBox::valueChanged, this,
				[write](int v) { write([v](calldata_t *d) { calldata_set_int(d, "value", v); }); });
			w = s;
		} else {
			auto *e = new QLineEdit(QString::fromUtf8(calldata_string(&cd, "value")));
			e->setPlaceholderText(prop.label);
			connect(e, &QLineEdit::editingFinished, this, [write, e] {
				const QByteArray v = e->text().toUtf8();
				write([v](calldata_t *d) { calldata_set_string(d, "value", v.constData()); });
			});
			w = e;
		}
		w->setEnabled(!prop.setProc.isEmpty());
		layout->addWidget(w);
		calldata_free(&cd);
	}
}

void ManagerWidget::selectType(const QString &id)
{
	typeId = id;
	if (panel)
		panel->clear();
	refreshInstances();
}

void ManagerWidget::refreshInstances()
{
	if (!instanceBox || !panel || panel->dirty())
		return;
	const QString previous = instanceBox->currentText();
	obs_frontend_source_list transitions = {};
	obs_frontend_get_transitions(&transitions);
	QVector<obs_source_t *> t(transitions.sources.array, transitions.sources.array + transitions.sources.num);
	instances = instancesOf(typeId, t);
	obs_frontend_source_list_free(&transitions);

	instanceBox->clear();
	for (const auto &i : instances)
		instanceBox->addItem(i.label);
	const int old = instanceBox->findText(previous);
	if (instances.isEmpty()) {
		instanceBox->addItem("Nessuna istanza: aggiungine una in OBS");
		panel->clear();
	} else {
		instanceBox->setCurrentIndex(qMax(0, old));
		selectInstance(instanceBox->currentIndex());
	}
}

void ManagerWidget::selectInstance(int i)
{
	if (!panel || i < 0 || i >= instances.size())
		return;
	OBSSourceAutoRelease s = obs_weak_source_get_source(instances[i].ref);
	panel->setSource(s);
}

void ManagerWidget::updateButtons()
{
	const bool has = panel && instanceBox && !instances.isEmpty();
	applyBtn->setEnabled(has && panel->dirty());
	restoreBtn->setEnabled(has);
	defaultsBtn->setEnabled(has);
}

void ManagerWidget::release()
{
	if (panel)
		panel->clear();
	instances.clear();
	if (instanceBox)
		instanceBox->clear();
	updateButtons();
}

void ManagerWidget::resizeEvent(QResizeEvent *e)
{
	splitter->setOrientation(e->size().width() < 520 ? Qt::Vertical : Qt::Horizontal);
	QWidget::resizeEvent(e);
}
}
