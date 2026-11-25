#include <string.h>
#include <dev2d.h>
#include <gensf.h>

extern "C" void (*gen_scale_func[BMT_TYPES])();
void (*gen_scale_func[BMT_TYPES])();

static int init_gen_scale_func()
{
	memset(gen_scale_func, 0, sizeof(gen_scale_func));
	gen_scale_func[BMT_FLAT8] = (void (*)())gen_flat8_scale;
	gen_scale_func[BMT_RSD8] = (void (*)())gen_rsd8_scale;
	gen_scale_func[BMT_FLAT16] = (void (*)())gen_flat16_scale;
	gen_scale_func[BMT_FLAT32] = (void (*)())gen_flat32_scale;
	return 0;
}

static int gen_scale_func_init = init_gen_scale_func();
