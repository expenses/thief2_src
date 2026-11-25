#include <string.h>
#include <dev2d.h>
#include <fl8lf.h>
#include <lftype.h>

extern "C" g2ul_func* flat8_uline_func[FILL_TYPES];
g2ul_func* flat8_uline_func[FILL_TYPES];

static int init_flat8_uline_func()
{
	memset(flat8_uline_func, 0, sizeof(flat8_uline_func));
	flat8_uline_func[FILL_NORM] = (g2ul_func*)flat8_uline_norm;
	flat8_uline_func[FILL_CLUT] = (g2ul_func*)flat8_uline_clut;
	flat8_uline_func[FILL_SOLID] = (g2ul_func*)flat8_uline_solid;
	flat8_uline_func[FILL_BLEND] = (g2ul_func*)flat8_uline_blend;
	flat8_uline_func[FILL_XOR] = (g2ul_func*)flat8_uline_xor;
	return 0;
}

static int flat8_uline_func_init = init_flat8_uline_func();
