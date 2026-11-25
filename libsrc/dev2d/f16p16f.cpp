#include <string.h>
#include <fill.h>
#include <grnull.h>
#include <f16pix.h>

extern "C" void (*flat16_upix16_func[FILL_TYPES])();
void (*flat16_upix16_func[FILL_TYPES])();

static int init_flat16_upix16_func()
{
	memset(flat16_upix16_func, 0, sizeof(flat16_upix16_func));
	flat16_upix16_func[FILL_NORM] = (void (*)())flat16_norm_upix16;
	flat16_upix16_func[FILL_XOR] = (void (*)())flat16_xor_upix16;
	flat16_upix16_func[FILL_BLEND] = (void (*)())flat16_tluc_upix16;
	flat16_upix16_func[FILL_CLUT] = (void (*)())flat16_clut_upix16;
	flat16_upix16_func[FILL_SOLID] = (void (*)())flat16_solid_upix16;
	return 0;
}

static int flat16_upix16_func_init = init_flat16_upix16_func();
