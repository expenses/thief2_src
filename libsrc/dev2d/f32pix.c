#include <pixftype.h>
#include <grd.h>

extern void (*flat32_upix8_func[])();
extern void (*flat32_upix16_func[])();
extern void (*flat32_upix32_func[])();

int flat32_ugpix8(int x, int y)
{
   int c = *((int *)(grd_bm.bits + 4*x + y*grd_bm.row));
   ushort c15 = GR_8888_TO_555((uint)c);
   return grd_ipal[c15];
}

#pragma off(unreferenced)
gdgpix_func *flat32_ugpix8_expose(int x, int y)
{
   return flat32_ugpix8;
}
#pragma on(unreferenced)

int flat32_ugpix16(int x, int y)
{
   ulong c = *((ulong *)(grd_bm.bits + 4*x + y*grd_bm.row));
   return GR_565_TO_8888(c);
}

#pragma off(unreferenced)
gdgpix_func *flat32_ugpix16_expose(int x, int y)
{
   return flat32_ugpix16;
}

gdupix_func *flat32_upix8_expose(int c, int x, int y)
{
   return (gdupix_func *)flat32_upix8_func[grd_gc.fill_type];
}

gdupix_func *flat32_upix16_expose(int c, int x, int y)
{
   return (gdupix_func *)flat32_upix16_func[grd_gc.fill_type];
}

gdupix_func *flat32_upix32_expose(int c, int x, int y)
{
   return (gdupix_func *)flat32_upix32_func[grd_gc.fill_type];
}
#pragma on(unreferenced)

void flat32_upix32(int c, int x, int y)
{
   (flat32_upix32_expose(c, x, y))(c, x, y);
}

void flat32_norm_upix8(int c, int x, int y)
{
   ulong c32 = GR_565_TO_8888(((ushort *)pixpal)[c]);
   *(ulong *)(grd_bm.bits + grd_bm.row*y + 4*x) = c32;
}

void flat32_clut_upix8(int c, int x, int y)
{
   ushort *clut16 = (ushort *)grd_gc.fill_parm;
   int c16 = ((ushort *)pixpal)[c];
   ulong c32;
   c16 = clut16[c16&255] + clut16[256+(c16>>8)];
   c32 = GR_565_TO_8888((uint)c16);
   *(ulong *)(grd_bm.bits + grd_bm.row*y + 4*x) = c32;
}

void flat32_xor_upix8(int c, int x, int y)
{
   ulong *p = (ulong *)(grd_bm.bits + grd_bm.row*y + 4*x);
   uint c16 = ((ushort *)pixpal)[c];
   ulong v = *p;
   *p = ((v & 0xffffff) ^ GR_565_TO_888(c16)) | (v & 0xff000000);
}

void flat32_tluc_upix8(int c, int x, int y)
{
   ulong *p = (ulong *)(grd_bm.bits + grd_bm.row*y + 4*x);
   ulong v = *p;
   int c565 = GR_8888_TO_565(v);
   uint c16;
   ushort *clut16 = (ushort *)tluc8tab[c];
   if (clut16 != NULL)
      c16 = clut16[256+(c565>>8)] + clut16[c565&255];
   else
      c16 = ((ushort *)pixpal)[c];
   *p = GR_565_TO_8888(c16);
}

#pragma off(unreferenced)
void flat32_solid_upix8(int c, int x, int y)
{
   ushort c16 = (ushort)grd_gc.fill_parm;
   ulong c32 = GR_565_TO_8888(c16);
   *(ulong *)(grd_bm.bits + grd_bm.row*y + 4*x) = c32;
}
#pragma on(unreferenced)

void flat32_norm_upix16(int c16, int x, int y)
{
   ulong c32 = GR_565_TO_8888((uint)c16);
   *(ulong *)(grd_bm.bits + grd_bm.row*y + 4*x) = c32;
}

void flat32_norm_upix32(int c, int x, int y)
{
   *(ulong *)(grd_bm.bits + grd_bm.row*y + 4*x) = c;
}

void flat32_clut_upix32(int c, int x, int y)
{
   ushort *clut16 = (ushort *)grd_gc.fill_parm;
   ushort c16 = GR_8888_TO_565((uint)c);
   ulong c32;
   c16 = clut16[256+(c16>>8)] + clut16[c16&255];
   c32 = GR_565_TO_8888(c16);
   *(ulong *)(grd_bm.bits + grd_bm.row*y + 4*x) = c32;
}
