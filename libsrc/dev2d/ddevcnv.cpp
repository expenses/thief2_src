#include <string.h>
#include <icanvas.h>
#include <grnull.h>
#include <general.h>
#include <ddevblt.h>

extern "C" void (*gdd_default_dispdev_canvas_table[GDC_CANVAS_FUNCS])();
void (*gdd_default_dispdev_canvas_table[GDC_CANVAS_FUNCS])();

static int init_gdd_default_dispdev_canvas_table()
{
	memset(gdd_default_dispdev_canvas_table, 0, sizeof(gdd_default_dispdev_canvas_table));
	gdd_default_dispdev_canvas_table[GDC_UBITMAP] = (void (*)())dispdev_ubitmap;
	gdd_default_dispdev_canvas_table[GDC_UBITMAP_EXPOSE] = (void (*)())dispdev_ubitmap_expose;
	return 0;
}

static int gdd_default_dispdev_canvas_table_init = init_gdd_default_dispdev_canvas_table();
