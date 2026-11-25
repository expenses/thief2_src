/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

// $Header: r:/t2repos/thief2/src/portal/wrdbrend.h,v 1.5 2000/01/29 13:37:42 adurant Exp $
#pragma once

#ifndef __WRDBREND_H
#define __WRDBREND_H

#ifdef RGB_LIGHTING

#ifdef RGB_888
typedef struct LightmapEntry {
   union {
      uint I;
      uchar A[4];
   };
} LightmapEntry;
#else
typedef ushort LightmapEntry;
#endif

#else
typedef uchar LightmapEntry;
#endif

typedef union LightmapEntry32 {
   uint I;
   uchar A[4];
} LightmapEntry32;

EXTERN int portal_lightmap_32bit;
EXTERN int g_lm_res_scaled;
EXTERN float g_lm_scale;
EXTERN int portal_lightmap_shift;
EXTERN int portal_lm_flags;

#define DEFAULT_LM_FLAGS 0xf
#define DEFAULT_LM_ATTEN 1.07f
#define DEFAULT_LM_SAT   1.4f
#define DEFAULT_WR_SIZE  1000.0

EXTERN double g_WrSize;

#define LIGHTMAP_ENTRY_SIZE (portal_lightmap_32bit ? sizeof(LightmapEntry32) : sizeof(LightmapEntry))

struct st_PortalPolygonRenderInfo
{
   mxs_vector tex_u, tex_v;
   float u_base,v_base;
   ushort texture_id;
   ushort cached_surface;

   mxs_real texture_mag;
   mxs_vector center;
};

struct st_PortalLightMap {
   short base_u, base_v; // these can be negative, they indicate top
                         // left of rectangle
   short pixel_row;      // bitmapesque data, hey, this is in pixels not bytes!
   uchar h, w;

// i changed these names to make sure I found all places that referenced
// them when doing RGB support
   LightmapEntry *data;  // the actual data--the static lightmap comes first,
                         // and then the bits for all the animated lightmaps,
                         // in the order in which they appear in the cell's
                         // palette
   LightmapEntry *dynamic_light;
                         // if it's dynamically lit, this has the new data

   uint anim_light_bitmask; // Which animated lights reaching this cell
                         // affect this polygon?  The bits match the
                         // anim light palette of the cell.
}; // 20 bytes

typedef struct sWrExtHeader
{
   int size;
   uint version;
   uint flags;
   int lightmap_format;
   int lightmap_scale;
} sWrExtHeader;

#define kWrExtNoSunSlot 0x1
#define kWrExtLmWater   0x2
#define kWrExtEnvZones  0x4

#define kWrExtMaxVersion 5

#ifdef __cplusplus
extern sWrExtHeader g_WrExt;
#endif

#endif
