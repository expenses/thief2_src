#include <string.h>
#include <dev2d.h>
#include <gentf.h>
#include <f16tf.h>
#include <tftype.h>

#define MAKE_INDEX(type, fill, flag) ((type) * (FILL_TYPES * 2) + (fill) * 2 + (flag))

extern "C" void (*flat16_lit_ulmap_setup_func[BMT_TYPES * FILL_TYPES * 2])();
void (*flat16_lit_ulmap_setup_func[BMT_TYPES * FILL_TYPES * 2])();

static int init_flat16_lit_ulmap_setup_func()
{
	memset(flat16_lit_ulmap_setup_func, 0, sizeof(flat16_lit_ulmap_setup_func));
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_NORM, BMF_TRANS)] = (void (*)())gen_flat8_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_CLUT, BMF_TRANS)] = (void (*)())gen_flat8_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_CLUT, BMF_OPAQUE)] = (void (*)())gen_flat8_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_SOLID, BMF_TRANS)] = (void (*)())gen_flat8_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gen_flat8_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_BLEND, BMF_TRANS)] = (void (*)())gen_flat8_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_BLEND, BMF_OPAQUE)] = (void (*)())gen_flat8_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_XOR, BMF_TRANS)] = (void (*)())gen_flat8_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_XOR, BMF_OPAQUE)] = (void (*)())gen_flat8_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT16, FILL_NORM, BMF_TRANS)] = (void (*)())gen_flat16_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT16, FILL_NORM, BMF_OPAQUE)] = (void (*)())gen_flat16_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT16, FILL_CLUT, BMF_TRANS)] = (void (*)())gen_flat16_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT16, FILL_CLUT, BMF_OPAQUE)] = (void (*)())gen_flat16_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT16, FILL_SOLID, BMF_TRANS)] = (void (*)())gen_flat16_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT16, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gen_flat16_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT16, FILL_BLEND, BMF_TRANS)] = (void (*)())gen_flat16_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT16, FILL_BLEND, BMF_OPAQUE)] = (void (*)())gen_flat16_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT16, FILL_XOR, BMF_TRANS)] = (void (*)())gen_flat16_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT16, FILL_XOR, BMF_OPAQUE)] = (void (*)())gen_flat16_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_NORM, BMF_TRANS)] = (void (*)())gen_rsd8_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_NORM, BMF_OPAQUE)] = (void (*)())gen_rsd8_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_CLUT, BMF_TRANS)] = (void (*)())gen_rsd8_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_CLUT, BMF_OPAQUE)] = (void (*)())gen_rsd8_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_SOLID, BMF_TRANS)] = (void (*)())gen_rsd8_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gen_rsd8_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_BLEND, BMF_TRANS)] = (void (*)())gen_rsd8_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_BLEND, BMF_OPAQUE)] = (void (*)())gen_rsd8_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_XOR, BMF_TRANS)] = (void (*)())gen_rsd8_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_RSD8, FILL_XOR, BMF_OPAQUE)] = (void (*)())gen_rsd8_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT32, FILL_NORM, BMF_TRANS)] = (void (*)())gen_flat32_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT32, FILL_NORM, BMF_OPAQUE)] = (void (*)())gen_flat32_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT32, FILL_CLUT, BMF_TRANS)] = (void (*)())gen_flat32_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT32, FILL_CLUT, BMF_OPAQUE)] = (void (*)())gen_flat32_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT32, FILL_SOLID, BMF_TRANS)] = (void (*)())gen_flat32_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT32, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gen_flat32_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT32, FILL_BLEND, BMF_TRANS)] = (void (*)())gen_flat32_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT32, FILL_BLEND, BMF_OPAQUE)] = (void (*)())gen_flat32_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT32, FILL_XOR, BMF_TRANS)] = (void (*)())gen_flat32_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT32, FILL_XOR, BMF_OPAQUE)] = (void (*)())gen_flat32_lit_ulmap_setup;
	flat16_lit_ulmap_setup_func[MAKE_INDEX(BMT_FLAT8, FILL_NORM, BMF_OPAQUE)] = (void (*)())opaque_lit_8to16_setup;
	return 0;
}

static int flat16_lit_ulmap_setup_func_init = init_flat16_lit_ulmap_setup_func();
