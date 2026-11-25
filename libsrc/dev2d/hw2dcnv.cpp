#include <string.h>
#include <fill.h>
#include <icanvas.h>
#include <hw2dpix.h>
#include <flat16.h>
#include <flat32.h>

extern "C" void (*hw2d_upix8_func[FILL_TYPES])();
void (*hw2d_upix8_func[FILL_TYPES])();

static int init_hw2d_upix8_func()
{
	memset(hw2d_upix8_func, 0, sizeof(hw2d_upix8_func));
	hw2d_upix8_func[FILL_NORM] = (void (*)())hw2d_norm_upix8;
	hw2d_upix8_func[FILL_XOR] = (void (*)())hw2d_norm_upix8;
	hw2d_upix8_func[FILL_BLEND] = (void (*)())hw2d_norm_upix8;
	hw2d_upix8_func[FILL_CLUT] = (void (*)())hw2d_clut_upix8;
	hw2d_upix8_func[FILL_SOLID] = (void (*)())hw2d_solid_upix8;
	return 0;
}

static int hw2d_upix8_func_init = init_hw2d_upix8_func();

extern "C" void (*hw2d_upix32_func[FILL_TYPES])();
void (*hw2d_upix32_func[FILL_TYPES])();

static int init_hw2d_upix32_func()
{
	memset(hw2d_upix32_func, 0, sizeof(hw2d_upix32_func));
	hw2d_upix32_func[FILL_NORM] = (void (*)())hw2d_norm_upix32;
	hw2d_upix32_func[FILL_XOR] = (void (*)())hw2d_norm_upix32;
	hw2d_upix32_func[FILL_BLEND] = (void (*)())hw2d_norm_upix32;
	hw2d_upix32_func[FILL_CLUT] = (void (*)())hw2d_clut_upix32;
	hw2d_upix32_func[FILL_SOLID] = (void (*)())hw2d_solid_upix32;
	return 0;
}

static int hw2d_upix32_func_init = init_hw2d_upix32_func();

extern "C" void (*hw2d_uhline_func[FILL_TYPES])();
void (*hw2d_uhline_func[FILL_TYPES])();

static int init_hw2d_uhline_func()
{
	memset(hw2d_uhline_func, 0, sizeof(hw2d_uhline_func));
	hw2d_uhline_func[FILL_NORM] = (void (*)())hw2d_norm_uhline;
	hw2d_uhline_func[FILL_XOR] = (void (*)())hw2d_norm_uhline;
	hw2d_uhline_func[FILL_BLEND] = (void (*)())hw2d_norm_uhline;
	hw2d_uhline_func[FILL_CLUT] = (void (*)())hw2d_clut_uhline;
	hw2d_uhline_func[FILL_SOLID] = (void (*)())hw2d_solid_uhline;
	return 0;
}

static int hw2d_uhline_func_init = init_hw2d_uhline_func();

extern "C" void (*hw2d_uvline_func[FILL_TYPES])();
void (*hw2d_uvline_func[FILL_TYPES])();

static int init_hw2d_uvline_func()
{
	memset(hw2d_uvline_func, 0, sizeof(hw2d_uvline_func));
	hw2d_uvline_func[FILL_NORM] = (void (*)())hw2d_norm_uvline;
	hw2d_uvline_func[FILL_XOR] = (void (*)())hw2d_norm_uvline;
	hw2d_uvline_func[FILL_BLEND] = (void (*)())hw2d_norm_uvline;
	hw2d_uvline_func[FILL_CLUT] = (void (*)())hw2d_clut_uvline;
	hw2d_uvline_func[FILL_SOLID] = (void (*)())hw2d_solid_uvline;
	return 0;
}

static int hw2d_uvline_func_init = init_hw2d_uvline_func();

extern "C" void (*hw2d_upix16_func[FILL_TYPES])();
void (*hw2d_upix16_func[FILL_TYPES])();

static int init_hw2d_upix16_func()
{
	memset(hw2d_upix16_func, 0, sizeof(hw2d_upix16_func));
	hw2d_upix16_func[FILL_NORM] = (void (*)())hw2d_norm_upix16;
	hw2d_upix16_func[FILL_XOR] = (void (*)())hw2d_norm_upix16;
	hw2d_upix16_func[FILL_BLEND] = (void (*)())hw2d_norm_upix16;
	hw2d_upix16_func[FILL_CLUT] = (void (*)())hw2d_clut_upix16;
	hw2d_upix16_func[FILL_SOLID] = (void (*)())hw2d_solid_upix8;
	return 0;
}

static int hw2d_upix16_func_init = init_hw2d_upix16_func();

extern "C" void (*gdd_default_hw2d_canvas_table[GDC_CANVAS_FUNCS])();
void (*gdd_default_hw2d_canvas_table[GDC_CANVAS_FUNCS])();

static int init_gdd_default_hw2d_canvas_table()
{
	memset(gdd_default_hw2d_canvas_table, 0, sizeof(gdd_default_hw2d_canvas_table));
	gdd_default_hw2d_canvas_table[GDC_UPIX] = (void (*)())hw2d_upix32;
	gdd_default_hw2d_canvas_table[GDC_UPIX_EXPOSE] = (void (*)())hw2d_upix32_expose;
	gdd_default_hw2d_canvas_table[GDC_UPIX8] = (void (*)())hw2d_upix8;
	gdd_default_hw2d_canvas_table[GDC_UPIX8_EXPOSE] = (void (*)())hw2d_upix8_expose;
	gdd_default_hw2d_canvas_table[GDC_UPIX16] = (void (*)())hw2d_upix16;
	gdd_default_hw2d_canvas_table[GDC_UPIX16_EXPOSE] = (void (*)())hw2d_upix16_expose;
	gdd_default_hw2d_canvas_table[GDC_LPIX] = (void (*)())flat32_lpix32;
	gdd_default_hw2d_canvas_table[GDC_LPIX_EXPOSE] = (void (*)())flat32_lpix32_expose;
	gdd_default_hw2d_canvas_table[GDC_LPIX8] = (void (*)())flat32_lpix8_hw2d;
	gdd_default_hw2d_canvas_table[GDC_LPIX8_EXPOSE] = (void (*)())flat32_lpix8_hw2d_expose;
	gdd_default_hw2d_canvas_table[GDC_LPIX16] = (void (*)())flat16_lpix16;
	gdd_default_hw2d_canvas_table[GDC_LPIX16_EXPOSE] = (void (*)())flat16_lpix16_expose;
	gdd_default_hw2d_canvas_table[GDC_UGPIX8] = (void (*)())hw2d_ugpix8;
	gdd_default_hw2d_canvas_table[GDC_UGPIX8_EXPOSE] = (void (*)())hw2d_ugpix8_expose;
	gdd_default_hw2d_canvas_table[GDC_UGPIX16] = (void (*)())hw2d_ugpix16;
	gdd_default_hw2d_canvas_table[GDC_UGPIX16_EXPOSE] = (void (*)())hw2d_ugpix16_expose;
	gdd_default_hw2d_canvas_table[GDC_UBITMAP] = (void (*)())hw2d_ubitmap;
	gdd_default_hw2d_canvas_table[GDC_UBITMAP_EXPOSE] = (void (*)())hw2d_ubitmap_expose;
	gdd_default_hw2d_canvas_table[GDC_UHLINE] = (void (*)())hw2d_uhline;
	gdd_default_hw2d_canvas_table[GDC_UHLINE_EXPOSE] = (void (*)())hw2d_uhline_expose;
	gdd_default_hw2d_canvas_table[GDC_UVLINE] = (void (*)())hw2d_uvline;
	gdd_default_hw2d_canvas_table[GDC_UVLINE_EXPOSE] = (void (*)())hw2d_uvline_expose;
	gdd_default_hw2d_canvas_table[GDC_UPIX32_EXPOSE] = (void (*)())hw2d_upix32_expose;
	gdd_default_hw2d_canvas_table[GDC_LPIX32_EXPOSE] = (void (*)())flat32_lpix32_expose;
	return 0;
}

static int gdd_default_hw2d_canvas_table_init = init_gdd_default_hw2d_canvas_table();
