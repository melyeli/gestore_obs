#include "property_panel.hpp"
#include "../core/config.hpp"
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDesktopServices>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFontDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QUrl>

namespace oupm {
static QString str(const char *s)
{
	return s ? QString::fromUtf8(s) : QString();
}

// I colori OBS sono interi 0xAABBGGRR.
static QColor fromObs(long long v)
{
	return QColor(v & 0xff, (v >> 8) & 0xff, (v >> 16) & 0xff, (v >> 24) & 0xff);
}
static long long toObs(const QColor &c)
{
	return (long long)c.red() | ((long long)c.green() << 8) | ((long long)c.blue() << 16) |
	       ((long long)c.alpha() << 24);
}

PropertyPanel::PropertyPanel(QWidget *parent) : QWidget(parent), root(new QVBoxLayout(this))
{
	root->setContentsMargins(0, 0, 0, 0);
}

PropertyPanel::~PropertyPanel()
{
	obs_properties_destroy(props);
}

OBSSource PropertyPanel::lock() const
{
	OBSSourceAutoRelease s = obs_weak_source_get_source(weak);
	return OBSSource(s.Get());
}

void PropertyPanel::setSource(obs_source_t *source)
{
	obs_properties_destroy(props);
	props = nullptr;
	draft = nullptr;
	touched.clear();
	snapshot.clear();
	OBSWeakSourceAutoRelease w = source ? obs_source_get_weak_source(source) : nullptr;
	weak = w.Get();
	if (source) {
		OBSDataAutoRelease current = obs_source_get_settings(source);
		snapshot = str(obs_data_get_json(current));
	}
	load();
}

void PropertyPanel::load()
{
	obs_properties_destroy(props);
	props = nullptr;
	touched.clear();
	OBSSource source = lock();
	if (source) {
		OBSDataAutoRelease d = obs_get_source_defaults(obs_source_get_id(source));
		OBSDataAutoRelease current = obs_source_get_settings(source);
		OBSDataAutoRelease copy = d ? obs_data_newref(d) : obs_data_create();
		obs_data_apply(copy, current);
		draft = copy.Get();
		props = obs_source_properties(source);
		if (props)
			obs_properties_apply_settings(props, draft);
	}
	rebuild();
	if (changed)
		changed();
}

void PropertyPanel::rebuild()
{
	if (body) {
		body->hide();
		body->deleteLater();
	}
	body = new QWidget(this);
	auto *form = new QFormLayout(body);
	form->setRowWrapPolicy(QFormLayout::WrapLongRows);
	root->addWidget(body);
	if (props && obs_properties_first(props))
		addProperties(props, form);
	else
		form->addRow(new QLabel(weak ? "Questa istanza non espone proprietà configurabili."
					     : "Seleziona un'istanza da configurare.",
					body));
}

void PropertyPanel::addProperties(obs_properties_t *list, QFormLayout *form)
{
	obs_property_t *p = obs_properties_first(list);
	for (; p; obs_property_next(&p)) {
		if (!obs_property_visible(p))
			continue;
		const QString label = str(obs_property_description(p));
		QWidget *w = editor(p);
		w->setObjectName(str(obs_property_name(p)));
		w->setEnabled(obs_property_enabled(p));
		w->setToolTip(str(obs_property_long_description(p)));
		const auto type = obs_property_get_type(p);
		if (type == OBS_PROPERTY_BOOL || type == OBS_PROPERTY_BUTTON || type == OBS_PROPERTY_GROUP)
			form->addRow(w);
		else
			form->addRow(label, w);
	}
}

void PropertyPanel::edited(obs_property_t *p)
{
	touched.insert(str(obs_property_name(p)));
	// La ricostruzione è differita: il widget che emette il segnale è ancora in uso.
	if (obs_property_modified(p, draft))
		QTimer::singleShot(0, this, [this] { rebuild(); });
	if (changed)
		changed();
}

QWidget *PropertyPanel::editor(obs_property_t *p)
{
	const QByteArray key = obs_property_name(p);
	const char *k = key.constData();
	switch (obs_property_get_type(p)) {
	case OBS_PROPERTY_BOOL: {
		auto *c = new QCheckBox(str(obs_property_description(p)));
		c->setChecked(obs_data_get_bool(draft, k));
		connect(c, &QCheckBox::toggled, this, [=, this](bool on) {
			obs_data_set_bool(draft, key.constData(), on);
			edited(p);
		});
		return c;
	}
	case OBS_PROPERTY_INT: {
		auto *spin = new QSpinBox;
		spin->setRange(obs_property_int_min(p), obs_property_int_max(p));
		spin->setSingleStep(obs_property_int_step(p));
		spin->setSuffix(str(obs_property_int_suffix(p)));
		spin->setValue((int)obs_data_get_int(draft, k));
		auto commit = [=, this](int v) {
			obs_data_set_int(draft, key.constData(), v);
			edited(p);
		};
		if (obs_property_int_type(p) != OBS_NUMBER_SLIDER) {
			connect(spin, &QSpinBox::valueChanged, this, commit);
			return spin;
		}
		auto *box = new QWidget;
		auto *row = new QHBoxLayout(box);
		row->setContentsMargins(0, 0, 0, 0);
		auto *slider = new QSlider(Qt::Horizontal);
		slider->setRange(spin->minimum(), spin->maximum());
		slider->setSingleStep(spin->singleStep());
		slider->setValue(spin->value());
		row->addWidget(slider, 1);
		row->addWidget(spin);
		connect(slider, &QSlider::valueChanged, spin, &QSpinBox::setValue);
		connect(spin, &QSpinBox::valueChanged, this, [=](int v) {
			slider->setValue(v);
			commit(v);
		});
		return box;
	}
	case OBS_PROPERTY_FLOAT: {
		auto *spin = new QDoubleSpinBox;
		spin->setDecimals(4);
		spin->setRange(obs_property_float_min(p), obs_property_float_max(p));
		spin->setSingleStep(obs_property_float_step(p));
		spin->setSuffix(str(obs_property_float_suffix(p)));
		spin->setValue(obs_data_get_double(draft, k));
		connect(spin, &QDoubleSpinBox::valueChanged, this, [=, this](double v) {
			obs_data_set_double(draft, key.constData(), v);
			edited(p);
		});
		return spin;
	}
	case OBS_PROPERTY_TEXT: {
		const auto type = obs_property_text_type(p);
		if (type == OBS_TEXT_INFO) {
			auto *l = new QLabel(str(obs_data_get_string(draft, k)));
			l->setWordWrap(true);
			return l;
		}
		if (type == OBS_TEXT_MULTILINE) {
			auto *t = new QPlainTextEdit(str(obs_data_get_string(draft, k)));
			t->setMaximumHeight(100);
			connect(t, &QPlainTextEdit::textChanged, this, [=, this] {
				obs_data_set_string(draft, key.constData(), t->toPlainText().toUtf8().constData());
				edited(p);
			});
			return t;
		}
		auto *e = new QLineEdit(str(obs_data_get_string(draft, k)));
		if (type == OBS_TEXT_PASSWORD)
			e->setEchoMode(QLineEdit::Password);
		connect(e, &QLineEdit::textEdited, this, [=, this](const QString &v) {
			obs_data_set_string(draft, key.constData(), v.toUtf8().constData());
			edited(p);
		});
		return e;
	}
	case OBS_PROPERTY_PATH: {
		auto *box = new QWidget;
		auto *row = new QHBoxLayout(box);
		row->setContentsMargins(0, 0, 0, 0);
		auto *e = new QLineEdit(str(obs_data_get_string(draft, k)));
		auto *b = new QPushButton("Sfoglia");
		row->addWidget(e, 1);
		row->addWidget(b);
		connect(e, &QLineEdit::textChanged, this, [=, this](const QString &v) {
			obs_data_set_string(draft, key.constData(), v.toUtf8().constData());
			edited(p);
		});
		connect(b, &QPushButton::clicked, this, [=, this] {
			const auto type = obs_property_path_type(p);
			const QString filter = str(obs_property_path_filter(p));
			const QString start = e->text().isEmpty() ? str(obs_property_path_default_path(p)) : e->text();
			const QString v = type == OBS_PATH_DIRECTORY
						  ? QFileDialog::getExistingDirectory(this, {}, start)
					  : type == OBS_PATH_FILE_SAVE
						  ? QFileDialog::getSaveFileName(this, {}, start, filter)
						  : QFileDialog::getOpenFileName(this, {}, start, filter);
			if (!v.isEmpty())
				e->setText(v);
		});
		return box;
	}
	case OBS_PROPERTY_LIST: {
		auto *c = new QComboBox;
		const auto format = obs_property_list_format(p);
		const bool editable = obs_property_list_type(p) == OBS_COMBO_TYPE_EDITABLE;
		c->setEditable(editable);
		for (size_t i = 0; i < obs_property_list_item_count(p); i++) {
			QVariant v;
			if (format == OBS_COMBO_FORMAT_INT)
				v = (qlonglong)obs_property_list_item_int(p, i);
			else if (format == OBS_COMBO_FORMAT_FLOAT)
				v = obs_property_list_item_float(p, i);
			else if (format == OBS_COMBO_FORMAT_STRING)
				v = str(obs_property_list_item_string(p, i));
#if LIBOBS_API_MAJOR_VER >= 31
			else if (format == OBS_COMBO_FORMAT_BOOL)
				v = obs_property_list_item_bool(p, i);
#endif
			c->addItem(str(obs_property_list_item_name(p, i)), v);
		}
		QVariant current = str(obs_data_get_string(draft, k));
		if (format == OBS_COMBO_FORMAT_INT)
			current = (qlonglong)obs_data_get_int(draft, k);
		else if (format == OBS_COMBO_FORMAT_FLOAT)
			current = obs_data_get_double(draft, k);
		else if (format != OBS_COMBO_FORMAT_STRING)
			current = obs_data_get_bool(draft, k);
		const int index = c->findData(current);
		c->setCurrentIndex(index);
		if (editable && index < 0)
			c->setEditText(current.toString());
		auto commit = [=, this] {
			const int i = c->currentIndex();
			const bool typed = editable && c->currentText() != c->itemText(i);
			const QVariant v = typed ? QVariant(c->currentText()) : c->currentData();
			if (!v.isValid())
				return;
			if (format == OBS_COMBO_FORMAT_INT)
				obs_data_set_int(draft, key.constData(), v.toLongLong());
			else if (format == OBS_COMBO_FORMAT_FLOAT)
				obs_data_set_double(draft, key.constData(), v.toDouble());
			else if (format == OBS_COMBO_FORMAT_STRING)
				obs_data_set_string(draft, key.constData(), v.toString().toUtf8().constData());
			else
				obs_data_set_bool(draft, key.constData(), v.toBool());
			edited(p);
		};
		connect(c, &QComboBox::currentIndexChanged, this, commit);
		if (editable)
			connect(c, &QComboBox::editTextChanged, this, commit);
		return c;
	}
	case OBS_PROPERTY_COLOR:
	case OBS_PROPERTY_COLOR_ALPHA: {
		const bool alpha = obs_property_get_type(p) == OBS_PROPERTY_COLOR_ALPHA;
		auto *b = new QPushButton;
		auto show = [=, this] {
			QColor c = fromObs(obs_data_get_int(draft, key.constData()));
			if (!alpha)
				c.setAlpha(255);
			b->setText(c.name(alpha ? QColor::HexArgb : QColor::HexRgb));
		};
		show();
		connect(b, &QPushButton::clicked, this, [=, this] {
			const QColor c = QColorDialog::getColor(
				fromObs(obs_data_get_int(draft, key.constData())), this, {},
				alpha ? QColorDialog::ShowAlphaChannel : QColorDialog::ColorDialogOptions());
			if (!c.isValid() || !draft)
				return;
			obs_data_set_int(draft, key.constData(), toObs(c));
			show();
			edited(p);
		});
		return b;
	}
	case OBS_PROPERTY_FONT: {
		auto *b = new QPushButton("Scegli carattere");
		connect(b, &QPushButton::clicked, this, [=, this] {
			OBSDataAutoRelease old = obs_data_get_obj(draft, key.constData());
			QFont start(str(obs_data_get_string(old, "face")));
			bool ok = false;
			const QFont f = QFontDialog::getFont(&ok, start, this);
			if (!ok)
				return;
			OBSDataAutoRelease o = obs_data_create();
			obs_data_set_string(o, "face", f.family().toUtf8().constData());
			obs_data_set_string(o, "style", f.styleName().toUtf8().constData());
			obs_data_set_int(o, "size", f.pointSize());
			obs_data_set_int(o, "flags",
					 (f.bold() ? OBS_FONT_BOLD : 0) | (f.italic() ? OBS_FONT_ITALIC : 0) |
						 (f.underline() ? OBS_FONT_UNDERLINE : 0) |
						 (f.strikeOut() ? OBS_FONT_STRIKEOUT : 0));
			obs_data_set_obj(draft, key.constData(), o);
			edited(p);
		});
		return b;
	}
	case OBS_PROPERTY_BUTTON: {
		auto *b = new QPushButton(str(obs_property_description(p)));
		connect(b, &QPushButton::clicked, this, [=, this] {
			if (obs_property_button_type(p) == OBS_BUTTON_URL) {
				const QUrl url(str(obs_property_button_url(p)));
				if (url.scheme() == "https" || url.scheme() == "http")
					QDesktopServices::openUrl(url);
				return;
			}
			OBSSource s = lock();
			if (s && obs_property_button_clicked(p, s.Get()))
				QTimer::singleShot(0, this, [this] { load(); });
		});
		return b;
	}
	case OBS_PROPERTY_GROUP: {
		auto *g = new QGroupBox(str(obs_property_description(p)));
		auto *form = new QFormLayout(g);
		if (obs_property_group_type(p) == OBS_GROUP_CHECKABLE) {
			g->setCheckable(true);
			g->setChecked(obs_data_get_bool(draft, k));
			connect(g, &QGroupBox::toggled, this, [=, this](bool on) {
				obs_data_set_bool(draft, key.constData(), on);
				edited(p);
			});
		}
		addProperties(obs_property_group_content(p), form);
		return g;
	}
	default: {
		auto *l = new QLabel("Tipo di controllo non supportato: usa la finestra originale di OBS.");
		l->setWordWrap(true);
		return l;
	}
	}
}

bool PropertyPanel::apply()
{
	OBSSource s = lock();
	if (!s || !draft) {
		report("L'istanza non esiste più: nessuna modifica applicata.");
		return false;
	}
	OBSDataAutoRelease changes = obs_data_create();
	for (const QString &name : touched) {
		const QByteArray key = name.toUtf8();
		obs_data_item_t *item = obs_data_item_byname(draft, key.constData());
		if (!item)
			continue;
		const char *k = key.constData();
		switch (obs_data_item_gettype(item)) {
		case OBS_DATA_BOOLEAN:
			obs_data_set_bool(changes, k, obs_data_get_bool(draft, k));
			break;
		case OBS_DATA_STRING:
			obs_data_set_string(changes, k, obs_data_get_string(draft, k));
			break;
		case OBS_DATA_NUMBER:
			if (obs_data_item_numtype(item) == OBS_DATA_NUM_DOUBLE)
				obs_data_set_double(changes, k, obs_data_get_double(draft, k));
			else
				obs_data_set_int(changes, k, obs_data_get_int(draft, k));
			break;
		case OBS_DATA_OBJECT: {
			OBSDataAutoRelease o = obs_data_get_obj(draft, k);
			obs_data_set_obj(changes, k, o);
			break;
		}
		default:
			break;
		}
		obs_data_item_release(&item);
	}
	obs_source_update(s, changes);
	load();
	return true;
}

bool PropertyPanel::restore()
{
	OBSSource s = lock();
	OBSDataAutoRelease d = obs_data_create_from_json(snapshot.toUtf8().constData());
	if (!s || !d)
		return false;
	obs_source_reset_settings(s, d);
	load();
	return true;
}

bool PropertyPanel::defaults()
{
	OBSSource s = lock();
	if (!s)
		return false;
	OBSDataAutoRelease empty = obs_data_create();
	obs_source_reset_settings(s, empty);
	load();
	return true;
}
}
