// $Header: x:/prj/tech/libsrc/font/RCS/setup.c 1.1 1997/01/23 14:05:38 KEVIN Exp $
// font information setup function.

#include <fonts.h>

#include <hw2dapi.h>

extern gdubm_func flat16_flat8_tluc16_ubitmap;
extern gdubm_func flat32_flat8_tluc32_ubitmap;
extern gdubm_func flat16_flat8_alpha16_ubitmap;
extern gdubm_func flat32_flat8_alpha32_ubitmap;
extern gdubm_func hw2d_font_ubitmap;

void font_setup(grs_font_info *fi, grs_font *f)
{
   int type;

   if (g_pHW2D && (grd_canvas->bm.flags & BMF_RELOCATABLE)) {
      IHW2DRenderer_AddFont(g_pHW2D, f);
      switch (f->id) {
      case FONTT_ANTIALIAS16:
         fi->blitter = hw2d_font_ubitmap;
         fi->align_mask = 0;
         fi->align_base = 0;
         type = BMT_FLAT8;
         break;

      case FONTT_ALPHA8:
         fi->blitter = hw2d_font_ubitmap;
         fi->align_mask = 0;
         fi->align_base = 0;
         type = BMT_FLAT8;
         break;

      case FONTT_FLAT8:
         fi->blitter = NULL;
         fi->align_mask = 0;
         fi->align_base = f->pal_id;
         type = BMT_FLAT8;
         break;

      case FONTT_MONO:
      default:
         fi->blitter = NULL;
         fi->align_mask = 7;
         type = BMT_MONO;
         break;
      }
   } else {
      switch (f->id) {
      case FONTT_FLAT8:
         fi->blitter = NULL;
         fi->align_mask = 0;
         fi->align_base = f->pal_id;
         type = BMT_FLAT8;
         break;

      case FONTT_ALPHA8:
         fi->blitter = (grd_canvas->bm.type == BMT_FLAT32) ?
            flat32_flat8_alpha32_ubitmap : flat16_flat8_alpha16_ubitmap;
         goto flat8_antialias;

      case FONTT_ANTIALIAS16:
         fi->blitter = (grd_canvas->bm.type == BMT_FLAT32) ?
            flat32_flat8_tluc32_ubitmap : flat16_flat8_tluc16_ubitmap;
flat8_antialias:
         fi->align_mask = 0;
         fi->align_base = 0;
         type = BMT_FLAT8;
         break;

      case FONTT_MONO:
      default:
         fi->blitter = NULL;
         fi->align_mask = 7;
         type = BMT_MONO;
         break;
      }
   }
   gr_init_bm(&fi->bm, NULL, type, BMF_TRANS, 0, f->h);
   if (fi->blitter==NULL)
      fi->blitter = gd_ubitmap_expose(&fi->bm, 0, 0);
   fi->bm.row = f->w;
   fi->bits = ((uchar *)f) + f->buf;
   fi->off_tab = &(f->off_tab);
   fi->range = f->max - f->min;
}


