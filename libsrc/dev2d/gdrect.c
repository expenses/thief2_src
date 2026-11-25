/*
 * $Source: s:/prj/tech/libsrc/dev2d/RCS/gdrect.c $
 * $Revision: 1.1 $
 * $Author: KEVIN $
 * $Date: 1996/04/10 15:41:34 $
 *
 * Constants for bitmap flags & type fields; prototypes for bitmap
 * functions.
 *
 * This file is part of the dev2d library.
 *
 */

#include <clip.h>
#include <gdlin.h>
#include <hw2dapi.h>

void gdi_box(int x, int y, int x1, int y1,
      gdulin_func *hlin_func, gdulin_func *vlin_func)
{
   if (y1<y)
      return;
   if (x<x1) {
      hlin_func(x, y, x1);
      if (y<y1) {
         hlin_func(x, y1, x1);
         if (y+1<y1) {
            vlin_func(x, y+1, y1-1);
            vlin_func(x1, y+1, y1-1);
         }
      }
      return;
   }
   if (x==x1)
      vlin_func(x, y, y1);
}

void gd_ubox(int x, int y, int x1, int y1)
{
   gdi_box(x, y, x1-1, y1-1,
      gd_uhline_expose(x, y, x1),
      gd_uvline_expose(x, y, y1));
}

int gd_box(int x, int y, int x1, int y1)
{
   if ((x>=grd_clip.right)||(y>=grd_clip.bot)||
       (x1<=grd_clip.left)||(y1<=grd_clip.top))
      return CLIP_ALL;
   gdi_box(x, y, x1-1, y1-1,
      (gdulin_func *)gd_hline,
      (gdulin_func *)gd_vline);
   return CLIP_NONE;
}



void gd_urect(int x, int y, int x1, int y1)
{
   gdulin_func *uhlin_func;
   if (g_pHW2D && (grd_canvas->bm.flags & BMF_RELOCATABLE))
   {
      ulong c32;
      ushort c16;
      if (grd_gc.fill_type == FILL_SOLID)
      {
         c16 = (ushort)grd_gc.fill_parm;
         c32 = GR_565_TO_8888(c16);
      }
      else if (grd_gc.fill_type == FILL_CLUT)
      {
         ushort *clut16 = (ushort *)grd_gc.fill_parm;
         c16 = grd_gc.fcolor;
         c16 = clut16[256+(c16>>8)] + clut16[c16&255];
         c32 = GR_565_TO_8888(c16);
      }
      else
         c32 = GR_565_TO_8888((ulong)grd_gc.fcolor);
      IHW2DRenderer_FillRect(g_pHW2D, x, y, x1, y1, c32, grd_gc.fill_type);
      return;
   }
   uhlin_func = gd_uhline_expose(x, y, x1);
   x1--;
   for (;y<y1; y++)
      uhlin_func(x, y, x1);
}

#define clip_rect(x, y, x1, y1) \
do {                          \
   if (x<grd_clip.left)       \
      x = grd_clip.left;      \
   if (y<grd_clip.top)        \
      y = grd_clip.top;       \
   if (x1>grd_clip.right)     \
      x1 = grd_clip.right;    \
   if (y1>grd_clip.bot)       \
      y1 = grd_clip.bot;      \
} while (0)

int gd_rect(int x, int y, int x1, int y1)
{
   if ((x>=grd_clip.right)||(y>=grd_clip.bot)||
       (x1<=grd_clip.left)||(y1<=grd_clip.top))
      return CLIP_ALL;
   clip_rect(x, y, x1, y1);
   gd_urect(x, y, x1, y1);
   return CLIP_NONE;
}

#include <context.h>
#include <hw2dapi.h>
#include <string.h>

void gd_clear(int c)
{
   if (c == 0 && grd_canvas->bm.type == BMT_FLAT32 && gr_get_fill_type() == FILL_NORM)
   {
      gd_clear_alpha(0, 0);
      return;
   }
   {
   int fc_save =            
      gr_get_fcolor();   
   gr_set_fcolor(c);     
   gd_urect(             
      gr_get_clip_l(),   
      gr_get_clip_t(),   
      gr_get_clip_r(),   
      gr_get_clip_b());  
   gr_set_fcolor(fc_save);  
   }
}

void gd_clear_alpha(int c, int alpha)
{
   ulong color;
   uchar *p;
   int x, y, i;

   if (grd_canvas->bm.type != BMT_FLAT32 || gr_get_fill_type() != FILL_NORM)
   {
      gd_clear(c);
      return;
   }
   i = (c & 0xff) * 3;
   if (c)
      color = (((alpha << 8) | grd_pal[i]) << 8 | grd_pal[i + 1]) << 8 | grd_pal[i + 2];
   else
      color = alpha << 24;

   if (g_pHW2D && (grd_canvas->bm.flags & BMF_RELOCATABLE))
   {
      IHW2DRenderer_ColorFill(g_pHW2D, gr_get_clip_l(), gr_get_clip_t(), gr_get_clip_r(), gr_get_clip_b(), color);
      return;
   }
   if (color == 0)
   {
      int rowbytes = grd_canvas->bm.w * 4;
      if (grd_canvas->bm.row == rowbytes)
         memset(grd_canvas->bm.bits, color, grd_canvas->bm.h * grd_canvas->bm.row);
      else
      {
         p = grd_canvas->bm.bits;
         for (y = 0; y < grd_canvas->bm.h; y++)
         {
            memset(p, 0, rowbytes);
            p += grd_canvas->bm.row;
         }
      }
   }
   else
   {
      p = grd_canvas->bm.bits;
      for (y = 0; y < grd_canvas->bm.h; y++)
      {
         ulong *q = (ulong *)p;
         for (x = 0; x < grd_canvas->bm.w; x++)
            *q++ = color;
         p += grd_canvas->bm.row;
      }
   }
}
