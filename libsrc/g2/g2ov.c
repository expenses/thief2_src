/* 
 * $Source: s:/prj/tech/libsrc/g2/RCS/g2ov.c $
 * $Revision: 1.1 $
 * $Author: KEVIN $
 * $Date: 1996/04/10 17:28:58 $
 */

#include <dev2d.h>
#include <buffer.h>
#include <rastel.h>
#include <hw2dapi.h>

int g2_oval (fix x0, fix y0, fix a, fix b)
{
   grs_raster *r0, *r;
   int y, y_max;
   gdulin_func *uhline_func;
   uint c16;
   ushort *clut16;

   if (g_pHW2D && (grd_canvas->bm.flags & BMF_RELOCATABLE)) {
      switch (grd_gc.fill_type) {
      case FILL_CLUT:
         c16 = grd_gc.fcolor;
         clut16 = (ushort *)grd_gc.fill_parm;
         c16 = (ushort)(clut16[256+(c16>>8)] + clut16[c16&255]);
         break;
      case FILL_SOLID:
         c16 = (ushort)grd_gc.fill_parm;
         break;
      default:
         c16 = (ushort)grd_gc.fcolor;
         break;
      }
      IHW2DRenderer_FillEllipse(g_pHW2D, x0>>16, y0>>16, (a+0x8000)>>16, (b+0x8000)>>16, GR_565_TO_8888(c16), grd_gc.fill_type);
      return CLIP_NONE;
   }
   r0 = gr_rasterize_fix_elipse(x0, y0, a, b);
   if (r0==NULL) {
      return CLIP_ALL;
   }
   uhline_func=gd_uhline_expose(0,0,0);
   y = r0->top;
   y_max = r0->bot;
   r = r0+1;
   while (y < y_max) {
      gd_hline_opt(r->left, y, r->right, uhline_func);
      y++;
      r++;
   }
   gr_free_temp(r0);
   return CLIP_NONE;
}
