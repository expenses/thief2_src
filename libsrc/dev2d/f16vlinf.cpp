#include <string.h>
#include <fill.h>
#include <grnull.h>
#include <f16lin.h>

extern "C" void (*flat16_uvline_func[FILL_TYPES])();
void (*flat16_uvline_func[FILL_TYPES])();

static int init_flat16_uvline_func()
{
	memset(flat16_uvline_func, 0, sizeof(flat16_uvline_func));
	flat16_uvline_func[FILL_NORM] = (void (*)())flat16_norm_uvline;
	flat16_uvline_func[FILL_XOR] = (void (*)())flat16_xor_uvline;
	flat16_uvline_func[FILL_BLEND] = (void (*)())flat16_tluc_uvline;
	flat16_uvline_func[FILL_CLUT] = (void (*)())flat16_clut_uvline;
	flat16_uvline_func[FILL_SOLID] = (void (*)())flat16_solid_uvline;
	return 0;
}

static int flat16_uvline_func_init = init_flat16_uvline_func();
