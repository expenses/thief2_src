#include <string.h>
#include <dev2d.h>
#include "icanvas.h"
#include "general.h"
#include "flat8.h"

extern "C" void (*g2d_default_flat8_canvas_table[G2C_TYPES])();
void (*g2d_default_flat8_canvas_table[G2C_TYPES])();

static int init_g2d_default_flat8_canvas_table()
{
	memset(g2d_default_flat8_canvas_table, 0, sizeof(g2d_default_flat8_canvas_table));
	g2d_default_flat8_canvas_table[G2C_ULINE_EXPOSE] = (void (*)())g2_flat8_uline_expose;
	g2d_default_flat8_canvas_table[G2C_ULINE] = (void (*)())g2_flat8_uline;
	g2d_default_flat8_canvas_table[G2C_USCALE_EXPOSE] = (void (*)())flat8_uscale_expose;
	g2d_default_flat8_canvas_table[G2C_USCALE] = (void (*)())flat8_uscale;
	g2d_default_flat8_canvas_table[G2C_SCALE_EXPOSE] = (void (*)())flat8_scale_expose;
	g2d_default_flat8_canvas_table[G2C_SCALE] = (void (*)())flat8_scale;
	g2d_default_flat8_canvas_table[G2C_UPOLY] = (void (*)())gen_upoly_setup;
	g2d_default_flat8_canvas_table[G2C_USPOLY] = (void (*)())flat8_uspoly_setup;
	g2d_default_flat8_canvas_table[G2C_ULMAP] = (void (*)())flat8_ulmap_setup;
	g2d_default_flat8_canvas_table[G2C_UPMAP] = (void (*)())flat8_upmap_setup;
	g2d_default_flat8_canvas_table[G2C_LIT_ULMAP] = (void (*)())flat8_lit_ulmap_setup;
	g2d_default_flat8_canvas_table[G2C_LIT_UPMAP] = (void (*)())flat8_lit_upmap_setup;
	return 0;
}

static int g2d_default_flat8_canvas_table_init = init_g2d_default_flat8_canvas_table();
