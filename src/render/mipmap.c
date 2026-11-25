/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

// $Header: r:/t2repos/thief2/src/render/mipmap.c,v 1.10 2000/02/19 12:35:28 toml Exp $

// dynamically create mipmap levels

#include <string.h>

#include <lg.h>
#include <dev2d.h>
#include <config.h>

#ifdef USE_MEM_RECT
#include <portal.h>
#endif

#include <mipmap.h>
#include <palmgr.h>

#include <mprintf.h>
#include <memall.h>

static uchar *tmap_ipal;
static uchar *tmap_pal;

bool mipmap_fix_phase = FALSE;
bool mipmap_dither = TRUE;
bool mipmap_enable = TRUE;

extern int g_nMipmapMode;

#define LIGHT_MAP

void mm_copy_bitmap_to_texture(uchar *dest, grs_bitmap *src)
{
   int i,drow;

   drow = src->w;

   for (i=0; i < src->h; ++i)
      memcpy(dest + i * drow, src->bits + i * src->row, src->w);
}

void mm_init_bitmap(grs_bitmap *dest, grs_bitmap *src, int w, int h)
{
   gr_init_bitmap(dest, dest->bits, src->type, src->flags, w, h);
   dest->align=src->align;
}

#define mm_index(x,y,row)  ((y)*(row) + (x))


//  compute weighted rgb values, and turn into palettes

#define init_rgb_sum()     int r_=0, g_=0, b_=0, n_=0

#define add_element_raw(bm, x, y, wt)                     \
           { int temp_ = (bm)->bits[mm_index((x),(y),bm->row)]*3; \
             r_ += tmap_pal[temp_+0] * (wt);               \
             g_ += tmap_pal[temp_+1] * (wt);               \
             b_ += tmap_pal[temp_+2] * (wt);               \
             n_ += (wt);                                  \
           }

#define add_element(bm, x, y)            add_element_raw(bm, x, y, 1)
#define add_element_weight(bm, x, y, w)  add_element_raw(bm, x, y, w)

#define compute_rgb_average() compute_rgb_average_raw(r_,g_,b_,n_)

int r_err, g_err, b_err;

unsigned char compute_rgb_average_raw(int r, int g, int b, int n)
{
   int c;
   
   r /= n; r += r_err; if (r < 0) r = 0; else if (r > 255) r = 255;
   g /= n; g += g_err; if (g < 0) g = 0; else if (g > 255) g = 255;
   b /= n; b += b_err; if (b < 0) b = 0; else if (b > 255) b = 255;

   c = tmap_ipal[gr_index_rgb(fix_make(r,0),fix_make(g,0),fix_make(b,0))];
   
   if (mipmap_dither) {
      r_err = r - tmap_pal[c*3+0];
      g_err = g - tmap_pal[c*3+1];
      b_err = b - tmap_pal[c*3+2];
   }

   return c;
}

//  note that compute_rgb_average doesn't actually clear the values,
//  which means we can incrementally update a box filter

  // downsample a bitmap by a factor of 2
void mm_downsample(grs_bitmap *dest, grs_bitmap *src)
{
   int w = src->w/2, h = src->h/2,x,y;

   if (w == 0)
      w = 1;
   if (h == 0)
      h = 1;

   if (src->type == BMT_FLAT32) {
      uchar *s = src->bits;
      uchar *drow = dest->bits;

      while (h) {
         uchar *s0 = s;
         uchar *s1 = s + 4;
         uchar *s2 = s + src->row;
         uchar *s3 = s2 + 4;
         uchar *d = drow;
         --h;
         x = w;
         while (x) {
            --x;
            *d++ = ((uint)*s3++ + *s2++ + *s1++ + *s0++) >> 2;
            *d++ = ((uint)*s3++ + *s2++ + *s1++ + *s0++) >> 2;
            *d++ = ((uint)*s3++ + *s2++ + *s1++ + *s0++) >> 2;
            *d++ = ((uint)*s3++ + *s2++ + *s1++ + *s0++) >> 2;
            s0 += 4;
            s1 += 4;
            s2 += 4;
            s3 += 4;
         }
         s += src->row * 2;
         drow += dest->row;
      }
   } else if (src->type == BMT_FLAT16) {
      ushort *drow = (ushort *)dest->bits;
      ushort *s = (ushort *)src->bits;

      if ((src->flags & BMF_RGB_MASK) == BMF_RGB_4444) {
         while (h) {
            ushort *s0 = s;
            ushort *s2 = (ushort *)((uchar *)s + src->row);
            ushort *s3 = s2 + 1;
            ushort *d = drow;
            --h;
            x = w;
            while (x) {
               uint p0 = s0[0], p1 = s0[1], p2 = s2[0], p3 = s3[0];
               --x;
               *d++ = ((((p0 & 0xf000) + (p1 & 0xf000) + (p2 & 0xf000) + (p3 & 0xf000)) >> 2) & 0xf000) |
                 ((((p0 & 0xf00) + (p1 & 0xf00) + (p2 & 0xf00) + (p3 & 0xf00)) >> 2) & 0xf00) |
                 ((((p0 & 0xf0) + (p1 & 0xf0) + (p2 & 0xf0) + (p3 & 0xf0)) >> 2) & 0xf0) |
                 (((p0 & 0xf) + (p1 & 0xf) + (p2 & 0xf) + (p3 & 0xf)) >> 2);
               s2 += 2;
               s3 += 2;
               s0 += 2;
            }
            s += src->row;
            drow = (ushort *)((uchar *)drow + dest->row);
         }
      } else {
         while (h) {
            ushort *s0 = s;
            ushort *s2 = (ushort *)((uchar *)s + src->row);
            ushort *s3 = s2 + 1;
            ushort *d = drow;
            --h;
            x = w;
            while (x) {
               uint p0 = s0[0], p1 = s0[1], p2 = s2[0], p3 = s3[0];
               --x;
               *d++ = ((((p0 & 0xf800) + (p1 & 0xf800) + (p2 & 0xf800) + (p3 & 0xf800)) >> 2) & 0xf800) |
                 ((((p0 & 0x7e0) + (p1 & 0x7e0) + (p2 & 0x7e0) + (p3 & 0x7e0)) >> 2) & 0x7e0) |
                 (((p0 & 0x1f) + (p1 & 0x1f) + (p2 & 0x1f) + (p3 & 0x1f)) >> 2);
               s2 += 2;
               s3 += 2;
               s0 += 2;
            }
            s += src->row;
            drow = (ushort *)((uchar *)drow + dest->row);
         }
      }
   } else {
      // iterate over the destination pixels
      for (y=0; y < h; ++y) {
         r_err = g_err = b_err = 0;
         for (x=0; x < w; ++x) {
            init_rgb_sum();
            add_element(src, x*2, y*2);
            add_element(src, x*2+1, y*2);
            add_element(src, x*2, y*2+1);
            add_element(src, x*2+1, y*2+1);
            dest->bits[mm_index(x,y,dest->row)] = compute_rgb_average();
         }
      }
   }
}

  // filter a texture
void mm_filter_downsample(grs_bitmap *dest, grs_bitmap *src,int width,int skip)
{
   int w = src->w/skip, h = src->h/skip;
   int w_mask = (src->w) - 1;
   int h_mask = (src->h) - 1;

   r_err = g_err = b_err = 0;

   mm_init_bitmap(dest, src, w, h);

   if (!mipmap_fix_phase) {
      int x,y;
      for (y=0; y < h; ++y) {
         int x2,y2;
         init_rgb_sum();

         // go total up our rectangle
         for (y2=y*skip; y2 < y*skip+width; ++y2)
            for (x2 = 0; x2 < width; ++x2)
               add_element(src, x2, y2 & h_mask);
                               // total executions: width*width*dest_h

         for (x=0; x < w; ++x) {
#if 0
            init_rgb_sum();

            // go total up our rectangle
            for (y2=y*skip; y2 < y*skip+width; ++y2)
               for (x2 = x*skip; x2 < x*skip+width; ++x2)
                  add_element(src, x2 & w_mask, y2 & h_mask);
#endif
            dest->bits[mm_index(x,y,dest->row)] = compute_rgb_average();
#if 1

               // remove the trailing edge
            for (x2 = x*skip; x2 < x*skip+skip; ++x2)
               for (y2 = y*skip; y2 < y*skip+width; ++y2)
                  add_element_weight(src, x2 & w_mask, y2 & h_mask,-1);
                               // width*w*dest_h, w = dest_w * skip

               // add the leading edge
            for (x2 = (x)*skip+width; x2 < (x+1)*skip+width; ++x2)
               for (y2 = y*skip; y2 < y*skip+width; ++y2)
                  add_element_weight(src, x2 & w_mask, y2 & h_mask, 1);
                               // width*w*dest_h, w = dest_w * skip
#endif
         }
      }
   } else {
      // if fix phase is true, then we want a half pixel from the edges,
      // and a quarter pixel from the corners.  Yuck!

      // In other words, output pixel 0,0 normally comes from
      // (0..width-1, 0..width-1)

      // with fix phase, then it uses the following weightings:
      // 1/4 * ([-1,-1] + [-1,width-1] + [width-1, -1] + [width-1, width-1])
      // 1/2 * ([-1,0..width-2] + [0..width-2,-1] + [width-1,0..width-2] +
      //                    [0..width-2,width-1]
      //   1 * ([0..width-2,0..width-2])

      // This makes a total of:  1/4 * 4,
      //                         1/2 * (width-1) * 4
      //                           1 * (width-1) * (width-1)
      //           or  1 + 2 * (width-1) + (width-1 * width-1)
      //           or  1 + 2*width - 2 + width*width - 2*width + 1
      //           or  1+1-2 + 2*width-2*width + width*width
   }
}

// used by family_cvrt in the texture family loading code
// takes a grs_bitmap sort of texture and puts it into portals mem mapping
r3s_texture create_mipmapped_texture(grs_bitmap *src_orig)
{
   r3s_texture tmap;
   int n;
   int w,h,total,i;
   uchar *bits;
   grs_bitmap temp, *src = &temp;

   *src = *src_orig;

   if (src_orig->exflags & BMEF_MIPMAPPED) {
      int levels = src_orig->mips;

      total = 0;
      if (src_orig->type == BMT_DXT) {
         for (i=0; i <= levels; ++i)
            total += ((src_orig[i].h + 3) / 4) * src_orig[i].row;
      } else {
         for (i=0; i <= levels; ++i)
            total += src_orig[i].h * src_orig[i].row;
      }

      tmap = (r3s_texture) Malloc((levels + 2) * sizeof(grs_bitmap) + total);
      memcpy(tmap, src_orig, (levels + 2) * sizeof(grs_bitmap));
      tmap->bits = (uchar *)(tmap + levels + 2);

      total = 0;
      for (i=0; i <= src_orig->mips; ++i) {
         int len;
         if (src_orig->type == BMT_DXT)
            len = ((tmap[i].h + 3) / 4) * tmap[i].row;
         else
            len = tmap[i].h * tmap[i].row;
         tmap[i].bits = tmap->bits + total;
         memcpy(tmap->bits + total, src_orig[i].bits, len);
         total += len;
         tmap[i].exflags &= ~BMEF_CUBEMAP;
      }
      return tmap;
   }

   n = 0;

   tmap_pal  = palmgr_get_pal(src->align);
   tmap_ipal = palmgr_get_ipal(src->align);

   if (mipmap_enable) {
      if (tmap_ipal && !(src->flags & BMF_TRANS)) {
#ifdef LIGHT_MAP
         while (src->w > (4 << n) && src->h > (4 << n))
#else
         while (src->w > (1 << n) && src->h > (1 << n))
#endif
            ++n;
      }
      if (g_nMipmapMode) {
         src->flags |= BMF_MIPMAP;
         n = 0;
      }
   }

   ++n;

   total = 0;
   w = src->row;
   h = src->h;
   for (i=0; i < n; ++i) {
      total += h*w;
      w >>= 1;
      h >>= 1;
      if (w == 0)
         w = 1;
      if (h == 0)
         h = 1;
   }

   tmap = (r3s_texture) Malloc(sizeof(grs_bitmap) * (n+1) + total);

   bits = ((uchar *) tmap + sizeof(grs_bitmap) * (n+1));
   w = src->row;
   h = src->h;
   for (i=0; i < n; ++i) {
      tmap[i].bits = bits;
      bits += w*h;
      w >>= 1;
      h >>= 1;
      if (w == 0)
         w = 1;
      if (h == 0)
         h = 1;
   }
   memset(&tmap[n], 0, sizeof(grs_bitmap));

   gr_init_bitmap(&tmap[0], tmap[0].bits, src->type, src->flags, src->w, src->h);
   {
      uchar *dest = tmap[0].bits;
      uchar *from = src->bits;
      for (i=src->h; i > 0; --i) {
         memcpy(dest, from, src->row);
         dest += src->row;
         from += src->row;
      }
   }

   tmap[0].align=src->align;
   tmap[0].wlog0=src->wlog0;
   tmap[0].hlog0=src->hlog0;
   tmap[0].w0=src->w0;
   tmap[0].h0=src->h0;
   tmap[0].extra=src->extra;

   tmap[n].w = 0;

   for (i=1; i < n; ++i) {
      tmap[i-1].mips = n - i;
      w = tmap[i-1].w / 2;
      h = tmap[i-1].h / 2;
      if (w == 0)
         w = 1;
      if (h == 0)
         h = 1;
      gr_init_bitmap(&tmap[i], tmap[i].bits, tmap[i-1].type, tmap[i-1].flags, w, h);
      tmap[i].align = tmap[i-1].align;
      tmap[i].extra = tmap[0].extra;
      mm_downsample(&tmap[i], &tmap[i-1]);
   }

   return tmap;
}

extern BOOL g_lgd3d;
#include <lgd3d.h>
#include <memall.h>
#include <dbmem.h>   // must be last header! 

__declspec(noinline) void free_mipmapped_texture(r3s_texture dest, bool free_rect)
{
   r3s_texture temp;

   if (g_lgd3d) {
      temp = dest;
      while (temp->w) {
         lgd3d_unload_texture(temp);
         gr_close_bitmap(temp);
         ++temp;
      }
   } else {
      temp = dest;
      while (temp->w) {
         gr_close_bitmap(temp);
         ++temp;
      }
   }

   Free(dest);
}
