
#include <astring.h>
#include <grd.h>
#include <bitmap.h>
#include <pal16.h>

extern ushort *grd_default_pal16_list[];
ulong grd_chroma_key32;

void flat32_flat32_opaque_ubitmap(grs_bitmap *bm, int x, int y)
{
   void (*memcpy_func)(void *dst, void *src, int count);
   int w, h, srow, drow;
   ulong *src, *dst;
   w = 4*bm->w;
   h = bm->h;
   if ((w<=0)||(h<=0))
      return;
   srow = bm->row;
   src = (ulong *)bm->bits;
   drow = grd_bm.row;
   dst = (ulong *)(grd_bm.bits + drow*y + 4*x);
   if (bm->flags&BMF_DEVICE_VIDMEM) {
      if ((grd_bm.flags&BMF_DEVICE_VIDMEM) &&
          ((((long )src)&3)!=(((long )dst)&3))) {
         memcpy_func = memcpy_by_byte;
      } else {
         memcpy_func = memcpy_align_src;
      }
   } else {
      if (grd_bm.flags&BMF_DEVICE_VIDMEM) {
         memcpy_func = memcpy_align_dst;
      } else {
         memcpy_func = memcpy_cache_dst;
      }
   }
   goto oloop_start;
   do {
      src = (ulong *)(((uchar *)src)+srow);
      dst = (ulong *)(((uchar *)dst)+drow);
oloop_start:
      memcpy_func(dst, src, w);
   } while (--h);
}

void flat32_flat32_trans_ubitmap(grs_bitmap *bm, int x, int y)
{
   int w, h, srow, drow, i;
   ulong *src, *dst, *s, *d;
   ulong key;
   ushort fmt;
   h = bm->h;
   w = bm->w;
   if ((w<=0)||(h<=0))
      return;
   srow = bm->row;
   drow = grd_bm.row;
   dst = (ulong *)(grd_bm.bits + drow*y + 4*x);
   src = (ulong *)bm->bits;
   fmt = bm->flags & BMF_RGB_MASK;
   if (fmt != BMF_RGB_8888 && fmt != BMF_RGB_INDEX) {
      key = GR_565_TO_8888(grd_chroma_key);
      grd_chroma_key32 = key;
      if (key == 0xff000000)
         grd_chroma_key32 = key = 0;
      for (;;) {
         for (i = w, s = src, d = dst; i; ) {
            ulong c = *s++;
            i--;
            if (c != key)
               *d = c;
            d++;
         }
         if (--h == 0)
            break;
         src = (ulong *)(((uchar *)src)+srow);
         dst = (ulong *)(((uchar *)dst)+drow);
      }
   } else {
      for (;;) {
         for (i = w, s = src, d = dst; i; ) {
            ulong c = *s++;
            i--;
            if (c & 0xff000000)
               *d = c;
            d++;
         }
         if (--h == 0)
            break;
         src = (ulong *)(((uchar *)src)+srow);
         dst = (ulong *)(((uchar *)dst)+drow);
      }
   }
}

void flat32_mono_trans_ubitmap(grs_bitmap *bm, int x, int y)
{
   int w, h;
   int bitmask;
   int bm0;
   ulong fc;
   uchar *p_src;
   ulong *p_dst;
   int p_src_delta, p_dst_delta;
   fc = GR_565_TO_8888((ulong)grd_gc.fcolor);
   h = bm->h;
   p_src = bm->bits;
   p_src_delta = bm->row - ((bm->align + bm->w)>>3);
   p_dst = (ulong *)(grd_bm.bits + y*grd_bm.row + 4*x);
   p_dst_delta = grd_bm.row - 4*bm->w;
   bm0 = (1 << (7-(bm->align&7)));
   while (h-- > 0)
   {
      bitmask = bm0;
      w = bm->w;
      while (w-- > 0)
      {
         int carry = bitmask&1;
         if (*p_src & bitmask)
            *p_dst = fc;
         p_dst++;
         p_src += carry;
         bitmask = (carry<<7) + (bitmask>>1);
      }
      p_dst = (ulong *)(((uchar *)p_dst) + p_dst_delta);
      p_src += p_src_delta;
   }
}

void flat32_mono_opaque_ubitmap(grs_bitmap *bm, int x, int y)
{
   int w, h;
   int bitmask;
   int bm0;
   ulong fc, bc;
   uchar *p_src;
   ulong *p_dst;
   int p_src_delta, p_dst_delta;
   fc = GR_565_TO_8888((ulong)grd_gc.fcolor);
   bc = GR_565_TO_8888((ulong)grd_gc.bcolor);
   h = bm->h;
   p_src = bm->bits;
   p_src_delta = bm->row - ((bm->align + bm->w)>>3);
   p_dst = (ulong *)(grd_bm.bits + y*grd_bm.row + 4*x);
   p_dst_delta = grd_bm.row - 4*bm->w;
   bm0 = (1 << (7-(bm->align&7)));
   while (h-- > 0)
   {
      bitmask = bm0;
      w = bm->w;
      while (w-- > 0)
      {
         int carry = bitmask&1;
         if (*p_src & bitmask)
            *p_dst = fc;
         else
            *p_dst = bc;
         p_dst++;
         p_src += carry;
         bitmask = (carry<<7) + (bitmask>>1);
      }
      p_dst = (ulong *)(((uchar *)p_dst) + p_dst_delta);
      p_src += p_src_delta;
   }
}

void flat32_flat8_opaque_ubitmap(grs_bitmap *bm, int x, int y)
{
   int w = bm->w;
   int h = bm->h;
   ushort *pal = grd_default_pal16_list[bm->align];
   uchar *src;
   ulong *dst;
   if (pal == NULL)
      return;
   src = bm->bits;
   dst = (ulong *)(grd_bm.bits + grd_bm.row*y + 4*x);
   while (h--) {
      uchar *s = src;
      ulong *d = dst;
      int i = w;
      while (i--)
         *d++ = GR_565_TO_8888(pal[*s++]);
      src += bm->row;
      dst = (ulong *)(((uchar *)dst) + grd_bm.row);
   }
}

void flat32_flat8_trans_ubitmap(grs_bitmap *bm, int x, int y)
{
   int w = bm->w;
   int h = bm->h;
   ushort *pal = grd_default_pal16_list[bm->align];
   uchar *src;
   ulong *dst;
   if (pal == NULL)
      return;
   src = bm->bits;
   dst = (ulong *)(grd_bm.bits + grd_bm.row*y + 4*x);
   while (h--) {
      uchar *s = src;
      ulong *d = dst;
      int i = w;
      while (i--) {
         int c = *s++;
         if (c)
            *d = GR_565_TO_8888(pal[c]);
         d++;
      }
      src += bm->row;
      dst = (ulong *)(((uchar *)dst) + grd_bm.row);
   }
}

void flat32_flat16_opaque_ubitmap(grs_bitmap *bm, int x, int y)
{
   int w = bm->w;
   int h = bm->h;
   uchar *src = bm->bits;
   ulong *dst = (ulong *)(grd_bm.bits + grd_bm.row*y + 4*x);
   while (h--) {
      ushort *s = (ushort *)src;
      ulong *d = dst;
      int i = w;
      while (i--) {
         ushort c = *s++;
         *d++ = GR_565_TO_8888(c);
      }
      src += bm->row;
      dst = (ulong *)(((uchar *)dst) + grd_bm.row);
   }
}

void flat32_flat16_trans_ubitmap(grs_bitmap *bm, int x, int y)
{
   int w = bm->w;
   int h = bm->h;
   uchar *src = bm->bits;
   ulong *dst = (ulong *)(grd_bm.bits + grd_bm.row*y + 4*x);
   while (h--) {
      ushort *s = (ushort *)src;
      ulong *d = dst;
      int i = w;
      while (i--) {
         ushort c = *s++;
         if (c != grd_chroma_key)
            *d = GR_565_TO_8888(c);
         d++;
      }
      src += bm->row;
      dst = (ulong *)(((uchar *)dst) + grd_bm.row);
   }
}
