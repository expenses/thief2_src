#include <pixftype.h>
#include <linftype.h>
#include <bmftype.h>
#include <grd.h>
#include <hw2dapi.h>

extern void (*hw2d_upix8_func[])();
extern void (*hw2d_upix16_func[])();
extern void (*hw2d_upix32_func[])();
extern void (*hw2d_uhline_func[])();
extern void (*hw2d_uvline_func[])();

void hw2d_norm_upix32(int c, int x, int y)
{
   if (g_pHW2D)
      IHW2DRenderer_DrawPixel(g_pHW2D, x, y, c, grd_gc.fill_type);
}

void hw2d_clut_upix32(int c, int x, int y)
{
   ushort *clut16;
   ushort c16;
   if (g_pHW2D) {
      clut16 = (ushort *)grd_gc.fill_parm;
      c16 = GR_8888_TO_565((uint)c);
      c16 = clut16[256+(c16>>8)] + clut16[c16&255];
      IHW2DRenderer_DrawPixel(g_pHW2D, x, y, GR_565_TO_8888(c16), grd_gc.fill_type);
   }
}

void hw2d_solid_upix32(int c, int x, int y)
{
   if (g_pHW2D)
      IHW2DRenderer_DrawPixel(g_pHW2D, x, y, grd_gc.fill_parm, grd_gc.fill_type);
}

#pragma off(unreferenced)
gdupix_func *hw2d_upix32_expose(int c, int x, int y)
{
   return (gdupix_func *)hw2d_upix32_func[grd_gc.fill_type];
}
#pragma on(unreferenced)

void hw2d_upix32(int c, int x, int y)
{
   (hw2d_upix32_expose(c, x, y))(c, x, y);
}

int hw2d_ugpix16(int x, int y)
{
   int c;
   ushort c16;
   if (g_pHW2D)
      c = IHW2DRenderer_GetPixel(g_pHW2D, x, y);
   else
      c = 0;
   c16 = GR_8888_TO_565((uint)c);
   return c16;
}

void hw2d_norm_upix16(int c16, int x, int y)
{
   if (g_pHW2D)
      IHW2DRenderer_DrawPixel(g_pHW2D, x, y, GR_565_TO_8888((uint)c16), grd_gc.fill_type);
}

void hw2d_clut_upix16(int c16, int x, int y)
{
   ushort *clut16;
   if (g_pHW2D) {
      clut16 = (ushort *)grd_gc.fill_parm;
      c16 = clut16[c16&255] + clut16[256+(c16>>8)];
      IHW2DRenderer_DrawPixel(g_pHW2D, x, y, GR_565_TO_8888((uint)c16), grd_gc.fill_type);
   }
}

#pragma off(unreferenced)
gdgpix_func *hw2d_ugpix16_expose(int x, int y)
{
   return hw2d_ugpix16;
}

gdupix_func *hw2d_upix16_expose(int c, int x, int y)
{
   return (gdupix_func *)hw2d_upix16_func[grd_gc.fill_type];
}
#pragma on(unreferenced)

void hw2d_upix16(int c, int x, int y)
{
   (hw2d_upix16_expose(c, x, y))(c, x, y);
}

int hw2d_ugpix8(int x, int y)
{
   int c;
   ushort c15;
   if (g_pHW2D)
      c = IHW2DRenderer_GetPixel(g_pHW2D, x, y);
   else
      c = 0;
   c15 = GR_8888_TO_555((uint)c);
   return grd_ipal[c15];
}

void hw2d_norm_upix8(int c, int x, int y)
{
   if (g_pHW2D)
      IHW2DRenderer_DrawPixel(g_pHW2D, x, y, GR_565_TO_8888(((ushort *)pixpal)[c]), grd_gc.fill_type);
}

void hw2d_clut_upix8(int c, int x, int y)
{
   ushort *clut16;
   int c16;
   if (g_pHW2D) {
      c16 = ((ushort *)pixpal)[c];
      clut16 = (ushort *)grd_gc.fill_parm;
      c16 = clut16[c16&255] + clut16[256+(c16>>8)];
      IHW2DRenderer_DrawPixel(g_pHW2D, x, y, GR_565_TO_8888((uint)c16), grd_gc.fill_type);
   }
}

#pragma off(unreferenced)
void hw2d_solid_upix8(int c, int x, int y)
{
   ushort c16;
   if (g_pHW2D) {
      c16 = (ushort)grd_gc.fill_parm;
      IHW2DRenderer_DrawPixel(g_pHW2D, x, y, GR_565_TO_8888(c16), grd_gc.fill_type);
   }
}

gdgpix_func *hw2d_ugpix8_expose(int x, int y)
{
   return hw2d_ugpix8;
}

gdupix_func *hw2d_upix8_expose(int c, int x, int y)
{
   return (gdupix_func *)hw2d_upix8_func[grd_gc.fill_type];
}
#pragma on(unreferenced)

void hw2d_upix8(int c, int x, int y)
{
   (hw2d_upix8_expose(c, x, y))(c, x, y);
}

void hw2d_norm_uhline(int x, int y, int x1)
{
   if (g_pHW2D)
      IHW2DRenderer_DrawLine(g_pHW2D, x, y, x1, y, GR_565_TO_8888((ulong)grd_gc.fcolor), grd_gc.fill_type);
}

void hw2d_clut_uhline(int x, int y, int x1)
{
   ushort c16;
   ushort *clut16;
   if (g_pHW2D) {
      c16 = grd_gc.fcolor;
      clut16 = (ushort *)grd_gc.fill_parm;
      c16 = clut16[256+(c16>>8)] + clut16[c16&255];
      IHW2DRenderer_DrawLine(g_pHW2D, x, y, x1, y, GR_565_TO_8888(c16), grd_gc.fill_type);
   }
}

void hw2d_solid_uhline(int x, int y, int x1)
{
   ushort c16;
   if (g_pHW2D) {
      c16 = (ushort)grd_gc.fill_parm;
      IHW2DRenderer_DrawLine(g_pHW2D, x, y, x1, y, GR_565_TO_8888(c16), grd_gc.fill_type);
   }
}

void hw2d_norm_uvline(int x, int y, int y1)
{
   if (g_pHW2D)
      IHW2DRenderer_DrawLine(g_pHW2D, x, y, x, y1, GR_565_TO_8888((ulong)grd_gc.fcolor), grd_gc.fill_type);
}

void hw2d_clut_uvline(int x, int y, int y1)
{
   ushort c16;
   ushort *clut16;
   if (g_pHW2D) {
      c16 = grd_gc.fcolor;
      clut16 = (ushort *)grd_gc.fill_parm;
      c16 = clut16[256+(c16>>8)] + clut16[c16&255];
      IHW2DRenderer_DrawLine(g_pHW2D, x, y, x, y1, GR_565_TO_8888(c16), grd_gc.fill_type);
   }
}

void hw2d_solid_uvline(int x, int y, int y1)
{
   ushort c16;
   if (g_pHW2D) {
      c16 = (ushort)grd_gc.fill_parm;
      IHW2DRenderer_DrawLine(g_pHW2D, x, y, x, y1, GR_565_TO_8888(c16), grd_gc.fill_type);
   }
}

#pragma off(unreferenced)
gdulin_func *hw2d_uhline_expose(int x, int y, int x1)
{
   return (gdulin_func *)hw2d_uhline_func[grd_gc.fill_type];
}

gdulin_func *hw2d_uvline_expose(int x, int y, int y1)
{
   return (gdulin_func *)hw2d_uvline_func[grd_gc.fill_type];
}
#pragma on(unreferenced)

void hw2d_uhline(int x, int y, int x1)
{
   (hw2d_uhline_expose(x, y, x1))(x, y, x1);
}

void hw2d_uvline(int x, int y, int y1)
{
   (hw2d_uvline_expose(x, y, y1))(x, y, y1);
}

void hw2d_ubitmap(grs_bitmap *bm, int x, int y)
{
   if (g_pHW2D)
      IHW2DRenderer_Blit(g_pHW2D, bm, x, y, grd_gc.fill_type);
}

#pragma off(unreferenced)
gdubm_func *hw2d_ubitmap_expose(grs_bitmap *bm, int x, int y)
{
   return hw2d_ubitmap;
}
#pragma on(unreferenced)

void hw2d_font_ubitmap(grs_bitmap *bm, int x, int y)
{
   if (g_pHW2D)
      IHW2DRenderer_Blit(g_pHW2D, bm, x, y, 3);
}
