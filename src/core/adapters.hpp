#pragma once
#include <QString>
#include <QStringList>
#include <QVector>

// Adapter dichiarativi (JSON): aggiungono conoscenza su un plugin senza ricompilare.
namespace oupm {
struct AdapterAction {
	QString label;
	QString type;       // "menu" | "proc" | "url"
	QStringList target; // testi voce di menu (anche localizzati), nome proc, oppure URL
};
struct AdapterProperty {
	QString label, type, getProc, setProc; // type: bool | int | string
};
struct Adapter {
	QString module, name, description;
	QStringList typeIds; // attribuzione manuale per OBS < 32
	QVector<AdapterAction> actions;
	QVector<AdapterProperty> properties;
};
class AdapterManager {
public:
	void clear() { list.clear(); }
	void loadDirectory(const QString &dir); // l'ultima cartella caricata prevale
	const Adapter *find(const QString &module) const;

private:
	QVector<Adapter> list;
};
}
