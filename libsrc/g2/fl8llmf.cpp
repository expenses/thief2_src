#include <string.h>
#include <dev2d.h>
#include <gentf.h>
#include <fl8tf.h>
#include <tftype.h>

#define MAKE_INDEX(type, fill, flag) ((type) * (FILL_TYPES * 2) + (fill) * 2 + (flag))

extern "C" tmap_setup_func* flat8_lit_ulmap_setup_func[BMT_TYPES * FILL_TYPES * 2];
tmap_setup_func* flat8_lit_ulmap_setup_func[BMT_TYPES * FILL_TYPES * 2];

static int init_flat8_lit_ulmap_setup_func()
{
	memset(flat8_lit_ulmap_setup_func, 0, sizeof(flat8_lit_ulmap_setup_func));
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_NORM, BMF_TRANS)] = (tmap_setup_func*)gen_flat8_lit_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_CLUT, BMF_TRANS)] = (tmap_setup_func*)gen_flat8_lit_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_CLUT, BMF_OPAQUE)] = (tmap_setup_func*)gen_flat8_lit_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_SOLID, BMF_TRANS)] = (tmap_setup_func*)gen_flat8_lit_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_SOLID, BMF_OPAQUE)] = (tmap_setup_func*)gen_flat8_lit_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_BLEND, BMF_TRANS)] = (tmap_setup_func*)gen_flat8_lit_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_BLEND, BMF_OPAQUE)] = (tmap_setup_func*)gen_flat8_lit_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_XOR, BMF_TRANS)] = (tmap_setup_func*)gen_flat8_lit_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_XOR, BMF_OPAQUE)] = (tmap_setup_func*)gen_flat8_lit_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_NORM, BMF_TRANS)] = (tmap_setup_func*)gen_rsd8_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_NORM, BMF_OPAQUE)] = (tmap_setup_func*)gen_rsd8_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_CLUT, BMF_TRANS)] = (tmap_setup_func*)gen_rsd8_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_CLUT, BMF_OPAQUE)] = (tmap_setup_func*)gen_rsd8_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_SOLID, BMF_TRANS)] = (tmap_setup_func*)gen_rsd8_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_SOLID, BMF_OPAQUE)] = (tmap_setup_func*)gen_rsd8_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_BLEND, BMF_TRANS)] = (tmap_setup_func*)gen_rsd8_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_BLEND, BMF_OPAQUE)] = (tmap_setup_func*)gen_rsd8_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_XOR, BMF_TRANS)] = (tmap_setup_func*)gen_rsd8_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_XOR, BMF_OPAQUE)] = (tmap_setup_func*)gen_rsd8_ulmap_setup;
	flat8_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_NORM, BMF_OPAQUE)] = (tmap_setup_func*)opaque_lit_8to8_setup;
	return 0;
}

static int flat8_lit_ulmap_setup_func_init = init_flat8_lit_ulmap_setup_func();
