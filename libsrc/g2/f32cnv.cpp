#include <string.h>
#include <dev2d.h>
#include "icanvas.h"
#include "general.h"
#include "flat16.h"

extern "C" {
extern void hw2d_g2_uline();
extern void hw2d_g2_uline_expose();
extern void hw2d_g2_uscale();
extern void hw2d_g2_uscale_expose();
extern void hw2d_g2_scale();
extern void hw2d_g2_scale_expose();
}

extern "C" void (*g2d_default_flat32_canvas_table[G2C_TYPES])();
void (*g2d_default_flat32_canvas_table[G2C_TYPES])();

static int init_g2d_default_flat32_canvas_table()
{
	memset(g2d_default_flat32_canvas_table, 0, sizeof(g2d_default_flat32_canvas_table));
	g2d_default_flat32_canvas_table[G2C_ULINE_EXPOSE] = (void (*)())gen_uline_expose;
	g2d_default_flat32_canvas_table[G2C_ULINE] = (void (*)())gen_uline;
	g2d_default_flat32_canvas_table[G2C_USCALE_EXPOSE] = (void (*)())gen_uscale_expose;
	g2d_default_flat32_canvas_table[G2C_USCALE] = (void (*)())gen_uscale;
	g2d_default_flat32_canvas_table[G2C_SCALE_EXPOSE] = (void (*)())gen_scale_expose;
	g2d_default_flat32_canvas_table[G2C_SCALE] = (void (*)())gen_scale;
	g2d_default_flat32_canvas_table[G2C_UPOLY] = (void (*)())gen_upoly_setup;
	g2d_default_flat32_canvas_table[G2C_USPOLY] = (void (*)())gen_uspoly_setup;
	g2d_default_flat32_canvas_table[G2C_ULMAP] = (void (*)())gen_ulmap_setup;
	g2d_default_flat32_canvas_table[G2C_LIT_ULMAP] = (void (*)())flat16_ulmap_setup;
	return 0;
}

static int g2d_default_flat32_canvas_table_init = init_g2d_default_flat32_canvas_table();
