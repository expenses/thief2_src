#include <string.h>
#include <dev2d.h>
#include <gensf.h>
#include <fl8sf.h>
#include <swarn.h>

#define MAKE_INDEX(type, fill, flag) ((type) * (FILL_TYPES * 2) + (fill) * 2 + (flag))

extern "C" void (*flat8_uscale_func[BMT_TYPES * FILL_TYPES * 2])();
void (*flat8_uscale_func[BMT_TYPES * FILL_TYPES * 2])();

static int init_flat8_uscale_func()
{
	memset(flat8_uscale_func, 0, sizeof(flat8_uscale_func));
	flat8_uscale_func[MAKE_INDEX(BMT_FLAT8, FILL_SOLID, BMF_TRANS)] = (void (*)())gen_flat8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_FLAT8, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gen_flat8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_FLAT8, FILL_BLEND, BMF_TRANS)] = (void (*)())gen_flat8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_FLAT8, FILL_BLEND, BMF_OPAQUE)] = (void (*)())gen_flat8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_FLAT8, FILL_XOR, BMF_TRANS)] = (void (*)())gen_flat8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_FLAT8, FILL_XOR, BMF_OPAQUE)] = (void (*)())gen_flat8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_RSD8, FILL_NORM, BMF_TRANS)] = (void (*)())gen_rsd8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_RSD8, FILL_NORM, BMF_OPAQUE)] = (void (*)())gen_rsd8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_RSD8, FILL_CLUT, BMF_TRANS)] = (void (*)())gen_rsd8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_RSD8, FILL_CLUT, BMF_OPAQUE)] = (void (*)())gen_rsd8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_RSD8, FILL_SOLID, BMF_TRANS)] = (void (*)())gen_rsd8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_RSD8, FILL_SOLID, BMF_OPAQUE)] = (void (*)())gen_rsd8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_RSD8, FILL_BLEND, BMF_TRANS)] = (void (*)())gen_rsd8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_RSD8, FILL_BLEND, BMF_OPAQUE)] = (void (*)())gen_rsd8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_RSD8, FILL_XOR, BMF_TRANS)] = (void (*)())gen_rsd8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_RSD8, FILL_XOR, BMF_OPAQUE)] = (void (*)())gen_rsd8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_FLAT8, FILL_NORM, BMF_TRANS)] = (void (*)())trans_8to8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_FLAT8, FILL_NORM, BMF_OPAQUE)] = (void (*)())opaque_8to8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_FLAT8, FILL_CLUT, BMF_TRANS)] = (void (*)())trans_clut_8to8_uscale;
	flat8_uscale_func[MAKE_INDEX(BMT_FLAT8, FILL_CLUT, BMF_OPAQUE)] = (void (*)())opaque_clut_8to8_uscale;
	return 0;
}

static int flat8_uscale_func_init = init_flat8_uscale_func();
