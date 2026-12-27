#include "../src/core/config.hpp"
#include "../src/core/registry.hpp"
#include "../src/ui/property_panel.hpp"
#include <QApplication>
#include <QCheckBox>
#include <QSpinBox>
#include <QTemporaryDir>
#include <cstdio>

using namespace oupm;
static int failed = 0;
#define CHECK(x)                                                        \
	do {                                                            \
		const bool ok = (x);                                    \
		printf("%s %s\n", ok ? "OK  " : "FAIL", #x);            \
		failed += !ok;                                          \
	} while (0)

static const Plugin *find(const QVector<Plugin> &v, const QString &key)
{
	for (const auto &p : v)
		if (p.key == key)
			return &p;
	return nullptr;
}

static void load(const char *path)
{
	obs_module_t *m = nullptr;
	CHECK(obs_open_module(&m, path, "") == MODULE_SUCCESS && obs_init_module(m));
}

int main(int argc, char **argv)
{
	QApplication app(argc, argv);
	if (!obs_startup("en-US", nullptr, nullptr)) {
		puts("FAIL obs_startup (su Linux serve un display, es. xvfb-run)");
		return 1;
	}
	QTemporaryDir dir;
	AdapterManager adapters;

	CHECK(!find(discover(adapters), "oupm-test-plugin"));
	load(TEST_PLUGIN); // "installazione" di un nuovo plugin
	load(EMPTY_PLUGIN);

	QFile f(dir.filePath("t.json"));
	CHECK(f.open(QIODevice::WriteOnly));
	f.write(R"({"module":"oupm-test-plugin","typeIds":["oupm_test_filter"]})");
	f.close();
	adapters.loadDirectory(dir.path());

	auto found = discover(adapters);
	const Plugin *p = find(found, "oupm-test-plugin");
	CHECK(p && p->components.size() == 1 && p->compat == Compat::Automatic);
	CHECK(p && !p->components.isEmpty() && p->components[0].kind == Kind::Filter);
	const Plugin *empty = find(found, "oupm-empty-plugin");
	CHECK(empty && empty->components.isEmpty() && empty->compat == Compat::None);

	{
		OBSSourceAutoRelease a = obs_source_create("oupm_test_filter", "A", nullptr, nullptr);
		OBSSourceAutoRelease b = obs_source_create("oupm_test_filter", "B", nullptr, nullptr);
		PropertyPanel panel;
		panel.setSource(a);
		auto *spin = panel.findChild<QSpinBox *>();
		auto *box = panel.findChild<QCheckBox *>("enabled");
		CHECK(spin && box && spin->value() == 10);
		if (spin && box) {
			spin->setValue(42);
			box->setChecked(true);
		}
		auto value = [](obs_source_t *s) {
			OBSDataAutoRelease d = obs_source_get_settings(s);
			return obs_data_get_int(d, "strength");
		};
		CHECK(panel.dirty() && value(a) == 10);
		CHECK(panel.apply() && value(a) == 42 && value(b) == 10);
		CHECK(panel.restore() && value(a) == 10);
		panel.setSource(b);
		b = nullptr; // istanza rimossa mentre il pannello è aperto
		CHECK(!panel.apply());
	}

	{
		OBSSceneAutoRelease scene = obs_scene_create("Scena");
		OBSSourceAutoRelease f = obs_source_create("oupm_test_filter", "F", nullptr, nullptr);
		obs_source_filter_add(obs_scene_get_source(scene), f);
		const auto list = instancesOf("oupm_test_filter");
		bool listed = false;
		for (const auto &i : list)
			listed |= i.label == "Scena › F";
		CHECK(listed);
		obs_source_filter_remove(obs_scene_get_source(scene), f);
	}

	Prefs prefs;
	prefs.lastModule = "x";
	prefs.knownModules = {"a", "b"};
	CHECK(savePrefs(dir.filePath("s.json"), prefs));
	CHECK(loadPrefs(dir.filePath("s.json")).knownModules == prefs.knownModules);

	obs_shutdown();
	printf("%s (%d errori)\n", failed ? "FALLITO" : "SUPERATO", failed);
	return failed != 0;
}
