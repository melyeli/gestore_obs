#pragma once
#include <QString>
#include <QStringList>

// Preferenze del gestionale e registro diagnostico.
namespace oupm {
struct Prefs {
	QString lastModule;
	QStringList knownModules; // moduli visti nelle sessioni precedenti
	bool dockShownOnce = false;
};
Prefs loadPrefs(const QString &file);
bool savePrefs(const QString &file, const Prefs &p);
void report(const QString &message); // log OBS + lista errori
QStringList errors();
}
