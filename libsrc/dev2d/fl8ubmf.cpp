#include <string.h>
#include <bitmap.h>
#include <fill.h>
#include <fl8bm.h>
#include <genbm.h>
#include <grnull.h>

#define MAKE_INDEX(type, fill, flag) ((type) * (FILL_TYPES * 2) + (fill) * 2 + (flag))

extern "C" void (*flat8_ubitmap_func[BMT_TYPES * FILL_TYPES * 2])();
void (*flat8_ubitmap_func[BMT_TYPES * FILL_TYPES * 2])();

static int init_flat8_ubitmap_func()
{
	memset(flat8_ubitmap_func, 0, sizeof(flat8_ubitmap_func));
	flat8_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_BLEND, BMF_OPAQUE)] = (void (*)())gen_mono_opaque_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_XOR, BMF_OPAQUE)] = (void (*)())gen_mono_opaque_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_BLEND, BMF_OPAQUE)] = (void (*)())gen_flat8_opaque_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_XOR, BMF_OPAQUE)] = (void (*)())gen_flat8_opaque_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_NORM, BMF_TRANS)] = (void (*)())flat8_rsd8_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat8_rsd8_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_BLEND, BMF_TRANS)] = (void (*)())gen_mono_trans_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_XOR, BMF_TRANS)] = (void (*)())gen_mono_trans_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_CLUT, BMF_TRANS)] = (void (*)())gen_rsd8_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_CLUT, BMF_OPAQUE)] = (void (*)())gen_rsd8_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_SOLID, BMF_TRANS)] = (void (*)())gen_rsd8_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gen_rsd8_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_BLEND, BMF_TRANS)] = (void (*)())gen_rsd8_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_BLEND, BMF_OPAQUE)] = (void (*)())gen_rsd8_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_XOR, BMF_TRANS)] = (void (*)())gen_rsd8_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_XOR, BMF_OPAQUE)] = (void (*)())gen_rsd8_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_NORM, BMF_TRANS)] = (void (*)())flat8_mono_trans_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat8_mono_opaque_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_CLUT, BMF_TRANS)] = (void (*)())flat8_mono_trans_clut_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_CLUT, BMF_OPAQUE)] = (void (*)())flat8_mono_opaque_clut_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_SOLID, BMF_TRANS)] = (void (*)())flat8_mono_trans_solid_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gen_opaque_solid_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_NORM, BMF_TRANS)] = (void (*)())flat8_flat8_trans_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat8_flat8_opaque_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_CLUT, BMF_TRANS)] = (void (*)())flat8_flat8_trans_clut_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_CLUT, BMF_OPAQUE)] = (void (*)())flat8_flat8_opaque_clut_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_SOLID, BMF_TRANS)] = (void (*)())flat8_flat8_trans_solid_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gen_opaque_solid_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_BLEND, BMF_TRANS)] = (void (*)())gen_flat8_trans_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_XOR, BMF_TRANS)] = (void (*)())gen_flat8_trans_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_BANK8, FILL_NORM, BMF_TRANS)] = (void (*)())flat8_bank8_trans_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_BANK8, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat8_bank8_opaque_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_MODEX, FILL_NORM, BMF_TRANS)] = (void (*)())flat8_modex_trans_ubitmap;
	flat8_ubitmap_func[MAKE_INDEX(BMT_MODEX, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat8_modex_opaque_ubitmap;
	return 0;
}

static int flat8_ubitmap_func_init = init_flat8_ubitmap_func();
