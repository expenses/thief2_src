#include <string.h>
#include <bitmap.h>
#include <fill.h>
#include <f16bm.h>
#include <genbm.h>
#include <grnull.h>

#define MAKE_INDEX(type, fill, flag) ((type) * (FILL_TYPES * 2) + (fill) * 2 + (flag))

extern "C" void (*flat16_ubitmap_func[BMT_TYPES * FILL_TYPES * 2])();
void (*flat16_ubitmap_func[BMT_TYPES * FILL_TYPES * 2])();

static int init_flat16_ubitmap_func()
{
	memset(flat16_ubitmap_func, 0, sizeof(flat16_ubitmap_func));
	flat16_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_BLEND, BMF_OPAQUE)] = (void (*)())gen_mono_opaque_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_XOR, BMF_OPAQUE)] = (void (*)())gen_mono_opaque_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_BLEND, BMF_OPAQUE)] = (void (*)())gen_flat8_opaque_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_XOR, BMF_OPAQUE)] = (void (*)())gen_flat8_opaque_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_BLEND, BMF_TRANS)] = (void (*)())gen_mono_trans_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_XOR, BMF_TRANS)] = (void (*)())gen_mono_trans_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_NORM, BMF_TRANS)] = (void (*)())flat16_rsd8_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat16_rsd8_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_BLEND, BMF_TRANS)] = (void (*)())gen_flat8_trans_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_XOR, BMF_TRANS)] = (void (*)())gen_flat8_trans_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_CLUT, BMF_TRANS)] = (void (*)())gen_rsd8_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_CLUT, BMF_OPAQUE)] = (void (*)())gen_rsd8_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_SOLID, BMF_TRANS)] = (void (*)())gen_rsd8_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gen_rsd8_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_XOR, BMF_TRANS)] = (void (*)())gen_rsd8_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_XOR, BMF_OPAQUE)] = (void (*)())gen_rsd8_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_BLEND, BMF_TRANS)] = (void (*)())flat16_rsd8_blend_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_RSD8, FILL_BLEND, BMF_OPAQUE)] = (void (*)())flat16_rsd8_blend_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT16, FILL_CLUT, BMF_TRANS)] = (void (*)())gen_flat16_trans_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT16, FILL_SOLID, BMF_TRANS)] = (void (*)())gen_flat16_trans_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT16, FILL_BLEND, BMF_TRANS)] = (void (*)())gen_flat16_trans_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT16, FILL_XOR, BMF_TRANS)] = (void (*)())gen_flat16_trans_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_NORM, BMF_TRANS)] = (void (*)())flat16_mono_trans_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat16_mono_opaque_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_CLUT, BMF_TRANS)] = (void (*)())flat16_mono_trans_clut_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_CLUT, BMF_OPAQUE)] = (void (*)())flat16_mono_opaque_clut_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_SOLID, BMF_TRANS)] = (void (*)())flat16_mono_trans_solid_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gen_opaque_solid_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_NORM, BMF_TRANS)] = (void (*)())flat16_flat8_trans_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat16_flat8_opaque_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_CLUT, BMF_TRANS)] = (void (*)())flat16_flat8_trans_clut_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_CLUT, BMF_OPAQUE)] = (void (*)())flat16_flat8_opaque_clut_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_SOLID, BMF_TRANS)] = (void (*)())flat16_flat8_trans_solid_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gen_opaque_solid_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT16, FILL_NORM, BMF_TRANS)] = (void (*)())flat16_flat16_trans_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT16, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat16_flat16_opaque_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT16, FILL_CLUT, BMF_OPAQUE)] = (void (*)())flat16_flat16_opaque_clut_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT16, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gen_flat16_opaque_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT16, FILL_BLEND, BMF_OPAQUE)] = (void (*)())gen_flat16_opaque_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT16, FILL_XOR, BMF_OPAQUE)] = (void (*)())gen_flat16_opaque_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT32, FILL_NORM, BMF_TRANS)] = (void (*)())flat16_flat32_trans_ubitmap;
	flat16_ubitmap_func[MAKE_INDEX(BMT_FLAT32, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat16_flat32_opaque_ubitmap;
	return 0;
}

static int flat16_ubitmap_func_init = init_flat16_ubitmap_func();
