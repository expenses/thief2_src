#include <dev2d.h>

static __declspec(noinline) void flat16_tluc16_il(ushort *dst, uchar *src, int n)
{
   ushort fc = grd_gc.fcolor;
   int fr = fc & 0xf800;
   int fg = fc & 0x7e0;
   int fb = fc & 0x1f;
   int max = grd_light_table_size - 1;
   int i;

   for (i = 0; i < n; i++) {
      int l = src[i];
      int d, dr, dg, db;
      if ((uint)(l - 1) >= (uint)max)
         continue;
      d = dst[i];
      dr = d & 0xf800;
      dg = d & 0x7e0;
      db = d & 0x1f;
      dst[i] = (((ushort)fr - dr) * l / max + dr) & 0xf800
             | (((ushort)fg - dg) * l / max + dg) & 0x7e0
             | (((ushort)fb - db) * l / max + db) & 0x1f;
   }
}

static __declspec(noinline) void flat32_tluc32_il(uchar *dst, uchar *src, int n)
{
   ulong c32 = GR_565_TO_8888((ulong)grd_gc.fcolor);
   uchar *c = (uchar *)&c32;
   int max = grd_light_table_size - 1;
   uchar *p = dst + 1;
   int i;

   for (i = 0; i < n; i++, p += 4) {
      int l = src[i];
      int d;
      if ((uint)(l - 1) >= (uint)max)
         continue;
      d = p[-1];
      p[-1] = d + (c[0] - d) * l / max;
      d = p[0];
      p[0] = d + (c[1] - d) * l / max;
      d = p[1];
      p[1] = d + (c[2] - d) * l / max;
   }
}

static __declspec(noinline) void flat16_alpha16_il(ushort *dst, uchar *src, int n)
{
   ushort fc = grd_gc.fcolor;
   int fr = fc & 0xf800;
   int fg = fc & 0x7e0;
   int fb = fc & 0x1f;
   int i;

   for (i = 0; i < n; i++) {
      int a = src[i];
      int d, dr, dg, db;
      if (a == 0)
         continue;
      d = dst[i];
      dr = d & 0xf800;
      dg = d & 0x7e0;
      db = d & 0x1f;
      dst[i] = (((ushort)fr - dr) * a / 255 + dr) & 0xf800
             | (((ushort)fg - dg) * a / 255 + dg) & 0x7e0
             | (((ushort)fb - db) * a / 255 + db) & 0x1f;
   }
}

static __declspec(noinline) void flat32_alpha32_il(uchar *dst, uchar *src, int n)
{
   uchar *p = dst + 1;
   int i;
   ulong c32 = GR_565_TO_8888((ulong)grd_gc.fcolor);
   uchar *c = (uchar *)&c32;

   for (i = 0; i < n; i++, p += 4) {
      int a = src[i];
      int d;
      if (a == 0)
         continue;
      d = p[-1];
      p[-1] = d + (c[0] - d) * a / 255;
      d = p[0];
      p[0] = d + (c[1] - d) * a / 255;
      d = p[1];
      p[1] = d + (c[2] - d) * a / 255;
   }
}

void flat16_flat8_tluc16_ubitmap(grs_bitmap *bm, int x, int y)
{
   uchar *src = bm->bits;
   int w = bm->w;
   int h = bm->h;
   uchar *dst = grd_bm.bits + grd_bm.row*y + 2*x;

   while (h--) {
      flat16_tluc16_il((ushort *)dst, src, w);
      src += bm->row;
      dst += grd_bm.row;
   }
}

void flat32_flat8_tluc32_ubitmap(grs_bitmap *bm, int x, int y)
{
   uchar *src = bm->bits;
   int w = bm->w;
   int h = bm->h;
   uchar *dst = grd_bm.bits + grd_bm.row*y + 4*x;

   while (h--) {
      flat32_tluc32_il(dst, src, w);
      src += bm->row;
      dst += grd_bm.row;
   }
}

void flat16_flat8_alpha16_ubitmap(grs_bitmap *bm, int x, int y)
{
   uchar *src = bm->bits;
   int w = bm->w;
   int h = bm->h;
   uchar *dst = grd_bm.bits + grd_bm.row*y + 2*x;

   while (h--) {
      flat16_alpha16_il((ushort *)dst, src, w);
      src += bm->row;
      dst += grd_bm.row;
   }
}

void flat32_flat8_alpha32_ubitmap(grs_bitmap *bm, int x, int y)
{
   uchar *src = bm->bits;
   int w = bm->w;
   int h = bm->h;
   uchar *dst = grd_bm.bits + grd_bm.row*y + 4*x;

   while (h--) {
      flat32_alpha32_il(dst, src, w);
      src += bm->row;
      dst += grd_bm.row;
   }
}
