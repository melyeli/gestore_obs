#include "config.hpp"
#include <obs.hpp>
#include <util/base.h>
#include <QDir>
#include <QFileInfo>
#include <mutex>

namespace oupm {
static std::mutex errorMutex;
static QStringList errorList;

Prefs loadPrefs(const QString &file)
{
	Prefs p;
	OBSDataAutoRelease d = obs_data_create_from_json_file_safe(file.toUtf8().constData(), "bak");
	if (!d)
		return p;
	p.lastModule = obs_data_get_string(d, "lastModule");
	p.knownModules = QString(obs_data_get_string(d, "knownModules")).split('\n', Qt::SkipEmptyParts);
	p.dockShownOnce = obs_data_get_bool(d, "dockShownOnce");
	return p;
}

bool savePrefs(const QString &file, const Prefs &p)
{
	QDir().mkpath(QFileInfo(file).absolutePath());
	OBSDataAutoRelease d = obs_data_create();
	obs_data_set_string(d, "lastModule", p.lastModule.toUtf8().constData());
	obs_data_set_string(d, "knownModules", p.knownModules.join('\n').toUtf8().constData());
	obs_data_set_bool(d, "dockShownOnce", p.dockShownOnce);
	bool ok = obs_data_save_json_safe(d, file.toUtf8().constData(), "tmp", "bak");
	if (!ok)
		report("Impossibile salvare le preferenze in " + file);
	return ok;
}

void report(const QString &message)
{
	blog(LOG_WARNING, "[oupm] %s", message.toUtf8().constData());
	std::lock_guard<std::mutex> lock(errorMutex);
	errorList << message;
	while (errorList.size() > 200)
		errorList.removeFirst();
}

QStringList errors()
{
	std::lock_guard<std::mutex> lock(errorMutex);
	return errorList;
}
}
