#include <string.h>
#include <dev2d.h>
#include <gensf.h>

extern "C" void (*gen_uscale_func[BMT_TYPES])();
void (*gen_uscale_func[BMT_TYPES])();

static int init_gen_uscale_func()
{
	memset(gen_uscale_func, 0, sizeof(gen_uscale_func));
	gen_uscale_func[BMT_FLAT8] = (void (*)())gen_flat8_uscale;
	gen_uscale_func[BMT_RSD8] = (void (*)())gen_rsd8_uscale;
	gen_uscale_func[BMT_FLAT16] = (void (*)())gen_flat16_uscale;
	return 0;
}

static int gen_uscale_func_init = init_gen_uscale_func();
