// Punto di ingresso ed Event Manager.
#include "core/config.hpp"
#include "ui/manager_widget.hpp"
#include <obs-frontend-api.h>
#include <obs-module.h>
#include <QDialog>
#include <QDockWidget>
#include <QMainWindow>
#include <QPointer>
#include <QTimer>
#include <QVBoxLayout>
#include <exception>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("obs-universal-plugin-manager", "en-US")

MODULE_EXPORT const char *obs_module_name(void)
{
	return "OBS Universal Plugin Manager";
}
MODULE_EXPORT const char *obs_module_description(void)
{
	return "Gestione centralizzata dei plugin di OBS";
}

static QPointer<oupm::ManagerWidget> dockWidget, windowWidget;
static QPointer<QTimer> debounce;
static bool connected = false;
static const char *signalNames[] = {"source_create", "source_destroy", "source_rename"};

static QString path(char *raw)
{
	const QString s = QString::fromUtf8(raw ? raw : "");
	bfree(raw);
	return s;
}

static oupm::ManagerWidget *create()
{
	return new oupm::ManagerWidget(path(obs_module_config_path("adapters")), path(obs_module_file("adapters")),
				       path(obs_module_config_path("settings.json")));
}

template<typename F> static void forEach(F f)
{
	try {
		if (dockWidget)
			f(dockWidget.data());
		if (windowWidget)
			f(windowWidget.data());
	} catch (const std::exception &e) {
		oupm::report(QString("Errore interno: ") + e.what());
	}
}

// I segnali libobs possono arrivare da altri thread: si passa al thread Qt.
static void onSourceSignal(void *, calldata_t *)
{
	if (debounce)
		QMetaObject::invokeMethod(debounce.data(), [] { if (debounce) debounce->start(); },
					  Qt::QueuedConnection);
}

static void disconnectSignals()
{
	if (!connected)
		return;
	for (const char *n : signalNames)
		signal_handler_disconnect(obs_get_signal_handler(), n, onSourceSignal, nullptr);
	connected = false;
}

static void showDockOnce()
{
	const QString file = path(obs_module_config_path("settings.json"));
	oupm::Prefs prefs = oupm::loadPrefs(file);
	if (prefs.dockShownOnce || !dockWidget)
		return;
	for (QObject *o = dockWidget->parent(); o; o = o->parent()) {
		if (auto *dock = qobject_cast<QDockWidget *>(o)) {
			dock->setVisible(true);
			dock->resize(720, 560);
			break;
		}
	}
	prefs.dockShownOnce = true;
	oupm::savePrefs(file, prefs);
}

static void onFrontendEvent(enum obs_frontend_event event, void *)
{
	switch (event) {
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
		// A questo punto tutti i moduli sono caricati, anche quelli dopo di noi.
		forEach([](auto *w) { w->refresh(); });
		showDockOnce();
		break;
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
		if (debounce)
			debounce->start();
		break;
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CLEANUP:
		forEach([](auto *w) { w->release(); });
		break;
	case OBS_FRONTEND_EVENT_EXIT:
		disconnectSignals();
		if (debounce)
			debounce->stop();
		forEach([](auto *w) { w->release(); });
		delete windowWidget.data();
		break;
	default:
		break;
	}
}

static void openWindow(void *)
{
	auto *main = static_cast<QWidget *>(obs_frontend_get_main_window());
	if (!windowWidget) {
		auto *dialog = new QDialog(main);
		dialog->setAttribute(Qt::WA_DeleteOnClose);
		dialog->setWindowTitle("OBS Universal Plugin Manager");
		auto *layout = new QVBoxLayout(dialog);
		windowWidget = create();
		layout->addWidget(windowWidget);
		dialog->resize(900, 650);
		windowWidget->refresh();
	}
	windowWidget->window()->show();
	windowWidget->window()->raise();
}

bool obs_module_load(void)
{
	dockWidget = create();
	if (!obs_frontend_add_dock_by_id("oupm-dock", "Gestione plugin", dockWidget.data())) {
		oupm::report("Impossibile creare il Dock");
		delete dockWidget.data();
		return false;
	}
	debounce = new QTimer(static_cast<QWidget *>(obs_frontend_get_main_window()));
	debounce->setSingleShot(true);
	debounce->setInterval(300);
	QObject::connect(debounce.data(), &QTimer::timeout, [] { forEach([](auto *w) { w->refreshInstances(); }); });
	for (const char *n : signalNames)
		signal_handler_connect(obs_get_signal_handler(), n, onSourceSignal, nullptr);
	connected = true;
	obs_frontend_add_event_callback(onFrontendEvent, nullptr);
	obs_frontend_add_tools_menu_item("Gestione plugin (finestra)", openWindow, nullptr);
	blog(LOG_INFO, "[oupm] caricato");
	return true;
}

void obs_module_unload(void)
{
	disconnectSignals();
	blog(LOG_INFO, "[oupm] scaricato");
}
