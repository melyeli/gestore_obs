#pragma once
#include "adapters.hpp"
#include <obs.hpp>
#include <QString>
#include <QVector>

// Discovery Engine, Plugin Registry e Compatibility Checker.
namespace oupm {
enum class Kind { Source, Filter, Transition, Output, Encoder, Service };
QString kindName(Kind k);

struct Component {
	Kind kind;
	QString id, label;
	bool configurable; // il tipo dichiara proprietà
};
enum class Compat { Automatic, AdapterOnly, ExternalOnly, None };
QString compatName(Compat c);

struct Plugin {
	QString key; // nome file senza estensione
	QString name, author, description, version, path;
	QVector<Component> components;
	bool hasAdapter = false;
	bool isNew = false;
	Compat compat = Compat::None;
};
struct Instance {
	OBSWeakSource ref;
	QString label;
};

QVector<Plugin> discover(const AdapterManager &adapters);
// Istanze concrete di un tipo (sorgenti, filtri, transizioni passate dal frontend).
QVector<Instance> instancesOf(const QString &typeId, const QVector<obs_source_t *> &transitions = {});
}
