/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

//  $Header: r:/t2repos/thief2/src/portal/portsurf.c,v 1.42 2000/02/19 13:18:58 toml Exp $
//
//  PORTAL
//
//  dynamic portal/cell-based renderer

#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <emmintrin.h>

#include <lg.h>
#include <r3d.h>
#include <mprintf.h>

#include <portal_.h>
#include <portclip.h>
#include <portdraw.h>

#include <pt.h>
#include <pt_clut.h>
#include <ptsurf.h>
#include <wrdbrend.h>
#include <porthw.h>

#include <profile.h>
#include <lgd3d.h>
#include <memall.h>
#include <dbmem.h>   // must be last header! 

BOOL g_lgd3d;
extern BOOL r3d_using_g2;

#ifdef DBG_ON
  #define STATIC
#else
  #define STATIC static
#endif

#define BORDER_COLOR 255

#define STATS_ON

#ifdef DBG_ON
  #ifndef STATS_ON
  #define STATS_ON
  #endif
#endif

bool surface_cache=TRUE;   // no longer used

uchar *temp_texture;

extern int stat_num_lit_pixels;
extern int stat_num_source_pixels;
bool palette_light;

#define OPAQUE_BM(b)    (!((b).flags & (BMF_TRANS | BMF_TLUC8)))


// globals for data schlepping
int _portal_surface_texture_row;
int _portal_surface_output_row;
int _portal_surface_lightmap_row;
uchar * _portal_surface_texture;
uchar * _portal_surface_output;
uchar * _portal_surface_lightmap;
ushort * _portal_surface_pal16;
int _portal_surface_texture_step;

#ifdef RGB_LIGHTING
extern ulong pl_red_mask, pl_green_mask, pl_blue_mask;
extern ushort *grd_default_pal16_list[256];
#endif

// This isn't being used any more, but is still here to preserve the
// decal code.
#ifdef DO_DECALS
static char tempbuf[256];

PortalDecal *compute_cached_block(uchar *dest, int row, int dx, int dy,
            int width, grs_bitmap *source, int align_x, int align_y,
            PortalLightMap *lt, int lx, int ly, int offset, PortalDecal *decal)
{
   int i,j;
   // load the light at each corner
   fix c0,c1,c2,c3, c, dc;
   uchar *l = (lt->dynamic ? lt->dynamic : lt->bits) + ly * lt->row + lx;
   uchar *s;

   uchar *bits_src;
   int bits_row;

   align_x = align_x & (source->w-1);
   align_y = align_y & (source->h-1);

   bits_src = source->bits + align_y*source->row + align_x;
   bits_row = source->row;

   // draw on the decals

   if (decal && offset == decal->offset) {
      // if this is the only decal, and it's opaque, fast case
      if (decal[1].offset != offset && OPAQUE_BM(decal->decal[mip_level])) {
         bits_src = decal->decal[mip_level].bits;
         bits_row = decal->decal[mip_level].row;
         ++decal;
      } else {
         grs_bitmap temp;
         grs_canvas dest;
         gr_init_bitmap(&temp, tempbuf, BMT_FLAT8, 0, width, width);
         gr_make_canvas(&temp, &dest);
         gr_push_canvas(&dest);
         if (!OPAQUE_BM(decal->decal[mip_level])) {
            grs_bitmap duh;
            gr_init_sub_bitmap(source, &duh, align_x, align_y, width, width);
            gr_bitmap(&duh, 0, 0);
         }

         do {
            gr_bitmap(&decal->decal[mip_level], 0, 0);
            ++decal;
         } while (offset == decal->offset);
         gr_pop_canvas();
         bits_src = tempbuf;
         bits_row = width;
      }
   }

   _portal_surface_texture = bits_src;
   _portal_surface_texture_row = bits_row;

   _portal_surface_output = dest + dy*row + dx;
   _portal_surface_output_row = row;

   _portal_surface_lightmap = l;
   _portal_surface_lightmap_row = lt->row;

   // We does what we does in the manner in which we chooses.
   switch (width)
   {
      case 0:
         goto worst_case;

      case 1:
         pt_surfbuild_1();
         stat_num_lit_pixels += 1;
         return decal;

      case 2:
         pt_surfbuild_2();
         stat_num_lit_pixels += 4;
         return decal;

      case 3:
         goto worst_case;

      case 4:
         pt_surfbuild_4();
         stat_num_lit_pixels += 16;
         return decal;

      case 5:
      case 6:
      case 7:
         goto worst_case;

      case 8:
      {
         pt_surfbuild_8();
         stat_num_lit_pixels += 64;
         return decal;
      }

      case 9:
      case 10:
      case 11:
      case 12:
      case 13:
      case 14:
      case 15:
         goto worst_case;

      case 16:
      {
         pt_surfbuild_16();
         stat_num_lit_pixels += 256;
         return decal;
      }

      default:
         break;
   }

worst_case:
   stat_num_lit_pixels += width * width;

   c0 = fix_make(l[0], 0x8000) / 16;
   c1 = fix_make(l[1], 0x8000) / 16;
   c2 = fix_make(l[lt->row], 0x8000) / 16;
   c3 = fix_make(l[lt->row+1], 0x8000) / 16;

   c2 = (c2 - c0) / width;
   c3 = (c3 - c1) / width;

   s = bits_src;
   for (j=0; j < width; ++j) {
      c = c0;
      dc = (c1 - c0) / width;
      for (i=0; i < width; ++i) {
         dest[(dy+j)*row+dx+i] = pt_light_table[256*fix_int(c) + s[i]];
         c += dc;
      }
      c0 += c2;
      c1 += c3;
      s += bits_row;
   }

   return decal;
}
#endif // DO_DECALS


bool surf_256 = TRUE;
bool cache_feedback = FALSE;

#define SURFACE_CACHE_SIZE  (1024*2048)
#define FRAME_MAX (SURFACE_CACHE_SIZE*3/4)
#define SURFACE_CACHE_ENTRIES  512

struct
{
   grs_bitmap bitmap;
   uchar *bits;
   short *ptr;     // thing that points to this entry
   ushort w, h;
   ushort mip_level;
   ushort active;
   ushort texture_id;
} surf_cache[SURFACE_CACHE_ENTRIES];

static int surf_first_free = 0;
static int surf_max = 0;
static int surf_mem = 0;
int surfs_alloced = 0;

static int get_surface(void)
{
   if (surf_first_free) {
      int n = surf_first_free;
      surf_first_free = surf_cache[n].mip_level;
      return n;
   } else {
      if (surf_max >= SURFACE_CACHE_ENTRIES-1)
         return 0;
      return ++surf_max;
   }
}

static void free_surface(int n)
{
   if (n == 0)
      Error(1, "Tried to free surface #0.\n");
   surf_cache[n].mip_level = surf_first_free;
   surf_first_free = n;
}

static void free_surface_cache(int n)
{
   if (surf_cache[n].bits) {
      surf_mem -= surf_cache[n].w * surf_cache[n].h;
      portal_free_mem_rect(surf_cache[n].bits,
          surf_cache[n].w * sizeof(ushort), surf_cache[n].h);

      surf_cache[n].bits = 0;
      free_surface(n);
   }
}

void clear_surface_cache(void)
{
   int i;
   porthw_flush();
   for (i=1; i < SURFACE_CACHE_ENTRIES; ++i)
      if (surf_cache[i].bits) {
         *(surf_cache[i].ptr) = 0;
         free_surface_cache(i);
      }
}

// When we animate textures, we want to invalidate all surface cache
// entries which have a particular texture id.
void clear_surfaces_for_texture(ushort texture_id)
{
   int i;

   if (g_lgd3d || r3d_using_g2)
      return;

   for (i = 1; i < SURFACE_CACHE_ENTRIES; ++i)
      if (surf_cache[i].bits && surf_cache[i].texture_id == texture_id) {
         *(surf_cache[i].ptr) = 0;
         free_surface_cache(i);
      }
}

static int cache_step=1;
void make_room_in_cache(int amt)
{
   int count = 0;
   while (amt + surf_mem >= SURFACE_CACHE_SIZE) {
      if (surf_cache[cache_step].bits) {
         if (surf_cache[cache_step].active)
            --surf_cache[cache_step].active;
         else {
            *(surf_cache[cache_step].ptr) = 0;
            free_surface_cache(cache_step);
         }
      }
      if (++cache_step == SURFACE_CACHE_ENTRIES)
         cache_step = 1;
      if (++count > SURFACE_CACHE_ENTRIES*2) {
         if (cache_feedback)
            mprintf("cache_feedback: Two passes through surface cache.\n");
         return;
      }
   }
}

// make sure there's at least one free id
void free_slot_in_cache(void)
{
   int count = 0;
   for(;;) {
      if (surf_cache[cache_step].bits) {
         if (surf_cache[cache_step].active)
            --surf_cache[cache_step].active;
         else {
            *(surf_cache[cache_step].ptr) = 0;
            free_surface_cache(cache_step);
            return;
         }
      }
      if (++cache_step == SURFACE_CACHE_ENTRIES)
         cache_step = 1;
      if (++count > SURFACE_CACHE_ENTRIES*2) {
         if (cache_feedback)
            mprintf("cache_feedback: Two passes through surface cache.\n");
         return;
      }
   }
}

int cache_mem_this_frame;
static int alloc_surface_cache(int x, int y, short *ptr, ushort texture_id)
{
   int i, n, sz, w_bytes;
   uchar *bits;

   if (cache_mem_this_frame > FRAME_MAX) return 0;

   n = get_surface();
   if (n == 0) {
      free_slot_in_cache();
      n = get_surface();
      if (n == 0) {
         if (cache_feedback)
            mprintf("cache_feedback: out of surface ids.\n");
         return 0;
      }
   }

   x += 4;
   y += 4;

   // increase y until it's 2 << n or 3 << n
   if (y > 8) {
      for (i=2; i <= 8; ++i) {
         if ((2 << i) >= y) {
            y = 2 << i;
            break;
         } else if ((3 << i) >= y) {
            y = 3 << i;
            break;
         }
      }
   }

   sz = x * y;
   if (sz + surf_mem > SURFACE_CACHE_SIZE) {
      make_room_in_cache(x * y);
   }

   if (grd_bpp > 8)
      w_bytes = 2*x;
   else
      w_bytes = x;

   bits = portal_allocate_mem_rect(w_bytes,y);

   if (!bits) {
      if (cache_feedback)
         mprintf("cache_feedback: Out of memory.\n");
      free_surface(n);
      return 0;
   }

   surf_mem += sz;
   cache_mem_this_frame += sz;

   surf_cache[n].w = x;
   surf_cache[n].h = y;
   surf_cache[n].bits = bits;
   surf_cache[n].ptr = ptr;
   surf_cache[n].active = (cache_mem_this_frame < FRAME_MAX ? 3 : 2);
   surf_cache[n].texture_id = texture_id;

   *ptr = n;

   gr_init_bitmap(&surf_cache[n].bitmap, bits, BMT_FLAT16, BMF_RGB_565, 256, 256);

   return n;
}


// We add lightmaps and clamp the result in a temporary buffer.
// A lightmap, currently, can be up to 17x17=289, or 64x64=4096 in
// hardware.
#ifdef BIG_LIGHTMAPS
LightmapEntry temp_lightmap_bits[4096 * sizeof(LightmapEntry32) / sizeof(LightmapEntry)];
#else // BIG_LIGHTMAPS
LightmapEntry temp_lightmap_bits[320];
#endif // BIG_LIGHTMAPS

uint _portal_lightmap_width;
uint _portal_lightmap_height;
uint _portal_lightmap_row;

/* ----- /-/-/-/-/-/-/-/-/ <<< (((((( /\ )))))) >>> \-\-\-\-\-\-\-\-\ ----- *\

   The temporary lightmap srarts off as a copy of the static lightmap
   for our polygon.  Then we add in the dynamic lightmaps.

\* ----- \-\-\-\-\-\-\-\-\ <<< (((((( \/ )))))) >>> /-/-/-/-/-/-/-/-/ ----- */
void set_up_temp_lightmap(PortalLightMap *map)
{
   _portal_lightmap_width = map->w;
   _portal_lightmap_height = map->h;
   _portal_lightmap_row = map->pixel_row;

   if (map->dynamic_light)
      memcpy(&temp_lightmap_bits[0], map->dynamic_light, LIGHTMAP_ENTRY_SIZE * map->pixel_row * map->h);
   else
      memcpy(&temp_lightmap_bits[0], map->data, LIGHTMAP_ENTRY_SIZE * map->pixel_row * map->h);
}


/* ----- /-/-/-/-/-/-/-/-/ <<< (((((( /\ )))))) >>> \-\-\-\-\-\-\-\-\ ----- *\

   We only add lightmaps to the temporary one.  We assume that the
   lightmaps have the same row value.

   The lightmap points are 0-255, but when we weight them here we
   cheat, right-shifting the product as though the range was 0-256.

   This will be replaced with ASM & use lookup tables, one bright day.


\* ----- \-\-\-\-\-\-\-\-\ <<< (((((( \/ )))))) >>> /-/-/-/-/-/-/-/-/ ----- */


#define RED_SHIFT 0
#define GREEN_SHIFT 5
#define BLUE_SHIFT 10


#define RED_MASK   0x001f
#define GREEN_MASK 0x03e0
#define BLUE_MASK  0x7c00

extern uint g_CPUSSELevel;

void add_to_temp_lightmap(LightmapEntry *source, uchar intensity)
{
   int i, j;
   uint v;
   LightmapEntry *dest = &temp_lightmap_bits[0];

#ifndef RGB_LIGHTING
   for (i = 0; i < _portal_lightmap_height; i++) {
      for (j = 0; j < _portal_lightmap_width; j++) {
         v = ((intensity * source[j]) >> 8) + dest[j];
         if (v > 255)
            v = 255;
         dest[j] = v;
      }
      source += _portal_lightmap_row;
      dest += _portal_lightmap_row;
   }
#else
   if (portal_lightmap_32bit) {
      LightmapEntry32 *src32 = (LightmapEntry32 *)source;
      LightmapEntry32 *dest32 = (LightmapEntry32 *)dest;
      uint scale = ((uint)intensity << 8) / 255;

      if (g_CPUSSELevel >= 2) {
         __m128i vscale = _mm_set1_epi16((short)scale);
         uint blocks = _portal_lightmap_width >> 2;
         __m128i zero = _mm_set1_epi32(0);
         __m128i s, d, lo, hi;
         __m128i ts, td;
         LightmapEntry32 *sp, *dp;

         switch (_portal_lightmap_width & 3) {
         case 0:
            for (i = 0; i < _portal_lightmap_height; i++) {
               sp = src32;
               dp = dest32;
               for (j = 0; j < blocks; j++) {
                  s = _mm_loadu_si128((__m128i *)sp);
                  d = _mm_loadu_si128((__m128i *)dp);
                  lo = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpacklo_epi8(zero, s), vscale), _mm_unpacklo_epi8(d, zero));
                  hi = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpackhi_epi8(zero, s), vscale), _mm_unpackhi_epi8(d, zero));
                  _mm_storeu_si128((__m128i *)dp, _mm_packus_epi16(lo, hi));
                  sp += 4;
                  dp += 4;
               }
               src32 += _portal_lightmap_row;
               dest32 += _portal_lightmap_row;
            }
            break;

         case 1:
            ts.m128i_u32[0] = ts.m128i_u32[1] = ts.m128i_u32[2] = ts.m128i_u32[3] = 0;
            td.m128i_u32[0] = td.m128i_u32[1] = td.m128i_u32[2] = td.m128i_u32[3] = 0;
            for (i = 0; i < _portal_lightmap_height; i++) {
               sp = src32;
               dp = dest32;
               for (j = 0; j < blocks; j++) {
                  s = _mm_loadu_si128((__m128i *)sp);
                  d = _mm_loadu_si128((__m128i *)dp);
                  lo = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpacklo_epi8(zero, s), vscale), _mm_unpacklo_epi8(d, zero));
                  hi = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpackhi_epi8(zero, s), vscale), _mm_unpackhi_epi8(d, zero));
                  _mm_storeu_si128((__m128i *)dp, _mm_packus_epi16(lo, hi));
                  sp += 4;
                  dp += 4;
               }
               ts.m128i_u32[0] = sp[0].I;
               td.m128i_u32[0] = dp[0].I;
               lo = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpacklo_epi8(zero, ts), vscale), _mm_unpacklo_epi8(td, zero));
               td = _mm_packus_epi16(lo, zero);
               dp[0].I = td.m128i_u32[0];
               src32 += _portal_lightmap_row;
               dest32 += _portal_lightmap_row;
            }
            break;

         case 2:
            ts.m128i_u32[0] = ts.m128i_u32[1] = ts.m128i_u32[2] = ts.m128i_u32[3] = 0;
            td.m128i_u32[0] = td.m128i_u32[1] = td.m128i_u32[2] = td.m128i_u32[3] = 0;
            for (i = 0; i < _portal_lightmap_height; i++) {
               sp = src32;
               dp = dest32;
               for (j = 0; j < blocks; j++) {
                  s = _mm_loadu_si128((__m128i *)sp);
                  d = _mm_loadu_si128((__m128i *)dp);
                  lo = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpacklo_epi8(zero, s), vscale), _mm_unpacklo_epi8(d, zero));
                  hi = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpackhi_epi8(zero, s), vscale), _mm_unpackhi_epi8(d, zero));
                  _mm_storeu_si128((__m128i *)dp, _mm_packus_epi16(lo, hi));
                  sp += 4;
                  dp += 4;
               }
               ts.m128i_u32[0] = sp[0].I;
               ts.m128i_u32[1] = sp[1].I;
               td.m128i_u32[0] = dp[0].I;
               td.m128i_u32[1] = dp[1].I;
               lo = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpacklo_epi8(zero, ts), vscale), _mm_unpacklo_epi8(td, zero));
               td = _mm_packus_epi16(lo, zero);
               dp[0].I = td.m128i_u32[0];
               dp[1].I = td.m128i_u32[1];
               src32 += _portal_lightmap_row;
               dest32 += _portal_lightmap_row;
            }
            break;

         case 3:
            ts.m128i_u32[0] = ts.m128i_u32[1] = ts.m128i_u32[2] = ts.m128i_u32[3] = 0;
            td.m128i_u32[0] = td.m128i_u32[1] = td.m128i_u32[2] = td.m128i_u32[3] = 0;
            for (i = 0; i < _portal_lightmap_height; i++) {
               sp = src32;
               dp = dest32;
               for (j = 0; j < blocks; j++) {
                  s = _mm_loadu_si128((__m128i *)sp);
                  d = _mm_loadu_si128((__m128i *)dp);
                  lo = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpacklo_epi8(zero, s), vscale), _mm_unpacklo_epi8(d, zero));
                  hi = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpackhi_epi8(zero, s), vscale), _mm_unpackhi_epi8(d, zero));
                  _mm_storeu_si128((__m128i *)dp, _mm_packus_epi16(lo, hi));
                  sp += 4;
                  dp += 4;
               }
               ts.m128i_u32[0] = sp[0].I;
               ts.m128i_u32[1] = sp[1].I;
               ts.m128i_u32[2] = sp[2].I;
               td.m128i_u32[0] = dp[0].I;
               td.m128i_u32[1] = dp[1].I;
               td.m128i_u32[2] = dp[2].I;
               lo = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpacklo_epi8(zero, ts), vscale), _mm_unpacklo_epi8(td, zero));
               hi = _mm_add_epi16(_mm_mulhi_epu16(_mm_unpackhi_epi8(zero, ts), vscale), _mm_unpackhi_epi8(td, zero));
               td = _mm_packus_epi16(lo, hi);
               dp[0].I = td.m128i_u32[0];
               dp[1].I = td.m128i_u32[1];
               dp[2].I = td.m128i_u32[2];
               src32 += _portal_lightmap_row;
               dest32 += _portal_lightmap_row;
            }
            break;
         }
      } else {
         for (i = 0; i < _portal_lightmap_height; i++) {
            uchar *sp = (uchar *)src32;
            uchar *dp = (uchar *)dest32;
            for (j = 0; j < _portal_lightmap_width; j++) {
               v = ((sp[0] * scale) >> 8) + dp[0];
               if (v > 255)
                  v = 255;
               dp[0] = v;

               v = ((sp[1] * scale) >> 8) + dp[1];
               if (v > 255)
                  v = 255;
               dp[1] = v;

               v = ((sp[2] * scale) >> 8) + dp[2];
               if (v > 255)
                  v = 255;
               dp[2] = v;

               sp += sizeof(LightmapEntry32);
               dp += sizeof(LightmapEntry32);
            }
            src32 += _portal_lightmap_row;
            dest32 += _portal_lightmap_row;
         }
      }
   } else {
      for (i = 0; i < _portal_lightmap_height; i++) {
         for (j = 0; j < _portal_lightmap_width; j++) {
            // as an optimization for RGB lighting, we add it with no scaling
            uint cur,plus,sum,r,g,b;
            cur = dest[j];
            plus = source[j];

            plus = (((plus & RED_MASK) * intensity) & (RED_MASK << 8)
                  | ((plus & GREEN_MASK) * intensity) & (GREEN_MASK << 8)
                  | ((plus & BLUE_MASK) * intensity) & (BLUE_MASK << 8)) >> 8;

            sum = cur + plus;

            // test for overflow
            //    how can we tell if overflow occured?  if we carried
            //    into a given bit (the next up bit).  How can we tell
            //    if we carried?  Because bit #n =
            //                (cur-n ^ plus-n ^ carry-n)
            //    so we can infer the carries with:
            //        (cur-n ^ plus-n ^ sum-n)
            if ((cur ^ plus ^ sum) & (32 + (32<<5) + (32<<10))) {
               // overflow, so do it the slow way
               r = (cur & RED_MASK) + (plus & RED_MASK);
               g = (cur & GREEN_MASK) + (plus & GREEN_MASK);
               b = (cur & BLUE_MASK) + (plus & BLUE_MASK);
               if (r > RED_MASK) r = RED_MASK;
               if (g > GREEN_MASK) g = GREEN_MASK;
               if (b > BLUE_MASK) b = BLUE_MASK;
               sum = r | g | b;
            }

            dest[j] = sum;
         }
         source += _portal_lightmap_row;
         dest += _portal_lightmap_row;
      }
   }
#endif
}


// Animated lightmaps at or below this intensity are not added in.
#define LIGHTMAP_ADD_CUTOFF 0

/* ----- /-/-/-/-/-/-/-/-/ <<< (((((( /\ )))))) >>> \-\-\-\-\-\-\-\-\ ----- *\

   This routine builds the current lightmap for a given polygon's
   surface.  It's only called if the polygon is reached by at least
   one animated light.

   The first PortalLightMap in lightmap_list is the static one, so
   we skip over it here.

   *intensities is a weighting 0-255 for all lights which reach our
   polygon's _cell_.

\* ----- \-\-\-\-\-\-\-\-\ <<< (((((( \/ )))))) >>> /-/-/-/-/-/-/-/-/ ----- */
void compute_lightmap(PortalLightMap *lightmap)
{
   ushort *anim_light_index = cur_anim_light_index_list;
   uchar *bits = (uchar *)lightmap->data;
   int size = lightmap->h * lightmap->pixel_row;
   uint light_bitmask = lightmap->anim_light_bitmask;
   uchar intensity;

   set_up_temp_lightmap(lightmap);

   while (light_bitmask) {
      if (light_bitmask & 1) {
         bits += LIGHTMAP_ENTRY_SIZE * size;             // advance to next lightmap data

         intensity = portal_anim_light_intensity[*anim_light_index];
         if (intensity > LIGHTMAP_ADD_CUTOFF)
            add_to_temp_lightmap((LightmapEntry *)bits, intensity);
      }
      anim_light_index++;
      light_bitmask >>= 1;
   }
}


#ifdef DO_DECALS
// This probably isn't the approach we want in the final setup.
void decal_dummy_func()
{
}

// The indices for these two arrays correspond to MIP levels.
static void (*decal_build_funcs[5])() = {
   decal_dummy_func, decal_dummy_func, decal_dummy_func,
   decal_dummy_func, decal_dummy_func
};

#endif

static void (*surf8_build_funcs[5])() = {
   pt_surfbuild_16_asm, pt_surfbuild_8_asm, pt_surfbuild_4_asm,
   pt_surfbuild_2_asm, pt_surfbuild_1_asm
};

static void (*surf8_setup_funcs[5])() = {
   pt_surfbuild_setup_16_asm, pt_surfbuild_setup_8_asm,
   pt_surfbuild_setup_4_asm, pt_surfbuild_setup_2_asm,
   pt_surfbuild_setup_1_asm
};

extern void pt16_surfbuild_16_asm(void);
extern void pt16_surfbuild_8_asm(void);
extern void pt16_surfbuild_4_asm(void);
extern void pt16_surfbuild_2_asm(void);
extern void pt16_surfbuild_1_asm(void);

extern void pt16_surfbuild_setup_1_asm(void);
extern void pt16_surfbuild_setup_2_asm(void);
extern void pt16_surfbuild_setup_4_asm(void);
extern void pt16_surfbuild_setup_8_asm(void);
extern void pt16_surfbuild_setup_16_asm(void);

void pt16_surfbuild_setup(void);
void pt16_surfbuild_1(void);
void pt16_surfbuild_2(void);
void pt16_surfbuild_4(void);
void pt16_surfbuild_8(void);
void pt16_surfbuild_16(void);

static void (*surf16_build_funcs[5])() = {
#ifdef RGB_LIGHTING
   pt16_surfbuild_16, pt16_surfbuild_8, pt16_surfbuild_4,
   pt16_surfbuild_2, pt16_surfbuild_1
#else
   pt16_surfbuild_16_asm, pt16_surfbuild_8_asm, pt16_surfbuild_4_asm,
   pt16_surfbuild_2_asm, pt16_surfbuild_1_asm
#endif
};

static void (*surf16_setup_funcs[5])() = {
#ifdef RGB_LIGHTING
   pt16_surfbuild_setup,
   pt16_surfbuild_setup,
   pt16_surfbuild_setup,
   pt16_surfbuild_setup,
   pt16_surfbuild_setup
#else
   pt16_surfbuild_setup_16_asm, pt16_surfbuild_setup_8_asm,
   pt16_surfbuild_setup_4_asm, pt16_surfbuild_setup_2_asm,
   pt16_surfbuild_setup_1_asm
#endif
};

void pt16_surfbuild(int slog);
void pt16_surfbuild_tex16(int slog);
void pt16_surfbuild_tex32(int slog);
void pt16_surfbuild_lm32(int slog);
void pt16_surfbuild_lm32_tex16(int slog);
void pt16_surfbuild_lm32_tex32(int slog);
void pt16_surfbuild_lm32x2(int slog);
void pt16_surfbuild_lm32x2_tex16(int slog);
void pt16_surfbuild_lm32x2_tex32(int slog);
void pt32_surfbuild(int slog);
void pt32_surfbuild_tex16(int slog);
void pt32_surfbuild_tex32(int slog);
void pt32_surfbuild_lm32(int slog);
void pt32_surfbuild_lm32_tex16(int slog);
void pt32_surfbuild_lm32_tex32(int slog);
void pt32_surfbuild_lm32x2(int slog);
void pt32_surfbuild_lm32x2_tex16(int slog);
void pt32_surfbuild_lm32x2_tex32(int slog);

static void (*surf_build_funcs[2][3][3])(int) = {
   {
      { pt16_surfbuild, pt16_surfbuild_tex16, pt16_surfbuild_tex32 },
      { pt16_surfbuild_lm32, pt16_surfbuild_lm32_tex16, pt16_surfbuild_lm32_tex32 },
      { pt16_surfbuild_lm32x2, pt16_surfbuild_lm32x2_tex16, pt16_surfbuild_lm32x2_tex32 },
   },
   {
      { pt32_surfbuild, pt32_surfbuild_tex16, pt32_surfbuild_tex32 },
      { pt32_surfbuild_lm32, pt32_surfbuild_lm32_tex16, pt32_surfbuild_lm32_tex32 },
      { pt32_surfbuild_lm32x2, pt32_surfbuild_lm32x2_tex16, pt32_surfbuild_lm32x2_tex32 },
   },
};

void uncache_surface(PortalPolygonRenderInfo *render)
{
   if (render->cached_surface && (!g_lgd3d) && (!r3d_using_g2))
   {
      free_surface_cache(render->cached_surface);
      render->cached_surface = 0;
   }
}

#ifdef RGB_LIGHTING
#ifndef RGB_888
ulong pl_red_convert[32], pl_blue_convert[32], pl_green_convert[32];
#define RED_SHIFT 0
#define GREEN_SHIFT 5
#define BLUE_SHIFT 10

ushort portal_color_convert(ushort color)
{
   int r,g,b;
   r = (color & pl_red_mask) >> RED_SHIFT;
   g = (color & pl_green_mask) >> GREEN_SHIFT;
   b = (color & pl_blue_mask) >> BLUE_SHIFT;
   return pl_red_convert[r] | pl_blue_convert[b] | pl_green_convert[g];
}
#endif // ~RGB_888
#endif

// This is called only from porthw.c, and is only called
// to produce the final output format--we never add dynamic
// light on top of this or anything
void portsurf_update_bits(uchar *dst, int row, PortalLightMap *lt)
{
   int y,x;
   LightmapEntry *src;

   if (lt->anim_light_bitmask) {
      compute_lightmap(lt);
      src = &temp_lightmap_bits[0];
   } else
      src = (lt->dynamic_light) ? lt->dynamic_light : lt->data;

   if (portal_lightmap_32bit) {
      if (lt->pixel_row * sizeof(LightmapEntry32) == row)
         memcpy(dst, src, lt->w * lt->h * sizeof(LightmapEntry32));
      else {
         int row_bytes = lt->w * sizeof(LightmapEntry32);
         for (y=0; y < lt->h; y++) {
            memcpy(dst, src, row_bytes);
            dst += row;
            src = (LightmapEntry *)((LightmapEntry32 *)src + lt->pixel_row);
         }
      }
   } else {
      for (y=0; y < lt->h; y++) {
         for (x=0; x < lt->w; ++x) {
            LightmapEntry color = portal_color_convert(src[x]);
            ((LightmapEntry *) dst)[x] = color;
         }
         src += lt->pixel_row;
         dst += row;
      }
   }
}

// get a cached surface.
grs_bitmap *get_cached_surface(PortalPolygonRenderInfo *render,
                               PortalLightMap *lt, grs_bitmap *texture,
                               int mip_level, int *new_mip_level)
{
   grs_bitmap *new_tex, *base_tex;
   int pixels_per_lm, tex_pixels_per_lm, tex_pixels_per_lm_v;
   int lm_w, lm_h, w, h, row, num_pixels;
   uchar lt_w, lt_h;
   int x, y, n;
   int tex_shift_u = 0, tex_shift_v = 0;
   uchar *bits, *data;
   uchar out_shift, lm_bpp;
   int lm_type;
   void (*surface_build_func)(int);
   uchar tile[16*16*4];

   *new_mip_level = mip_level;

   if (g_lm_res_scaled || (lt_w = lt->w) <= 1 || (lt_h = lt->h) <= 1)
      return NULL;

   pixels_per_lm = 64 >> (mip_level + 2);
   lm_w = lt_w - 1;
   lm_h = lt_h - 1;
   h = lm_h * pixels_per_lm;
   w = lm_w * pixels_per_lm;
   num_pixels = w * h;
   base_tex = texture - mip_level;
   tex_pixels_per_lm = pixels_per_lm;

     // too big to surface cache, so drop to a coarser mip level
   if (w > 256-16 || h > 256-16) {
      do {
         pixels_per_lm = 64 >> (++mip_level + 2);
         if (pixels_per_lm < 1 || mip_level + 2 > 6)
            return NULL;
         if (texture->mips) {
            ++texture;
            tex_pixels_per_lm = pixels_per_lm;
         }
         w = lm_w * pixels_per_lm;
         h = lm_h * pixels_per_lm;
      } while (w > 256-16 || h > 256-16);
      num_pixels = w * h;
      *new_mip_level = mip_level;
   }

   if (render->cached_surface) {

      n = render->cached_surface;

      if (!lt->dynamic_light && surf_cache[n].mip_level == pixels_per_lm) {

         stat_num_source_pixels += num_pixels;
         surf_cache[n].active = 1;

         return &surf_cache[n].bitmap;
      }

      if (cache_feedback)
         mprintf("cache_feedback: Throw out mip level %d for %d.\n",
                 surf_cache[n].mip_level, pixels_per_lm);
      free_surface_cache(n);
      render->cached_surface = 0;
   }

   if (pixels_per_lm < 1)
      return NULL;

   _portal_surface_texture_step = 1;
   tex_pixels_per_lm_v = tex_pixels_per_lm;

     // replacement textures can be larger than the original they replace
   if (base_tex->w != base_tex->w0 || base_tex->h != base_tex->h0) {
      fix scale_u = (base_tex->w << 16) / base_tex->w0;
      fix scale_v = (base_tex->h << 16) / base_tex->h0;
      int su, sv, need;

      if (scale_u < FIX_UNIT || scale_v < FIX_UNIT)
         return NULL;

      su = fix_int(scale_u);
      if (scale_u == scale_v) {
         while (texture->mips) {
            if (su <= 1)
               goto scaled;
            su >>= 1;
            ++texture;
         }
         if (su > 1) {
            need = 1 << (4 - mip_level);
            do {
               su >>= 1;
               ++tex_shift_u;
            } while (su > 1);
            tex_shift_v = tex_shift_u;
            if ((texture->w << tex_shift_u) >= need && (texture->h << tex_shift_u) >= need) {
               tex_pixels_per_lm <<= tex_shift_u;
               tex_pixels_per_lm_v = tex_pixels_per_lm;
               _portal_surface_texture_step = 1 << tex_shift_u;
            }
         }
      } else {
         need = 1 << (4 - mip_level);
         sv = fix_int(scale_v);
         while (texture->mips) {
            if (su <= 1)
               goto count_v;
            if (sv <= 1)
               break;
            su >>= 1;
            sv >>= 1;
            ++texture;
         }
         for (; su > 1; su >>= 1)
            ++tex_shift_u;
count_v:
         for (; sv > 1; sv >>= 1)
            ++tex_shift_v;
         if ((texture->w << tex_shift_u) >= need && (texture->h << tex_shift_v) >= need) {
            tex_pixels_per_lm_v = tex_pixels_per_lm << tex_shift_v;
            tex_pixels_per_lm <<= tex_shift_u;
            _portal_surface_texture_step = 1 << tex_shift_u;
         }
      }
   }
scaled:

#ifdef STATS_ON
   stat_num_source_pixels += num_pixels;
#endif

   if (!lt->dynamic_light &&
         (n = alloc_surface_cache(w, h, &render->cached_surface,
                                  render->texture_id)) != 0) {
      new_tex = &surf_cache[n].bitmap;
      surf_cache[n].mip_level = pixels_per_lm;
   } else {
      static grs_bitmap temp_tex;
      if (!temp_texture)
         temp_texture = (uchar *)Malloc(256*256*4);
      if (cache_feedback)
         mprintf("cache_feedback: failed to cache surface.\n");

      new_tex = &temp_tex;
      gr_init_bitmap(new_tex, temp_texture, BMT_FLAT16, BMF_RGB_565, 256, 256);
   }

   row = new_tex->row;
   bits = new_tex->bits;
   out_shift = new_tex->bpp >> 1;
   lm_bpp = (portal_lightmap_32bit != 0) + 1;
   lm_type = (lm_bpp == 2) ? portal_lightmap_shift + 1 : lm_bpp - 1;
   surface_build_func = surf_build_funcs[out_shift - 1][lm_type][texture->bpp >> 1];

   {  // surface cache for real!
      uchar *texture_pos = texture->bits;
      uchar *output_pos = bits + (new_tex->bpp + row) * 2;
      uchar *lightmap_pos =
              (uchar *)((lt->dynamic_light)? lt->dynamic_light : lt->data);
      int bytes_per_lm = (1 << out_shift) * pixels_per_lm;
      int lightmap_u_limit = lt->w - 1;
      int lightmap_v_limit = lt->h - 1;
      int lightmap_dy = lt->pixel_row;

      int output_dy = row * pixels_per_lm;

      int texture_x_step = texture->bpp * tex_pixels_per_lm;
      int texture_y_mask = (texture->h - 1) * texture->row;
      int texture_dy = texture->row * tex_pixels_per_lm_v;
      int texture_y_offset = (lt->base_v * texture_dy) & texture_y_mask;
      int texture_x_mask = texture->w * texture->bpp - 1;
      int texture_x_offset = (lt->base_u * texture_x_step) & texture_x_mask;
      int texture_x_offset_base;
      int lm_entry_size = LIGHTMAP_ENTRY_SIZE;
      int slog = 4 - mip_level;
      int size = 1 << slog;

      texture_x_offset_base = texture_x_offset;

      // add in any animated light
      if (lt->anim_light_bitmask) {
         compute_lightmap(lt);
         lightmap_pos = (uchar *)temp_lightmap_bits;
      }

      // The row sizes are constant over the surface.
      _portal_surface_texture_row = texture->row << tex_shift_v;
      _portal_surface_output_row = row;
      _portal_surface_lightmap_row = lt->pixel_row;

      grd_ltab816 = grd_ltab816_list[texture->align];
      _portal_surface_pal16 = grd_default_pal16_list[texture->align];

        // a texture smaller than a lightmap cell gets tiled
      if ((texture->w << tex_shift_u) < size || (texture->h << tex_shift_v) < size) {
         int tw = texture->w;
         int h_mask = texture->h - 1;
         int du = 1 << tex_shift_u;
         int dv = 1 << tex_shift_v;
         int u, v;

         _portal_surface_texture_row = texture->bpp * size;
         switch (texture->bpp) {
         case 1: {
            uchar *p = tile;
            for (v = 0; v < size; v += dv)
               for (u = 0; u < size; u += du)
                  *p++ = texture_pos[(u & (tw - 1)) + (v & h_mask) * tw];
            break;
         }
         case 2: {
            ushort *p = (ushort *)tile;
            for (v = 0; v < size; v += dv)
               for (u = 0; u < size; u += du)
                  *p++ = ((ushort *)texture_pos)[(u & (tw - 1)) + (v & h_mask) * tw];
            break;
         }
         case 4: {
            uint *p = (uint *)tile;
            for (v = 0; v < size; v += dv)
               for (u = 0; u < size; u += du)
                  *p++ = ((uint *)texture_pos)[(u & (tw - 1)) + (v & h_mask) * tw];
            break;
         }
         }
         texture_pos = tile;
         texture_dy = _portal_surface_texture_row * tex_pixels_per_lm_v;
         texture_y_mask = h_mask * _portal_surface_texture_row;
         texture_y_offset = (lt->base_v * _portal_surface_texture_row * tex_pixels_per_lm_v) & texture_y_mask;
      }

      for (y = 0; y < lightmap_v_limit; ++y) {
         _portal_surface_output = output_pos;
         _portal_surface_lightmap = lightmap_pos;

         for (x = 0; x < lightmap_u_limit; ++x) {
            _portal_surface_texture
               = texture_pos + texture_x_offset + texture_y_offset;

            // do the work
            surface_build_func(slog);

            // advance our inner-loop pointers
            _portal_surface_output += bytes_per_lm;
            _portal_surface_lightmap += lm_entry_size;
            texture_x_offset
               = (texture_x_offset + texture_x_step) & texture_x_mask;
         }

         output_pos += output_dy;
         lightmap_pos += lm_entry_size * lightmap_dy;
         texture_y_offset
            = (texture_y_offset + texture_dy) & texture_y_mask;
         texture_x_offset = texture_x_offset_base;
      }
   }
#ifdef STATS_ON
   stat_num_lit_pixels += num_pixels;
#endif

   // duplicate the data at the edges
   memset(bits, BORDER_COLOR, (w+4)<<out_shift);
   memcpy(bits + row, bits + row*2, w<<out_shift);
   memcpy(bits + row * (h+2), bits + row * (h+1), w<<out_shift);
   memset(bits + row*(h+3), BORDER_COLOR, (w+4)<<out_shift);

   if (out_shift == 0) {
      for (y=0; y <= h+3; ++y) {
         bits[y*row+1] = bits[y*row+2];
         bits[y*row+w+2] = bits[y*row+w+1];
         bits[y*row] = bits[y*row+w+3] = BORDER_COLOR;
      }
   } else if (out_shift == 2) {
      uint *b = (uint *)bits;
      int r = row>>2;
      for (y=0; y <= h+3; ++y) {
         b[y*r+1]    = b[y*r+2];
         b[y*r+w+2]  = b[y*r+w+1];
         b[y*r] = b[y*r+w+3] = BORDER_COLOR;
      }
   } else {
      ushort *b = (ushort *)bits;
      int r = row>>1;
      for (y=0; y <= h+3; ++y) {
         b[y*r+1]    = b[y*r+2];
         b[y*r+w+2]  = b[y*r+w+1];
         b[y*r] = b[y*r+w+3] = BORDER_COLOR;
      }
   }

   return new_tex;
}

#define PT_LM16_TO_565(l) ((ushort)pl_blue_convert[((l) >> 10) & 0x1f] \
                          | (ushort)pl_green_convert[((l) >> 5) & 0x1f] \
                          | (ushort)pl_red_convert[(l) & 0x1f])
#define PT_LM16_TO_8888(c) (0xff000000 | (((c) & 0x1f) << 19) | (((c) & 0x1c) << 14) | (((c) & 0x3e0) << 6) \
                            | (((c) & 0x380) << 1) | (((c) & 0x7c00) >> 7) | (((c) & 0x7000) >> 12))
#define PT_565_TO_8888(c) (0xff000000 | (((c) & 0xf800) << 8) | (((c) & 0xe000) << 3) | (((c) & 0x7e0) << 5) \
                           | (((c) & 0x600) >> 1) | (((c) & 0x1f) << 3) | (((c) & 0x1c) >> 2))

static __declspec(noinline) ushort pt16_light_pixel(ushort c, ushort l)
{
   uint g = ((uint)(c & 0x7e0) * (l & 0x7e0)) / 0x7e0;
   uint r = ((uint)(c & 0xf800) * (l & 0xf800)) / 0xf800;
   uint b = ((uint)(c & 0x1f) * (l & 0x1f)) / 0x1f;
   return (ushort)((g & 0x7e0) | (r & 0xf800) | b);
}

static __declspec(noinline) ushort pt16_light_pixel_2x(ushort c, ushort l)
{
   uint b = ((uint)(c & 0x1f) * (l & 0x1f) * 2) / 0x1f;
   uint g = ((uint)(c & 0x7e0) * (l & 0x7e0) * 2) / 0x7e0;
   uint r = ((uint)(c & 0xf800) * (l & 0xf800) * 2) / 0xf800;
   if (b > 0x1f)
      b = 0x1f;
   if (g > 0x7e0)
      g = 0x7e0;
   if (r > 0xf800)
      r = 0xf800;
   return (ushort)((r & 0xf800) | (g & 0x7e0) | b);
}

static __inline ushort pt_rgb_to_565(uint r, uint g, uint b)
{
   return (ushort)(((r & 0xf8) << 8) | ((g & 0xfc) << 3) | ((b >> 3) & 0x1f));
}

static __inline ushort pt_rgb32_to_565(ushort c)
{
   return (ushort)(((c >> 8) & 0xf800) | ((c >> 5) & 0x7e0) | ((c >> 3) & 0x1f));
}

void pt16_surfbuild(int slog)
{
   uchar *src = _portal_surface_texture;
   int drow = _portal_surface_output_row >> 1;
   ushort *dest = (ushort *)_portal_surface_output;
   int size = 1 << slog;
   ushort light = PT_LM16_TO_565(*(LightmapEntry *)_portal_surface_lightmap);
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *s = src;
      for (i = 0; i < size; ++i) {
         dest[i] = pt16_light_pixel(_portal_surface_pal16[*s], light);
         s += _portal_surface_texture_step;
      }
      dest += drow;
      src += _portal_surface_texture_row;
   }
}

void pt16_surfbuild_setup(void) {}

void pt16_surfbuild_1(void)
{
   pt16_surfbuild(0);
}

void pt16_surfbuild_2(void)
{
   pt16_surfbuild(1);
}

void pt16_surfbuild_4(void)
{
   pt16_surfbuild(2);
}

void pt16_surfbuild_8(void)
{
   pt16_surfbuild(3);
}

void pt16_surfbuild_16(void)
{
   pt16_surfbuild(4);
}

void pt16_surfbuild_lm32(int slog)
{
   int size = 1 << slog;
   uchar *src = _portal_surface_texture;
   int drow = _portal_surface_output_row >> 1;
   ushort *dest = (ushort *)_portal_surface_output;
   uchar *lm = _portal_surface_lightmap;
   ushort light = pt_rgb_to_565(lm[2], lm[1], lm[0]);
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *s = src;
      for (i = 0; i < size; ++i) {
         dest[i] = pt16_light_pixel(_portal_surface_pal16[*s], light);
         s += _portal_surface_texture_step;
      }
      dest += drow;
      src += _portal_surface_texture_row;
   }
}

void pt16_surfbuild_lm32_tex16(int slog)
{
   int size = 1 << slog;
   uchar *src = _portal_surface_texture;
   int drow = _portal_surface_output_row >> 1;
   ushort *dest = (ushort *)_portal_surface_output;
   uchar *lm = _portal_surface_lightmap;
   ushort light = pt_rgb_to_565(lm[2], lm[1], lm[0]);
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *s = src;
      for (i = 0; i < size; ++i) {
         dest[i] = pt16_light_pixel(*(ushort *)s, light);
         s += _portal_surface_texture_step * 2;
      }
      dest += drow;
      src += _portal_surface_texture_row;
   }
}

void pt16_surfbuild_lm32_tex32(int slog)
{
   int size = 1 << slog;
   ushort *dest = (ushort *)_portal_surface_output;
   uchar *src = _portal_surface_texture;
   int drow = _portal_surface_output_row >> 1;
   uchar *lm = _portal_surface_lightmap;
   uint lb = lm[0], lg = lm[1], lr = lm[2];
   int step = _portal_surface_texture_step * 4;
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *s = src;
      for (i = 0; i < size; ++i) {
         uint r = (s[2] * lr) / 255;
         uint g = (s[1] * lg) / 255;
         uint b = (s[0] * lb) / 255;
         s += step;
         dest[i] = pt_rgb_to_565(r, g, b);
      }
      dest += drow;
      src += _portal_surface_texture_row;
   }
}

void pt32_surfbuild_lm32(int slog)
{
   int size = 1 << slog;
   uchar *dest = _portal_surface_output;
   uchar *src = _portal_surface_texture;
   uchar *lm = _portal_surface_lightmap;
   uint lb = lm[0], lg = lm[1], lr = lm[2];
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *d = dest;
      int x = 0;
      for (i = 0; i < size; ++i) {
         uint c = PT_565_TO_8888(_portal_surface_pal16[src[x]]);
         *d++ = (uchar)(((uchar)c * lb) / 255);
         *d++ = (uchar)(((uchar)(c >> 8) * lg) / 255);
         *d++ = (uchar)(((uchar)(c >> 16) * lr) / 255);
         *d++ = 255;
         x += _portal_surface_texture_step;
      }
      dest += _portal_surface_output_row;
      src += _portal_surface_texture_row;
   }
}

void pt32_surfbuild_lm32_tex16(int slog)
{
   int size = 1 << slog;
   uchar *dest = _portal_surface_output;
   uchar *src = _portal_surface_texture;
   uchar *lm = _portal_surface_lightmap;
   uint lb = lm[0], lg = lm[1], lr = lm[2];
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *d = dest;
      int x = 0;
      for (i = 0; i < size; ++i) {
         uint c = PT_565_TO_8888(((ushort *)src)[x]);
         *d++ = (uchar)(((uchar)c * lb) / 255);
         *d++ = (uchar)(((uchar)(c >> 8) * lg) / 255);
         *d++ = (uchar)(((uchar)(c >> 16) * lr) / 255);
         *d++ = 255;
         x += _portal_surface_texture_step;
      }
      dest += _portal_surface_output_row;
      src += _portal_surface_texture_row;
   }
}

void pt32_surfbuild_lm32_tex32(int slog)
{
   int size = 1 << slog;
   uchar *dest = _portal_surface_output;
   uchar *src = _portal_surface_texture;
   uchar *lm = _portal_surface_lightmap;
   uint lb = lm[0], lg = lm[1], lr = lm[2];
   int step = _portal_surface_texture_step * 4;
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *d = dest;
      uchar *s = src;
      for (i = 0; i < size; ++i) {
         *d++ = (uchar)((s[0] * lb) / 255);
         *d++ = (uchar)((s[1] * lg) / 255);
         *d++ = (uchar)((s[2] * lr) / 255);
         *d++ = 255;
         s += step;
      }
      dest += _portal_surface_output_row;
      src += _portal_surface_texture_row;
   }
}

void pt16_surfbuild_lm32x2(int slog)
{
   uchar *src = _portal_surface_texture;
   int drow = _portal_surface_output_row >> 1;
   ushort *dest = (ushort *)_portal_surface_output;
   int size = 1 << slog;
   uchar *lm = _portal_surface_lightmap;
   ushort light = pt_rgb_to_565(lm[2], lm[1], lm[0]);
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *s = src;
      for (i = 0; i < size; ++i) {
         dest[i] = pt16_light_pixel_2x(_portal_surface_pal16[*s], light);
         s += _portal_surface_texture_step;
      }
      dest += drow;
      src += _portal_surface_texture_row;
   }
}

void pt16_surfbuild_lm32x2_tex16(int slog)
{
   int size = 1 << slog;
   uchar *src = _portal_surface_texture;
   int drow = _portal_surface_output_row >> 1;
   ushort *dest = (ushort *)_portal_surface_output;
   uchar *lm = _portal_surface_lightmap;
   ushort light = pt_rgb_to_565(lm[2], lm[1], lm[0]);
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *s = src;
      for (i = 0; i < size; ++i) {
         dest[i] = pt16_light_pixel_2x(*(ushort *)s, light);
         s += _portal_surface_texture_step * 2;
      }
      dest += drow;
      src += _portal_surface_texture_row;
   }
}

void pt16_surfbuild_lm32x2_tex32(int slog)
{
   int size = 1 << slog;
   ushort *dest = (ushort *)_portal_surface_output;
   uchar *src = _portal_surface_texture;
   int drow = _portal_surface_output_row >> 1;
   uchar *lm = _portal_surface_lightmap;
   uint lb = lm[0], lg = lm[1], lr = lm[2];
   int step = _portal_surface_texture_step * 4;
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *s = src;
      for (i = 0; i < size; ++i) {
         uint r = (s[2] * lr * 2) / 255;
         uint g = (s[1] * lg * 2) / 255;
         uint b = (s[0] * lb * 2) / 255;
         if (r > 255)
            r = 255;
         if (g > 255)
            g = 255;
         if (b > 255)
            b = 255;
         s += step;
         dest[i] = pt_rgb_to_565(r, g, b);
      }
      dest += drow;
      src += _portal_surface_texture_row;
   }
}

void pt32_surfbuild_lm32x2(int slog)
{
   int size = 1 << slog;
   uchar *dest = _portal_surface_output;
   uchar *src = _portal_surface_texture;
   uchar *lm = _portal_surface_lightmap;
   uint lb = lm[0], lg = lm[1], lr = lm[2];
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *d = dest;
      int x = 0;
      for (i = 0; i < size; ++i) {
         uint c = PT_565_TO_8888(_portal_surface_pal16[src[x]]);
         {
            uint v = ((uchar)c * lb * 2) / 255;
            *d++ = (uchar)(v > 255 ? 255 : v);
         }
         {
            uint v = ((uchar)(c >> 8) * lg * 2) / 255;
            *d++ = (uchar)(v > 255 ? 255 : v);
         }
         {
            uint v = ((uchar)(c >> 16) * lr * 2) / 255;
            *d++ = (uchar)(v > 255 ? 255 : v);
         }
         *d++ = 255;
         x += _portal_surface_texture_step;
      }
      dest += _portal_surface_output_row;
      src += _portal_surface_texture_row;
   }
}

void pt32_surfbuild_lm32x2_tex16(int slog)
{
   int size = 1 << slog;
   uchar *dest = _portal_surface_output;
   uchar *src = _portal_surface_texture;
   uchar *lm = _portal_surface_lightmap;
   uint lb = lm[0], lg = lm[1], lr = lm[2];
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *d = dest;
      int x = 0;
      for (i = 0; i < size; ++i) {
         uint c = PT_565_TO_8888(((ushort *)src)[x]);
         {
            uint v = ((uchar)c * lb * 2) / 255;
            *d++ = (uchar)(v > 255 ? 255 : v);
         }
         {
            uint v = ((uchar)(c >> 8) * lg * 2) / 255;
            *d++ = (uchar)(v > 255 ? 255 : v);
         }
         {
            uint v = ((uchar)(c >> 16) * lr * 2) / 255;
            *d++ = (uchar)(v > 255 ? 255 : v);
         }
         *d++ = 255;
         x += _portal_surface_texture_step;
      }
      dest += _portal_surface_output_row;
      src += _portal_surface_texture_row;
   }
}

void pt32_surfbuild_lm32x2_tex32(int slog)
{
   int size = 1 << slog;
   uchar *dest = _portal_surface_output;
   uchar *src = _portal_surface_texture;
   uchar *lm = _portal_surface_lightmap;
   uint lb = lm[0], lg = lm[1], lr = lm[2];
   int step = _portal_surface_texture_step * 4;
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *d = dest;
      uchar *s = src;
      for (i = 0; i < size; ++i) {
         {
            uint v = (s[0] * lb * 2) / 255;
            *d++ = (uchar)(v > 255 ? 255 : v);
         }
         {
            uint v = (s[1] * lg * 2) / 255;
            *d++ = (uchar)(v > 255 ? 255 : v);
         }
         {
            uint v = (s[2] * lr * 2) / 255;
            *d++ = (uchar)(v > 255 ? 255 : v);
         }
         *d++ = 255;
         s += step;
      }
      dest += _portal_surface_output_row;
      src += _portal_surface_texture_row;
   }
}

void pt16_surfbuild_tex16(int slog)
{
   uchar *src = _portal_surface_texture;
   ushort *dest = (ushort *)_portal_surface_output;
   int size = 1 << slog;
   int drow = _portal_surface_output_row >> 1;
   ushort light = PT_LM16_TO_565(*(LightmapEntry *)_portal_surface_lightmap);
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *s = src;
      for (i = 0; i < size; ++i) {
         dest[i] = pt16_light_pixel(*(ushort *)s, light);
         s += _portal_surface_texture_step * 2;
      }
      dest += drow;
      src += _portal_surface_texture_row;
   }
}

void pt16_surfbuild_tex32(int slog)
{
   int size = 1 << slog;
   ushort *dest = (ushort *)_portal_surface_output;
   uchar *src = _portal_surface_texture;
   int drow = _portal_surface_output_row >> 1;
   uint l = PT_LM16_TO_8888(*(LightmapEntry *)_portal_surface_lightmap);
   uchar *lm = (uchar *)&l;
   int step = _portal_surface_texture_step * 4;
   int i, j;

   for (j = 0; j < size; ++j) {
      uchar *s = src;
      for (i = 0; i < size; ++i) {
         uint r = (s[2] * (uint)lm[2]) / 255;
         uint g = (s[1] * (uint)lm[1]) / 255;
         uint b = (s[0] * (uint)lm[0]) / 255;
         s += step;
         dest[i] = pt_rgb_to_565(r, g, b);
      }
      dest += drow;
      src += _portal_surface_texture_row;
   }
}

void pt32_surfbuild(int slog)
{
   uchar *src = _portal_surface_texture;
   uchar *dest = _portal_surface_output;
   int size = 1 << slog;
   ushort light = PT_LM16_TO_565(*(LightmapEntry *)_portal_surface_lightmap);
   int i, j;

   for (j = 0; j < size; ++j) {
      uint *d = (uint *)dest;
      int x = 0;
      for (i = 0; i < size; ++i) {
         ushort c = pt16_light_pixel(_portal_surface_pal16[src[x]], light);
         *d++ = PT_565_TO_8888(c);
         x += _portal_surface_texture_step;
      }
      dest += _portal_surface_output_row;
      src += _portal_surface_texture_row;
   }
}

void pt32_surfbuild_tex16(int slog)
{
   uchar *src = _portal_surface_texture;
   uchar *dest = _portal_surface_output;
   int size = 1 << slog;
   ushort light = PT_LM16_TO_565(*(LightmapEntry *)_portal_surface_lightmap);
   int i, j;

   for (j = 0; j < size; ++j) {
      uint *d = (uint *)dest;
      int x = 0;
      for (i = 0; i < size; ++i) {
         ushort c = pt16_light_pixel(((ushort *)src)[x], light);
         *d++ = PT_565_TO_8888(c);
         x += _portal_surface_texture_step;
      }
      dest += _portal_surface_output_row;
      src += _portal_surface_texture_row;
   }
}

void pt32_surfbuild_tex32(int slog)
{
   int size = 1 << slog;
   uchar *dest = _portal_surface_output;
   uchar *src = _portal_surface_texture;
   ushort light = PT_LM16_TO_565(*(LightmapEntry *)_portal_surface_lightmap);
   int i, j;

   for (j = 0; j < size; ++j) {
      uint *d = (uint *)dest;
      uchar *s = src;
      for (i = 0; i < size; ++i) {
         ushort c = pt16_light_pixel(pt_rgb32_to_565(*(uint *)s), light);
         *d++ = PT_565_TO_8888(c);
         s += _portal_surface_texture_step * 4;
      }
      dest += _portal_surface_output_row;
      src += _portal_surface_texture_row;
   }
}
