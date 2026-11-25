#include <string.h>
#include <bitmap.h>
#include <fill.h>
#include <grnull.h>
#include <f32bm.h>

#define MAKE_INDEX(type, fill, flag) ((type) * (FILL_TYPES * 2) + (fill) * 2 + (flag))

extern "C" void (*flat32_ubitmap_func[BMT_TYPES * FILL_TYPES * 2])();
void (*flat32_ubitmap_func[BMT_TYPES * FILL_TYPES * 2])();

static int init_flat32_ubitmap_func()
{
	memset(flat32_ubitmap_func, 0, sizeof(flat32_ubitmap_func));
	flat32_ubitmap_func[MAKE_INDEX(BMT_FLAT32, FILL_CLUT, BMF_TRANS)] = (void (*)())gr_null;
	flat32_ubitmap_func[MAKE_INDEX(BMT_FLAT32, FILL_SOLID, BMF_TRANS)] = (void (*)())gr_null;
	flat32_ubitmap_func[MAKE_INDEX(BMT_FLAT32, FILL_BLEND, BMF_TRANS)] = (void (*)())gr_null;
	flat32_ubitmap_func[MAKE_INDEX(BMT_FLAT32, FILL_XOR, BMF_TRANS)] = (void (*)())gr_null;
	flat32_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_NORM, BMF_TRANS)] = (void (*)())flat32_mono_trans_ubitmap;
	flat32_ubitmap_func[MAKE_INDEX(BMT_MONO, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat32_mono_opaque_ubitmap;
	flat32_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_NORM, BMF_TRANS)] = (void (*)())flat32_flat8_trans_ubitmap;
	flat32_ubitmap_func[MAKE_INDEX(BMT_FLAT8, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat32_flat8_opaque_ubitmap;
	flat32_ubitmap_func[MAKE_INDEX(BMT_FLAT16, FILL_NORM, BMF_TRANS)] = (void (*)())flat32_flat16_trans_ubitmap;
	flat32_ubitmap_func[MAKE_INDEX(BMT_FLAT16, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat32_flat16_opaque_ubitmap;
	flat32_ubitmap_func[MAKE_INDEX(BMT_FLAT32, FILL_NORM, BMF_TRANS)] = (void (*)())flat32_flat32_trans_ubitmap;
	flat32_ubitmap_func[MAKE_INDEX(BMT_FLAT32, FILL_NORM, BMF_OPAQUE)] = (void (*)())flat32_flat32_opaque_ubitmap;
	flat32_ubitmap_func[MAKE_INDEX(BMT_FLAT32, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gr_scream;
	flat32_ubitmap_func[MAKE_INDEX(BMT_FLAT32, FILL_BLEND, BMF_OPAQUE)] = (void (*)())gr_scream;
	flat32_ubitmap_func[MAKE_INDEX(BMT_FLAT32, FILL_XOR, BMF_OPAQUE)] = (void (*)())gr_scream;
	return 0;
}

static int flat32_ubitmap_func_init = init_flat32_ubitmap_func();
