#include <string.h>
#include <fill.h>
#include <grnull.h>
#include <f32lin.h>

extern "C" void (*flat32_uhline_func[FILL_TYPES])();
void (*flat32_uhline_func[FILL_TYPES])();

static int init_flat32_uhline_func()
{
	memset(flat32_uhline_func, 0, sizeof(flat32_uhline_func));
	flat32_uhline_func[FILL_NORM] = (void (*)())flat32_norm_uhline;
	flat32_uhline_func[FILL_XOR] = (void (*)())flat32_xor_uhline;
	return 0;
}

static int flat32_uhline_func_init = init_flat32_uhline_func();
