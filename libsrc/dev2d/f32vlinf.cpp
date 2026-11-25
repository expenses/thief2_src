#include <string.h>
#include <fill.h>
#include <grnull.h>
#include <f32lin.h>

extern "C" void (*flat32_uvline_func[FILL_TYPES])();
void (*flat32_uvline_func[FILL_TYPES])();

static int init_flat32_uvline_func()
{
	memset(flat32_uvline_func, 0, sizeof(flat32_uvline_func));
	flat32_uvline_func[FILL_NORM] = (void (*)())flat32_norm_uvline;
	flat32_uvline_func[FILL_XOR] = (void (*)())flat32_xor_uvline;
	flat32_uvline_func[FILL_CLUT] = (void (*)())flat32_clut_uvline;
	flat32_uvline_func[FILL_SOLID] = (void (*)())flat32_solid_uvline;
	return 0;
}

static int flat32_uvline_func_init = init_flat32_uvline_func();
