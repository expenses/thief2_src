#include <string.h>
#include <bitmap.h>
#include <genbm.h>
#include <grnull.h>

extern "C" void (*gen_bitmap_func[BMT_TYPES])();
void (*gen_bitmap_func[BMT_TYPES])();

static int init_gen_bitmap_func()
{
	memset(gen_bitmap_func, 0, sizeof(gen_bitmap_func));
	gen_bitmap_func[BMT_MODEX] = (void (*)())gen_modex_bitmap;
	gen_bitmap_func[BMT_MONO] = (void (*)())gen_mono_bitmap;
	gen_bitmap_func[BMT_FLAT8] = (void (*)())gen_flat8_bitmap;
	gen_bitmap_func[BMT_FLAT16] = (void (*)())gen_flat16_bitmap;
	gen_bitmap_func[BMT_RSD8] = (void (*)())gen_rsd8_bitmap;
	gen_bitmap_func[BMT_BANK8] = (void (*)())gen_flat8_bitmap;
	gen_bitmap_func[BMT_TLUC8] = (void (*)())gen_flat8_bitmap;
	gen_bitmap_func[BMT_FLAT32] = (void (*)())gen_flat32_bitmap;
	return 0;
}

static int gen_bitmap_func_init = init_gen_bitmap_func();
