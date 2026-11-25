/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

// $Header: r:/t2repos/thief2/src/render/camovl.cpp,v 1.10 2000/03/16 19:47:18 bfarquha Exp $

// "Overlay" (read "2d") effects for when we're looking through the remote camera.


//
// We're thinking of doing three things:
// 1) A fade to black around the edges
// 2) chipped lens effect (like FU raindrops), perhaps with cracks, too.
// 3) Alpha'd smudges.
//

#include <windows.h>
#include <ddraw.h>
#include <d3d.h>
#include <lg.h>

// For frosted edges:
#include <stdlib.h>
#include <math.h>
#include <r3d.h>
#include <fix.h>
#include <lgd3d.h>
#include <scrnmode.h>
#include <config.h>


// For smudges:
#include <guistyle.h>
#include <resapi.h>
#include <imgrstyp.h>
#include <palrstyp.h>
#include <binrstyp.h>
#include <palmgr.h>
#include <imgdds.h>
#include <appagg.h>
#include <matrix.h>

#include <objlight.h>
#include <camera.h>
#include <playrobj.h>
#include <simtime.h>
#include <tmgr.h>

// For chips:
#include <scrnman.h>


#include <camovl.h>
#include <camovlp.h>
#include <objmodel.h>

#include <mprintf.h>
#include <dev2d.h>
#include <config.h>
#include <lgd3d.h>
#include <memall.h>
#include <d6states.h>
#include <d6prim.h>
#include <d8prim.h>
#include <dbmem.h>   // must be last header!

struct IDirect3DDevice9;
class cD6States;
extern IDirect3DDevice9 *g_lpD3D9Device;
extern cD6States *pcStates;
extern int g_nD8ActiveEffect;
EXTERN BOOL UseD3DDisplay();
EXTERN BOOL g_bD3DChips = TRUE;


#define PI 3.14159265
#define TWOPI (2*PI)

extern "C" BOOL g_lgd3d;


EXTERN BOOL g_bD3DDistortionFX;

class IRemoteCameraEffect
{
public:
   virtual void Init() = 0;
   virtual void Term() = 0;
   virtual void OnFrame() = 0;
   virtual void Render(BOOL bIsScreenLocked) = 0;
   virtual void OnCameraSwitch() {}
   virtual void GetDistortion(int *pEffects, int *pnEffects) {}
};

struct goddamn_stupid_r3s_point
{
   mxs_vector p;
   ulong ccodes;
   g2s_point grp;
};


///////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////


// Rendered as subdivided quads. Each quad goes from center of screen to corners of screen.
// quad is subdivied into 'n' wedge-like shapes. On top of that, there is an "inner" circle,
// into which no polys are rendered, and an outer circle, after which the polys are solid black.
// The outer circle goes from top to bottom of screen. Aspect ratio should be considered when
// determining screen width extents of both circles.



struct sFrostyPolygon
{
   r3s_point *(pPoints[4]);
};


class cFrostedEdgesEffect : public IRemoteCameraEffect
{
public:
   cFrostedEdgesEffect();

   virtual void Init();
   virtual void Term();
   virtual void OnFrame();
   virtual void Render(BOOL bIsScreenLocked);
   virtual void OnCameraSwitch() { nStartTime = GetSimTime(); }
   virtual void GetDistortion(int *pEffects, int *pnEffects)
   {
      if (g_bD3DDistortionFX && nBasePoints)
         pEffects[(*pnEffects)++] = 4;
   }

private:
   void ComputePolys();
   void ReadFrostedData();
   void SetupPoint(int pt, int x, int y, float a);
   static void ScalePoint(g2s_point *pPt, const float *pCenter, float fScale, float fAlpha);
   void RenderD3D();

   int nPointsPerQuad;
   float fInnerCircleSize;
   float fOuterCircleSize;

   int nWidth; // Screen width and height
   int nHeight;
   int nNumPoints;
   int nNumPolygons;
   sFrostyPolygon *pPolygons;
   goddamn_stupid_r3s_point *pPoints;
   int nBasePoints;
   goddamn_stupid_r3s_point *pBasePoints;
   ulong nStartTime;
};



cFrostedEdgesEffect::cFrostedEdgesEffect()
   : nWidth(-1), nHeight(-1), pPoints(0), pPolygons(0)
{}


// @TBD: when Zarko has hooks, set this on init.
BOOL bCardSupportsIteratedAlpha = TRUE;

void cFrostedEdgesEffect::ReadFrostedData()
{
   IRes *pFrostedDataRes;
   char *pFrostedData;
   char *pFound;
   char TempStr[256];

   IResMan *pResMan = AppGetObj(IResMan);

   pFrostedDataRes = IResMan_Bind(pResMan, "camovl.txt", RESTYPE_RAWTEXT, NULL, "camera\\", 0);
   if (!pFrostedDataRes)
      return;

   pFrostedData = (char *)pFrostedDataRes->Lock();
   if (!pFrostedData)
   {
      Warning(("Strange Error getting Frosted data\n"));
      pFrostedDataRes->Release();
      return;
   }

   // It is expected that the smudge  fields are defined in this order:
   // FrostedInnerSize [0 to 1]
   // FrostedOuterSize [0 to 1]
   // FrostedPoints [positive int]

   BOOL bFailed = FALSE;

   if (bCardSupportsIteratedAlpha)
   {
      if ((pFound = strstr(pFrostedData, "FrostedInnerSize")) == 0)
         bFailed = TRUE;
      else if (sscanf(pFound, "%s %f", TempStr, &fInnerCircleSize) != 2)
         bFailed = TRUE;
      else if ((pFound = strstr(pFound, "FrostedOuterSize")) == 0)
         bFailed = TRUE;
      else if (sscanf(pFound, "%s %f", TempStr, &fOuterCircleSize) != 2)
         bFailed = TRUE;
      else if ((pFound = strstr(pFound, "FrostedPoints")) == 0)
         bFailed = TRUE;
      else if (sscanf(pFound, "%s %d", TempStr, &nPointsPerQuad) != 2)
         bFailed = TRUE;
   }
   else
   {
      if ((pFound = strstr(pFrostedData, "FrostedInnerSizeNIA")) == 0)
         bFailed = TRUE;
      else if (sscanf(pFound, "%s %f", TempStr, &fInnerCircleSize) != 2)
         bFailed = TRUE;
      else if ((pFound = strstr(pFound, "FrostedOuterSizeNIA")) == 0)
         bFailed = TRUE;
      else if (sscanf(pFound, "%s %f", TempStr, &fOuterCircleSize) != 2)
         bFailed = TRUE;
      else if ((pFound = strstr(pFound, "FrostedPointsNIA")) == 0)
         bFailed = TRUE;
      else if (sscanf(pFound, "%s %d", TempStr, &nPointsPerQuad) != 2)
         bFailed = TRUE;
   }

   // Just to make sure:
   if (bFailed)
      Warning(("Failed to read Frosted data\n"));

   if (nBasePoints && strstr(pFrostedData, "NoFrostedShaderEffects"))
      nBasePoints = 0;

   pFrostedDataRes->Unlock();
   pFrostedDataRes->Release();
}



static BOOL bForcedIteratedAlphaSupported;
static BOOL bUseForcedIteratedAlpha = FALSE;

void cFrostedEdgesEffect::Init()
{
   if (config_is_defined("ForceCameraOverlaySimple"))
   {
      bForcedIteratedAlphaSupported = FALSE;
      bUseForcedIteratedAlpha = TRUE;
   }
   else if (config_is_defined("ForceCameraOverlayComplex"))
   {
      bForcedIteratedAlphaSupported = TRUE;
      bUseForcedIteratedAlpha = TRUE;
   }
   else
      bUseForcedIteratedAlpha = FALSE;

   nBasePoints = g_bD3DDistortionFX && !config_is_defined("ForceCameraOverlayNormal")
                 && !config_is_defined("ForceCameraOverlaySimple");
}

void cFrostedEdgesEffect::OnFrame()
{}

void cFrostedEdgesEffect::Term()
{
   if (pPoints)
   {
      delete []pPoints;
      pPoints = 0;
   }
   if (pPolygons)
   {
      delete []pPolygons;
      pPolygons = 0;
   }

   nNumPoints = 0;
   nNumPolygons = 0;
   nWidth = -1;
   nHeight = -1;
   if (pBasePoints)
   {
      delete []pBasePoints;
      pBasePoints = 0;
   }
}


static float fInvWidth;
static float fInvHeight;

inline void cFrostedEdgesEffect::SetupPoint(int pt, int x, int y, float a)
{
   pPoints[(pt)].grp.sx = fix_make((x),0);
   pPoints[(pt)].grp.sy = fix_make((y),0);
   pPoints[(pt)].grp.i = 0;
   pPoints[(pt)].grp.u = (float)(x * fInvWidth);
   pPoints[(pt)].grp.v = (float)(y * fInvHeight);
   pPoints[(pt)].grp.h = 0;
   pPoints[(pt)].grp.d = 0;
   pPoints[(pt)].grp.w = 1;
   if (bCardSupportsIteratedAlpha)
      pPoints[(pt)].grp.a = a;
   else
      pPoints[(pt)].grp.a = 1;
}

extern "C" int g_lgd3d_device_index;


// DUMB DUMB DUMB. Some cards don't think an upper left of 0,0 is sufficient, so we must use -1,-1.

#define DUMB_ADJUST 1

void cFrostedEdgesEffect::ComputePolys()
{
   int nMidX, nMidY;
   float fTheta;
   int nX, nY;
   int i;
   int nPointsPerSide;
   int nQuadPoints;
   int nOuterWidth;
   int nInnerWidth;
   int nOuterHeight;
   int nInnerHeight;
   int nNextPointSet;
   float fAspect;
   int nQuad;

   BOOL bIteratedAlphaMode;

   sScrnMode Mode;

   ScrnModeGet(&Mode);

   if (bUseForcedIteratedAlpha)
      bIteratedAlphaMode = bForcedIteratedAlphaSupported;
   else
      bIteratedAlphaMode = !!(lgd3d_get_device_info(g_lgd3d_device_index)->flags & LGD3DF_CAN_DO_ITERATE_ALPHA);

// mprintf("Using device %d, alpha mode = %d\n", g_lgd3d_device_index, (int)bIteratedAlphaMode);

   if ((Mode.w != nWidth) || (Mode.h != nHeight) || (bIteratedAlphaMode != bCardSupportsIteratedAlpha)) // Not already computed
   {
      bCardSupportsIteratedAlpha = bIteratedAlphaMode;

      ReadFrostedData(); // Read data that applies to alpha mode.

      nWidth = Mode.w;
      nHeight = Mode.h;
      nMidX = nWidth/2;
      nMidY = nHeight/2;
      fInvWidth = 1.0f / nWidth;
      fInvHeight = 1.0f / nHeight;

      // from dev2d if context is available, else find some other way to get it:
      // aspect is w/h
      fAspect = fix_float(grd_mode_cap.aspect);

      nOuterHeight = fOuterCircleSize*nHeight*0.50000;
      nInnerHeight = fInnerCircleSize*nHeight*0.50000;
      nOuterWidth = fOuterCircleSize*nHeight*0.50000/fAspect;
      nInnerWidth = fInnerCircleSize*nHeight*0.50000/fAspect;

      nNumPoints = (nPointsPerQuad+2)*4*3-12; // corner points are shared.
      nNumPolygons = (nPointsPerQuad+1)*4*2;

      if (pPoints)
         delete []pPoints;
      pPoints = new goddamn_stupid_r3s_point[nNumPoints];

      if (pPolygons)
         delete pPolygons;
      pPolygons = new sFrostyPolygon[nNumPolygons];

      nPointsPerSide = nPointsPerQuad+1;
      nQuadPoints = nPointsPerSide*3;

      // Points are stored by quad, outer, mid then inner.

      // Top quad:
      nQuad = 0;
      for (i = 0; i < nPointsPerSide; i++)
      {
         nX = (i/(float)nPointsPerSide)*nWidth-DUMB_ADJUST;
         fTheta = atan2((double)(nHeight/2),(double)(nX-nMidX));

         // Outer points (along edge of screen)
         SetupPoint(nQuad*nQuadPoints+i*3, nX, 0-DUMB_ADJUST, 1);

         // Mid Points (given outer radius)
         nX = nMidX+cos(fTheta)*nOuterWidth;
         nY = nMidY-sin(fTheta)*nOuterHeight;
         SetupPoint(nQuad*nQuadPoints+i*3+1, nX, nY, 1);

         // Inner Points (given inner radius)
         nX = nMidX+cos(fTheta)*nInnerWidth;
         nY = nMidY-sin(fTheta)*nInnerHeight;
         SetupPoint(nQuad*nQuadPoints+i*3+2, nX, nY, 0);
      }

      // Right quad:
      nQuad = 1;
      for (i = 0; i < nPointsPerSide; i++)
      {
         nY = (i/(float)nPointsPerSide)*nHeight - DUMB_ADJUST;
         fTheta = atan2((double)(nMidY-nY),(double)(nWidth/2));

         // Outer points (along edge of screen)
         SetupPoint(nQuad*nQuadPoints+i*3, nWidth, nY, 1);

         // Mid Points (given outer radius)
         nX = nMidX+cos(fTheta)*nOuterWidth;
         nY = nMidY-sin(fTheta)*nOuterHeight;
         SetupPoint(nQuad*nQuadPoints+i*3+1, nX, nY, 1);

         // Inner Points (given inner radius)
         nX = nMidX+cos(fTheta)*nInnerWidth;
         nY = nMidY-sin(fTheta)*nInnerHeight;
         SetupPoint(nQuad*nQuadPoints+i*3+2, nX, nY, 0);
      }


      // Bottom quad:
      nQuad = 2;
      for (i = 0; i < nPointsPerSide; i++)
      {
         nX = nWidth-(i/(float)nPointsPerSide)*nWidth;
         fTheta = atan2((double)(-nHeight/2),(double)(nX-nMidX));

         // Outer points (along edge of screen)
         SetupPoint(nQuad*nQuadPoints+i*3, nX, nHeight, 1);

         // Mid Points (given outer radius)
         nX = nMidX+cos(fTheta)*nOuterWidth;
         nY = nMidY-sin(fTheta)*nOuterHeight;
         SetupPoint(nQuad*nQuadPoints+i*3+1, nX, nY, 1);

         // Inner Points (given inner radius)
         nX = nMidX+cos(fTheta)*nInnerWidth;
         nY = nMidY-sin(fTheta)*nInnerHeight;
         SetupPoint(nQuad*nQuadPoints+i*3+2, nX, nY, 0);
      }


      // Left quad:
      nQuad = 3;
      for (i = 0; i < nPointsPerSide; i++)
      {
         nY = nHeight-(i/(float)nPointsPerSide)*nHeight;
         fTheta = atan2((double)(nMidY-nY),(double)(-nWidth/2));

         // Outer points (along edge of screen)
         SetupPoint(nQuad*nQuadPoints+i*3, 0-DUMB_ADJUST, nY, 1);

         // Mid Points (given outer radius)
         nX = nMidX+cos(fTheta)*nOuterWidth;
         nY = nMidY-sin(fTheta)*nOuterHeight;
         SetupPoint(nQuad*nQuadPoints+i*3+1, nX, nY, 1);

         // Inner Points (given inner radius)
         nX = nMidX+cos(fTheta)*nInnerWidth;
         nY = nMidY-sin(fTheta)*nInnerHeight;
         SetupPoint(nQuad*nQuadPoints+i*3+2, nX, nY, 0);
      }


      // Then we associated polys with points. First poly has upper left point in upper left corner:
      for (i = 0; i < nNumPolygons/2; i++)
      {
         nNextPointSet = i+1;
         if (nNextPointSet*3 == nNumPoints)
            nNextPointSet = 0;

         // Outer polygon:
         pPolygons[i*2].pPoints[0] = (r3s_point *)(pPoints+i*3);
         pPolygons[i*2].pPoints[1] = (r3s_point *)(pPoints+nNextPointSet*3);
         pPolygons[i*2].pPoints[2] = (r3s_point *)(pPoints+nNextPointSet*3+1);
         pPolygons[i*2].pPoints[3] = (r3s_point *)(pPoints+i*3+1);

         // Inner polygon:
         pPolygons[i*2+1].pPoints[0] = (r3s_point *)(pPoints+i*3+1);
         pPolygons[i*2+1].pPoints[1] = (r3s_point *)(pPoints+nNextPointSet*3+1);
         pPolygons[i*2+1].pPoints[2] = (r3s_point *)(pPoints+nNextPointSet*3+2);
         pPolygons[i*2+1].pPoints[3] = (r3s_point *)(pPoints+i*3+2);
      }

      if (nBasePoints)
      {
         pBasePoints = new goddamn_stupid_r3s_point[nPointsPerSide*8];
         for (i = 0; i < nPointsPerSide; i++)
         {
            pBasePoints[i*4+0] = pPoints[i*3+2];
            pBasePoints[i*4+1] = pPoints[nQuadPoints*1+i*3+2];
            pBasePoints[i*4+2] = pPoints[nQuadPoints*2+i*3+2];
            pBasePoints[i*4+3] = pPoints[nQuadPoints*3+i*3+2];
            pBasePoints[nPointsPerSide*4+i*4+0] = pPoints[i*3+1];
            pBasePoints[nPointsPerSide*4+i*4+1] = pPoints[nQuadPoints*1+i*3+1];
            pBasePoints[nPointsPerSide*4+i*4+2] = pPoints[nQuadPoints*2+i*3+1];
            pBasePoints[nPointsPerSide*4+i*4+3] = pPoints[nQuadPoints*3+i*3+1];
         }
      }
   }
}


void cFrostedEdgesEffect::ScalePoint(g2s_point *pPt, const float *pCenter, float fScale, float fAlpha)
{
   float x = (fix_float(pPt->sx) - pCenter[0]) * fScale + pCenter[0];
   pPt->sx = fix_from_float(x);
   float y = (fix_float(pPt->sy) - pCenter[1]) * fScale + pCenter[1];
   pPt->sy = fix_from_float(y);
   pPt->u = x * fInvWidth;
   pPt->v = y * fInvHeight;
   pPt->a = fAlpha;
}

#define kFrostFadeStart 800
#define kFrostFadeEnd   1150

void cFrostedEdgesEffect::RenderD3D()
{
   r3_set_polygon_context(R3_PL_POLYGON|R3_PL_TEXTURE|R3_PL_RGBA_GOURAUD);
   if (r3d_state.cur_con->prim.bm)
   {
      r3d_state.cur_con->prim.bm = 0;
      r3d_do_setup = TRUE;
   }
   if (lgd3d_begin_effect(4))
   {
      int nRings = nPointsPerQuad + 1;
      int nQuadPoints = nRings * 3;
      float center[2] = { 0.5 / fInvWidth, 0.5 / fInvHeight };
      ulong nElapsed = GetSimTime() - nStartTime;
      float fInnerScale = 0.6f;
      float fOuterScale = 0.65f;
      float fOuterAlpha = 0.95f;
      float fAlpha = 0.6f;
      if (nElapsed < kFrostFadeEnd)
      {
         double f = (nElapsed <= kFrostFadeStart)
                  ? 0.0
                  : sqrt((double)(nElapsed - kFrostFadeStart) / (kFrostFadeEnd - kFrostFadeStart));
         fInnerScale = f * 0.95 * 0.6f + 0.05 * 0.6f;
         fOuterScale = f * 0.9 * 0.65f + 0.1 * 0.65f;
         fOuterAlpha = (1.0 - f) * 0.15 + 0.85;
         fAlpha = f * 0.7 * 0.6f + 0.3 * 0.6f;
      }

      int i;
      for (i = 0; i < nNumPoints; i++)
      {
         pPoints[i].grp.r = fAlpha;
         pPoints[i].grp.g = fAlpha;
         pPoints[i].grp.b = fAlpha;
      }

      for (i = 0; i < nRings; i++)
      {
         ScalePoint(&pPoints[i * 3 + 2].grp, center, fInnerScale, 0);
         ScalePoint(&pPoints[nQuadPoints * 1 + i * 3 + 2].grp, center, fInnerScale, 0);
         ScalePoint(&pPoints[nQuadPoints * 2 + i * 3 + 2].grp, center, fInnerScale, 0);
         ScalePoint(&pPoints[nQuadPoints * 3 + i * 3 + 2].grp, center, fInnerScale, 0);
         ScalePoint(&pPoints[i * 3 + 1].grp, center, fOuterScale, fOuterAlpha);
         ScalePoint(&pPoints[nQuadPoints * 1 + i * 3 + 1].grp, center, fOuterScale, fOuterAlpha);
         ScalePoint(&pPoints[nQuadPoints * 2 + i * 3 + 1].grp, center, fOuterScale, fOuterAlpha);
         ScalePoint(&pPoints[nQuadPoints * 3 + i * 3 + 1].grp, center, fOuterScale, fOuterAlpha);
      }

      for (i = 0; i < nNumPolygons; i++)
      {
         r3d_do_setup = TRUE;
         r3_draw_poly(4, pPolygons[i].pPoints);
      }
      lgd3d_end_effect();

      for (i = 0; i < nNumPoints; i++)
      {
         pPoints[i].grp.r = 0;
         pPoints[i].grp.g = 0;
         pPoints[i].grp.b = 0;
      }
      for (i = 0; i < nRings; i++)
      {
         pPoints[i * 3 + 2] = pBasePoints[i * 4 + 0];
         pPoints[nQuadPoints * 1 + i * 3 + 2] = pBasePoints[i * 4 + 1];
         pPoints[nQuadPoints * 2 + i * 3 + 2] = pBasePoints[i * 4 + 2];
         pPoints[nQuadPoints * 3 + i * 3 + 2] = pBasePoints[i * 4 + 3];
         pPoints[i * 3 + 1] = pBasePoints[nRings * 4 + i * 4 + 0];
         pPoints[nQuadPoints * 1 + i * 3 + 1] = pBasePoints[nRings * 4 + i * 4 + 1];
         pPoints[nQuadPoints * 2 + i * 3 + 1] = pBasePoints[nRings * 4 + i * 4 + 2];
         pPoints[nQuadPoints * 3 + i * 3 + 1] = pBasePoints[nRings * 4 + i * 4 + 3];
      }
   }
   r3_set_polygon_context(R3_PL_RGBA_GOURAUD);
   for (int j = 0; j < nNumPolygons; j++)
   {
      r3d_do_setup = TRUE;
      r3_draw_poly(4, pPolygons[j].pPoints);
   }
}


// OK, this sucks. There are no lgd3d_g2 routines that can do iterated alpha.
// *sigh*. We'll have to splurf these into 3d polys.
void cFrostedEdgesEffect::Render(BOOL bIsScreenLocked)
{
   if (!g_lgd3d || bIsScreenLocked || !r3d_state.cur_con)
      return;

   ////////////////////////////
   // Setup:

   int nStride;
   BOOL bRestoreZWrite = lgd3d_is_zwrite_on();
   BOOL bRestoreZCompare = lgd3d_is_zcompare_on();
   int nOldAlphaRef = lgd3d_set_alpha_test_ref(0);

   lgd3d_set_zwrite(FALSE);
   lgd3d_set_zcompare(FALSE);

   lgd3d_set_fog_enable(FALSE);
   lgd3d_set_blend(TRUE);

   r3_set_clipmode(R3_NO_CLIP);
   r3_set_clip_flags(R3_CLIP_RGBA);

   gr_set_fill_type(FILL_NORM);
   r3_set_prim(); // synch r3d and g2

   nStride = r3d_glob.cur_stride;
   r3d_glob.cur_stride = sizeof(goddamn_stupid_r3s_point);

   r3_set_polygon_context(R3_PL_POLYGON|R3_PL_SOLID|R3_PL_RGBA_GOURAUD);
   r3_set_color(0xffffff);

   // Make sure our polys match current screen mode:
   ComputePolys();

   ////////////////////////////
   // Render:

   if (nBasePoints && g_bD3DDistortionFX && lgd3d_effect_available(4))
      RenderD3D();
   else
   {
      for (int i = 0; i < nNumPolygons; i++)
      {
         r3d_do_setup = TRUE;
         r3_draw_poly(4, pPolygons[i].pPoints);
      }
   }


   ////////////////////////////
   // Cleanup:

   r3d_glob.cur_stride = nStride;
   lgd3d_set_zwrite(bRestoreZWrite);
   lgd3d_set_zcompare(bRestoreZCompare);

   lgd3d_set_blend(FALSE);
   lgd3d_set_alpha_test_ref(nOldAlphaRef);
}



///////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////

// Smudge data is stored in text file that defines:
//    1) Texture name (lives in art\finals\camera\*.*)
//    2) If it's an alpha texture or not
//    3) Overall alpha
//    4) Overall color
//    5) Position on screen expressed as 0-1 values
//    6) X&Y Scale, expressed as 0-1
//    7) Rotation, expressed in degrees
//

struct sSmudgeData
{
   char Name[256];
   IRes *pRes;

   goddamn_stupid_r3s_point Points[4];
   float fAlpha;
   BOOL bIsAlphaTexture;
   mxs_vector Color;
   float fXScale;
   float fYScale;
   float fXPos;
   float fYPos;
   float fRotation; // in rads.
   int nPalIx;
};

class cSmudgesEffect : public IRemoteCameraEffect
{
public:
   cSmudgesEffect();

   virtual void Init();
   virtual void Term();
   virtual void OnFrame();
   virtual void Render(BOOL bIsScreenLocked);

private:
   void ReadSmudgeData();
   void ComputeSmudgeData();

   int nWidth; // Screen width and height
   int nHeight;

   float fOverallLighting;
   BOOL bRendered;

   sSmudgeData *pSmudges;
   int nNumSmudges;
};


cSmudgesEffect::cSmudgesEffect()
   : nWidth(-1), nHeight(-1), pSmudges(0), nNumSmudges(0), fOverallLighting(-1), bRendered(FALSE)
{}


void cSmudgesEffect::ReadSmudgeData()
{
   IRes *pSmudgeDataRes;
   char *pSmudgeData;
   char *pFound;
   char TempStr[256];

   IResMan *pResMan = AppGetObj(IResMan);

   pSmudgeDataRes = IResMan_Bind(pResMan, "camovl.txt", RESTYPE_RAWTEXT, NULL, "camera\\", 0);
   if (!pSmudgeDataRes)
      return;

   pSmudgeData = (char *)pSmudgeDataRes->Lock();
   if (!pSmudgeData)
   {
      Warning(("Strange Error getting smudge data\n"));
      pSmudgeDataRes->Release();
      return;
   }

   nNumSmudges = 0;

   // It is expected that the smudge  fields are defined in this order:
   // Name [str]
   // IsAlpha [0 or 1]
   // AlphaLevel [0 to 1]
   // Color [r g b]
   // Scale [x:0->1, y:0->1]
   // SmudgePos [x:0->1, y:0->1]
   // SmudgeRotation [degrees]

   BOOL bFailed = FALSE;

   pFound = strstr(pSmudgeData, "SmudgeName");
   while (pFound)
   {
      if (!pSmudges)
         pSmudges = (sSmudgeData *)Malloc(sizeof(sSmudgeData));
      else
         pSmudges = (sSmudgeData *)Realloc(pSmudges, sizeof(sSmudgeData)*(nNumSmudges+1));
      memset(pSmudges+nNumSmudges, 0, sizeof(sSmudgeData));

      if (sscanf(pFound, "%s %s", TempStr, pSmudges[nNumSmudges].Name) != 2)
      {
         bFailed = TRUE;
         break;
      }

      pFound = strstr(pFound, "IsAlpha");
      if (!pFound)
      {
         bFailed = TRUE;
         break;
      }
      if (sscanf(pFound, "%s %d", TempStr, &pSmudges[nNumSmudges].bIsAlphaTexture) != 2)
      {
         bFailed = TRUE;
         break;
      }

      pFound = strstr(pFound, "AlphaLevel");
      if (!pFound)
      {
         bFailed = TRUE;
         break;
      }
      if (sscanf(pFound, "%s %f", TempStr, &pSmudges[nNumSmudges].fAlpha) != 2)
      {
         bFailed = TRUE;
         break;
      }

      pFound = strstr(pFound, "Color");
      if (!pFound)
      {
         bFailed = TRUE;
         break;
      }
      if (sscanf(pFound, "%s %f %f %f", TempStr, &pSmudges[nNumSmudges].Color.x, &pSmudges[nNumSmudges].Color.y, &pSmudges[nNumSmudges].Color.z) != 4)
      {
         bFailed = TRUE;
         break;
      }

      pFound = strstr(pFound, "Scale");
      if (!pFound)
      {
         bFailed = TRUE;
         break;
      }
      if (sscanf(pFound, "%s %f %f", TempStr, &pSmudges[nNumSmudges].fXScale, &pSmudges[nNumSmudges].fYScale) != 3)
      {
         bFailed = TRUE;
         break;
      }

      pFound = strstr(pFound, "SmudgePos");
      if (!pFound)
      {
         bFailed = TRUE;
         break;
      }
      if (sscanf(pFound, "%s %f %f", TempStr, &pSmudges[nNumSmudges].fXPos, &pSmudges[nNumSmudges].fYPos) != 3)
      {
         bFailed = TRUE;
         break;
      }

      pFound = strstr(pFound, "SmudgeRotation");
      if (!pFound)
      {
         bFailed = TRUE;
         break;
      }
      if (sscanf(pFound, "%s %f", TempStr, &pSmudges[nNumSmudges].fRotation) != 2)
      {
         bFailed = TRUE;
         break;
      }

      pSmudges[nNumSmudges].fRotation = pSmudges[nNumSmudges].fRotation*PI/180;

      nNumSmudges++;
      pFound = strstr(pFound, "SmudgeName");
   }

   // Just to make sure:
   if (bFailed)
      Warning(("Failed to read smudge data\n"));

   pSmudgeDataRes->Unlock();
   pSmudgeDataRes->Release();
}


void cSmudgesEffect::ComputeSmudgeData()
{
   int i,j;
   sScrnMode Mode;
   float fCenterX, fCenterY;
   mxs_vector Corners[4];
   mxs_vector RotCorners[4];
   int nPosX, nPosY;

   ScrnModeGet(&Mode);

   if ((Mode.w == nWidth) && (Mode.h == nHeight)) // Already computed
      return;

   nWidth = Mode.w;
   nHeight = Mode.h;

   IResMan *pResMan = AppGetObj(IResMan);

   // Ah, don't worry about aspect ratio. Who cares?

   for (i = 0; i < nNumSmudges; i++)
   {
      if (!pSmudges[i].pRes)
         pSmudges[i].pRes = IResMan_Bind(pResMan, pSmudges[i].Name, RESTYPE_IMAGE, NULL, "camera\\", 0);

      if (!pSmudges[i].pRes)
      {
         Warning(("Unable to load smudge %s\n", pSmudges[i].Name));
         continue;
      }

      Corners[0].x = -pSmudges[i].fXScale*0.50000;
      Corners[0].y = -pSmudges[i].fYScale*0.50000;
      Corners[1].x = pSmudges[i].fXScale*0.50000;
      Corners[1].y = Corners[0].y;
      Corners[2].x = Corners[1].x;
      Corners[2].y = pSmudges[i].fYScale*0.50000;
      Corners[3].x = Corners[0].x;
      Corners[3].y = Corners[2].y;

      fCenterX = nWidth*pSmudges[i].fXPos;
      fCenterY = nHeight*pSmudges[i].fYPos;

      for (j = 0; j < 4; j++)
      {
         mx_rot_z_vec(RotCorners+j, Corners+j, mx_rad2ang(pSmudges[i].fRotation));
         nPosX = fCenterX+RotCorners[j].x*nWidth;
         nPosX = __max(__min(nPosX, nWidth), 0);
         nPosY = fCenterY+RotCorners[j].y*nHeight;
         nPosY = __max(__min(nPosY, nHeight), 0);
         pSmudges[i].Points[j].grp.sx = fix_make(nPosX, 0);
         pSmudges[i].Points[j].grp.sy = fix_make(nPosY, 0);
         pSmudges[i].Points[j].grp.w = 1;
         pSmudges[i].Points[j].p.z = 1;
      }

      pSmudges[i].Points[0].grp.u = 0;
      pSmudges[i].Points[0].grp.v = 0;
      pSmudges[i].Points[1].grp.u = 1;
      pSmudges[i].Points[1].grp.v = 0;
      pSmudges[i].Points[2].grp.u = 1;
      pSmudges[i].Points[2].grp.v = 1;
      pSmudges[i].Points[3].grp.u = 0;
      pSmudges[i].Points[3].grp.v = 1;

      if (!pSmudges[i].bIsAlphaTexture)
      {
         IRes *pPalRes = IResMan_Bind(pResMan, IRes_GetName(pSmudges[i].pRes), RESTYPE_PALETTE,
                                NULL, "camera\\", 0);
         if (pPalRes)
         {
            // Okay, we've got the palette -- set it up and dump it
            pSmudges[i].nPalIx = palmgr_alloc_pal((uchar *)IRes_Lock(pPalRes));
            palmgr_update_pal_slot(pSmudges[i].nPalIx);
            pPalRes->Unlock();
            SafeRelease(pPalRes);
         }
         else
            pSmudges[i].nPalIx = -1;
      }
      else if (g_bForce32BitTextures)
      {
         g_bForce32BitTextures = FALSE;
         pSmudges[i].pRes->Lock();
         pSmudges[i].pRes->Unlock();
         g_bForce32BitTextures = TRUE;
      }
   }
}


// We make this 256 just in case texture is wrong. Really, we only use the first 16
static ushort AlphaTable[256] =
{
   0x0fff, 0x1fff, 0x2fff, 0x3fff,
   0x4fff, 0x5fff, 0x6fff, 0x7fff,
   0x8fff, 0x9fff, 0xafff, 0xbfff,
   0xcfff, 0xdfff, 0xefff, 0xffff
};

void cSmudgesEffect::Init()
{
   ReadSmudgeData();
   fOverallLighting = -1;
   bRendered = FALSE;
   for (int i = 16; i < 256; i++)
      AlphaTable[i] = 0;
}

void cSmudgesEffect::Term()
{
   if (pSmudges)
   {
      for (int i = 0; i < nNumSmudges; i++)
         if (pSmudges[i].pRes)
            SafeRelease(pSmudges[i].pRes);

      Free(pSmudges);
      pSmudges = 0;
      nNumSmudges = 0;
   }

   nWidth = -1;
   nHeight = -1;
   fOverallLighting = -1;
   bRendered = FALSE;
}




// If we didn't render last frame, setup so we can compute new lighting next time we render:
void cSmudgesEffect::OnFrame()
{
   if (!bRendered)
      fOverallLighting = -1;
   bRendered = FALSE;
}

void cSmudgesEffect::Render(BOOL bIsScreenLocked)
{
   int i,j;
//   int r,g,b;
   size_t nStride;

   if (!g_lgd3d || bIsScreenLocked || !nNumSmudges)
      return;

   ComputeSmudgeData();

   bRendered = TRUE;

   if (fOverallLighting < 0) // Needs to be computed. We just do this once, when remote camera first activates.
      fOverallLighting = compute_object_lighting(PlayerCamera()->objid);

   grs_bitmap *pBitmap;
   r3s_point *(Points[4]);
   BOOL bRestoreZWrite = lgd3d_is_zwrite_on();
   BOOL bRestoreZCompare = lgd3d_is_zcompare_on();
   int nOldAlphaRef = lgd3d_set_alpha_test_ref(0);

   lgd3d_set_zwrite(FALSE);
   lgd3d_set_zcompare(FALSE);
   lgd3d_set_fog_enable(FALSE);
   lgd3d_set_blend(TRUE);
   lgd3d_disable_palette();

   r3_set_clipmode(R3_NO_CLIP);
   r3_set_clip_flags(R3_CLIP_UV|R3_CLIP_RGB);

   r3_set_polygon_context(R3_PL_POLYGON|R3_PL_TEXTURE|R3_PL_RGB_GOURAUD);

   nStride = r3d_glob.cur_stride;
   r3d_glob.cur_stride = sizeof(goddamn_stupid_r3s_point);

   r3_set_color(0xffffff);

   for (i = 0; i < nNumSmudges; i++)
   {
      if (!pSmudges[i].pRes)
         continue;

      pBitmap = (grs_bitmap *)pSmudges[i].pRes->Lock();
      if (!pBitmap)
         continue;

      if (pSmudges[i].bIsAlphaTexture) // Must be an alpha texture:
      {
         gr_set_fill_type(FILL_BLEND);
         lgd3d_set_alpha_pal(AlphaTable);
      }
      else // setup palette for resource, and mark bitmap as having transparency:
      {
         if (pSmudges[i].nPalIx < 0)
         {
            pSmudges[i].pRes->Unlock();
            continue;
         }
         gr_set_fill_type(FILL_NORM);
         pBitmap->align = pSmudges[i].nPalIx;
         pBitmap->flags|=BMF_TRANS;
      }

      lgd3d_set_alpha(pSmudges[i].fAlpha);

      r3_set_prim();

// We do this per-vertex now
//      r = pSmudges[i].Color.x*255*fOverallLighting;
//      g = pSmudges[i].Color.y*255*fOverallLighting;
//      b = pSmudges[i].Color.z*255*fOverallLighting;
//      r = __max(__min(r, 255), 0);
//      g = __max(__min(g, 255), 0);
//      b = __max(__min(b, 255), 0);

//      r3_set_color((r<<16)|(g<<8)|b);

      r3_set_texture(pBitmap);
      for (j = 0; j < 4; j++)
      {
         Points[j] = (r3s_point *)(pSmudges[i].Points+j);

         pSmudges[i].Points[j].grp.i = pSmudges[i].Color.x*fOverallLighting;
         pSmudges[i].Points[j].grp.h = pSmudges[i].Color.y*fOverallLighting;
         pSmudges[i].Points[j].grp.d = pSmudges[i].Color.z*fOverallLighting;
         pSmudges[i].Points[j].grp.i = __max(__min(pSmudges[i].Points[j].grp.i, 1), 0);
         pSmudges[i].Points[j].grp.h = __max(__min(pSmudges[i].Points[j].grp.h, 1), 0);
         pSmudges[i].Points[j].grp.d = __max(__min(pSmudges[i].Points[j].grp.d, 1), 0);
      }
      r3_draw_poly(4, Points);

      pSmudges[i].pRes->Unlock();
   }

   lgd3d_set_zwrite(bRestoreZWrite);
   lgd3d_set_zcompare(bRestoreZCompare);
   lgd3d_set_blend(FALSE);
   lgd3d_set_alpha(1);
   lgd3d_set_alpha_test_ref(nOldAlphaRef);
   lgd3d_enable_palette();
   gr_set_fill_type(FILL_NORM);
   r3_set_prim();
   r3d_glob.cur_stride = nStride;
}



///////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////

static uchar *pCanvasBits = 0;
static int nBitmapRow = 0;

// Size in pixels:
#define CHIP_SIZE 16

// Half of CHIP_SIZE:
#define CHIP_PART_SIZE 8

// The chips are constructed from a circular element, by specifying which parts of circle are
// to be used, as broken into octants:
//
//    Single octants:
//    0 = 12 to 1:30
//    1 = 1:30 to 3
//    2 = 3 to 4:30
//    3 = 4:30 to 6
//    4 = 6 to 7:30
//    5 = 7:30 to 9
//    6 = 9 to 10:30
//    7 = 10:30 to 12
//
//    Quarters:
//    8  = 12 to 3
//    9  = 1:30 to 3:30
//    10 = 3 to 6
//    11 = 4:30 7:30
//    12 = 6 to 9
//    13 = 7:30 to 10:30
//    14 = 9 to 12
//    15 = 10:30 to 1:30
//
//    Halves:
//    16  = 12 to 6
//    17  = 1:30 to 6:30
//    18 = 3 to 9
//    19 = 4:30 10:30
//    20 = 6 to 12
//    21 = 7:30 to 1:30
//    22 = 9 to 3
//    23 = 10:30 to 4:30
//
//    24 = whole thing
//

struct sStartStop
{
   int nStartIx;
   int nEndIx;
};

struct sScreenPos
{
   float fX, fY;
};

class cChipData
{
public:
   void Render();
   void RenderSoftware();
   void ComputeUV(int i, int j, float fInvW, float fInvH, float *pU, float *pV);
   void BuildDistortTexture();

   float fXPos;
   float fYPos;
   int nProfile;

   sScreenPos SrcPos[CHIP_SIZE*CHIP_SIZE];

   // Row each row, what is first and last index.
   sStartStop StartStop[CHIP_SIZE];

   int nXUpperLeft;
   int nYUpperLeft;
   grs_bitmap *pDistortBm;
};


void cChipData::Render()
{
   if (!pDistortBm)
      return;

   sScrnMode Mode;
   ScrnModeGet(&Mode);
   lgd3d_set_effect_texture(pDistortBm);

   float fX0 = (float)nXUpperLeft;
   float fY0 = (float)nYUpperLeft;
   float fX1 = (float)(nXUpperLeft + CHIP_SIZE);
   float fY1 = (float)(nYUpperLeft + CHIP_SIZE);
   float fW = (float)Mode.w;
   float fH = (float)Mode.h;
   _MTVERTEX aVerts[4] =
   {
      { fX0, fY0, 1.0f, 1.0f, 0xFFFFFFFF, 0, 0.0f, 0.0f, (float)nXUpperLeft / fW, (float)nYUpperLeft / fH },
      { fX1, fY0, 1.0f, 1.0f, 0xFFFFFFFF, 0, 1.0f, 0.0f, (float)(nXUpperLeft + CHIP_SIZE) / fW, (float)nYUpperLeft / fH },
      { fX1, fY1, 1.0f, 1.0f, 0xFFFFFFFF, 0, 1.0f, 1.0f, (float)(nXUpperLeft + CHIP_SIZE) / fW, (float)(nYUpperLeft + CHIP_SIZE) / fH },
      { fX0, fY1, 1.0f, 1.0f, 0xFFFFFFFF, 0, 0.0f, 1.0f, (float)nXUpperLeft / fW, (float)(nYUpperLeft + CHIP_SIZE) / fH },
   };

   if (g_lpD3D9Device && pcRenderBuffer && g_nD8ActiveEffect)
      ((cD8Primitives *)pcRenderBuffer)->DrawMTVertices(4, aVerts);
}

void cChipData::RenderSoftware()
{
   int i,j;

   if (grd_mode_info[grd_mode].bitDepth == 32)
   {
      for (i = 0; i < CHIP_SIZE; i++)
         for (j = StartStop[i].nStartIx; j <= StartStop[i].nEndIx; j++)
         {
            int x = (int)(SrcPos[i*CHIP_SIZE+j].fX);
            int y = (int)(SrcPos[i*CHIP_SIZE+j].fY);
            ulong *src = (ulong *)&pCanvasBits[y*nBitmapRow];
            ulong *dst = (ulong *)&pCanvasBits[(nYUpperLeft+i)*nBitmapRow];
            dst[nXUpperLeft+j] = src[x];
         }
   }
   else
   {
      for (i = 0; i < CHIP_SIZE; i++)
         for (j = StartStop[i].nStartIx; j <= StartStop[i].nEndIx; j++)
         {
            int x = (int)(SrcPos[i*CHIP_SIZE+j].fX);
            int y = (int)(SrcPos[i*CHIP_SIZE+j].fY);
            ushort *src = (ushort *)&pCanvasBits[y*nBitmapRow];
            ushort *dst = (ushort *)&pCanvasBits[(nYUpperLeft+i)*nBitmapRow];
            dst[nXUpperLeft+j] = src[x];
         }
   }
}



void cChipData::ComputeUV(int i, int j, float fInvW, float fInvH, float *pU, float *pV)
{
   float fU = (SrcPos[i * CHIP_SIZE + j].fX - (float)(nXUpperLeft + j)) * fInvW;
   float fV = (SrcPos[i * CHIP_SIZE + j].fY - (float)(nYUpperLeft + i)) * fInvH;
   *pU = fU * 0.5f + 0.5f;
   *pV = fV * 0.5f + 0.5f;
   if (*pU < 0.0)
      *pU = 0.0;
   else if (*pU > 1.0)
      *pU = 1.0;
   if (*pV < 0.0)
      *pV = 0.0;
   else if (*pV > 1.0)
      *pV = 1.0;
}

#define kChipDistortScale 0.25
#define kChipEdgeRings 2
#define kChipEdgeFalloff 0.15
#define kChipNeutralTexel 0xFF7F7F7F

void cChipData::BuildDistortTexture()
{
   BOOL bReload = FALSE;
   if (!pDistortBm)
   {
      pDistortBm = gr_alloc_bitmap(BMT_FLAT32, BMF_RGB_8888, CHIP_SIZE, CHIP_SIZE);
      if (!pDistortBm)
         return;
   }
   else if (pDistortBm->flags & BMF_LOADED)
   {
      if (g_tmgr)
         g_tmgr->unload_texture(pDistortBm);
      bReload = TRUE;
   }

   sScrnMode Mode;
   ScrnModeGet(&Mode);
   float fInvW = 1.0f / (Mode.w * (float)kChipDistortScale);
   float fInvH = 1.0f / ((float)kChipDistortScale * Mode.h);

   ulong *pBits = (ulong *)pDistortBm->bits;
   for (int n = pDistortBm->w * pDistortBm->h; n; n--)
      *pBits++ = kChipNeutralTexel;

   for (int i = 0; i < CHIP_SIZE; i++)
   {
      for (int j = StartStop[i].nStartIx; j <= StartStop[i].nEndIx; j++)
      {
         float u, v;
         ComputeUV(i, j, fInvW, fInvH, &u, &v);
         uchar *pTexel = pDistortBm->bits + pDistortBm->row * i + j * 4;
         pTexel[0] = 0x7F;
         pTexel[3] = 0xFF;
         pTexel[1] = (uchar)(u * 255.0);
         pTexel[2] = (uchar)(v * 255.0);
      }
   }

   for (int k = 0; k < kChipEdgeRings; k++)
   {
      float fScale = 1.0f - (k + 1) * kChipEdgeFalloff;
      float fScaledW = fInvW * fScale;
      float fScaledH = fInvH * fScale;
      uchar nAlpha = 0x80 >> k;
      for (int i = 0; i < CHIP_SIZE; i++)
      {
         int nStart = StartStop[i].nStartIx;
         int nEnd = StartStop[i].nEndIx;
         if (nEnd >= nStart)
         {
            float u, v;
            if (nStart > k)
            {
               int j = nStart - k;
               ComputeUV(i, j - 1, fScaledW, fScaledH, &u, &v);
               uchar *pTexel = pDistortBm->bits + pDistortBm->row * i + j * 4 - 4;
               pTexel[0] = 0x7F;
               pTexel[1] = (uchar)(u * 255.0);
               pTexel[2] = (uchar)(v * 255.0);
               pTexel[3] = nAlpha;
            }
            if (nEnd < CHIP_SIZE - 1 - k)
            {
               int j = nEnd + k;
               ComputeUV(i, j + 1, fScaledW, fScaledH, &u, &v);
               uchar *pTexel = pDistortBm->bits + pDistortBm->row * i + j * 4 + 4;
               pTexel[0] = 0x7F;
               pTexel[1] = (uchar)(u * 255.0);
               pTexel[2] = (uchar)(v * 255.0);
               pTexel[3] = nAlpha;
            }
         }
      }
   }

   if (bReload && g_tmgr)
      g_tmgr->load_texture(pDistortBm);
}


class cChipsEffect : public IRemoteCameraEffect
{
public:
   cChipsEffect();

   virtual void Init();
   virtual void Term();
   virtual void OnFrame();
   virtual void Render(BOOL bIsScreenLocked);
   virtual void GetDistortion(int *pEffects, int *pnEffects)
   {
      if (g_bD3DDistortionFX && nNumChips && !bNoChips)
         pEffects[(*pnEffects)++] = 1;
   }

private:
   void ReadChipData();
   void ComputeChipData();
   void ComputeChipBits(int ix, float fStartAng, float fStopAng);
   void RenderD3D();

   cChipData *pChips;
   int nNumChips;
   BOOL bComputedMainChip;
   int nWidth;
   int nHeight;

   BOOL bNoChips;
};


cChipsEffect::cChipsEffect()
   : pChips(0),
     nNumChips(0),
     nWidth(-1),
     nHeight(-1),
     bComputedMainChip(FALSE),
     bNoChips(FALSE)
{}



void cChipsEffect::ReadChipData()
{
   IRes *pChipDataRes;
   char *pChipData;
   char *pFound;
   char TempStr[256];

   IResMan *pResMan = AppGetObj(IResMan);

   pChipDataRes = IResMan_Bind(pResMan, "camovl.txt", RESTYPE_RAWTEXT, NULL, "camera\\", 0);
   if (!pChipDataRes)
      return;

   pChipData = (char *)pChipDataRes->Lock();
   if (!pChipData)
   {
      Warning(("Strange Error getting chip data\n"));
      pChipDataRes->Release();
      return;
   }

   nNumChips = 0;

   // It is expected that the chip fields are defined in this order:
   // ChipProfile [0 to 24]
   // ChipPos [x:0->1, y:0->1]

   BOOL bFailed = FALSE;

   pFound = strstr(pChipData, "ChipProfile");
   while (pFound)
   {
      if (!pChips)
         pChips = (cChipData *)Malloc(sizeof(cChipData));
      else
         pChips = (cChipData *)Realloc(pChips, sizeof(cChipData)*(nNumChips+1));
      memset(pChips+nNumChips, 0, sizeof(cChipData));

      if (sscanf(pFound, "%s %d", TempStr, &pChips[nNumChips].nProfile) != 2)
      {
         bFailed = TRUE;
         break;
      }

      pFound = strstr(pFound, "ChipPos");
      if (!pFound)
      {
         bFailed = TRUE;
         break;
      }
      if (sscanf(pFound, "%s %f %f", TempStr, &pChips[nNumChips].fXPos, &pChips[nNumChips].fYPos) != 3)
      {
         bFailed = TRUE;
         break;
      }

      nNumChips++;
      pFound = strstr(pFound, "ChipProfile");
   }

   // Just to make sure:
   if (bFailed)
      Warning(("Failed to read chip data\n"));

   pChipDataRes->Unlock();
   pChipDataRes->Release();
}


struct sChipDot
{
   float fXOffset;
   float fYOffset;
};


static sChipDot MainChip[CHIP_SIZE*CHIP_SIZE];
// This is the part along y axis - left edge of upper-right quadrant. This gets rotated to form
// a symmetrical chip.
static const sChipDot ChipPart[CHIP_PART_SIZE] =
{
   {0,-0.250000},
   {0,-0.218750},
   {0,-0.187500},
   {0,-0.156250},
   {0,-0.125000},
   {0,-0.093750},
   {0,-0.006250},
   {0,-0.003125},
};


void cChipsEffect::ComputeChipBits(int ix, float fStartAng, float fStopAng)
{
   int i,j;
   float fCenterX;
   float fCenterY;
   float fAng;

   fStartAng = fStartAng*PI/180;
   fStopAng = fStopAng*PI/180;

   // First copy over from main chip directly:
      for (i = 0; i < CHIP_SIZE; i++) // For each column
      {
         fCenterX = CHIP_PART_SIZE - ((CHIP_SIZE-1) - i + 0.5);
         for (j = 0; j < CHIP_SIZE; j++) // For each row
         {
            fCenterY = CHIP_PART_SIZE - ((CHIP_SIZE-1) - j + 0.5);
            fAng = atan2(fCenterY,fCenterX);
            // Make sure it's positive
            fAng = fAng+TWOPI;

            // We expect ang to be clockwise from noon, so convert screen ang to this:
            fAng = (TWOPI-fAng)+PI*0.50000;

            // normalize it:
            fAng = fmod(fAng, (float)TWOPI);

            if (fStopAng < TWOPI)
            {
               if ((fAng >= fStartAng) && (fAng <= fStopAng))
               {
                  pChips[ix].SrcPos[j*CHIP_SIZE+i].fX = MainChip[j*CHIP_SIZE+i].fXOffset;
                  pChips[ix].SrcPos[j*CHIP_SIZE+i].fY = MainChip[j*CHIP_SIZE+i].fYOffset;
               }
               else
               {
                  pChips[ix].SrcPos[j*CHIP_SIZE+i].fX = 0;
                  pChips[ix].SrcPos[j*CHIP_SIZE+i].fY = 0;
               }
            }
            else // we've wrapped.
            {
               if ((fAng >= fStartAng) || (fAng <= (fStopAng-TWOPI)))
               {
                  pChips[ix].SrcPos[j*CHIP_SIZE+i].fX = MainChip[j*CHIP_SIZE+i].fXOffset;
                  pChips[ix].SrcPos[j*CHIP_SIZE+i].fY = MainChip[j*CHIP_SIZE+i].fYOffset;
               }
               else
               {
                  pChips[ix].SrcPos[j*CHIP_SIZE+i].fX = 0;
                  pChips[ix].SrcPos[j*CHIP_SIZE+i].fY = 0;
               }
            }
         }
      }

   // Determine start and stop ix:
      for (i = 0; i < CHIP_SIZE; i++) // For each row
      {
         // from left:
         for (j = 0; j < CHIP_SIZE; j++)
            if ((fabs(pChips[ix].SrcPos[i*CHIP_SIZE+j].fX) > 0.001) || (fabs(pChips[ix].SrcPos[i*CHIP_SIZE+j].fY) > 0.001))
               break;
         pChips[ix].StartStop[i].nStartIx = j;

         // from right:
         for (j = CHIP_SIZE-1; j >= 0; j--)
            if ((fabs(pChips[ix].SrcPos[i*CHIP_SIZE+j].fX) > 0.001) || (fabs(pChips[ix].SrcPos[i*CHIP_SIZE+j].fY) > 0.001))
               break;
         pChips[ix].StartStop[i].nEndIx = j;
      }

   // Then determine screen coords, making sure we don't go off screen:
   pChips[ix].nXUpperLeft = pChips[ix].fXPos*nWidth;
   pChips[ix].nYUpperLeft = pChips[ix].fYPos*nHeight;

   if ((pChips[ix].nXUpperLeft+CHIP_SIZE) >= nWidth)
      pChips[ix].nXUpperLeft = nWidth-1-CHIP_SIZE;

   if ((pChips[ix].nYUpperLeft+CHIP_SIZE) >= nHeight)
      pChips[ix].nYUpperLeft = nHeight-1-CHIP_SIZE;

   // Now calc screen coords for chip:
   for (i = 0; i < CHIP_SIZE; i++)
      for (j = pChips[ix].StartStop[i].nStartIx; j <= pChips[ix].StartStop[i].nEndIx; j++)
      {
         int nRemainingWidth, nRemainingHeight;

         if (pChips[ix].SrcPos[i*CHIP_SIZE+j].fX < 0)
            nRemainingWidth = pChips[ix].nXUpperLeft+j;
         else
            nRemainingWidth = (nWidth-pChips[ix].nXUpperLeft+j);

         if (pChips[ix].SrcPos[i*CHIP_SIZE+j].fY < 0)
            nRemainingHeight = pChips[ix].nYUpperLeft+i;
         else
            nRemainingHeight = (nHeight-pChips[ix].nYUpperLeft+i);

         pChips[ix].SrcPos[i*CHIP_SIZE+j].fX = pChips[ix].nXUpperLeft+j+pChips[ix].SrcPos[i*CHIP_SIZE+j].fX*nRemainingWidth;
         pChips[ix].SrcPos[i*CHIP_SIZE+j].fX = __max(__min(pChips[ix].SrcPos[i*CHIP_SIZE+j].fX, nWidth-1), 1);

         pChips[ix].SrcPos[i*CHIP_SIZE+j].fY = pChips[ix].nYUpperLeft+i+pChips[ix].SrcPos[i*CHIP_SIZE+j].fY*nRemainingHeight;
         pChips[ix].SrcPos[i*CHIP_SIZE+j].fY = __max(__min(pChips[ix].SrcPos[i*CHIP_SIZE+j].fY, nHeight-1), 1);
      }
}


void cChipsEffect::ComputeChipData()
{
   if (!bComputedMainChip)
   {
      mxs_vector OffsetVec, DestVec;
      float fMaxDist;
      float fCenterX, fCenterY; // coords relative to center.
      float fXOff, fYOff;
      float fXOffLow, fYOffLow;
      float fXOffHigh, fYOffHigh;
      float fDist; // Distance from center of bitmap.
      float fWeight;
      float fAngle;
      int nHighIx, nLowIx;
      int i,j;

      bComputedMainChip = TRUE;
      memset(MainChip, 0, sizeof(sChipDot)*CHIP_SIZE*CHIP_SIZE);

   // We are given leftmost vertical strip in upper right quad. Generate rest of upper right quad:

      fMaxDist = sqrt((CHIP_PART_SIZE-0.5)*(CHIP_PART_SIZE-0.5)+0.25);

      for (i = 0; i < CHIP_PART_SIZE; i++) // For each column
      {
         fCenterX = i + 0.5;
         for (j = 0; j < CHIP_PART_SIZE; j++) // For each row
         {
            fCenterY = (CHIP_PART_SIZE-1) - j + 0.5;
            fDist = sqrt(fCenterX*fCenterX+fCenterY*fCenterY);
            if (fDist > fMaxDist) // too far, it's 0.
            {
               MainChip[j*CHIP_SIZE + CHIP_PART_SIZE + i].fXOffset = 0;
               MainChip[j*CHIP_SIZE + CHIP_PART_SIZE + i].fYOffset = 0;
               continue;
            }

            // OK, we need to calc rotate value for this element.
            // First grab nearest strip elements, and do weighted average based on distance
            nHighIx = ceil(fDist-0.5);
            nLowIx = floor(fDist-0.5);
            if (nHighIx < 0)
               nHighIx = 0;
            if (nLowIx < 0)
               nLowIx = 0;
            if (nHighIx >= CHIP_PART_SIZE)
               nHighIx = CHIP_PART_SIZE-1;
            if (nLowIx >= CHIP_PART_SIZE)
               nLowIx = CHIP_PART_SIZE-1;

            // A weight of 0 is all HighIx, a weight of 1 is all LowIx
            fWeight = (nHighIx+0.5)-fDist;

            // Apply weight to make new offsets
            fXOffLow = ChipPart[CHIP_PART_SIZE-1-nLowIx].fXOffset;
            fYOffLow = ChipPart[CHIP_PART_SIZE-1-nLowIx].fYOffset;
            fXOffHigh = ChipPart[CHIP_PART_SIZE-1-nHighIx].fXOffset;
            fYOffHigh = ChipPart[CHIP_PART_SIZE-1-nHighIx].fYOffset;

            fXOff = fXOffHigh + (fXOffHigh-fXOffLow)*fWeight;
            fYOff = fYOffHigh + (fYOffHigh-fYOffLow)*fWeight;

            // OK, now rotate these based on element's angle around center, relative to vertical strip (y axis).
            fAngle = -(PI/2-atan2(fCenterY, fCenterX));

            OffsetVec.x = fXOff;
            OffsetVec.y = fYOff;
            mx_rot_z_vec(&DestVec, &OffsetVec, mx_rad2ang(fAngle));
            fXOff = -DestVec.x; // make sign negative, since x and y signs are reversed for screen coords.
            fYOff = DestVec.y;

            MainChip[j*CHIP_SIZE + CHIP_PART_SIZE + i].fXOffset = fXOff;
            MainChip[j*CHIP_SIZE + CHIP_PART_SIZE + i].fYOffset = fYOff;
         }
      }

      // Right. Now mirror this quad to fill out all four quads.

      // First flip upper right to upper left, which reverses x offsets.
      for (i = 0; i < CHIP_PART_SIZE; i++) // rows
         for (j = 0; j < CHIP_PART_SIZE; j++) // cols
         {
            MainChip[i*CHIP_SIZE + (CHIP_PART_SIZE-1-j)] = MainChip[i*CHIP_SIZE + CHIP_PART_SIZE + j];
            MainChip[i*CHIP_SIZE + (CHIP_PART_SIZE-1-j)].fXOffset = -MainChip[i*CHIP_SIZE + (CHIP_PART_SIZE-1-j)].fXOffset;
         }

      // Then reverse top to bottom, which reverses y offsets.
      for (i = 0; i < CHIP_PART_SIZE; i++) // rows
         for (j = 0; j < CHIP_SIZE; j++) // cols
         {
            MainChip[(i+CHIP_PART_SIZE)*CHIP_SIZE + j] = MainChip[(CHIP_PART_SIZE-1-i)*CHIP_SIZE + j];
            MainChip[(i+CHIP_PART_SIZE)*CHIP_SIZE + j].fYOffset = -MainChip[(i+CHIP_PART_SIZE)*CHIP_SIZE + j].fYOffset;
         }

/*
mprintf("MainChip: \n");
for (i = 0; i < CHIP_SIZE; i++)
{
   for (j = 0; j < CHIP_SIZE; j++)
      mprintf("   (%.3g, %.3g)", MainChip[i*CHIP_SIZE+j].fXOffset, MainChip[i*CHIP_SIZE+j].fYOffset);
   mprintf("\n");
}
*/
   }


   sScrnMode Mode;
   ScrnModeGet(&Mode);

   if ((Mode.w == nWidth) && (Mode.h == nHeight)) // Already computed
      return;

   nWidth = Mode.w;
   nHeight = Mode.h;

   // Compute profiles:
   for (int i = 0; i < nNumChips; i++)
   {
      float fStartAng, fStopAng; // 12 oclock is 0, 3 is 90, etc.

      if (pChips[i].nProfile < 8) // octants
      {
         fStartAng = 45*pChips[i].nProfile;
         fStopAng = fStartAng+45;
      }
      else if (pChips[i].nProfile < 16) // quarters
      {
         fStartAng = 45*(pChips[i].nProfile-8);
         fStopAng = fStartAng+90;
      }
      else if (pChips[i].nProfile < 24) // halves
      {
         fStartAng = 45*(pChips[i].nProfile-16);
         fStopAng = fStartAng+180;
      }
      else // is whole chip
      {
         fStartAng = 0;
         fStopAng = 360;
      }

      ComputeChipBits(i, fStartAng, fStopAng);

/*
mprintf("ChipBits(%d): \n", i);
for (int j = 0; j < CHIP_SIZE; j++)
{
   for (int k = 0; k < CHIP_SIZE; k++)
      mprintf("   (%4.0g, %4.0g)", pChips[i].SrcPos[j*CHIP_SIZE+k].fX, pChips[i].SrcPos[j*CHIP_SIZE+k].fY);
   mprintf("\n");
}
*/
   }

   if (g_bD3DDistortionFX)
      for (int nChip = 0; nChip < nNumChips; nChip++)
         pChips[nChip].BuildDistortTexture();
}

void cChipsEffect::Init()
{
   ReadChipData();
   bNoChips = config_is_defined("ReducedRemoteCameraEffects");
}

void cChipsEffect::OnFrame()
{
}

void cChipsEffect::Term()
{
   if (pChips)
   {
      for (int i = 0; i < nNumChips; i++)
      {
         cChipData *pChip = &pChips[i];
         if (pChip->pDistortBm)
         {
            if ((pChip->pDistortBm->flags & BMF_LOADED) && g_tmgr)
               g_tmgr->unload_texture(pChip->pDistortBm);
            grs_bitmap *pBm = pChip->pDistortBm;
            if (pBm)
            {
               gr_close_bitmap(pBm);
               gr_free(pBm);
            }
            pChip->pDistortBm = NULL;
         }
      }
      Free(pChips);
      pChips = 0;
      nNumChips = 0;
   }

   nWidth = -1;
   nHeight = -1;
}



void cChipsEffect::RenderD3D()
{
   if (!g_bD3DDistortionFX)
      return;

   BOOL bZWrite = lgd3d_is_zwrite_on();
   BOOL bZCompare = lgd3d_is_zcompare_on();
   lgd3d_set_zwrite(FALSE);
   lgd3d_set_zcompare(FALSE);

   float fCenter[2] = { 0.25f, 0.25f };
   lgd3d_set_effect_param(1, 0, fCenter);
   if (lgd3d_begin_effect(1))
   {
      for (int i = 0; i < nNumChips; i++)
         pChips[i].Render();
      lgd3d_end_effect();
   }

   lgd3d_set_zwrite(bZWrite);
   lgd3d_set_zcompare(bZCompare);
}

void cChipsEffect::Render(BOOL bIsScreenLocked)
{
   if (!g_lgd3d || !nNumChips || bNoChips)
      return;

   ComputeChipData();

   if (UseD3DDisplay())
   {
      RenderD3D();
      return;
   }

   if (!grd_canvas)
      return;

   if (!bIsScreenLocked)
      ScrnLockDrawCanvas();

   pCanvasBits = grd_canvas->bm.bits;
   if (!pCanvasBits)
      return;

   nBitmapRow = grd_canvas->bm.row;

   for (int i = 0; i < nNumChips; i++)
      pChips[i].RenderSoftware();

   if (!bIsScreenLocked)
      ScrnUnlockDrawCanvas();
}


///////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////



static cFrostedEdgesEffect FrostedEdges;
static cSmudgesEffect Smudges;
static cChipsEffect Chips;
static IRemoteCameraEffect *(Effects[]) =
{
   &Chips,
   &Smudges,
   &FrostedEdges,
   0
};


static mxs_angvec FacingAng;

enum eCamOvlImageMode
{
   kCamOvlImageStretch,
   kCamOvlImage4x3Bars,
   kCamOvlImage4x3,
   kCamOvlImage16x9Bars,
   kCamOvlImage16x9,
};

struct sCamOvlImage
{
   int nRes;
   int mode;
   uchar alpha;
   uchar rgb[3];
   uchar pad;
   uchar barRGB[3];
};

__forceinline void CamOvlSetQuad(goddamn_stupid_r3s_point *pPts, int x0, int y0, int x1, int y1,
                          float u0, float u1, const float *pColor)
{
   g2s_point *p = &pPts[0].grp;
   p->sx = fix_make(x0, 0) - fix_make(0, 0x8000);
   p->sy = fix_make(y0, 0) - fix_make(0, 0x8000);
   p->w = 1.0;
   p->u = u0;
   p->v = 0.0;
   p->r = pColor[0];
   p->g = pColor[1];
   p->b = pColor[2];
   p->a = pColor[3];

   p = &pPts[1].grp;
   p->sx = fix_make(x1, 0) - fix_make(0, 0x8000);
   p->sy = fix_make(y0, 0) - fix_make(0, 0x8000);
   p->w = 1.0;
   p->u = u1;
   p->v = 0.0;
   p->r = pColor[0];
   p->g = pColor[1];
   p->b = pColor[2];
   p->a = pColor[3];

   p = &pPts[2].grp;
   p->sx = fix_make(x1, 0) - fix_make(0, 0x8000);
   p->sy = fix_make(y1, 0) - fix_make(0, 0x8000);
   p->w = 1.0;
   p->u = u1;
   p->v = 1.0;
   p->r = pColor[0];
   p->g = pColor[1];
   p->b = pColor[2];
   p->a = pColor[3];

   p = &pPts[3].grp;
   p->sx = fix_make(x0, 0) - fix_make(0, 0x8000);
   p->sy = fix_make(y1, 0) - fix_make(0, 0x8000);
   p->w = 1.0;
   p->u = u0;
   p->v = 1.0;
   p->r = pColor[0];
   p->g = pColor[1];
   p->b = pColor[2];
   p->a = pColor[3];
}

void CameraOverlayDrawImage(int nTexture, sCamOvlImage *pImg)
{
   if (!r3d_state.cur_con)
      return;

   BOOL bZWrite = lgd3d_is_zwrite_on();
   BOOL bZCompare = lgd3d_is_zcompare_on();
   int nAlphaRef = lgd3d_set_alpha_test_ref(0);
   BOOL bWrap = lgd3d_set_texture_wrapping(0, FALSE);
   lgd3d_set_zwrite(FALSE);
   lgd3d_set_zcompare(FALSE);
   lgd3d_set_fog_enable(FALSE);
   lgd3d_set_blend(TRUE);
   lgd3d_disable_palette();

   r3_set_clipmode(R3_NO_CLIP);
   r3_set_clip_flags(R3_CLIP_UV | R3_CLIP_RGBA);
   r3_set_polygon_context(R3_PL_POLYGON | R3_PL_TEXTURE | R3_PL_RGBA_GOURAUD);
   int nStride = r3d_glob.cur_stride;
   r3d_glob.cur_stride = sizeof(goddamn_stupid_r3s_point);
   ulong nR = pImg->rgb[0];
   ulong nG = pImg->rgb[1];
   ulong nB = pImg->rgb[2];
   ulong nA = pImg->alpha;
   r3_set_color(0xffffff);
   r3_set_prim();
   r3_set_texture((r3s_texture)nTexture);

   sScrnMode Mode;
   ScrnModeGet(&Mode);

   float fColor[4];
   fColor[0] = nR / 255.0f;
   fColor[1] = nG / 255.0f;
   fColor[2] = nB / 255.0f;
   fColor[3] = nA / 255.0f;

   int x0 = 0, x1 = Mode.w, y0 = 0, y1 = Mode.h;
   float u0 = 0.0, u1 = 1.0;
   int nBars = 0;
   switch (pImg->mode)
   {
      case kCamOvlImage4x3Bars:
      case kCamOvlImage4x3:
         if (Mode.w * 3 > Mode.h * 4)
         {
            int nW = Mode.h * 4 / 3;
            x0 = (Mode.w - nW) / 2;
            x1 = x0 + nW;
            nBars = 1;
         }
         else if (Mode.w * 3 < Mode.h * 4)
         {
            int nH = Mode.w * 3 / 4;
            y0 = (Mode.h - nH) / 2;
            y1 = y0 + nH;
            nBars = 2;
         }
         break;
      case kCamOvlImage16x9Bars:
      case kCamOvlImage16x9:
      {
         if (Mode.w * 9 == Mode.h * 16)
            break;
         double fWidth = Mode.w;
         double fAspect = Mode.h / fWidth;
         if (fAspect >= 9.0 / 16.0 && fAspect <= 3.0 / 4.0)
         {
            int nTrim = Mode.h * 16 / 9 - Mode.w;
            AssertMsg(nTrim >= 0, "trimw >= 0");
            nTrim /= 2;
            u0 = nTrim / fWidth;
            u1 = (Mode.w - nTrim) / fWidth;
         }
         else if (Mode.w * 9 > Mode.h * 16)
         {
            int nW = Mode.h * 16 / 9;
            x0 = (Mode.w - nW) / 2;
            x1 = x0 + nW;
            nBars = 1;
         }
         else
         {
            int nH = Mode.w * 3 / 4;
            y0 = (Mode.h - nH) / 2;
            y1 = y0 + nH;
            u0 = 0.125f;
            u1 = 0.875f;
            nBars = 2;
         }
         break;
      }
   }

   goddamn_stupid_r3s_point Pts[4];
   r3s_point *pPts[4] = { (r3s_point *)&Pts[0], (r3s_point *)&Pts[1], (r3s_point *)&Pts[2], (r3s_point *)&Pts[3] };
   CamOvlSetQuad(Pts, x0, y0, x1, y1, u0, u1, fColor);
   r3_draw_poly(4, pPts);

   if (nBars)
   {
      float fBar[4] = { 0.0, 0.0, 0.0, 1.0 };
      if (pImg->mode == kCamOvlImage4x3Bars || pImg->mode == kCamOvlImage16x9Bars)
      {
         r3_set_clip_flags(R3_CLIP_RGBA);
         r3_set_polygon_context(R3_PL_POLYGON | R3_PL_RGBA_GOURAUD);
         fBar[0] = pImg->barRGB[0] / 255.0f;
         fBar[1] = pImg->barRGB[1] / 255.0f;
         fBar[2] = pImg->barRGB[2] / 255.0f;
      }
      if (nBars == 1)
      {
         CamOvlSetQuad(Pts, 0, 0, x0, Mode.h, 0, 0, fBar);
         r3_draw_poly(4, pPts);
         CamOvlSetQuad(Pts, x1, 0, Mode.w, Mode.h, 0, 0, fBar);
      }
      else
      {
         CamOvlSetQuad(Pts, 0, 0, Mode.w, y0, 0, 0, fBar);
         r3_draw_poly(4, pPts);
         CamOvlSetQuad(Pts, 0, y1, Mode.w, Mode.h, 0, 0, fBar);
      }
      r3_draw_poly(4, pPts);
   }

   lgd3d_set_zwrite(bZWrite);
   lgd3d_set_zcompare(bZCompare);
   lgd3d_set_texture_wrapping(0, bWrap);
   lgd3d_set_blend(FALSE);
   lgd3d_set_alpha(1.0);
   lgd3d_set_alpha_test_ref(nAlphaRef);
   lgd3d_enable_palette();
   gr_set_fill_type(FILL_NORM);
   r3_set_prim();
   r3d_glob.cur_stride = nStride;
}


extern "C"
void CameraOverlayInit()
{
   mxs_matrix FacingMat;
   int i = 0;
   while(Effects[i])
   {
      Effects[i]->Init();
      i++;
   }

   mx_identity_mat(&FacingMat);
   mx_mat2ang(&FacingAng, &FacingMat);
}

extern "C"
void CameraOverlayTerm()
{
   int i = 0;
   while(Effects[i])
   {
      Effects[i]->Term();
      i++;
   }
}

extern "C"
// Called before any rendering
void CameraOverlayOnFrame()
{
   int i = 0;
   while(Effects[i])
   {
      Effects[i]->OnFrame();
      i++;
   }
}

BOOL D8_ColorCorrectionActive();
void D8_FlushPostProcessing();
EXTERN BOOL lgd3d_run_effects(int *pEffects, int nEffects);

extern "C"
void CameraOverlayCameraSwitch()
{
   int i = 0;
   while (Effects[i])
   {
      Effects[i]->OnCameraSwitch();
      i++;
   }
}

extern "C"
void CameraOverlayRender(BOOL bIsScreenLocked)
{
   int i = 0;
   int nEffects;
   int aEffects[17];
   mxs_vector OriginPos = {0, 0, 0};

   if (UseD3DDisplay() && config_is_defined("d3d_disp_camoverlay_postpost"))
      D8_FlushPostProcessing();

   if (g_lgd3d && g_bD3DDistortionFX)
   {
      nEffects = 0;
      while (Effects[i])
      {
         Effects[i]->GetDistortion(aEffects, &nEffects);
         i++;
      }
      if (nEffects)
      {
         float fScale = 1.5f;
         lgd3d_set_effect_param(nEffects + 5, nEffects, &fScale);
         lgd3d_run_effects(aEffects, nEffects);
      }
   }

   i = 0;
   r3_start_frame();
   r3_set_view_angles(&OriginPos, &FacingAng, R3_DEFANG);
   r3_set_space(R3_CLIPPING_SPACE);
   while (Effects[i])
   {
      Effects[i]->Render(FALSE);
      i++;
   }
   r3_end_frame();
}

extern "C"
BOOL CameraOverlayRenderProp(ObjID obj)
{
   int nTexture = 0;
   sCamOverlayProp *pProp;
   sCamOverlayProp *pFound;

   if (!g_lgd3d || !obj)
      return FALSE;

   pFound = NULL;
   pProp = g_pCamOverlayProp->Get(obj, &pFound) ? pFound : NULL;
   if (!pProp || !pProp->active)
      return FALSE;

   if (pProp->filterColor.a > 0)
   {
      int nFrame = -1;
      if (pProp->cachedBitmap == -1 && pProp->bitmapName[0])
         pProp->cachedBitmap = objmodelLoadModel(pProp->bitmapName);
      if (pProp->cachedBitmap != -1)
      {
         int nFrames = objmodelBitmapNumFrames(pProp->cachedBitmap);
         if (nFrames > 1)
         {
            if (pProp->aniFrameTime > 0)
               nFrame = (GetSimTime() / pProp->aniFrameTime) % nFrames;
            else
               nFrame = 0;
            nTexture = (int)objmodelSetupBitmapTexture(pProp->cachedBitmap, nFrame);
         }
         else
            nTexture = (int)objmodelGetModel(pProp->cachedBitmap);
      }

      if (UseD3DDisplay() && config_is_defined("d3d_disp_camoverlay_postpost"))
         D8_FlushPostProcessing();

      mxs_vector OriginPos = {0, 0, 0};
      r3_start_frame();
      r3_set_view_angles(&OriginPos, &FacingAng, R3_DEFANG);
      r3_set_space(R3_CLIPPING_SPACE);
      if (!nTexture)
      {
         BOOL bZWrite = lgd3d_is_zwrite_on();
         BOOL bZCompare = lgd3d_is_zcompare_on();
         lgd3d_set_zwrite(FALSE);
         lgd3d_set_zcompare(FALSE);
         lgd3d_disable_palette();
         lgd3d_set_blend(TRUE);
         lgd3d_set_alpha(pProp->filterColor.a / 255.0);
         lgd3d_clear((pProp->filterColor.r << 16) | (pProp->filterColor.g << 8) | pProp->filterColor.b);
         lgd3d_set_alpha(1.0);
         lgd3d_set_blend(FALSE);
         lgd3d_enable_palette();
         lgd3d_set_zwrite(bZWrite);
         lgd3d_set_zcompare(bZCompare);
         r3d_do_setup = TRUE;
      }
      else
         CameraOverlayDrawImage(nTexture, (sCamOvlImage *)pProp);
      r3_end_frame();
      if (nFrame >= 0)
         objmodelReleaseBitmapTexture(pProp->cachedBitmap, nFrame);
   }
   return TRUE;
}
