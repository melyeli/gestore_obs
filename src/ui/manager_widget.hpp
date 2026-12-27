#pragma once
#include "../core/config.hpp"
#include "../core/registry.hpp"
#include <QWidget>

class QComboBox;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSplitter;
class QScrollArea;
class QVBoxLayout;

namespace oupm {
class PropertyPanel;

class ManagerWidget : public QWidget {
public:
	ManagerWidget(const QString &userAdapters, const QString &builtinAdapters, const QString &prefsFile);
	void refresh();       // riesegue discovery e ridisegna
	void refreshInstances(); // solo istanze; non scarta bozze non applicate
	void release();       // lascia ogni riferimento a oggetti OBS

protected:
	void resizeEvent(QResizeEvent *e) override;

private:
	QString userDir, builtinDir, prefsFile;
	Prefs prefs;
	AdapterManager adapters;
	QVector<Plugin> plugins;
	QVector<Instance> instances;
	QStringList newOnes;
	QString typeId;

	QSplitter *splitter;
	QLineEdit *search;
	QComboBox *category, *instanceBox = nullptr;
	QListWidget *list;
	QScrollArea *detail;
	PropertyPanel *panel = nullptr;
	QPushButton *applyBtn, *restoreBtn, *defaultsBtn;

	void fillList();
	void showPlugin(const QString &key);
	void selectType(const QString &id);
	void selectInstance(int index);
	void addAdapterSection(const Plugin &p, QVBoxLayout *layout);
	void updateButtons();
};
}
