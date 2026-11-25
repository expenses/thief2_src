/*
 * $Source: x:/prj/tech/libsrc/dev2d/RCS/lpix.c $
 * $Revision: 1.2 $
 * $Author: KEVIN $
 * $Date: 1998/03/26 10:40:22 $
 *
 * Constants for bitmap flags & type fields; prototypes for bitmap
 * functions.
 *
 * This file is part of the dev2d library.
 *
 */

#include <grd.h>
#include <pixftype.h>

int flat8_lpix8(fix i, int c)
{
   int l = fix_int(i);
   if (l < 0)
      l = 0;
   else if (l >= grd_light_table_size)
      l = grd_light_table_size - 1;
   return ((uchar *)grd_light_table)[(l<<8)+c];
}

int flat16_lpix16(fix i, int c)
{
   ushort *clut;
   int l = fix_int(i);
   if (l < 0)
      l = 0;
   else if (l >= grd_light_table_size)
      l = grd_light_table_size - 1;
   clut = ((ushort *)grd_light_table)+(l<<9);
   return (clut[c&0xff]+clut[256+(c>>8)]);
}

static int flat16_lpix8_pal(fix i, int c)
{
   return flat16_lpix16(i, ((ushort *)pixpal)[c]);
}

static int flat16_lpix8_direct(fix i, int c)
{
   return grd_ltab816[((i>>8)&~0xff)+c];
}

int flat16_lpix8(fix i, int c)
{
   return (grd_ltab816==NULL) ?
      flat16_lpix8_pal(i, c):
      flat16_lpix8_direct(i, c);
}

int flat32_lpix16(fix i, int c)
{
   ushort *clut;
   int l = fix_int(i);
   if (l < 0)
      l = 0;
   else if (l >= grd_light_table_size)
      l = grd_light_table_size - 1;
   clut = ((ushort *)grd_light_table) + (l << 9);
   c = clut[c & 0xff] + clut[256 + (c >> 8)];
   return GR_565_TO_8888((uint)c);
}

static int flat32_lpix8_pal(fix i, int c)
{
   return flat32_lpix16(i, ((ushort *)pixpal)[c]);
}

int flat32_lpix8_direct(fix i, int c)
{
   uint c16 = grd_ltab816[(fix_int(i) << 8) + c];
   return GR_565_TO_8888(c16);
}

int flat32_lpix8(fix i, int c)
{
   return (grd_ltab816 == NULL) ?
      flat32_lpix8_pal(i, c):
      flat32_lpix8_direct(i, c);
}

int flat32_lpix8_hw2d(fix i, int c)
{
   if (grd_ltab816 == NULL)
      return flat16_lpix16(i, ((ushort *)pixpal)[c]);
   return flat32_lpix8_direct(i, c);
}

int flat32_lpix32(fix i, int c)
{
   uchar *p = (uchar *)&c;
   uchar r[4];
   if (i <= fix_make(15, 0)) {
      if (i >= 0) {
         r[0] = (uint)(p[0] * i) / fix_make(15, 0);
         r[1] = (uint)(p[1] * i) / fix_make(15, 0);
         r[2] = (uint)(p[2] * i) / fix_make(15, 0);
      } else
         return c & 0xff000000;
   } else {
      if (i <= fix_make(23, 0)) {
         i -= fix_make(15, 0);
         r[0] = p[0] + ((uint)((255 - p[0]) * i) >> 19);
         r[1] = p[1] + ((uint)((255 - p[1]) * i) >> 19);
         r[2] = p[2] + ((uint)((255 - p[2]) * i) >> 19);
      } else
         return c | 0xffffff;
   }
   r[3] = p[3];
   return *(int *)r;
}

#pragma off(unreferenced)
gdlpix_func *flat8_lpix8_expose(fix i, int c)
{

   return flat8_lpix8;
}

gdlpix_func *flat16_lpix8_expose(fix i, int c)
{
   return (grd_ltab816==NULL) ?
      flat16_lpix8_pal:flat16_lpix8_direct;
}

gdlpix_func *flat16_lpix16_expose(fix i, int c)
{
   return flat16_lpix16;
}
gdlpix_func *flat32_lpix8_expose(fix i, int c)
{
   return (grd_ltab816==NULL) ?
      flat32_lpix8_pal:flat32_lpix8_direct;
}

gdlpix_func *flat32_lpix8_hw2d_expose(fix i, int c)
{
   return (grd_ltab816==NULL) ?
      flat16_lpix8_pal:flat32_lpix8_direct;
}

gdlpix_func *flat32_lpix16_expose(fix i, int c)
{
   return flat32_lpix16;
}

gdlpix_func *flat32_lpix32_expose(fix i, int c)
{
   return flat32_lpix32;
}
#pragma on(unreferenced)
