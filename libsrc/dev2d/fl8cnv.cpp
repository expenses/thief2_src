#include <string.h>
#include <icanvas.h>
#include <grnull.h>
#include <general.h>
#include <flat8.h>

extern "C" void (*gdd_default_flat8_canvas_table[GDC_CANVAS_FUNCS])();
void (*gdd_default_flat8_canvas_table[GDC_CANVAS_FUNCS])();

static int init_gdd_default_flat8_canvas_table()
{
	memset(gdd_default_flat8_canvas_table, 0, sizeof(gdd_default_flat8_canvas_table));
	gdd_default_flat8_canvas_table[GDC_UPIX] = (void (*)())flat8_upix8;
	gdd_default_flat8_canvas_table[GDC_UPIX_EXPOSE] = (void (*)())flat8_upix8_expose;
	gdd_default_flat8_canvas_table[GDC_UPIX8] = (void (*)())flat8_upix8;
	gdd_default_flat8_canvas_table[GDC_UPIX8_EXPOSE] = (void (*)())flat8_upix8_expose;
	gdd_default_flat8_canvas_table[GDC_UPIX16] = (void (*)())flat8_upix16;
	gdd_default_flat8_canvas_table[GDC_UPIX16_EXPOSE] = (void (*)())flat8_upix16_expose;
	gdd_default_flat8_canvas_table[GDC_LPIX] = (void (*)())flat8_lpix8;
	gdd_default_flat8_canvas_table[GDC_LPIX_EXPOSE] = (void (*)())flat8_lpix8_expose;
	gdd_default_flat8_canvas_table[GDC_LPIX8] = (void (*)())flat8_lpix8;
	gdd_default_flat8_canvas_table[GDC_LPIX8_EXPOSE] = (void (*)())flat8_lpix8_expose;
	gdd_default_flat8_canvas_table[GDC_UGPIX8] = (void (*)())flat8_ugpix8;
	gdd_default_flat8_canvas_table[GDC_UGPIX8_EXPOSE] = (void (*)())flat8_ugpix8_expose;
	gdd_default_flat8_canvas_table[GDC_UBITMAP] = (void (*)())flat8_ubitmap;
	gdd_default_flat8_canvas_table[GDC_UBITMAP_EXPOSE] = (void (*)())flat8_ubitmap_expose;
	gdd_default_flat8_canvas_table[GDC_UHLINE] = (void (*)())flat8_uhline;
	gdd_default_flat8_canvas_table[GDC_UHLINE_EXPOSE] = (void (*)())flat8_uhline_expose;
	gdd_default_flat8_canvas_table[GDC_UVLINE] = (void (*)())flat8_uvline;
	gdd_default_flat8_canvas_table[GDC_UVLINE_EXPOSE] = (void (*)())flat8_uvline_expose;
	return 0;
}

static int gdd_default_flat8_canvas_table_init = init_gdd_default_flat8_canvas_table();
