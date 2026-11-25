/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

// $Header: r:/t2repos/thief2/src/dark/drkscrs.cpp,v 1.9 2000/02/29 19:10:54 patmac Exp $
#include <windows.h>
#include <psapi.h>
#include <scrptapi.h>
#include <scrptbas.h>
#include <scrptsrv.h>

#include <drkscrs.h>
#include <drkmislp.h>
#include <plyrmode.h>
#include <config.h>
#include <playtest.h>
#include <drkamap.h>

#include <drkstats.h>
#include <gen_bind.h>
#include <command.h>

#include <intrin.h>
#include <lglog.h>
#include <appagg.h>
#include <resapi.h>
#include <imgrstyp.h>
#include <2d.h>
#include <g2.h>
#include <guistyle.h>
#include <r3d.h>
#include <lgd3d_o.h>
#include <imgdds.h>
#include <hw2dapi.h>
#include <drkovrly.h>

//must be last header
EXTERN BOOL g_bDark1;

#include <dbmem.h>

//
// Dark UI script service
//

DECLARE_SCRIPT_SERVICE_IMPL(cDarkGameSrv,DarkGame)
{
   STDMETHOD(KillPlayer)()
   {
#ifdef PLAYTEST
      if (CheatsActive())
         if (config_is_defined("no_endgame"))
            return S_FALSE;
#endif
      g_pPlayerMode->SetMode(kPM_Dead);
      return S_OK;
   }


   STDMETHOD(EndMission)()
   {
#ifdef PLAYTEST
      if (CheatsActive())
         if (config_is_defined("no_endgame"))
            return S_FALSE;
#endif
      UnwindToMissionLoop();
      return S_OK;
   }

   STDMETHOD(FadeToBlack)(float fade_time)
   {
#ifdef PLAYTEST
      // is this necessary?  dunno, but it would be a shame
      // to fade to black and have the mission keep going
      if (CheatsActive())
         if (config_is_defined("no_endgame"))
            return S_FALSE;
#endif
      g_pPlayerMode->StartFadeOut(tSimTime(fade_time*1000), 0, 0, 0);
      return S_OK;
   }

   STDMETHOD(FoundObject)(ObjID obj)
   {
      if (DarkStatCheckBit(obj, kDarkStatBitHidden))
      {
         DarkStatInc(kDarkStatSecrets);
         DarkStatSetBit(obj, kDarkStatBitHidden, FALSE);
      }
      return S_OK;
   }


   STDMETHOD_(BOOL, ConfigIsDefined)(const char *name)
   {
      return config_is_defined(name);
   }

   STDMETHOD_(BOOL, ConfigGetInt)(const char *name, int ref value)
   {
      return config_get_int(name, &value);
   }

   STDMETHOD_(BOOL, ConfigGetFloat)(const char *name, float ref value)
   {
      return config_get_float(name, &value);
   }

   STDMETHOD_(real, BindingGetFloat)(const char *name)
   {
       char comval[255];
       sprintf(comval,"echo $%s",name);
       return (atof (g_pInputBinder->ProcessCmd (comval)));
   }

   STDMETHOD_(BOOL, GetAutomapLocationVisited)(int page, int location)
   {
      if (g_bDark1 || (uint)location > 255)
         return FALSE;
      return DarkAutomapGetLocationVisited( page, location );
   }

   STDMETHOD(SetAutomapLocationVisited)(int page, int location)
   {
      DarkAutomapSetLocationVisited( page, location );
      return S_OK;
   }

   STDMETHOD_(void, SetNextMission)(int mission)
   {
      SetFollowingMission(mission);
   }

   STDMETHOD_(int, GetCurrentMission)()
   {
      return GetNextMission();
   }

   STDMETHOD_(BOOL, RespawnPlayer)()
   {
      return FALSE;
   }

   STDMETHOD(FadeIn)(float time)
   {
      return E_FAIL;
   }
};

IMPLEMENT_SCRIPT_SERVICE_IMPL(cDarkGameSrv,DarkGame);

//
// Dark overlay script service
//

#define MAX_OVERLAY_BITMAPS   128
#define MAX_TOVERLAYS         64

struct sOverlayHandlerNode
{
   sOverlayHandlerNode(IDarkOverlayHandler *pH, HMODULE hMod)
    : pHandler(pH), hModule(hMod), pNext(NULL)
   {
   }

   IDarkOverlayHandler *pHandler;
   HMODULE hModule;
   sOverlayHandlerNode *pNext;
};

struct sOverlayBitmap
{
   IRes *pRes;
   grs_bitmap *pBm;
};

struct sTOverlay
{
   BOOL bDrawThisFrame;
   HLGD3DOVERLAY hOverlay;
   sLGD3DOverlayInfo info;
};

EXTERN r3s_xform_context portal_saved_xform;
EXTERN r3s_global_context portal_saved_glob;
EXTERN float portal_saved_near_plane;
EXTERN BOOL GetObjScreenBoundsSaved(ObjID obj, fix *mn, fix *mx);

static sOverlayHandlerNode *g_pOverlayHandlers;
static int g_nOverlayBitmaps;
static int g_nTOverlays;
static sOverlayBitmap g_OverlayBitmaps[MAX_OVERLAY_BITMAPS];
static sTOverlay g_TOverlays[MAX_TOVERLAYS];
static int g_nInDrawHUD;
static grs_font *g_pOverlayFont;
static int g_nInDrawTOverlay;
static grs_bitmap *g_pLockedTOverlayBitmap;
static grs_canvas g_TOverlayCanvas;
static int g_iUpdatingTOverlay = -1;

static HMODULE g_hPsapi;
static BOOL (WINAPI *g_pfnEnumProcessModules)(HANDLE, HMODULE *, DWORD, LPDWORD);
static BOOL (WINAPI *g_pfnGetModuleInformation)(HANDLE, HMODULE, LPMODULEINFO, DWORD);

#define OverlayDrawAllowed() (g_nInDrawHUD || g_iUpdatingTOverlay != -1)

static HMODULE GetModuleFromAddress(void *pAddr)
{
   DWORD cbNeeded;
   MODULEINFO modInfo;
   HMODULE hMods[1024];

   if (!g_hPsapi)
   {
      g_hPsapi = LoadLibrary("psapi.dll");
      if (!g_hPsapi)
      {
         LogMsg("failed to load psapi.dll");
         return NULL;
      }
      g_pfnEnumProcessModules = (BOOL (WINAPI *)(HANDLE, HMODULE *, DWORD, LPDWORD))GetProcAddress(g_hPsapi, "EnumProcessModules");
      g_pfnGetModuleInformation = (BOOL (WINAPI *)(HANDLE, HMODULE, LPMODULEINFO, DWORD))GetProcAddress(g_hPsapi, "GetModuleInformation");
      if (!g_pfnEnumProcessModules || !g_pfnGetModuleInformation)
      {
         g_pfnEnumProcessModules = NULL;
         g_pfnGetModuleInformation = NULL;
         LogMsg("failed to resolve functions from psapi.dll");
         return NULL;
      }
   }

   if (!g_pfnEnumProcessModules)
      return NULL;

   HANDLE hProcess = GetCurrentProcess();
   if (!g_pfnEnumProcessModules(hProcess, hMods, sizeof(hMods), &cbNeeded))
      return NULL;

   for (DWORD i = 0; i < cbNeeded / sizeof(HMODULE); i++)
   {
      if (g_pfnGetModuleInformation(hProcess, hMods[i], &modInfo, sizeof(modInfo))
          && pAddr >= modInfo.lpBaseOfDll && pAddr < (char *)modInfo.lpBaseOfDll + modInfo.SizeOfImage)
         return hMods[i];
   }
   return NULL;
}

static void SetModuleOverlayHandler(IDarkOverlayHandler *pHandler, HMODULE hModule)
{
   sOverlayHandlerNode *pPrev = NULL;
   sOverlayHandlerNode *pNode;

   for (pNode = g_pOverlayHandlers; pNode; pNode = pNode->pNext)
   {
      if (pNode->hModule == hModule)
      {
         if (!pHandler)
         {
            if (pPrev)
               pPrev->pNext = pNode->pNext;
            else
               g_pOverlayHandlers = pNode->pNext;
            delete pNode;
         }
         else
            pNode->pHandler = pHandler;
         return;
      }
      pPrev = pNode;
   }

   if (pHandler)
   {
      pNode = new sOverlayHandlerNode(pHandler, hModule);
      if (pPrev)
         pPrev->pNext = pNode;
      else
         g_pOverlayHandlers = pNode;
   }
}

static BOOL OverlayBitmapValid(int handle)
{
   if (g_OverlayBitmaps[handle].pBm)
   {
      if (g_OverlayBitmaps[handle].pBm->flags & BMF_NO_MIPMAP)
      {
         g_OverlayBitmaps[handle].pRes->Unlock();
         SafeRelease(g_OverlayBitmaps[handle].pRes);
         g_OverlayBitmaps[handle].pRes = NULL;
         g_OverlayBitmaps[handle].pBm = NULL;
      }
      else
         return TRUE;
   }
   return FALSE;
}

static BOOL BeginTOverlayUpdate(int handle)
{
   sTOverlay &over = g_TOverlays[handle];
   grs_bitmap *pBm;

   if (over.hOverlay == -1 || !lgd3d_aol_is_valid(over.hOverlay))
      pBm = over.info.pBitmap;
   else if (lgd3d_aol_lock_bitmap_data(over.hOverlay, &g_pLockedTOverlayBitmap) >= 0)
      pBm = g_pLockedTOverlayBitmap;
   else
      return FALSE;

   if (pBm)
   {
      gr_make_canvas(pBm, &g_TOverlayCanvas);
      gr_push_canvas(&g_TOverlayCanvas);
      g_iUpdatingTOverlay = handle;
      return TRUE;
   }
   return FALSE;
}

static void EndTOverlayUpdate(void)
{
   gr_pop_canvas();
   gr_close_canvas(&g_TOverlayCanvas);
   memset(&g_TOverlayCanvas, 0, sizeof(g_TOverlayCanvas));
   if (g_pLockedTOverlayBitmap)
   {
      lgd3d_aol_unlock_bitmap_data(g_TOverlays[g_iUpdatingTOverlay].hOverlay);
      g_pLockedTOverlayBitmap = NULL;
   }
   g_iUpdatingTOverlay = -1;
}


void DarkOverlayDrawTOverlay(void)
{
   if (!g_pOverlayHandlers)
      return;

   for (sOverlayHandlerNode *pNode = g_pOverlayHandlers; pNode; pNode = pNode->pNext)
   {
      if (!pNode->pHandler)
         continue;

      int fcolor = grd_canvas->gc.fcolor;
      grs_font *pFont = (grs_font *)grd_canvas->gc.font;

      if (GetCurrentStyle())
         guiStyleSetupFont(GetCurrentStyle(), StyleFontNormal);
      grd_canvas->gc.fcolor = guiStyleGetColor(NULL, StyleColorFG);
      g_nInDrawTOverlay++;
      g_pOverlayFont = (grs_font *)grd_canvas->gc.font;
      pNode->pHandler->DrawTOverlay();
      if (GetCurrentStyle())
         guiStyleCleanupFont(GetCurrentStyle(), StyleFontNormal);

      grd_canvas->gc.fcolor = fcolor;
      g_pOverlayFont = NULL;
      grd_canvas->gc.font = pFont;
      if (g_iUpdatingTOverlay != -1)
         EndTOverlayUpdate();
      g_nInDrawTOverlay--;
   }

   for (int i = 0; i < g_nTOverlays; i++)
   {
      sTOverlay &over = g_TOverlays[i];
      if (over.bDrawThisFrame)
      {
         over.bDrawThisFrame = FALSE;
         if (over.hOverlay == -1 || !lgd3d_aol_is_valid(over.hOverlay))
            if (lgd3d_aol_add(&over.info, &over.hOverlay) < 0)
               over.hOverlay = -1;
      }
      else if (over.hOverlay != -1)
      {
         lgd3d_aol_remove(over.hOverlay);
         over.hOverlay = -1;
      }
   }
}

void DarkOverlayDrawHUD(void)
{
   for (sOverlayHandlerNode *pNode = g_pOverlayHandlers; pNode; pNode = pNode->pNext)
   {
      if (!pNode->pHandler)
         continue;

      int fcolor = grd_canvas->gc.fcolor;
      grs_font *pFont = (grs_font *)grd_canvas->gc.font;

      if (GetCurrentStyle())
         guiStyleSetupFont(GetCurrentStyle(), StyleFontNormal);
      grd_canvas->gc.fcolor = guiStyleGetColor(NULL, StyleColorFG);
      g_nInDrawHUD++;
      g_pOverlayFont = (grs_font *)grd_canvas->gc.font;
      pNode->pHandler->DrawHUD();
      g_nInDrawHUD--;
      if (GetCurrentStyle())
         guiStyleCleanupFont(GetCurrentStyle(), StyleFontNormal);

      grd_canvas->gc.fcolor = fcolor;
      g_pOverlayFont = NULL;
      grd_canvas->gc.font = pFont;
   }
}

void DarkOverlayOnUIEnterMode(void)
{
   for (sOverlayHandlerNode *pNode = g_pOverlayHandlers; pNode; pNode = pNode->pNext)
      if (pNode->pHandler)
         pNode->pHandler->OnUIEnterMode();
}

void DarkOverlayRemoveTOverlays(void)
{
   for (int i = 0; i < g_nTOverlays; i++)
   {
      sTOverlay &over = g_TOverlays[i];
      if (over.info.pBitmap && over.hOverlay != -1)
      {
         lgd3d_aol_remove(over.hOverlay);
         over.hOverlay = -1;
      }
   }
}

void DarkOverlayReset(void)
{
   int i;

   for (i = 0; i < g_nOverlayBitmaps; i++)
   {
      sOverlayBitmap &bitmap = g_OverlayBitmaps[i];
      if (bitmap.pRes)
      {
         bitmap.pRes->Unlock();
         SafeRelease(bitmap.pRes);
         bitmap.pRes = NULL;
         bitmap.pBm = NULL;
      }
   }
   g_nOverlayBitmaps = 0;

   for (i = 0; i < g_nTOverlays; i++)
   {
      sTOverlay &over = g_TOverlays[i];
      if (over.info.pBitmap)
      {
         if (over.hOverlay != -1)
            lgd3d_aol_remove(over.hOverlay);
         grs_bitmap *pBm = over.info.pBitmap;
         if (pBm)
         {
            gr_close_bitmap(pBm);
            gr_free(pBm);
         }
         memset(&over, 0, sizeof(over));
      }
   }
   g_nTOverlays = 0;

   while (g_pOverlayHandlers)
   {
      sOverlayHandlerNode *pNode = g_pOverlayHandlers;
      g_pOverlayHandlers = pNode->pNext;
      delete pNode;
   }
}

DECLARE_SCRIPT_SERVICE_IMPL(cDarkOverlaySrv, DarkOverlay)
{
   int CreateTOverlay(int x, int y, int width, int height, int alpha, int bm_handle, BOOL trans_bg);

public:
   STDMETHOD_(void,SetHandler)(IDarkOverlayHandler *pHandler)
   {
      void *pRet = *(void **)((char *)&pHandler - 2 * sizeof(void *));
      SetModuleOverlayHandler(pHandler, GetModuleFromAddress(pRet));
   }

   STDMETHOD_(int,GetBitmap)(const char *name, const char *path)
   {
      if (!name || !*name || !path || !*path)
         return -1;

      IResMan *pResMan = AppGetObj(IResMan);
      IRes *pRes = pResMan->Bind(name, RESTYPE_IMAGE, NULL, path, 0);
      if (!pRes)
      {
         pResMan->Release();
         return -1;
      }

      int i;
      for (i = 0; i < g_nOverlayBitmaps; i++)
      {
         if (g_OverlayBitmaps[i].pRes == pRes)
         {
            pRes->Release();
            pResMan->Release();
            return i;
         }
      }

      BOOL bReuse = FALSE;
      i = g_nOverlayBitmaps;
      if (g_nOverlayBitmaps >= MAX_OVERLAY_BITMAPS)
      {
         for (int j = 0; j < MAX_OVERLAY_BITMAPS; j++)
         {
            if (!g_OverlayBitmaps[j].pRes)
            {
               i = j;
               bReuse = TRUE;
               break;
            }
         }
         if (!bReuse)
         {
            pResMan->Release();
            return -1;
         }
      }

      int bForce32 = g_bForce32BitTextures;
      g_bForce32BitTextures = TRUE;
      grs_bitmap *pBm = (grs_bitmap *)pRes->Lock();
      g_bForce32BitTextures = bForce32;

      if (pBm)
      {
         if (pBm->flags & BMF_NO_MIPMAP)
            pRes->Unlock();
         else
         {
            g_OverlayBitmaps[i].pRes = pRes;
            g_OverlayBitmaps[i].pBm = pBm;
            if (!bReuse)
               i = g_nOverlayBitmaps++;
            pResMan->Release();
            return i;
         }
      }
      pRes->Release();
      pResMan->Release();
      return -1;
   }

   STDMETHOD_(void,FlushBitmap)(int handle)
   {
      if ((uint)handle >= (uint)g_nOverlayBitmaps || !g_OverlayBitmaps[handle].pBm)
         return;

      sOverlayBitmap &bitmap = g_OverlayBitmaps[handle];
      if (bitmap.pRes)
      {
         bitmap.pRes->Unlock();
         SafeRelease(bitmap.pRes);
         bitmap.pRes = NULL;
         bitmap.pBm = NULL;
      }

      if (handle == g_nOverlayBitmaps - 1)
      {
         do
            g_nOverlayBitmaps--;
         while (g_nOverlayBitmaps && !g_OverlayBitmaps[g_nOverlayBitmaps - 1].pRes);
      }
   }

   STDMETHOD_(void,GetBitmapSize)(int handle, int ref width, int ref height)
   {
      if ((uint)handle < (uint)g_nOverlayBitmaps && g_OverlayBitmaps[handle].pBm)
      {
         width = g_OverlayBitmaps[handle].pBm->w;
         height = g_OverlayBitmaps[handle].pBm->h;
      }
   }

   STDMETHOD_(BOOL,WorldToScreen)(const vector ref pos, int ref x, int ref y)
   {
      if (!OverlayDrawAllowed())
         return FALSE;

      mxs_vector v;
      mx_trans_mul_vec(&v, &portal_saved_xform.w2c.t, (mxs_vector *)&pos);

      double w = 1.0 / v.z;
      int sy = (int)(v.y * w) + portal_saved_glob.y_off;
      float xclip = portal_saved_glob.x_clip * v.z;
      float yclip = portal_saved_glob.y_clip * v.z;

      if (v.z < portal_saved_near_plane
          || v.x < -xclip || v.x > xclip
          || v.y < -yclip || v.y > yclip)
         return FALSE;

      x = ((int)(v.x * w) + portal_saved_glob.x_off) >> 16;
      y = sy >> 16;
      return TRUE;
   }

   STDMETHOD_(BOOL,GetObjectScreenBounds)(const object ref obj, int ref x1, int ref y1, int ref x2, int ref y2)
   {
      fix mn[2], mx[2];

      if (!OverlayDrawAllowed())
         return FALSE;
      if (!ScriptObjID(obj) || !GetObjScreenBoundsSaved(ScriptObjID(obj), mn, mx))
         return FALSE;
      x1 = mn[0] >> 16;
      y1 = mn[1] >> 16;
      x2 = mx[0] >> 16;
      y2 = mx[1] >> 16;
      if (x1 > x2 || y1 > y2)
         return FALSE;
      return TRUE;
   }

   STDMETHOD_(int,CreateTOverlayItem)(int x, int y, int width, int height, int alpha, BOOL trans_bg)
   {
      return CreateTOverlay(x, y, width, height, alpha, -1, trans_bg);
   }

   STDMETHOD_(int,CreateTOverlayItemFromBitmap)(int x, int y, int alpha, int bm_handle, BOOL trans_bg)
   {
      if ((uint)bm_handle >= (uint)g_nOverlayBitmaps || !OverlayBitmapValid(bm_handle))
         return -1;
      grs_bitmap *pBm = g_OverlayBitmaps[bm_handle].pBm;
      return CreateTOverlay(x, y, pBm->w, pBm->h, alpha, bm_handle, trans_bg);
   }

   STDMETHOD_(void,DestroyTOverlayItem)(int handle)
   {
      if ((uint)handle >= (uint)g_nTOverlays || !g_TOverlays[handle].info.pBitmap)
         return;

      if (g_nTOverlays - 1 == handle)
      {
         g_nTOverlays--;
         while (g_nTOverlays && !g_TOverlays[g_nTOverlays - 1].info.pBitmap)
            g_nTOverlays--;
      }

      sTOverlay &over = g_TOverlays[handle];
      if (over.hOverlay != -1)
         lgd3d_aol_remove(over.hOverlay);
      grs_bitmap *pBm = over.info.pBitmap;
      if (pBm)
      {
         gr_close_bitmap(pBm);
         gr_free(pBm);
      }
      memset(&over, 0, sizeof(over));
   }

   STDMETHOD_(void,UpdateTOverlayAlpha)(int handle, int alpha)
   {
      if ((uint)handle < (uint)g_nTOverlays && g_TOverlays[handle].info.pBitmap)
      {
         g_TOverlays[handle].info.nAlpha = alpha;
         if (g_TOverlays[handle].hOverlay != -1)
            lgd3d_aol_set_alpha(g_TOverlays[handle].hOverlay, alpha);
      }
   }

   STDMETHOD_(void,UpdateTOverlayPosition)(int handle, int x, int y)
   {
      if ((uint)handle < (uint)g_nTOverlays && g_TOverlays[handle].info.pBitmap)
      {
         sTOverlay &over = g_TOverlays[handle];
         over.info.fX1 += (float)(x - (int)over.info.fX0);
         over.info.fY1 += (float)(y - (int)over.info.fY0);
         over.info.fX0 = (float)x;
         over.info.fY0 = (float)y;
         if (over.hOverlay != -1)
            lgd3d_aol_set_position(over.hOverlay, (float)x, (float)y);
      }
   }

   STDMETHOD_(void,UpdateTOverlaySize)(int handle, int width, int height)
   {
      if ((uint)handle < (uint)g_nTOverlays && g_TOverlays[handle].info.pBitmap)
      {
         sTOverlay &over = g_TOverlays[handle];
         float x1 = over.info.fX0 + width;
         over.info.fX1 = x1;
         float y1 = over.info.fY0 + height;
         over.info.fY1 = y1;
         if (over.hOverlay != -1)
         {
            sLGD3DOverlayInfo info;
            info.dwFlags = LGD3DOI_LOWER_RIGHT_CORNER;
            info.fX1 = x1;
            info.fY1 = y1;
            lgd3d_aol_update(over.hOverlay, &info);
         }
      }
   }

   STDMETHOD_(void,DrawBitmap)(int handle, int x, int y)
   {
      if (OverlayDrawAllowed() && (uint)handle < (uint)g_nOverlayBitmaps && OverlayBitmapValid(handle))
         gr_bitmap(g_OverlayBitmaps[handle].pBm, x, y);
   }

   STDMETHOD_(void,DrawSubBitmap)(int handle, int x, int y, int src_x, int src_y, int src_width, int src_height)
   {
      if (!OverlayDrawAllowed() || src_width <= 0 || src_height <= 0 || (uint)handle >= (uint)g_nOverlayBitmaps)
         return;
      if (!OverlayBitmapValid(handle))
         return;

      grs_bitmap *pBm = g_OverlayBitmaps[handle].pBm;
      if (src_x >= pBm->w)
         src_x = pBm->w - 1;
      if (src_y >= pBm->h)
         src_y = pBm->h - 1;
      if (src_x + src_width > pBm->w)
         src_width = pBm->w - src_x;
      if (src_y + src_height > pBm->h)
         src_height = pBm->h - src_y;
      if (src_width <= 0 || src_height <= 0)
         return;

      grs_bitmap subBm;
      gr_init_sub_bitmap_unsafe(pBm, &subBm, src_x, src_y, src_width, src_height);
      if (g_pHW2D && (grd_canvas->bm.flags & BMF_RELOCATABLE))
         g_pHW2D->Cache(pBm);
      gr_bitmap(&subBm, x, y);
      gr_close_bitmap(&subBm);
   }

   STDMETHOD_(void,SetTextColorFromStyle)(int style_color)
   {
      if (OverlayDrawAllowed() && (uint)style_color < StyleNumColors)
         grd_canvas->gc.fcolor = guiStyleGetColor(NULL, (StyleColorKind)style_color);
   }

   STDMETHOD_(void,SetTextColor)(int r, int g, int b)
   {
      if (OverlayDrawAllowed())
         grd_canvas->gc.fcolor = gr_make_screen_fcolor(((b & 0xff) << 16) | ((g & 0xff) << 8) | (r & 0xff));
   }

   STDMETHOD_(void,GetStringSize)(const char *text, int ref width, int ref height)
   {
      if (!OverlayDrawAllowed())
         return;
      height = 0;
      width = 0;
      if (text && *text && g_pOverlayFont)
      {
         short w = 0, h = 0;
         gr_font_string_size(g_pOverlayFont, (char *)text, &w, &h);
         width = w;
         height = h;
      }
   }

   STDMETHOD_(void,DrawString)(const char *text, int x, int y)
   {
      if (OverlayDrawAllowed() && text && *text && g_pOverlayFont)
         gr_font_string(g_pOverlayFont, (char *)text, x, y);
   }

   STDMETHOD_(void,DrawLine)(int x1, int y1, int x2, int y2)
   {
      if (!OverlayDrawAllowed())
         return;
      if (x1 == x2)
         gr_vline(x1, y1, y2);
      else if (y1 == y2)
         gr_hline(x1, y1, x2);
      else
      {
         grs_vertex v0, v1;
         v0.x = fix_make(x1, 0);
         v0.y = fix_make(y1, 0);
         v1.x = fix_make(x2, 0);
         v1.y = fix_make(y2, 0);
         gr_line(&v0, &v1);
      }
   }

   STDMETHOD_(void,FillTOverlay)(int color_idx, int alpha)
   {
      if (g_iUpdatingTOverlay != -1)
         gd_clear_alpha(color_idx, alpha);
   }

   STDMETHOD_(BOOL,BeginTOverlayUpdate)(int handle)
   {
      if (!g_nInDrawTOverlay)
         return FALSE;
      if (g_iUpdatingTOverlay != -1)
         return FALSE;
      int fcolor = grd_canvas->gc.fcolor;
      if ((uint)handle < (uint)g_nTOverlays && g_TOverlays[handle].info.pBitmap && ::BeginTOverlayUpdate(handle))
      {
         grd_canvas->gc.fcolor = fcolor;
         return TRUE;
      }
      return FALSE;
   }

   STDMETHOD_(void,EndTOverlayUpdate)()
   {
      if (g_nInDrawTOverlay && g_iUpdatingTOverlay != -1)
         ::EndTOverlayUpdate();
   }

   STDMETHOD_(void,DrawTOverlayItem)(int handle)
   {
      if (g_nInDrawTOverlay && (uint)handle < (uint)g_nTOverlays && g_TOverlays[handle].info.pBitmap)
         g_TOverlays[handle].bDrawThisFrame = TRUE;
   }
};

int cDarkOverlaySrv::CreateTOverlay(int x, int y, int width, int height, int alpha, int bm_handle, BOOL trans_bg)
{
   int handle = g_nTOverlays;

   if (g_nTOverlays >= MAX_TOVERLAYS)
   {
      sTOverlay *pFree;
      handle = 0;
      for (pFree = g_TOverlays; pFree < &g_TOverlays[MAX_TOVERLAYS]; pFree++, handle++)
         if (!pFree->info.pBitmap)
            break;
      if (pFree >= &g_TOverlays[MAX_TOVERLAYS])
         return -1;
   }
   else
      g_nTOverlays++;

   sTOverlay &over = g_TOverlays[handle];
   over.info.fX0 = (float)x;
   over.info.fY0 = (float)y;
   over.info.nAlpha = alpha;
   over.info.fX1 = (float)(x + width);
   over.info.fY1 = (float)(y + height);
   over.hOverlay = -1;
   over.info.dwFlags = LGD3DOI_BITMAP | LGD3DOI_ALPHA;
   over.info.pBitmap = gr_alloc_bitmap(BMT_FLAT32, BMF_RGB_8888, width, height);

   grs_canvas cnv;
   gr_make_canvas(over.info.pBitmap, &cnv);
   gr_push_canvas(&cnv);
   gd_clear_alpha(0, trans_bg ? 0 : 255);
   if ((uint)bm_handle < (uint)g_nOverlayBitmaps && OverlayBitmapValid(bm_handle))
      gr_bitmap(g_OverlayBitmaps[bm_handle].pBm, 0, 0);
   gr_pop_canvas();
   gr_close_canvas(&cnv);

   return handle;
}

IMPLEMENT_SCRIPT_SERVICE_IMPL(cDarkOverlaySrv, DarkOverlay);
