#include "adapters.hpp"
#include "config.hpp"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace oupm {
static QStringList strings(const QJsonValue &v)
{
	if (v.isString())
		return {v.toString()};
	QStringList out;
	for (const auto &item : v.toArray())
		out << item.toString();
	return out;
}

void AdapterManager::loadDirectory(const QString &dir)
{
	for (const auto &info : QDir(dir).entryInfoList({"*.json"}, QDir::Files, QDir::Name)) {
		QFile f(info.absoluteFilePath());
		if (!f.open(QIODevice::ReadOnly) || f.size() > 1024 * 1024) {
			report("Adapter non leggibile: " + info.fileName());
			continue;
		}
		QJsonParseError err;
		const QJsonObject o = QJsonDocument::fromJson(f.readAll(), &err).object();
		if (err.error != QJsonParseError::NoError || o["module"].toString().isEmpty()) {
			report("Adapter non valido: " + info.fileName() + " " + err.errorString());
			continue;
		}
		Adapter a;
		a.module = o["module"].toString();
		a.name = o["name"].toString(a.module);
		a.description = o["description"].toString();
		a.typeIds = strings(o["typeIds"]);
		for (const auto &v : o["actions"].toArray()) {
			const auto x = v.toObject();
			AdapterAction act{x["label"].toString(), x["type"].toString(), strings(x["target"])};
			const bool known = act.type == "menu" || act.type == "proc" ||
					   (act.type == "url" && !act.target.isEmpty() && act.target[0].startsWith("https://"));
			if (known && !act.target.isEmpty())
				a.actions << act;
			else
				report("Azione ignorata in " + info.fileName() + ": " + act.label);
		}
		for (const auto &v : o["properties"].toArray()) {
			const auto x = v.toObject();
			AdapterProperty p{x["label"].toString(), x["type"].toString(), x["get"].toString(),
					  x["set"].toString()};
			if ((p.type == "bool" || p.type == "int" || p.type == "string") && !p.getProc.isEmpty())
				a.properties << p;
		}
		list.removeIf([&](const Adapter &old) { return old.module == a.module; });
		list << a;
	}
}

const Adapter *AdapterManager::find(const QString &module) const
{
	for (const auto &a : list)
		if (a.module == module)
			return &a;
	return nullptr;
}
}
