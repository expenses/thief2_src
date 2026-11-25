#include <string.h>
#include <dev2d.h>
#include <gentf.h>
#include <tftype.h>

extern "C" tmap_setup_func* gen_ulmap_setup_func[BMT_TYPES];
tmap_setup_func* gen_ulmap_setup_func[BMT_TYPES];

static int init_gen_ulmap_setup_func()
{
	memset(gen_ulmap_setup_func, 0, sizeof(gen_ulmap_setup_func));
	gen_ulmap_setup_func[BMT_FLAT8] = (tmap_setup_func*)gen_flat8_ulmap_setup;
	gen_ulmap_setup_func[BMT_FLAT16] = (tmap_setup_func*)gen_flat16_ulmap_setup;
	gen_ulmap_setup_func[BMT_RSD8] = (tmap_setup_func*)gen_rsd8_ulmap_setup;
	gen_ulmap_setup_func[BMT_FLAT32] = (tmap_setup_func*)gen_flat32_ulmap_setup;
	return 0;
}

static int gen_ulmap_setup_func_init = init_gen_ulmap_setup_func();
