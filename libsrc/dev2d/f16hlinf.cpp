#include <string.h>
#include <fill.h>
#include <grnull.h>
#include <f16lin.h>

extern "C" void (*flat16_uhline_func[FILL_TYPES])();
void (*flat16_uhline_func[FILL_TYPES])();

static int init_flat16_uhline_func()
{
	memset(flat16_uhline_func, 0, sizeof(flat16_uhline_func));
	flat16_uhline_func[FILL_NORM] = (void (*)())flat16_norm_uhline;
	flat16_uhline_func[FILL_XOR] = (void (*)())flat16_xor_uhline;
	flat16_uhline_func[FILL_BLEND] = (void (*)())flat16_tluc_uhline;
	flat16_uhline_func[FILL_CLUT] = (void (*)())flat16_clut_uhline;
	flat16_uhline_func[FILL_SOLID] = (void (*)())flat16_solid_uhline;
	return 0;
}

static int flat16_uhline_func_init = init_flat16_uhline_func();
