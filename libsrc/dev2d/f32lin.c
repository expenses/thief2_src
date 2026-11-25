#include <intrin.h>
#include <linftype.h>
#include <grd.h>

#pragma intrinsic(__stosd)

extern void (*flat32_uhline_func[])();
extern void (*flat32_uvline_func[])();

#pragma off(unreferenced)
gdulin_func *flat32_uhline_expose(int x, int y, int x1)
{
   return (gdulin_func *)flat32_uhline_func[grd_gc.fill_type];
}

gdulin_func *flat32_uvline_expose(int x, int y, int y1)
{
   return (gdulin_func *)flat32_uvline_func[grd_gc.fill_type];
}
#pragma on(unreferenced)

void flat32_uhline(int x, int y, int x1)
{
   (flat32_uhline_expose(x, y, x1))(x, y, x1);
}

void flat32_uvline(int x, int y, int y1)
{
   (flat32_uvline_expose(x, y, y1))(x, y, y1);
}

static __forceinline void flat32_uhline_fill(ushort c16, int x, int y, int x1)
{
   ulong *p;
   int n;
   if (x1 < x)
      return;
   p = (ulong *)(grd_bm.bits + grd_bm.row*y + 4*x);
   n = x1 - x + 1;
   if (n)
      __stosd(p, GR_565_TO_8888(c16), n);
}

void flat32_norm_uhline(int x, int y, int x1)
{
   ushort c = grd_gc.fcolor;
   flat32_uhline_fill(c, x, y, x1);
}

void flat32_xor_uhline(int x, int y, int x1)
{
   ulong *p, *p_last;
   ulong c32 = GR_565_TO_8888((ulong)grd_gc.fcolor);
   p = (ulong *)(grd_bm.bits + grd_bm.row*y);
   p_last = p + x1;
   for (p+=x; p<=p_last; p++)
      *p = *p^c32;
}

static void flat32_uvline_fill(ulong c32, int x, int y, int y1)
{
   ulong *p;
   int i, row;
   if (y1<y)
      return;
   row = grd_bm.row;
   p = (ulong *)(grd_bm.bits + row*y + 4*x);
   for (i=y; i<=y1; i++) {
      *p = c32;
      p=(ulong *)(((uchar *)p) + row);
   }
}

void flat32_norm_uvline(int x, int y, int y1)
{
   ushort c = grd_gc.fcolor;
   flat32_uvline_fill(GR_565_TO_8888(c), x, y, y1);
}

void flat32_clut_uvline(int x, int y, int y1)
{
   ushort c16 = grd_gc.fcolor;
   ushort *clut16 = (ushort *)grd_gc.fill_parm;
   c16 = clut16[256+(c16>>8)] + clut16[c16&255];
   flat32_uvline_fill(GR_565_TO_8888(c16), x, y, y1);
}

void flat32_solid_uvline(int x, int y, int y1)
{
   ushort c = grd_gc.fill_parm;
   flat32_uvline_fill(GR_565_TO_8888(c), x, y, y1);
}

void flat32_xor_uvline(int x, int y, int y1)
{
   ulong *p;
   ulong c32 = GR_565_TO_8888((ulong)grd_gc.fcolor);
   int i, row;
   if (y1<y)
      return;
   row = grd_bm.row;
   p = (ulong *)(grd_bm.bits + row*y + 4*x);
   for (i=y; i<=y1; i++) {
      *p ^= c32;
      p=(ulong *)(((uchar *)p) + row);
   }
}
