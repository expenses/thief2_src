#include <string.h>
#include <fill.h>
#include <grnull.h>
#include <fl8lin.h>

extern "C" void (*flat8_uvline_func[FILL_TYPES])();
void (*flat8_uvline_func[FILL_TYPES])();

static int init_flat8_uvline_func()
{
	memset(flat8_uvline_func, 0, sizeof(flat8_uvline_func));
	flat8_uvline_func[FILL_NORM] = (void (*)())flat8_norm_uvline;
	flat8_uvline_func[FILL_XOR] = (void (*)())flat8_xor_uvline;
	flat8_uvline_func[FILL_BLEND] = (void (*)())flat8_tluc_uvline;
	flat8_uvline_func[FILL_CLUT] = (void (*)())flat8_clut_uvline;
	flat8_uvline_func[FILL_SOLID] = (void (*)())flat8_solid_uvline;
	return 0;
}

static int flat8_uvline_func_init = init_flat8_uvline_func();
