#include <dev2d.h>
#include <clip.h>
#include <hw2dapi.h>
#include <g2spoint.h>

extern int r3_hw2d_line(void *p0, void *p1);

int hw2d_g2_uline(g2s_point *p0, g2s_point *p1)
{
   if (g_pHW2D)
      return r3_hw2d_line(p0, p1);
}

#pragma off(unreferenced)
void *hw2d_g2_uline_expose(g2s_point *p0, g2s_point *p1)
{
   return hw2d_g2_uline;
}
#pragma on(unreferenced)

void hw2d_g2_uscale(grs_bitmap *bm, int x, int y, int w, int h)
{
   if (w != 0 && h > 0 && g_pHW2D)
      COMCall6(g_pHW2D, ScaleBlit, bm, x, y, w, h, grd_gc.fill_type);
}

int hw2d_g2_scale(grs_bitmap *bm, int x, int y, int w, int h)
{
   int x0, x1;
   if (w == 0 || h <= 0)
      return CLIP_ALL;
   if (w < 0) {
      x0 = x + w;
      x1 = x;
   } else {
      x0 = x;
      x1 = x + w;
   }
   if (x0 >= grd_clip.right || x1 <= grd_clip.left || y >= grd_clip.bot || y + h <= grd_clip.top)
      return CLIP_ALL;
   if (g_pHW2D)
      COMCall6(g_pHW2D, ScaleBlit, bm, x, y, w, h, grd_gc.fill_type);
   return CLIP_NONE;
}

#pragma off(unreferenced)
void *hw2d_g2_uscale_expose(grs_bitmap *bm, int x, int y, int w, int h)
{
   return hw2d_g2_uscale;
}

void *hw2d_g2_scale_expose(grs_bitmap *bm, int x, int y, int w, int h)
{
   return hw2d_g2_scale;
}
#pragma on(unreferenced)
