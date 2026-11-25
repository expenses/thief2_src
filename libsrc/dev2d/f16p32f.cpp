#include <string.h>
#include <fill.h>
#include <grnull.h>
#include <f16pix.h>

extern "C" void (*flat16_upix32_func[FILL_TYPES])();
void (*flat16_upix32_func[FILL_TYPES])();

static int init_flat16_upix32_func()
{
	memset(flat16_upix32_func, 0, sizeof(flat16_upix32_func));
	flat16_upix32_func[FILL_NORM] = (void (*)())flat16_norm_upix32;
	flat16_upix32_func[FILL_CLUT] = (void (*)())flat16_clut_upix32;
	return 0;
}

static int flat16_upix32_func_init = init_flat16_upix32_func();
