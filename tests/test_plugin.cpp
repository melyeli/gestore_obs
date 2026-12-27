// Modulo di prova: simula un plugin installato dopo OUPM.
#include <obs-module.h>
#include <cstdlib>
OBS_DECLARE_MODULE()

static const char *name(void *) { return "Filtro di prova"; }
static void *create(obs_data_t *, obs_source_t *s) { return s; }
static void destroy(void *) {}
static void defaults(obs_data_t *d)
{
	obs_data_set_default_int(d, "strength", 10);
	obs_data_set_default_string(d, "mode", "a");
}
static obs_properties_t *properties(void *data)
{
	if (!data)
		abort(); // la discovery non deve interrogare il tipo senza istanza
	obs_properties_t *p = obs_properties_create();
	obs_properties_add_int_slider(p, "strength", "Intensita", 0, 100, 1);
	obs_properties_add_bool(p, "enabled", "Abilitato");
	obs_property_t *l = obs_properties_add_list(p, "mode", "Modo", OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	obs_property_list_add_string(l, "A", "a");
	obs_property_list_add_string(l, "B", "b");
	obs_properties_add_color(p, "color", "Colore");
	obs_properties_add_path(p, "file", "File", OBS_PATH_FILE, "*.*", nullptr);
	return p;
}

bool obs_module_load(void)
{
	static obs_source_info info = {};
	info.id = "oupm_test_filter";
	info.type = OBS_SOURCE_TYPE_FILTER;
	info.output_flags = OBS_SOURCE_VIDEO;
	info.get_name = name;
	info.create = create;
	info.destroy = destroy;
	info.get_defaults = defaults;
	info.get_properties = properties;
	obs_register_source(&info);
	return true;
}
