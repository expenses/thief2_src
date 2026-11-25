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

extern "C" void (*g2d_default_hw2d_canvas_table[G2C_TYPES])();
void (*g2d_default_hw2d_canvas_table[G2C_TYPES])();

static int init_g2d_default_hw2d_canvas_table()
{
	memset(g2d_default_hw2d_canvas_table, 0, sizeof(g2d_default_hw2d_canvas_table));
	g2d_default_hw2d_canvas_table[G2C_ULINE_EXPOSE] = (void (*)())hw2d_g2_uline_expose;
	g2d_default_hw2d_canvas_table[G2C_ULINE] = (void (*)())hw2d_g2_uline;
	g2d_default_hw2d_canvas_table[G2C_USCALE_EXPOSE] = (void (*)())hw2d_g2_uscale_expose;
	g2d_default_hw2d_canvas_table[G2C_USCALE] = (void (*)())hw2d_g2_uscale;
	g2d_default_hw2d_canvas_table[G2C_SCALE_EXPOSE] = (void (*)())hw2d_g2_scale_expose;
	g2d_default_hw2d_canvas_table[G2C_SCALE] = (void (*)())hw2d_g2_scale;
	return 0;
}

static int g2d_default_hw2d_canvas_table_init = init_g2d_default_hw2d_canvas_table();
