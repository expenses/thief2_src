#include <string.h>
#include <icanvas.h>
#include <grnull.h>
#include <flat32.h>

extern "C" void (*gdd_default_flat32_canvas_table[GDC_CANVAS_FUNCS])();
void (*gdd_default_flat32_canvas_table[GDC_CANVAS_FUNCS])();

static int init_gdd_default_flat32_canvas_table()
{
	memset(gdd_default_flat32_canvas_table, 0, sizeof(gdd_default_flat32_canvas_table));
	gdd_default_flat32_canvas_table[GDC_UPIX] = (void (*)())flat32_upix32;
	gdd_default_flat32_canvas_table[GDC_UPIX_EXPOSE] = (void (*)())flat32_upix32_expose;
	gdd_default_flat32_canvas_table[GDC_UPIX8_EXPOSE] = (void (*)())flat32_upix8_expose;
	gdd_default_flat32_canvas_table[GDC_UPIX16_EXPOSE] = (void (*)())flat32_upix16_expose;
	gdd_default_flat32_canvas_table[GDC_LPIX] = (void (*)())flat32_lpix32;
	gdd_default_flat32_canvas_table[GDC_LPIX_EXPOSE] = (void (*)())flat32_lpix32_expose;
	gdd_default_flat32_canvas_table[GDC_LPIX8] = (void (*)())flat32_lpix8;
	gdd_default_flat32_canvas_table[GDC_LPIX8_EXPOSE] = (void (*)())flat32_lpix8_expose;
	gdd_default_flat32_canvas_table[GDC_LPIX16] = (void (*)())flat32_lpix16;
	gdd_default_flat32_canvas_table[GDC_LPIX16_EXPOSE] = (void (*)())flat32_lpix16_expose;
	gdd_default_flat32_canvas_table[GDC_UGPIX8] = (void (*)())flat32_ugpix8;
	gdd_default_flat32_canvas_table[GDC_UGPIX8_EXPOSE] = (void (*)())flat32_ugpix8_expose;
	gdd_default_flat32_canvas_table[GDC_UGPIX16] = (void (*)())flat32_ugpix16;
	gdd_default_flat32_canvas_table[GDC_UGPIX16_EXPOSE] = (void (*)())flat32_ugpix16_expose;
	gdd_default_flat32_canvas_table[GDC_UBITMAP] = (void (*)())flat32_ubitmap;
	gdd_default_flat32_canvas_table[GDC_UBITMAP_EXPOSE] = (void (*)())flat32_ubitmap_expose;
	gdd_default_flat32_canvas_table[GDC_UHLINE] = (void (*)())flat32_uhline;
	gdd_default_flat32_canvas_table[GDC_UHLINE_EXPOSE] = (void (*)())flat32_uhline_expose;
	gdd_default_flat32_canvas_table[GDC_UVLINE] = (void (*)())flat32_uvline;
	gdd_default_flat32_canvas_table[GDC_UVLINE_EXPOSE] = (void (*)())flat32_uvline_expose;
	gdd_default_flat32_canvas_table[GDC_UPIX32_EXPOSE] = (void (*)())flat32_upix32_expose;
	gdd_default_flat32_canvas_table[GDC_LPIX32_EXPOSE] = (void (*)())flat32_lpix32_expose;
	return 0;
}

static int gdd_default_flat32_canvas_table_init = init_gdd_default_flat32_canvas_table();
