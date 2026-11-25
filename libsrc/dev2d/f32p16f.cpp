#include <string.h>
#include <fill.h>
#include <grnull.h>
#include <f32pix.h>

extern "C" void (*flat32_upix16_func[FILL_TYPES])();
void (*flat32_upix16_func[FILL_TYPES])();

static int init_flat32_upix16_func()
{
	memset(flat32_upix16_func, 0, sizeof(flat32_upix16_func));
	flat32_upix16_func[FILL_NORM] = (void (*)())flat32_norm_upix16;
	return 0;
}

static int flat32_upix16_func_init = init_flat32_upix16_func();
