#include <string.h>
#include <fill.h>
#include <grnull.h>
#include <fl8pix.h>

extern "C" void (*flat8_upix8_func[FILL_TYPES])();
void (*flat8_upix8_func[FILL_TYPES])();

static int init_flat8_upix8_func()
{
	memset(flat8_upix8_func, 0, sizeof(flat8_upix8_func));
	flat8_upix8_func[FILL_NORM] = (void (*)())flat8_norm_upix8;
	flat8_upix8_func[FILL_XOR] = (void (*)())flat8_xor_upix8;
	flat8_upix8_func[FILL_BLEND] = (void (*)())flat8_tluc_upix8;
	flat8_upix8_func[FILL_CLUT] = (void (*)())flat8_clut_upix8;
	flat8_upix8_func[FILL_SOLID] = (void (*)())flat8_solid_upix8;
	return 0;
}

static int flat8_upix8_func_init = init_flat8_upix8_func();
