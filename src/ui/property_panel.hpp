#pragma once
#include <obs.hpp>
#include <QSet>
#include <QWidget>
#include <functional>

class QFormLayout;
class QVBoxLayout;

// Property Inspector + Dynamic UI Generator per una singola istanza.
namespace oupm {
class PropertyPanel : public QWidget {
public:
	explicit PropertyPanel(QWidget *parent = nullptr);
	~PropertyPanel() override;
	void setSource(obs_source_t *source);
	void clear() { setSource(nullptr); }
	bool apply();    // scrive solo le chiavi modificate
	bool restore();  // torna ai valori presenti alla selezione
	bool defaults(); // valori predefiniti del tipo
	bool dirty() const { return !touched.isEmpty(); }
	std::function<void()> changed;

private:
	OBSWeakSource weak;
	obs_properties_t *props = nullptr;
	OBSData draft;
	QString snapshot;
	QSet<QString> touched;
	QVBoxLayout *root;
	QWidget *body = nullptr;

	OBSSource lock() const;
	void load();
	void rebuild();
	void addProperties(obs_properties_t *list, QFormLayout *form);
	QWidget *editor(obs_property_t *p);
	void edited(obs_property_t *p);
};
}
