/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

// $Header: r:/t2repos/thief2/src/render/corona.cpp,v 1.3 2000/01/20 15:47:31 MAT Exp $

/* --<<= -+-/-/-/=/=/\/- <<< ((( ((( / \ ))) ))) >>> -\/\=\=\-\-\-+- =>>-- *\
   corona.cpp


\* --<<= -+-\-\-\=\=\/\- <<< ((( ((( \ / ))) ))) >>> -/\/=/=/-/-/-+- =>>-- */


#include <math.h>

#include <dynarray.h>
#include <lgd3d.h>
#include <r3d.h>

#include <prophash.h>
#include <dataops.h>
#include <obprpimp.h>
#include <sdesbase.h>
#include <sdesc.h>

#include <vhot.h>
#include <objmodel.h>
#include <port.h>
#include <simtime.h>
#include <objpos.h>
#include <camera.h>
#include <playrobj.h>
#include <animlgts.h>
#include <litprops.h>
#include <litprop.h>
#include <pgrpprop.h>
#include <propface.h>
#include <propfac_.h>
#include <objcast.h>
#include <rendprop.h>

#include <corona.h>
#include <dbmem.h>
#include <initguid.h>
#include <coronag.h>


extern "C" float portal_evaluate_spotlight(mxs_vector *loc, mxs_vector *light_loc, mxs_vector *light_dir, float inner, float outer);
extern "C" BOOL FindVhotLocation(mxs_vector *offset, ObjID obj, int vhot);
extern "C" void (*portal_post_render_cback)(void);
extern "C" BOOL g_bEnhancedCoronaTrace;
extern "C" cGenericBoolProperty *g_pNoBlockCoronasProp;
extern "C" uint g_aNoBlockBits[256];
#ifdef EDITOR
extern "C" g_lgd3d;
#endif // EDITOR


/* --<<= -+-/-/-/=/=/\/- <<< ((( ((( / \ ))) ))) >>> -\/\=\=\-\-\-+- =>>-- *\

   property

\* --<<= -+-\-\-\=\=\/\- <<< ((( ((( \ / ))) ))) >>> -/\/=/=/-/-/-+- =>>-- */

// lime?
struct sCoronaLight
{
   // things set by code
   int m_iObjModelIdx;          // figgered out on obj set
   mxs_vector m_WorldPos;       // figgered out on set or change on obj pos

   // things set in the SDESC
   float m_fNearRadius;
   float m_fFarRadius;
   float m_fMaxDist;
   float m_fAlpha;
   char m_aszTexture[16];

   // things set by code per-frame
   float m_fStrength;           // 1.0 unless it's an animated light

   int m_iFlags;
   float m_afColor[3];
   float m_fSpotScale;
   mxs_vector m_SpotDir;
};


#undef  INTERFACE
#define INTERFACE ICoronaProperty

DECLARE_PROPERTY_INTERFACE(ICoronaProperty)
{
   DECLARE_UNKNOWN_PURE();
   DECLARE_PROPERTY_PURE();
   DECLARE_PROPERTY_ACCESSORS(sCoronaLight *);
};

static sPropertyDesc g_CoronaDesc
= {
   "Corona",
   kPropertyNoInherit | kPropertyInstantiate, // flags
   0,           // constraints
   1, 0,        // version
   { "Renderer", "Corona", "glow rendered in front of a light" },
   kPropertyChangeLocally,
};

class cCoronaOps : public cClassDataOps<sCoronaLight>
{
public:
   STDMETHOD_(sDatum,New)()
   {
      sCoronaLight *pCorona = new sCoronaLight;
      memset(pCorona, 0, sizeof(*pCorona));
      pCorona->m_iObjModelIdx = -1;
      pCorona->m_afColor[0] = 1.0;
      pCorona->m_afColor[1] = 1.0;
      pCorona->m_afColor[2] = 1.0;
      pCorona->m_fSpotScale = 1.0;
      return pCorona;
   }
};

class cCoronaStore : public cHashPropertyStore<cCoronaOps>
{
};

typedef cSpecificProperty<ICoronaProperty, &IID_ICoronaProperty, sCoronaLight *,
   cCoronaStore> cBaseCoronaProperty;

#define CORONA_FLAG_SPOTLIGHT 2
#define CORONA_FLAG_DYNAMIC 4
#define CORONA_FLAG_ATTACHED_VHOT 8

static void CoronaCalcSpotDir(ObjID obj, sCoronaLight *pCorona)
{
   if (pCorona->m_iFlags & CORONA_FLAG_SPOTLIGHT) {
      mxs_vector *pSpot;
      if (ObjGetSpotlight(obj, &pSpot)) {
         mxs_vector end, vec;
         if (FindVhotLocation(&end, obj, kVHotLightSource2)) {
            mx_sub_vec(&vec, &end, &pCorona->m_WorldPos);
            if (mx_norm_vec_safe(&pCorona->m_SpotDir, &vec) != 0)
               return;
         }
         pCorona->m_SpotDir.x = 0;
         pCorona->m_SpotDir.y = 0;
         pCorona->m_SpotDir.z = -1;
         mxs_matrix rot;
         Position *pPos = ObjPosGet(obj);
         mx_ang2mat(&rot, &pPos->fac);
         mx_mat_muleq_vec(&rot, &pCorona->m_SpotDir);
      }
   }
}

static void CoronaFindWorldPos(ObjID obj, sCoronaLight *pCorona)
{
   if ((pCorona->m_iFlags & CORONA_FLAG_ATTACHED_VHOT) && (pCorona->m_iFlags & CORONA_FLAG_SPOTLIGHT)) {
      ObjID attach;
      ObjGetDetailAttachment(obj, &attach, NULL);
      if (attach && attach != obj) {
         FindVhotLocation(&pCorona->m_WorldPos, attach, kVHotLightSource);
         CoronaCalcSpotDir(attach, pCorona);
         FindVhotLocation(&pCorona->m_WorldPos, obj, kVHotLightSource);
         return;
      }
   }
   FindVhotLocation(&pCorona->m_WorldPos, obj, kVHotLightSource);
   CoronaCalcSpotDir(obj, pCorona);
}

class cCoronaProperty : public cBaseCoronaProperty
{
public:
   cCoronaProperty(const sPropertyDesc *desc)
      : cBaseCoronaProperty(desc)
   {
   }

   STANDARD_DESCRIBE_TYPE(cCoronaProperty);

   void OnListenMsg(ePropertyListenMsg type, ObjID obj, uPropListenerValue val)
   {
      cBaseCoronaProperty::OnListenMsg(type, obj, val);

      if (OBJ_IS_ABSTRACT(obj))
         return;

      if (type & (kListenPropSet | kListenPropModify)) {
         sCoronaLight *pCorona = (sCoronaLight *) val.ptrval;
         if (!pCorona)
            return;

         CoronaFindWorldPos(obj, pCorona);

         if (!pCorona->m_aszTexture[0]) {
            pCorona->m_iObjModelIdx = MIDX_INVALID;
            return;
         }
         pCorona->m_iObjModelIdx = objmodelLoadModel(pCorona->m_aszTexture);

#ifndef SHIP
         if (pCorona->m_iObjModelIdx == MIDX_INVALID)
            Warning(("corona: can't find texture %s on object %d.\n",
                     pCorona->m_aszTexture, obj));
#endif // ~SHIP
      }
   }

protected:
   void CreateEditor();
};


static sFieldDesc g_aCoronaFieldDesc[]
= {
   { "radius up close", kFieldTypeFloat,
     FieldLocation(sCoronaLight, m_fNearRadius) },
   { "radius at max dist", kFieldTypeFloat,
     FieldLocation(sCoronaLight, m_fFarRadius) },
   { "max. dist. visible", kFieldTypeFloat,
     FieldLocation(sCoronaLight, m_fMaxDist) },
   { "alpha", kFieldTypeFloat,
     FieldLocation(sCoronaLight, m_fAlpha) },
   { "texture", kFieldTypeString,
     FieldLocation(sCoronaLight, m_aszTexture) },
};

static sStructDesc g_CoronaStructDesc
= StructDescBuild(cCoronaProperty, kStructFlagNone,
                  g_aCoronaFieldDesc);

void cCoronaProperty::CreateEditor()
{
   AutoAppIPtr(StructDescTools);
   pStructDescTools->Register(&g_CoronaStructDesc);
   cPropertyBase::CreateEditor(this);
}

ICoronaProperty *g_pCoronaProperty;


/* --<<= -+-/-/-/=/=/\/- <<< ((( ((( / \ ))) ))) >>> -\/\=\=\-\-\-+- =>>-- *\

   editor-only machinery

\* --<<= -+-\-\-\=\=\/\- <<< ((( ((( \ / ))) ))) >>> -/\/=/=/-/-/-+- =>>-- */

// When a designer moves an object the designer's computer moves its corona.
// If it has one.
#ifdef EDITOR
static void ObjPosCallback(ObjID Obj, const ObjPos* pos, void* data)
{
   sCoronaLight *pCorona;
   if (g_pCoronaProperty->Get(Obj, &pCorona))
      FindVhotLocation(&pCorona->m_WorldPos, Obj, kVHotLightSource);
}
#endif // EDITOR


/* --<<= -+-/-/-/=/=/\/- <<< ((( ((( / \ ))) ))) >>> -\/\=\=\-\-\-+- =>>-- *\

   actual callback/rendering stuff

\* --<<= -+-\-\-\=\=\/\- <<< ((( ((( \ / ))) ))) >>> -/\/=/=/-/-/-+- =>>-- */

// next in post_rendering callback chain
static void (*g_pfnNextPostRenderCallback)(void) = 0;

extern int g_nAlphaTestRef;

#define CORONA_FLAG_EXTRA_BLEND 1
#define CORONA_BLEND_EXTENDED 0x20000

static const int kMaxLightsInFrame = 128;
static sCoronaLight *g_apLightsInFrame[kMaxLightsInFrame];
static int g_iNumLightsInFrame;
static const Location *g_pCamLoc;
static ObjID g_CamObj;
static mxs_matrix g_CamOrientation;

struct sR3SPlus : public r3s_point
{
   float m_afPlus[4];
};

static sR3SPlus g_aPt[4];
static sR3SPlus *g_apPt[4] = {g_aPt, g_aPt + 1, g_aPt + 2, g_aPt + 3};
static mxs_vector g_aV[4];


// post-portal render callback--renders our coronas & resets counter
// to 0 for next frame
void CoronaRender()
{
   if (g_iNumLightsInFrame) {
      int iOldStride = r3d_glob.cur_stride;
      r3d_glob.cur_stride = sizeof(sR3SPlus);

      r3_start_block();
      r3_set_clip_flags(R3_CLIP_UV | R3_CLIP_RGBA);
      r3_set_polygon_context(R3_PL_POLYGON | R3_PL_TEXTURE | R3_PL_RGBA_GOURAUD);
      lgd3d_set_blend(TRUE);

      int iZWrite = lgd3d_is_zwrite_on();
      lgd3d_set_zwrite(FALSE);

      int iZCompare = lgd3d_is_zcompare_on();
      lgd3d_set_zcompare(FALSE);

      int iOldAlphaRef = g_nAlphaTestRef;
      int iBlendExtra = FALSE;
      lgd3d_set_alpha_test_ref(0);

      for (int i = 0; i < g_iNumLightsInFrame; ++i) {
         register sCoronaLight *pCorona = g_apLightsInFrame[i];

         float fDist = mx_dist_vec(&pCorona->m_WorldPos, &g_pCamLoc->vec);
         if (fDist > pCorona->m_fMaxDist)
            continue;

         // change size w/distance
         float fDistFrac = fDist / pCorona->m_fMaxDist;
         float fRadius = pCorona->m_fNearRadius
            + (pCorona->m_fFarRadius - pCorona->m_fNearRadius)
            * fDistFrac * fDistFrac * pCorona->m_fStrength;

         // fade w/distance
         float fAlpha = (1.0 - sqrt(fDistFrac)) * pCorona->m_fAlpha
                       * pCorona->m_fStrength;

         int iExtra = pCorona->m_iFlags & CORONA_FLAG_EXTRA_BLEND;
         if (iBlendExtra != iExtra) {
            iBlendExtra = iExtra;
            if (iExtra)
               lgd3d_blend_multiply(BLEND_SRC_SRC | BLEND_DEST_SRC | CORONA_BLEND_EXTENDED);
            else
               lgd3d_blend_normal();
         }

         mxs_vector u, v;  // worldspace
         mx_scale_vec(&u, &g_CamOrientation.vec[1], fRadius);
         mx_scale_vec(&v, &g_CamOrientation.vec[2], fRadius);

         // set up our four corners in worldspace
         mx_add_vec(&g_aV[0], &u, &pCorona->m_WorldPos);
         mx_addeq_vec(&g_aV[0], &v);

         mx_sub_vec(&g_aV[1], &pCorona->m_WorldPos, &u);
         mx_addeq_vec(&g_aV[1], &v);

         mx_sub_vec(&g_aV[2], &pCorona->m_WorldPos, &u);
         mx_subeq_vec(&g_aV[2], &v);

         mx_add_vec(&g_aV[3], &pCorona->m_WorldPos, &u);
         mx_subeq_vec(&g_aV[3], &v);

         for (int j = 0; j < 4; ++j) {
            g2s_point *pGP = (g2s_point *) &g_aPt[j].grp;

            pGP->r = pCorona->m_afColor[0];
            pGP->g = pCorona->m_afColor[1];
            pGP->b = pCorona->m_afColor[2];
            pGP->a = fAlpha;
         }

         r3_transform_block(4, g_aPt, g_aV);

         r3_set_texture((r3s_texture)
                        objmodelGetModel(pCorona->m_iObjModelIdx));
         r3_draw_poly(4, (r3s_point **) g_apPt);
      }

      g_iNumLightsInFrame = 0;

      lgd3d_set_alpha(1.0);
      lgd3d_set_zcompare(iZCompare);
      lgd3d_set_zwrite(iZWrite);
      lgd3d_set_blend(FALSE);
      lgd3d_set_alpha_test_ref(iOldAlphaRef);
      if (iBlendExtra)
         lgd3d_blend_normal();
      r3_end_block();
      r3d_glob.cur_stride = iOldStride;
   }

   if (g_pfnNextPostRenderCallback)
      g_pfnNextPostRenderCallback();
}


static sPropertyDesc g_NoBlockCoronasDesc = { "NoBlockCoronas" };

#define NOBLOCK_WORD(obj) g_aNoBlockBits[(obj) / 32]
#define NOBLOCK_BIT(obj) (1 << ((obj) & 31))

static void LGAPI NoBlockCoronasListener(sPropertyListenMsg *pMsg, PropListenerData)
{
   ObjID obj = pMsg->obj;
   if (obj <= 0)
      return;

   if (pMsg->type & kListenPropRebuildConcrete) {
      if (pMsg->type & kListenPropRebuildConcreteRelevant)
         NOBLOCK_WORD(obj) |= NOBLOCK_BIT(obj);
      else
         NOBLOCK_WORD(obj) &= ~NOBLOCK_BIT(obj);
   }
   else if (pMsg->type & (kListenPropSet | kListenPropLoad))
      NOBLOCK_WORD(obj) |= NOBLOCK_BIT(obj);
   else if (pMsg->type & kListenPropUnset)
      NOBLOCK_WORD(obj) &= ~NOBLOCK_BIT(obj);
}

static void NoBlockCoronasInit(void)
{
   memset(g_aNoBlockBits, 0, sizeof(g_aNoBlockBits));
   g_pNoBlockCoronasProp = new cGenericBoolProperty(&g_NoBlockCoronasDesc, kPropertyImplSparseHash);
   g_pNoBlockCoronasProp->SetRebuildConcretes(TRUE);
   g_pNoBlockCoronasProp->Listen(kListenPropModify | kListenPropSet | kListenPropUnset | kListenPropLoad |
                 kListenPropRebuildConcrete | kListenPropRebuildConcreteRelevant,
                 NoBlockCoronasListener, 0);
}

void CoronaInit(void)
{
   g_aPt[0].grp.u = g_aPt[3].grp.u = 0.0;
   g_aPt[1].grp.u = g_aPt[2].grp.u = 1.0;
   g_aPt[0].grp.v = g_aPt[1].grp.v = 0.0;
   g_aPt[2].grp.v = g_aPt[3].grp.v = 1.0;

   for (int i = 0; i < 4; ++i) {
      g2s_point *pGP = (g2s_point *) &g_aPt[i].grp;

      pGP->a = 1.0;
      pGP->i = 1.0;
      pGP->r = 1.0;
      pGP->g = 1.0;
      pGP->b = 1.0;
   }

   g_pfnNextPostRenderCallback = portal_post_render_cback;
   portal_post_render_cback = CoronaRender;

   g_pCoronaProperty = new cCoronaProperty(&g_CoronaDesc);

   NoBlockCoronasInit();

#ifdef EDITOR
   ObjPosListen(ObjPosCallback, 0);
#endif // EDITOR
}


void CoronaTerm(void)
{
   SafeRelease(g_pCoronaProperty);
   SafeRelease(g_pNoBlockCoronasProp);
}


// called from rendloop so we don't have to find camera ourselves
void CoronaFrame(ObjID CamObj, const Position *pPos)
{
   g_pCamLoc = &pPos->loc;
   mx_ang2mat(&g_CamOrientation, &pPos->fac);
   g_CamObj = CamObj;
}


class cIgnoreSelfCastCoronaObj : public IBoolProperty
{
public:
   cIgnoreSelfCastCoronaObj(ObjID obj)
      : m_obj1(obj), m_obj2(g_CamObj)
   {
      if (m_obj1 > 0) {
         m_bWasSet1 = NOBLOCK_WORD(m_obj1) & NOBLOCK_BIT(m_obj1);
         NOBLOCK_WORD(m_obj1) |= NOBLOCK_BIT(m_obj1);
      }
      else
         m_bWasSet1 = TRUE;

      if (g_CamObj > 0) {
         m_bWasSet2 = NOBLOCK_WORD(m_obj2) & NOBLOCK_BIT(m_obj2);
         NOBLOCK_WORD(m_obj2) |= NOBLOCK_BIT(m_obj2);
      }
      else
         m_bWasSet2 = TRUE;
   }

   ~cIgnoreSelfCastCoronaObj()
   {
      if (!m_bWasSet1)
         NOBLOCK_WORD(m_obj1) &= ~NOBLOCK_BIT(m_obj1);
      if (!m_bWasSet2)
         NOBLOCK_WORD(m_obj2) &= ~NOBLOCK_BIT(m_obj2);
   }

   DECLARE_OBJCAST_FILTER_STUBS()

   STDMETHOD_(BOOL, Get)(ObjID obj, BOOL *pVal) CONSTFUNC
   {
      if (NOBLOCK_WORD(obj) & NOBLOCK_BIT(obj)) {
         *pVal = FALSE;
         return TRUE;
      }
      eRenderType type = ObjRenderType(obj);
      *pVal = (type != kRenderNotAtAll && type != kRenderCoronaOnly);
      return TRUE;
   }

   ObjID m_obj1;
   ObjID m_obj2;
   BOOL m_bWasSet1;
   BOOL m_bWasSet2;
};


void CoronaCheckObj(ObjID Obj)
{
#ifdef EDITOR
   if (!g_lgd3d)
      return;
#endif // EDITOR

   sCoronaLight *pCorona;
   if (!g_pCoronaProperty->Get(Obj, &pCorona))
      return;

#ifndef SHIP
   if (pCorona->m_iObjModelIdx == MIDX_INVALID)
      return;
#endif // ~SHIP

   if (g_iNumLightsInFrame == kMaxLightsInFrame) {
      Warning(("corona: More than %d lights in frame.\n", kMaxLightsInFrame));
      return;
   }

   Position *pPos = ObjPosGetUnsafe(Obj);

   BOOL bDefaultSpotDir = FALSE;
   if (pCorona->m_iFlags & CORONA_FLAG_DYNAMIC) {
      mxs_trans trans;
      if (ObjGetVhotTrans(&trans, Obj, kVHotLightSource, TRUE)) {
         pCorona->m_WorldPos = trans.vec;
         if (pCorona->m_iFlags & CORONA_FLAG_SPOTLIGHT) {
            if (ObjGetVhotTrans(&trans, Obj, kVHotLightSource2, TRUE)) {
               mxs_vector dir;
               mx_sub_vec(&dir, &trans.vec, &pCorona->m_WorldPos);
               if (mx_normeq_vec_safe(&dir) != 0)
                  pCorona->m_SpotDir = dir;
            }
            else
               bDefaultSpotDir = TRUE;
         }
      }
      else {
         pCorona->m_WorldPos = pPos->loc.vec;
         if (pCorona->m_iFlags & CORONA_FLAG_SPOTLIGHT)
            bDefaultSpotDir = TRUE;
      }
   }

   if (bDefaultSpotDir) {
      mxs_matrix rot;
      pCorona->m_SpotDir.x = 0;
      pCorona->m_SpotDir.y = 0;
      pCorona->m_SpotDir.z = -1;
      mx_ang2mat(&rot, &pPos->fac);
      mx_mat_muleq_vec(&rot, &pCorona->m_SpotDir);
   }

   ObjID LightObj = Obj;
   if (pCorona->m_iFlags & CORONA_FLAG_ATTACHED_VHOT) {
      ObjID Attach;
      ObjGetDetailAttachment(Obj, &Attach, NULL);
      if (Attach)
         LightObj = Attach;
   }

   Location CoronaLoc;
   MakeHintedLocationFromVector(&CoronaLoc, &pCorona->m_WorldPos, &pPos->loc);

   Location HitLoc;
   if (g_bEnhancedCoronaTrace) {
      cIgnoreSelfCastCoronaObj Filter(LightObj);
      if (ObjRaycast((Location *) g_pCamLoc, &CoronaLoc, &HitLoc, kObjCastStopAtAnyHit,
                     NULL, kObjCastAllObjs, &Filter, FALSE) != kObjCastNone)
         return;
   }
   else {
      if (!PortalRaycast((Location *) g_pCamLoc, &CoronaLoc, &HitLoc, 0))
         return;
   }

   pCorona->m_fStrength = 1.0;
   sAnimLightProp *pAnimLight;
   if (ObjAnimLightGet(LightObj, &pAnimLight)) {
      if (!pCorona->m_fStrength)
         return;
      pCorona->m_fStrength = pAnimLight->animation.brightness
                           / pAnimLight->animation.max_brightness;
   }

   mxs_vector *pSpot;
   if ((pCorona->m_iFlags & CORONA_FLAG_SPOTLIGHT) && ObjGetSpotlight(LightObj, &pSpot)) {
      double dInner = pSpot->x * pCorona->m_fSpotScale;
      float fInner = cos((dInner > 180.0 ? 180.0 : dInner) * 3.141592 / 180.0);
      double dOuter = pSpot->y * pCorona->m_fSpotScale;
      float fOuter = cos((dOuter > 180.0 ? 180.0 : dOuter) * 3.141592 / 180.0);
      pCorona->m_fStrength *= portal_evaluate_spotlight((mxs_vector *) &g_pCamLoc->vec, &pCorona->m_WorldPos,
                                                        &pCorona->m_SpotDir, fInner, fOuter);
      if (!pCorona->m_fStrength)
         return;
   }

   g_apLightsInFrame[g_iNumLightsInFrame++] = pCorona;
}
