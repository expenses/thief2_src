#include <string.h>
#include <dev2d.h>
#include <gentf.h>
#include <tftype.h>

extern "C" tmap_setup_func* gen_lit_ulmap_setup_func[BMT_TYPES];
tmap_setup_func* gen_lit_ulmap_setup_func[BMT_TYPES];

static int init_gen_lit_ulmap_setup_func()
{
	memset(gen_lit_ulmap_setup_func, 0, sizeof(gen_lit_ulmap_setup_func));
	gen_lit_ulmap_setup_func[BMT_FLAT8] = (tmap_setup_func*)gen_flat8_lit_ulmap_setup;
	gen_lit_ulmap_setup_func[BMT_FLAT16] = (tmap_setup_func*)gen_flat16_lit_ulmap_setup;
	gen_lit_ulmap_setup_func[BMT_RSD8] = (tmap_setup_func*)gen_rsd8_ulmap_setup;
	return 0;
}

static int gen_lit_ulmap_setup_func_init = init_gen_lit_ulmap_setup_func();
