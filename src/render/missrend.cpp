/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

// $Header: r:/t2repos/thief2/src/render/missrend.cpp,v 1.13 2000/02/13 20:21:04 adurant Exp $
#include <missrend.h>
#include <appagg.h>
#include <filevar.h>
#include <palmgr.h>
#include <resapi.h>
#include <palrstyp.h>
#include <respaths.h>
#include <palette.h>
#include <matrix.h>

#include <sdestool.h>
#include <sdesbase.h>
#include <port.h>

#include <config.h>
#include <imgrstyp.h>
#include <stdio.h>
#include <csg.h>

// must be last header
#include <dbmem.h>

////////////////////////////////////////////////////////////
// Misc Rendering Params
//


// Here's my descriptor, which identifies my stuff to the tag file & editor
sFileVarDesc gRenderParamsDesc = 
{
   kMissionVar,         // Where do I get saved?
   "RENDPARAMS",          // Tag file tag
   "Rendering Parameters",// friendly name
   FILEVAR_TYPE(sMissionRenderParams),  // Type (for editing)
   { 1, 0},             // version
   { 1, 0},             // last valid version 
}; 

void pal_set(void); 

EXTERN BOOL g_bDark1;
EXTERN int g_bForce32BitTextures;
EXTERN BOOL g_bLegacy32BitTxtPal;
EXTERN BOOL g_bFamPal32Bit;

struct sDark1RenderParams
{
   char pal_res[16];
   float ambient_light;
};

// The actual global variable
class cRenderParams : public cFileVar<sMissionRenderParams,&gRenderParamsDesc> 
{
public: 

   // Silly assignment operator 
   cRenderParams& operator =(const sMissionRenderParams& v) { *(sMissionRenderParams*)this = v; return *this; }; 


   void Update()
   {
      //So the palette gets set when we go into game mode anyway.
      //now, it's possible this will cause problems viewing things in 
      //and editor window.  In which case, I'll ifdef the editor bit, I guess.
      //Let's just see if it works.  AMSD

#ifdef EDITOR
        pal_set();
#endif

#ifdef DBG_ON
#ifndef EDITOR  
        //check for those things in txt16 that maybe shouldn't be...
        if (config_is_defined("wastedpalettes"))
          pal_set();
#endif 
#endif
      int r, g, b;
      portal_convert_hsb_to_rgb(&r, &g, &b, sun_h, sun_s);
      sun_rgb.x = r / 255.0;
      sun_rgb.y = g / 255.0;
      sun_rgb.z = b / 255.0;
      mx_scale_vec(&sun_scaled_rgb, &sun_rgb, sun_b);

      mx_norm_vec_safe(&portal_sunlight_norm, &sunlight_vector);
      mx_scale_vec(&portal_sunlight, &portal_sunlight_norm,
                   kPortalSunlightCastLength);
      mx_scaleeq_vec(&portal_sunlight_norm, -1);
      ambient_zone[0] = ambient_light;
   }

   void Read(ITagFile* file, char* block, int size, const TagVersion* ver)
   {
      if (ver->major < 2 && g_bDark1)
      {
         sDark1RenderParams old;
         file->Read((char *)&old, sizeof(old));
         sMissionRenderParams *pParams = (sMissionRenderParams *)block;
         memcpy(pParams->pal_res, old.pal_res, sizeof(pParams->pal_res));
         pParams->ambient_light.x = pParams->ambient_light.y = pParams->ambient_light.z = old.ambient_light;
         pParams->use_sun = FALSE;
         pParams->sun_h = 0;
         pParams->sun_s = 0;
         pParams->sun_b = 0;
         pParams->sun_scaled_rgb.x = pParams->sun_scaled_rgb.y = pParams->sun_scaled_rgb.z = 0;
         pParams->sun_rgb.x = pParams->sun_rgb.y = pParams->sun_rgb.z = 0;
      }
      else
         file->Read(block, size);
      if (g_bForce32BitTextures && (g_bFamPal32Bit || g_bLegacy32BitTxtPal))
         pal_set();
   }

   void Reset()
   {
      pal_res[0] = '\0';
      mx_mk_vec(&ambient_light, .25, .25, .25);
      use_sun = FALSE;
      sunlight_quad = FALSE;
      mx_mk_vec(&sunlight_vector, .25, .1, -1);
      sun_h = 0;
      sun_s = 1;
      sun_b = 100;
      view_dist = 0;
      ambient_zone[0] = ambient_light;
      memset(&ambient_zone[1], 0, sizeof(ambient_zone[1]) * MISSION_AMBIENT_ZONES);
      memset(ai_vis_bias, 0, sizeof(ai_vis_bias));
   }
};

static cRenderParams gRenderParams; 

//------------------------------------------------------------
// SDESC 
//

static char *sunlight_mode_names[] =
{
   "Single Unshadowed",
   "Quad + Objcast Shadows",
   "Quad Unshadowed",
   "Single + Objcast Shadows",
};

static sFieldDesc param_field[] = 
{
   { "Palette Res", kFieldTypeString, FieldLocation(sMissionRenderParams,pal_res), },
   { "Ambient Light", kFieldTypeVector, FieldLocation(sMissionRenderParams,ambient_light), },
   { "Use Sunlight", kFieldTypeBool, FieldLocation(sMissionRenderParams,use_sun), },
   { "Sunlight Mode", kFieldTypeEnum, FieldLocation(sMissionRenderParams,sunlight_quad), kFieldFlagNone, 0, 4, 4, sunlight_mode_names },
   { "Sunlight Direction", kFieldTypeVector, FieldLocation(sMissionRenderParams,sunlight_vector), },
   { "Sunlight Hue (0-1)", kFieldTypeFloat, FieldLocation(sMissionRenderParams,sun_h), },
   { "Sunlight Saturation (0-1)", kFieldTypeFloat, FieldLocation(sMissionRenderParams,sun_s), },
   { "Sunlight Brightness (0-1023)", kFieldTypeFloat, FieldLocation(sMissionRenderParams,sun_b), },
   { "Required View Dist", kFieldTypeFloat, FieldLocation(sMissionRenderParams,view_dist), },
   { "Global AI Vis Bias", kFieldTypeFloat, FieldLocation(sMissionRenderParams,ai_vis_bias[0]), },
   { "Ambient Light Zone 1", kFieldTypeVector, FieldLocation(sMissionRenderParams,ambient_zone[1]), },
   { "Amb Zone AI Vis Bias 1", kFieldTypeFloat, FieldLocation(sMissionRenderParams,ai_vis_bias[1]), },
   { "Ambient Light Zone 2", kFieldTypeVector, FieldLocation(sMissionRenderParams,ambient_zone[2]), },
   { "Amb Zone AI Vis Bias 2", kFieldTypeFloat, FieldLocation(sMissionRenderParams,ai_vis_bias[2]), },
   { "Ambient Light Zone 3", kFieldTypeVector, FieldLocation(sMissionRenderParams,ambient_zone[3]), },
   { "Amb Zone AI Vis Bias 3", kFieldTypeFloat, FieldLocation(sMissionRenderParams,ai_vis_bias[3]), },
   { "Ambient Light Zone 4", kFieldTypeVector, FieldLocation(sMissionRenderParams,ambient_zone[4]), },
   { "Amb Zone AI Vis Bias 4", kFieldTypeFloat, FieldLocation(sMissionRenderParams,ai_vis_bias[4]), },
   { "Ambient Light Zone 5", kFieldTypeVector, FieldLocation(sMissionRenderParams,ambient_zone[5]), },
   { "Amb Zone AI Vis Bias 5", kFieldTypeFloat, FieldLocation(sMissionRenderParams,ai_vis_bias[5]), },
   { "Ambient Light Zone 6", kFieldTypeVector, FieldLocation(sMissionRenderParams,ambient_zone[6]), },
   { "Amb Zone AI Vis Bias 6", kFieldTypeFloat, FieldLocation(sMissionRenderParams,ai_vis_bias[6]), },
   { "Ambient Light Zone 7", kFieldTypeVector, FieldLocation(sMissionRenderParams,ambient_zone[7]), },
   { "Amb Zone AI Vis Bias 7", kFieldTypeFloat, FieldLocation(sMissionRenderParams,ai_vis_bias[7]), },
   { "Ambient Light Zone 8", kFieldTypeVector, FieldLocation(sMissionRenderParams,ambient_zone[8]), },
   { "Amb Zone AI Vis Bias 8", kFieldTypeFloat, FieldLocation(sMissionRenderParams,ai_vis_bias[8]), },
};


static sStructDesc param_sdesc = StructDescBuild(sMissionRenderParams,kStructFlagNone,param_field); 

//------------------------------------------------------------
// Environment map zones
//

EXTERN BOOL UseD3DDisplay(void);

#define kNumEnvMapZones   64
#define kEnvMapNameLen    64

struct sEnvMapTable
{
   int unknown0;
   char zones[kNumEnvMapZones][kEnvMapNameLen];
};

sFileVarDesc gEnvMapFileVarDesc =
{
   kMissionVar,
   "ENVMAPVAR",
   "Environment Maps",
   FILEVAR_TYPE(sEnvMapTable),
   { 1, 0},
   { 0, 0},
};

class cEnvMapTable : public cFileVar<sEnvMapTable,&gEnvMapFileVarDesc>
{
public:
   cEnvMapTable()
   {
      memset(m_pRes, 0, sizeof(m_pRes));
      memset(m_pBits, 0, sizeof(m_pBits));
   }

   void SetZone(int iZone, const char *pszName);

   void Update()
   {
      for (int i = 0; i < kNumEnvMapZones; i++)
         SetZone(i, zones[i]);
   }

   void Reset()
   {
      for (int i = 0; i < kNumEnvMapZones; i++)
      {
         if (m_pRes[i])
         {
            m_pBits[i] = NULL;
            m_pRes[i]->Unlock();
            m_pRes[i] = NULL;
         }
         memset(zones[i], 0, sizeof(zones[i]));
      }
   }

   IRes *m_pRes[kNumEnvMapZones];
   void *m_pBits[kNumEnvMapZones];
};

void cEnvMapTable::SetZone(int iZone, const char *pszName)
{
   if ((uint)iZone >= kNumEnvMapZones)
      return;
   if (m_pRes[iZone])
   {
      m_pBits[iZone] = NULL;
      m_pRes[iZone]->Unlock();
      m_pRes[iZone] = NULL;
   }
   if (!pszName || !*pszName)
   {
      zones[iZone][0] = '\0';
      return;
   }
   strncpy_s(zones[iZone], sizeof(zones[iZone]), pszName, _TRUNCATE);
   AutoAppIPtr(ResMan);
   if (!UseD3DDisplay())
   {
      char path[72];
      const char *pSlash = strrchr(pszName, '\\');
      const char *pFwd = strrchr(pszName, '/');
      if (pFwd > pSlash)
         pSlash = pFwd;
      if (!pSlash)
         sprintf(path, "2d\\%s", pszName);
      else
      {
         int nDir = pSlash + 1 - pszName;
         strncpy(path, pszName, nDir);
         sprintf(path + nDir, "2d\\%s", pSlash + 1);
      }
      m_pRes[iZone] = pResMan->Bind(path, RESTYPE_IMAGE, NULL, NULL, 0);
   }
   if (!m_pRes[iZone])
   {
      m_pRes[iZone] = pResMan->Bind(pszName, RESTYPE_IMAGE, NULL, NULL, 0);
      if (!m_pRes[iZone])
         return;
   }
   m_pBits[iZone] = m_pRes[iZone]->Lock();
}

static cEnvMapTable g_EnvMapTable;

static sFieldDesc envmap_field[] =
{
   { "Global", kFieldTypeString, FieldLocation(sEnvMapTable,zones[0]), },
#define ENVMAP_ZONE_FIELD(n) { "Env Zone " #n, kFieldTypeString, FieldLocation(sEnvMapTable,zones[n]), }
   ENVMAP_ZONE_FIELD(1), ENVMAP_ZONE_FIELD(2), ENVMAP_ZONE_FIELD(3), ENVMAP_ZONE_FIELD(4),
   ENVMAP_ZONE_FIELD(5), ENVMAP_ZONE_FIELD(6), ENVMAP_ZONE_FIELD(7), ENVMAP_ZONE_FIELD(8),
   ENVMAP_ZONE_FIELD(9), ENVMAP_ZONE_FIELD(10), ENVMAP_ZONE_FIELD(11), ENVMAP_ZONE_FIELD(12),
   ENVMAP_ZONE_FIELD(13), ENVMAP_ZONE_FIELD(14), ENVMAP_ZONE_FIELD(15), ENVMAP_ZONE_FIELD(16),
   ENVMAP_ZONE_FIELD(17), ENVMAP_ZONE_FIELD(18), ENVMAP_ZONE_FIELD(19), ENVMAP_ZONE_FIELD(20),
   ENVMAP_ZONE_FIELD(21), ENVMAP_ZONE_FIELD(22), ENVMAP_ZONE_FIELD(23), ENVMAP_ZONE_FIELD(24),
   ENVMAP_ZONE_FIELD(25), ENVMAP_ZONE_FIELD(26), ENVMAP_ZONE_FIELD(27), ENVMAP_ZONE_FIELD(28),
   ENVMAP_ZONE_FIELD(29), ENVMAP_ZONE_FIELD(30), ENVMAP_ZONE_FIELD(31), ENVMAP_ZONE_FIELD(32),
   ENVMAP_ZONE_FIELD(33), ENVMAP_ZONE_FIELD(34), ENVMAP_ZONE_FIELD(35), ENVMAP_ZONE_FIELD(36),
   ENVMAP_ZONE_FIELD(37), ENVMAP_ZONE_FIELD(38), ENVMAP_ZONE_FIELD(39), ENVMAP_ZONE_FIELD(40),
   ENVMAP_ZONE_FIELD(41), ENVMAP_ZONE_FIELD(42), ENVMAP_ZONE_FIELD(43), ENVMAP_ZONE_FIELD(44),
   ENVMAP_ZONE_FIELD(45), ENVMAP_ZONE_FIELD(46), ENVMAP_ZONE_FIELD(47), ENVMAP_ZONE_FIELD(48),
   ENVMAP_ZONE_FIELD(49), ENVMAP_ZONE_FIELD(50), ENVMAP_ZONE_FIELD(51), ENVMAP_ZONE_FIELD(52),
   ENVMAP_ZONE_FIELD(53), ENVMAP_ZONE_FIELD(54), ENVMAP_ZONE_FIELD(55), ENVMAP_ZONE_FIELD(56),
   ENVMAP_ZONE_FIELD(57), ENVMAP_ZONE_FIELD(58), ENVMAP_ZONE_FIELD(59), ENVMAP_ZONE_FIELD(60),
   ENVMAP_ZONE_FIELD(61), ENVMAP_ZONE_FIELD(62), ENVMAP_ZONE_FIELD(63),
#undef ENVMAP_ZONE_FIELD
};

static sStructDesc envmap_sdesc = StructDescBuild(sEnvMapTable,kStructFlagNone,envmap_field);

static void EnvMapInit(void)
{
   AutoAppIPtr_(StructDescTools,pTools);
   pTools->Register(&envmap_sdesc);
}

void EnvMapSetZone(int iZone, const char *pszName)
{
   g_EnvMapTable.SetZone(iZone, pszName);
}

void *EnvMapGetZoneBits(int iZone)
{
   return g_EnvMapTable.m_pBits[iZone];
}


//------------------------------------------------------------
// API
// 

static TagVersion g_Dark1RenderParamsVersion = { 2, 0 };

__declspec(noinline) void MissionRenderInit(void)
{
   if (g_bDark1)
      gRenderParamsDesc.version = g_Dark1RenderParamsVersion;
   AutoAppIPtr_(StructDescTools,pTools); 
   pTools->Register(&param_sdesc); 
   EnvMapInit();
}

void MissionRenderTerm(void)
{
   for (int i = 0; i < kNumEnvMapZones; i++)
      g_EnvMapTable.SetZone(i, NULL);
}


//----------------------------------------

#define PRIMARY_PAL 0

static void pal_set(void)
{
   const char* pal_res = gRenderParams.pal_res; 

   char buf[32]; 
   if (!*pal_res)
   {
      buf[0] = '\0';
      if (config_get_raw("default_game_palette",buf,sizeof(buf)))
         pal_res = buf; 
   }

   if (*pal_res)
   {
      AutoAppIPtr(ResMan); 
      IRes* res = pResMan->Bind(pal_res,RESTYPE_PALETTE,NULL,PAL_RES_SUBDIR); 
      if (res)
      {
         // set palette slot zero
         palmgr_set_pal_slot_passively(0,256,(uchar*)res->Lock(),PRIMARY_PAL); 
         res->Unlock(); 
         SafeRelease(res); 
      }
   }
   else
   {
      // build the 8-bit rgb palette
      static uchar bits[] = { 3, 3, 2 };          // bits per rgb channel
      static uchar masks[] = { 0x7, 0x7, 0x3 };   // masks for same

      uchar pal[768]; 
      int n = 0; 
      for (int i = 0; i < 256; i++)
      {
         int c = i;  // use i as our bit pattern 
         int j = 0; 
         // shift up the bits so they are most significant 
         // Really, you could optimize this further by eliminating the arrays.
         
         pal[n++] = (c & masks[j]) << (8 - bits[j]); c >>= bits[j++]; 
         pal[n++] = (c & masks[j]) << (8 - bits[j]); c >>= bits[j++]; 
         pal[n++] = (c & masks[j]) << (8 - bits[j]); c >>= bits[j++]; 
      }

      palmgr_set_pal_slot_passively(0,256,pal,PRIMARY_PAL); 

   }
}

void MissionPalSet(void)
{
   pal_set(); 
   pal_update(); 
}

//----------------------------------------


const sMissionRenderParams* GetMissionRenderParams(void)
{
   return &gRenderParams; 
}


void SetMissionRenderParams(const sMissionRenderParams* params)
{
   gRenderParams = *params; 
   gRenderParams.Update(); 
}

