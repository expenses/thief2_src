#include <string.h>
#include <fill.h>
#include <grnull.h>
#include <f32pix.h>

extern "C" void (*flat32_upix8_func[FILL_TYPES])();
void (*flat32_upix8_func[FILL_TYPES])();

static int init_flat32_upix8_func()
{
	memset(flat32_upix8_func, 0, sizeof(flat32_upix8_func));
	flat32_upix8_func[FILL_NORM] = (void (*)())flat32_norm_upix8;
	flat32_upix8_func[FILL_XOR] = (void (*)())flat32_xor_upix8;
	flat32_upix8_func[FILL_BLEND] = (void (*)())flat32_tluc_upix8;
	flat32_upix8_func[FILL_CLUT] = (void (*)())flat32_clut_upix8;
	flat32_upix8_func[FILL_SOLID] = (void (*)())flat32_solid_upix8;
	return 0;
}

static int flat32_upix8_func_init = init_flat32_upix8_func();
