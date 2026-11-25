/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

// $Header: r:/t2repos/thief2/src/render/rendprop.cpp,v 1.48 2000/02/18 14:17:51 MAT Exp $

#include <lg.h>
#include <mprintf.h>

#include <wrtype.h>
#include <wrobj.h>
#include <refsys.h>

#include <rendprop.h>
#include <camovlp.h>
#include <property.h>
#include <propert_.h>
#include <propface.h>
#include <propfac_.h>
#include <dataops_.h>
#include <propsprs.h>
#include <srgba.h>
#include <objremap.h>
#include <propbase.h>
#include <prophash.h>
#include <propbase.h>
#include <objquery.h>

#include <linkbase.h>
#include <lnkquery.h>
#include <relation.h>

#include <traitman.h>
#include <trait.h>
#include <traitbas.h>
#include <objsys.h>
#include <iobjsys.h>
#include <objnotif.h>
#include <objedit.h>
#include <editobj.h>
#include <iobjnet.h>

#include <parttype.h>
#include <pgrpprop.h>
#include <objpos.h>
#include <fasprop.h>
#include <fastype.h>
#include <rndflash.h>
#include <viewmgr.h>

#include <sdesbase.h>
#include <sdestool.h>

// Must be last header
#include <config.h>
#include <objcast.h>
#include <render.h>
#include <mnamprop.h>
#include <litprop.h>
#include <litprops.h>
#include <math.h>
#include <dbmem.h>

////////////////////////////////////////////////////////////
// HAS REFS PROPERTIES
//

static sPropertyDesc refPropDesc =
{
   PROP_REF_NAME,
   kPropertyInstantiate|kPropertyNoInherit|kPropertyNoClone, // flags
   NULL, // constraints
   0, 0, // Version
   { "Renderer", "Has Refs" }, // ui strings
};

typedef cGenericBoolProperty cRefPropBase;

class cRefProp : public cRefPropBase
{
public:
   cRefProp (const sPropertyDesc* desc)
      : cRefPropBase(desc,kPropertyImplSparseHash)
   {
   }

   void OnListenMsg(ePropertyListenMsg msg, ObjID obj, uPropListenerValue val)
   {
      ObjPosTouch(obj);
      cRefPropBase::OnListenMsg(msg,obj,val);
   }
};


IBoolProperty* RefProp = NULL;

BOOL ObjHasRefs(ObjID obj)
{
   Assert_(RefProp);
   BOOL result = TRUE;
   RefProp->Get(obj,&result);
   return result;
}

void ObjSetHasRefs(ObjID obj,BOOL hasrefs)
{
   Assert_(RefProp);
   RefProp->Set(obj,hasrefs);
}


////////////////////////////////////////////////////////////////////
// This property is used in some lighting situations (light gem) to
// cast against those objects objects that have this property
//

#define OBJSHAD_IMP  kPropertyImplVerySparse

sPropertyDesc objshad_render_desc =
{
   PROP_OBJSHAD_NAME,
   0,      // flags
   NULL,   // constraints
   1,0,    // version
   {
      "Renderer",
      "Runtime Object Shadow"
   }
};

IBoolProperty *g_pObjShadowProp = NULL;

static ulong g_ObjShadowBits[HACK_MAX_OBJ/32];

// casts only against objects with the property, never the one being lit
class cObjShadowCastFilter : public IBoolProperty
{
public:
   cObjShadowCastFilter() : m_IgnoreObj(OBJ_NULL) {}

   DECLARE_OBJCAST_FILTER_STUBS()

   STDMETHOD_(BOOL, Get)(ObjID obj, BOOL *pVal) CONSTFUNC
   {
      if (obj != m_IgnoreObj && (obj <= 0 || (g_ObjShadowBits[obj/32] & (1 << (obj & 31)))))
         return g_pObjShadowProp->Get(obj, pVal);
      *pVal = FALSE;
      return FALSE;
   }

   ObjID m_IgnoreObj;
};

static cObjShadowCastFilter g_ObjShadowCastFilter;
IBoolProperty *g_pObjShadowCastFilter = NULL;

static void LGAPI ObjShadowListener(sPropertyListenMsg *msg, PropListenerData data)
{
   ObjID obj = msg->obj;
   if (obj <= 0)
      return;
   if (msg->type & kListenPropRebuildConcrete)
   {
      if (msg->type & kListenPropRebuildConcreteRelevant)
         g_ObjShadowBits[obj/32] |= (1 << (obj & 31));
      else
         g_ObjShadowBits[obj/32] &= ~(1 << (obj & 31));
   }
   else if (msg->type & (kListenPropSet|kListenPropLoad))
      g_ObjShadowBits[obj/32] |= (1 << (obj & 31));
   else if (msg->type & kListenPropUnset)
      g_ObjShadowBits[obj/32] &= ~(1 << (obj & 31));
}

static void ObjShadPropInit(void)
{
   g_pObjShadowProp = CreateBoolProperty(&objshad_render_desc, kPropertyImplDense);
   ((cGenericBoolProperty *)g_pObjShadowProp)->SetRebuildConcretes(TRUE);
   g_pObjShadowProp->Listen(kListenPropModify|kListenPropSet|kListenPropUnset|kListenPropLoad|
                            kListenPropRebuildConcrete|kListenPropRebuildConcreteRelevant,
                            ObjShadowListener, NULL);
   g_pObjShadowCastFilter = &g_ObjShadowCastFilter;
}

BOOL ObjShadowPropAnyObjs(void)
{
   sPropertyObjIter iter;
   ObjID obj;
   g_pObjShadowProp->IterStart(&iter);
   if (g_pObjShadowProp->IterNext(&iter, &obj))
   {
      g_pObjShadowProp->IterStop(&iter);
      return TRUE;
   }
   g_pObjShadowProp->IterStop(&iter);
   return FALSE;
}

void ObjShadowCastIgnoreObj(ObjID obj)
{
   g_ObjShadowCastFilter.m_IgnoreObj = obj;
}

sPropertyDesc statshad_render_desc =
{
   "StatShad",
   0,      // flags
   NULL,   // constraints
   1,0,    // version
   {
      "Renderer",
      "Force Static Shadow"
   }
};

IBoolProperty *g_pStatShadowProp = NULL;

static void StatShadPropInit(void)
{
   g_pStatShadowProp = CreateBoolProperty(&statshad_render_desc, OBJSHAD_IMP);
}



////////////////////////////////////////////////////////////
// RENDER ALPHA PROPERTY
//

#define ALPHA_IMP  kPropertyImplDense

sPropertyDesc alpha_ref_render_desc =
{
   PROP_ALPHAREF_NAME,
   0,      // flags
   NULL,   // constraints
   1,0,    // version
   {
      "Renderer",
      "Alpha Test Threshold"
   }
};

sPropertyDesc alpha_render_desc =
{
   PROP_ALPHA_NAME,
   0,      // flags
   NULL,   // constraints
   1,0,    // version
   {
      "Renderer",
      "Transparency (alpha)"
   }
};

IFloatProperty *gAlphaRenderProp;
IFloatProperty *gAlphaRefRenderProp;
static char alpha_ui_name[64];

static void AlphaRenderPropInit(void)
{
   if (config_get_raw("transparent_property_name", alpha_ui_name, sizeof(alpha_ui_name)) && alpha_ui_name[0])
      alpha_render_desc.ui.friendly_name = alpha_ui_name;

   gAlphaRenderProp = CreateFloatProperty(&alpha_render_desc, ALPHA_IMP);
   gAlphaRefRenderProp = CreateFloatProperty(&alpha_ref_render_desc, ALPHA_IMP);
}

////////////////////////////////////////////////////////////
// SELF-ILLUMINATION PROPERTY
//

#define SELF_ILLUM_IMP  kPropertyImplVerySparse

sPropertyDesc self_illum_render_desc =
{
   PROP_SELF_ILLUM_NAME,
   0,      // flags
   NULL,   // constraints
   1,0,    // version
   {
      "Renderer",
      "Self Illumination"
   },
};

IFloatProperty *g_pSelfIlluminationProp;
static void SelfIllumPropInit(void)
{
   g_pSelfIlluminationProp = CreateFloatProperty(&self_illum_render_desc, SELF_ILLUM_IMP);
}

////////////////////////////////////////////////////////////
// RENDER TYPE PROPERTY
//

static sPropertyDesc rTypePropDesc =
{
   PROP_RENDER_TYPE_NAME,
   0,  // flags
   NULL, // constraints
   0, 0, // Version
   { "Renderer", "Render Type" }, // ui strings
};

//
// Render type sdesc
//
static char* rend_type_strings[] =
{
   "Normal",
   "Not Rendered",
   "Unlit",
   "Editor Only",
   "Corona Only",
};

#define NUM_REND_STRINGS (sizeof(rend_type_strings)/sizeof(rend_type_strings[0]))

#define RENDTYPE_TYPENAME "tRendType"

static sFieldDesc rendtype_field[] =
{
   { "", kFieldTypeEnum, sizeof(int), 0, kFieldFlagUnsigned, 0, NUM_REND_STRINGS, NUM_REND_STRINGS, rend_type_strings },
};

static sStructDesc rendtype_sdesc =
{
   RENDTYPE_TYPENAME,
   sizeof(int),
   kStructFlagNone,
   sizeof(rendtype_field)/sizeof(rendtype_field[0]),
   rendtype_field,
};

static sPropertyTypeDesc rendtype_tdesc =
{
   RENDTYPE_TYPENAME,
   sizeof(int),
};

#define RTYPE_IMPL kPropertyImplHash

IIntProperty* RenderTypeProp = NULL;

eRenderType ObjRenderType(ObjID obj)
{
   Assert_(RenderTypeProp);
   eRenderType result = kRenderNormally;
   RenderTypeProp->Get(obj,&result);
   return result;
}

BOOL ObjRenderUnlit(ObjID obj)
{
   return ObjRenderType(obj) == kRenderUnlit || ObjRenderType(obj) == kRenderCoronaOnly;
}

void ObjSetRenderType(ObjID obj,eRenderType type)
{
   Assert_(RenderTypeProp);
   RenderTypeProp->Set(obj,type);
}

static void RendTypePropInit()
{
   AutoAppIPtr_(StructDescTools,pTools);
   pTools->Register(&rendtype_sdesc);
   RenderTypeProp = CreateIntegralProperty(&rTypePropDesc,&rendtype_tdesc,RTYPE_IMPL);
}

////////////////////////////////////////////////////////////
// RENDER ORDER PROPERTY
//

static sPropertyDesc renderOrderPropDesc =
{
   "RenderOrder",
   0,  // flags
   NULL, // constraints
   0, 0, // Version
   { "Renderer", "Render Order" }, // ui strings
};

static char* render_order_pass_strings[] =
{
   "Pre Opaque 1 (first)",
   "Pre Opaque 2",
   "Pre Opaque 3",
   "Pre Opaque 4",
   "Post Opaque 1 (first)",
   "Post Opaque 2",
   "Post Opaque 3",
   "Post Opaque 4",
};

static char* render_order_flag_strings[] =
{
   "No Z-Write",
};

#define RENDORDER_TYPENAME "tRendOrder"

static sFieldDesc renderorder_fields[] =
{
   { "Pass", kFieldTypeEnum, FieldLocation(sRenderOrder, pass), kFieldFlagNone, -4, 4, 8, render_order_pass_strings },
   { "Flags", kFieldTypeBits, FieldLocation(sRenderOrder, flags), kFieldFlagUnsigned, 0, 1, 1, render_order_flag_strings },
};

static sStructDesc renderorder_sdesc =
{
   RENDORDER_TYPENAME,
   sizeof(sRenderOrder),
   kStructFlagNone,
   sizeof(renderorder_fields)/sizeof(renderorder_fields[0]),
   renderorder_fields,
};

static sPropertyTypeDesc renderorder_tdesc =
{
   RENDORDER_TYPENAME,
   sizeof(sRenderOrder),
};

IIntProperty* g_pRenderOrderProp = NULL;

static void RenderOrderPropInit()
{
   AutoAppIPtr_(StructDescTools,pTools);
   pTools->Register(&renderorder_sdesc);
   g_pRenderOrderProp = CreateIntegralProperty(&renderOrderPropDesc,&renderorder_tdesc,kPropertyImplVerySparse);
}

////////////////////////////////////////////////////////////
// BLEND MODE PROPERTY
//

static sPropertyDesc blendModePropDesc =
{
   "BlendMode",
   0,  // flags
   NULL, // constraints
   0, 0, // Version
   { "Renderer", "Alpha Blend Mode" }, // ui strings
};

static char* blend_mode_strings[] =
{
   "Normal",
   "Add",
   "Multiply Dest",
   "Multiply Dest and Add",
   "Multiply Inv Dest",
   "Multiply Inv Dest and Add",
   "Multiply Dest 2X",
};

#define NUM_BLEND_MODE_STRINGS (sizeof(blend_mode_strings)/sizeof(blend_mode_strings[0]))

#define BLENDMODE_TYPENAME "tBlendMode"

static sFieldDesc blendmode_field[] =
{
   { "", kFieldTypeEnum, sizeof(int), 0, kFieldFlagUnsigned, 0, NUM_BLEND_MODE_STRINGS, NUM_BLEND_MODE_STRINGS, blend_mode_strings },
};

static sStructDesc blendmode_sdesc =
{
   BLENDMODE_TYPENAME,
   sizeof(int),
   kStructFlagNone,
   sizeof(blendmode_field)/sizeof(blendmode_field[0]),
   blendmode_field,
};

static sPropertyTypeDesc blendmode_tdesc =
{
   BLENDMODE_TYPENAME,
   sizeof(int),
};

IIntProperty* g_pBlendModeProp = NULL;

static void BlendModePropInit()
{
   AutoAppIPtr_(StructDescTools,pTools);
   pTools->Register(&blendmode_sdesc);
   g_pBlendModeProp = CreateIntegralProperty(&blendModePropDesc,&blendmode_tdesc,kPropertyImplDense);
}

////////////////////////////////////////////////////////////
// BITMAP COLOR PROPERTY
//

static sPropertyDesc bitmapColorPropDesc =
{
   "BitmapColor",
   0,  // flags
   NULL, // constraints
   0, 0, // Version
   { "Renderer", "Bitmap Color" }, // ui strings
};

#define BITMAPCOLOR_TYPENAME "tBitmapColor"

static sFieldDesc bitmapcolor_field[] =
{
   { "", kFieldTypeRGBA, sizeof(int), 0, kFieldFlagPackedNormal },
};

static sStructDesc bitmapcolor_sdesc =
{
   BITMAPCOLOR_TYPENAME,
   sizeof(int),
   kStructFlagNone,
   sizeof(bitmapcolor_field)/sizeof(bitmapcolor_field[0]),
   bitmapcolor_field,
};

static sPropertyTypeDesc bitmapcolor_tdesc =
{
   BITMAPCOLOR_TYPENAME,
   sizeof(int),
};

IIntProperty *g_pBitmapColorProp = NULL;

static void BitmapColorPropInit()
{
   AutoAppIPtr_(StructDescTools,pTools);
   pTools->Register(&bitmapcolor_sdesc);
   g_pBitmapColorProp = CreateIntegralProperty(&bitmapColorPropDesc,&bitmapcolor_tdesc,kPropertyImplVerySparse);
}

////////////////////////////////////////////////////////////
// BITMAP WORLDSPACE PROPERTY
//

#undef  INTERFACE
#define INTERFACE IBitmapWorldspaceProperty

DECLARE_PROPERTY_INTERFACE(IBitmapWorldspaceProperty)
{
   DECLARE_UNKNOWN_PURE();
   DECLARE_PROPERTY_PURE();
   DECLARE_PROPERTY_ACCESSORS(sBitmapWorldspace *);
};

static sPropertyDesc g_BitmapWorldspaceDesc
= {
   "BitmapWorld",
   0,           // flags
   NULL,        // constraints
   1, 0,        // version
   { "Renderer", "Bitmap Worldspace", "bitmap not always facing camera" },
   kPropertyChangeLocally,
};

class cBitmapWorldspaceOps : public cClassDataOps<sBitmapWorldspace>
{
};

class cBitmapWorldspaceStore : public cHashPropertyStore<cBitmapWorldspaceOps>
{
};

typedef cSpecificProperty<IBitmapWorldspaceProperty,
   &IID_IBitmapWorldspaceProperty, sBitmapWorldspace *,
   cBitmapWorldspaceStore> cBaseBitmapWorldspaceProperty;

static void UpdateObjBrush(ObjID obj)
{
   mxs_vector Scale;
   mx_mk_vec(&Scale, 0, 0, 0);
   editobjUpdateBrushFromObjScale(obj, &Scale);
   mx_mk_vec(&Scale, 1, 1, 1);
   editobjUpdateBrushFromObjScale(obj, &Scale);
}

class cBitmapWorldspaceProperty : public cBaseBitmapWorldspaceProperty
{
public:
   cBitmapWorldspaceProperty(const sPropertyDesc *desc)
      : cBaseBitmapWorldspaceProperty(desc)
   {
   }

   STANDARD_DESCRIBE_TYPE(cBitmapWorldspaceProperty);

   // In the editor we want changes to this property to force updates
   // of object brushes, since this property is sort of acting as a
   // scale.
#ifdef EDITOR
   void OnListenMsg(ePropertyListenMsg type, ObjID obj, uPropListenerValue val)
   {
      cBaseBitmapWorldspaceProperty::OnListenMsg(type, obj, val);

      if (type & kListenPropLoad)
         return;

      if (type & (kListenPropModify|kListenPropUnset)) {
         if (OBJ_IS_CONCRETE(obj)) {
            UpdateObjBrush(obj);
         } else {
            IObjectQuery* query = mpDonors->GetAllHeirs(obj, kObjectConcrete);
            for (; !query->Done(); query->Next()) {
               UpdateObjBrush(query->Object());
            }
            SafeRelease(query);
         }
         vm_redraw_from_camera();
      }
   }
#endif // EDITOR

protected:
   void CreateEditor();
};


static char* g_aBitmapWorldspaceFlagNames[] =
{
   "Double sided",
   "Flip backside UV",
   "Lit",
   "Face camera (axial)",
   "No UV Tiling",
};

static sFieldDesc g_aBitmapWorldspaceFieldDesc[] =
{
   { "x size (feet)", kFieldTypeFloat,
     FieldLocation(sBitmapWorldspace, m_fXSize) },
   { "y size (feet)", kFieldTypeFloat,
     FieldLocation(sBitmapWorldspace, m_fYSize) },
   { "x feet per tile", kFieldTypeFloat,
     FieldLocation(sBitmapWorldspace, m_fXFeetPerTile) },
   { "y feet per tile", kFieldTypeFloat,
     FieldLocation(sBitmapWorldspace, m_fYFeetPerTile) },
   { "Flags", kFieldTypeBits,
     FieldLocation(sBitmapWorldspace, m_iFlags), FullFieldNames(g_aBitmapWorldspaceFlagNames) },
   { "Axial Fade", kFieldTypeFloat,
     FieldLocation(sBitmapWorldspace, m_fAxialFade) },
};

static sStructDesc g_BitmapWorldspaceStructDesc
= StructDescBuild(cBitmapWorldspaceProperty, kStructFlagNone,
                  g_aBitmapWorldspaceFieldDesc);

void cBitmapWorldspaceProperty::CreateEditor()
{
   AutoAppIPtr(StructDescTools);
   pStructDescTools->Register(&g_BitmapWorldspaceStructDesc);
   cPropertyBase::CreateEditor(this);
}

IBitmapWorldspaceProperty *g_pBitmapWorldspaceProperty;

static void BitmapWorldspacePropInit()
{
   AutoAppIPtr_(StructDescTools, pTools);
   pTools->Register(&g_BitmapWorldspaceStructDesc);
   g_pBitmapWorldspaceProperty
      = new cBitmapWorldspaceProperty(&g_BitmapWorldspaceDesc);
}

BOOL ObjBitmapWorldspace(ObjID obj, sBitmapWorldspace **ppBWS)
{
   return g_pBitmapWorldspaceProperty->Get(obj, ppBWS);
}


////////////////////////////////////////////////////////////
// BITMAP ANIMATION PROPERTY
//

static sPropertyDesc baPropDesc =
{
   PROP_BITMAP_ANIMATION_NAME,
   kPropertyInstantiate,
   NULL, // constraints
   0, 0, // Version
   { "Renderer", "Bitmap Animation" }, // ui strings
};

static char* bitmap_flags[] =
{
   "Kill on completion",
};

#define BA_TYPENAME "tBitmapAnimationType"

static sFieldDesc ba_field[] =
{
   { "Flags", kFieldTypeBits, sizeof(int), 0, FullFieldNames(bitmap_flags) },
};

static sStructDesc ba_sdesc =
{
   BA_TYPENAME,
   sizeof(int),
   kStructFlagNone,
   sizeof(ba_field)/sizeof(ba_field[0]),
   ba_field,
};

static sPropertyTypeDesc ba_tdesc =
{
   BA_TYPENAME,
   sizeof(int),
};

#define BA_IMPL kPropertyImplHash

static IIntProperty* BitmapFlagsProp = NULL;

BitmapFlags ObjBitmapFlags(ObjID obj)
{
   Assert_(BitmapFlagsProp);
   BitmapFlags result = 0;
   BitmapFlagsProp->Get(obj,&result);
   return result;
}

////////////////////////////////////////////////////////////
// CAMERA OVERLAY PROPERTY
//

static sPropertyDesc g_CamOverlayDesc =
{
   "CameraOverlay",
   0,           // flags
   NULL,        // constraints
   0, 0,        // version
   { "Renderer", "Camera Overlay" },
   kPropertyChangeLocally,
};

static char *cam_overlay_scale_strings[] =
{
   "Scale to fit screen",
   "Fit 4:3, mask w. color",
   "Fit 4:3, mask w. edge",
   "Crop 16:9, mask w. color",
   "Crop 16:9, mask w. edge",
};

static sFieldDesc g_aCamOverlayFieldDesc[] =
{
   { "Active", kFieldTypeBool, FieldLocation(sCamOverlayProp, active) },
   { "Bitmap scale mode", kFieldTypeEnum, FieldLocation(sCamOverlayProp, scaleMode), kFieldFlagNone, 0, 5, 5, cam_overlay_scale_strings },
   { "Filter color", kFieldTypeRGBA, FieldLocation(sCamOverlayProp, filterColor) },
   { "Alpha", kFieldTypeInt, FieldLocation(sCamOverlayProp, filterColor.a), kFieldFlagUnsigned },
   { "Mask color", kFieldTypeRGBA, FieldLocation(sCamOverlayProp, maskColor) },
   { "Bitmap name", kFieldTypeString, FieldLocation(sCamOverlayProp, bitmapName) },
   { "Ani frame time (ms)", kFieldTypeInt, FieldLocation(sCamOverlayProp, aniFrameTime) },
};

static sStructDesc g_CamOverlayStructDesc = StructDescBuild(sCamOverlayProp, kStructFlagNone, g_aCamOverlayFieldDesc);

class cCamOvlOps : public cClassDataOps<sCamOverlayProp>
{
public:
   STDMETHOD_(sDatum, New)()
   {
      sCamOverlayProp *pProp = new sCamOverlayProp;
      if (mFlags & kZeroMemory)
      {
         memset(pProp, 0, sizeof(*pProp));
         pProp->active = TRUE;
         pProp->filterColor.a = 255;
         pProp->filterColor.r = 255;
         pProp->filterColor.g = 255;
         pProp->filterColor.b = 255;
         pProp->maskColor.a = 255;
         pProp->cachedBitmap = -1;
      }
      return pProp;
   }
};

class cCamOvlStore : public cHashPropertyStore<cCamOvlOps>
{
};

typedef cSpecificProperty<ICamOverlayProperty, &IID_ICamOverlayProperty, sCamOverlayProp *, cCamOvlStore> cBaseCamOvlProperty;

class cCamOvlProperty : public cBaseCamOvlProperty
{
public:
   cCamOvlProperty()
      : cBaseCamOvlProperty(&g_CamOverlayDesc)
   {
   }

   STANDARD_DESCRIBE_TYPE(cCamOvlProperty);

   void OnListenMsg(ePropertyListenMsg type, ObjID obj, uPropListenerValue val)
   {
      cBaseCamOvlProperty::OnListenMsg(type, obj, val);
      if (type & (kListenPropModify | kListenPropSet | kListenPropLoad))
         ((sCamOverlayProp *)val.ptrval)->cachedBitmap = -1;
   }

protected:
   void CreateEditor()
   {
      AutoAppIPtr_(StructDescTools, pTools);
      pTools->Register(&g_CamOverlayStructDesc);
      cPropertyBase::CreateEditor(this);
   }
};

ICamOverlayProperty *g_pCamOverlayProp = NULL;

static void CamOverlayPropInit()
{
   AutoAppIPtr_(StructDescTools, pTools);
   pTools->Register(&g_CamOverlayStructDesc);
   g_pCamOverlayProp = new cCamOvlProperty;
}

////////////////////////////////////////////////////////////
// DISTANCE ALPHA PROPERTY
//

struct sDistAlphaProp
{
   float nearDist;
   float farDist;
   float nearAlpha;
   float farAlpha;
   int falloff;
   ObjID animLight;
};

#undef  INTERFACE
#define INTERFACE IDistAlphaProperty

DECLARE_PROPERTY_INTERFACE(IDistAlphaProperty)
{
   DECLARE_UNKNOWN_PURE();
   DECLARE_PROPERTY_PURE();
   DECLARE_PROPERTY_ACCESSORS(sDistAlphaProp *);
};

static sPropertyDesc g_DistAlphaDesc =
{
   "DistAlpha",
   0,           // flags
   NULL,        // constraints
   0, 0,        // version
   { "Renderer", "Distance Alpha" },
};

static char *dist_alpha_falloff_strings[] =
{
   "Linear",
   "Smoother at Near",
   "Smoother at Far",
};

static sFieldDesc g_aDistAlphaFieldDesc[] =
{
   { "Near Alpha", kFieldTypeFloat, FieldLocation(sDistAlphaProp, nearAlpha) },
   { "Far Alpha", kFieldTypeFloat, FieldLocation(sDistAlphaProp, farAlpha) },
   { "Near Distance", kFieldTypeFloat, FieldLocation(sDistAlphaProp, nearDist) },
   { "Far Distance", kFieldTypeFloat, FieldLocation(sDistAlphaProp, farDist) },
   { "Falloff Type", kFieldTypeEnum, FieldLocation(sDistAlphaProp, falloff), kFieldFlagNone, 0, 3, 3, dist_alpha_falloff_strings },
   { "Anim Light", kFieldTypeInt, FieldLocation(sDistAlphaProp, animLight) },
};

static sStructDesc g_DistAlphaStructDesc = StructDescBuild(sDistAlphaProp, kStructFlagNone, g_aDistAlphaFieldDesc);

#define DIST_ALPHA_OBJ_WORDS 256
static ulong g_aDistAlphaObjs[DIST_ALPHA_OBJ_WORDS];

class cDistAlphaOps : public cClassDataOps<sDistAlphaProp>
{
public:
   STDMETHOD(Read)(sDatum *dat, IDataOpsFile *file, int version)
   {
      HRESULT result = cClassDataOps<sDistAlphaProp>::Read(dat, file, version);
      if (FAILED(result))
         return result;
      sDistAlphaProp *pProp = (sDistAlphaProp *)dat->value;
      if (pProp->animLight > 0)
         pProp->animLight = ObjRemapOnLoad(pProp->animLight);
      return result;
   }
};

class cDistAlphaStore : public cHashPropertyStore<cDistAlphaOps>
{
};

typedef cSpecificProperty<IDistAlphaProperty, &IID_IDistAlphaProperty, sDistAlphaProp *, cDistAlphaStore> cBaseDistAlphaProperty;

class cDistAlphaProperty : public cBaseDistAlphaProperty
{
public:
   cDistAlphaProperty()
      : cBaseDistAlphaProperty(&g_DistAlphaDesc)
   {
      SetRebuildConcretes(TRUE);
   }

   STANDARD_DESCRIBE_TYPE(cDistAlphaProperty);

   void OnListenMsg(ePropertyListenMsg type, ObjID obj, uPropListenerValue val)
   {
      if (obj > 0)
      {
         if (type & kListenPropRebuildConcrete)
         {
            if (type & kListenPropRebuildConcreteRelevant)
               g_aDistAlphaObjs[obj / 32] |= 1 << (obj & 31);
            else
               g_aDistAlphaObjs[obj / 32] &= ~(1 << (obj & 31));
         }
         else if (type & (kListenPropSet | kListenPropLoad))
            g_aDistAlphaObjs[obj / 32] |= 1 << (obj & 31);
         else if (type & kListenPropUnset)
            g_aDistAlphaObjs[obj / 32] &= ~(1 << (obj & 31));
      }
      cBaseDistAlphaProperty::OnListenMsg(type, obj, val);
   }

protected:
   void CreateEditor()
   {
      AutoAppIPtr_(StructDescTools, pTools);
      pTools->Register(&g_DistAlphaStructDesc);
      cPropertyBase::CreateEditor(this);
   }
};

IDistAlphaProperty *g_pDistAlphaProp = NULL;

static void DistAlphaPropInit()
{
   AutoAppIPtr_(StructDescTools, pTools);
   pTools->Register(&g_DistAlphaStructDesc);
   g_pDistAlphaProp = new cDistAlphaProperty;
}

EXTERN Position g_RenderCameraPos;

BOOL ObjHasDistAlpha(ObjID obj)
{
   if (obj > 0)
      return (g_aDistAlphaObjs[obj / 32] & (1 << (obj & 31))) != 0;
   sDistAlphaProp *pProp = NULL;
   return g_pDistAlphaProp->Get(obj, &pProp) != 0;
}

BOOL ObjApplyDistAlpha(ObjID obj, float *pAlpha)
{
   ObjPos *pPos;
   mxs_vector delta;
   float dist, alpha;
   ObjID light;

   if (obj > 0 && !(g_aDistAlphaObjs[obj / 32] & (1 << (obj & 31))))
      return FALSE;
   sDistAlphaProp *pTmp = NULL;
   sDistAlphaProp *pProp = g_pDistAlphaProp->Get(obj, &pTmp) ? pTmp : NULL;
   if (!pProp)
      return FALSE;
   pPos = ObjPosGet(obj);
   if (!pPos)
      return FALSE;

   mx_sub_vec(&delta, &pPos->loc.vec, &g_RenderCameraPos.loc.vec);
   dist = mx_mag_vec(&delta);
   if (dist <= pProp->nearDist)
      alpha = pProp->nearAlpha;
   else if (dist >= pProp->farDist)
      alpha = pProp->farAlpha;
   else
   {
      float frac = (pProp->farDist > pProp->nearDist) ? (dist - pProp->nearDist) / (pProp->farDist - pProp->nearDist) : 0.0f;
      if (pProp->falloff)
         frac = (pProp->falloff == 1) ? frac * frac : sqrt(frac);
      alpha = (pProp->farAlpha - pProp->nearAlpha) * frac + pProp->nearAlpha;
   }
   *pAlpha *= alpha;

   light = pProp->animLight;
   if (light)
   {
      if (light < 0)
      {
         ObjID attach;
         ObjGetDetailAttachment(obj, &attach, NULL);
         if (attach > 0)
            light = attach;
      }
      if (light > 0)
      {
         sAnimLightProp *pLight;
         if (g_AnimLightProp->Get(light, &pLight))
            *pAlpha *= pLight->animation.brightness / pLight->animation.max_brightness;
      }
   }
   return TRUE;
}

////////////////////////////////////////////////////////////
// MODEL LOD PROPERTY
//

struct sModelLodProp
{
   char lod0Model[16];
   char lod1Model[16];
   char lod2Model[16];
   float lod01Dist;
   float lod12Dist;
};

#define MODEL_LOD_DEFAULT_01_DIST 40.0
#define MODEL_LOD_DEFAULT_12_DIST 70.0

#undef  INTERFACE
#define INTERFACE IModelLodProperty

DECLARE_PROPERTY_INTERFACE(IModelLodProperty)
{
   DECLARE_UNKNOWN_PURE();
   DECLARE_PROPERTY_PURE();
   DECLARE_PROPERTY_ACCESSORS(sModelLodProp *);
};

static sPropertyDesc g_ModelLodDesc =
{
   "ModelLOD",
   0,           // flags
   NULL,        // constraints
   0, 0,        // version
   { "Shape", "Model LOD" },
};

static sPropertyDesc g_ModelLodStateDesc =
{
   "ModelLODState",
   kPropertyNoInherit|kPropertyConcrete|kPropertyTransient|kPropertyInstantiate|kPropertyNoEdit,
   NULL,        // constraints
   0, 0,        // version
   { "Shape", "Model LOD State" },
   kPropertyChangeLocally,
};

static sFieldDesc g_aModelLodFieldDesc[] =
{
   { "LOD 0 Model", kFieldTypeString, FieldLocation(sModelLodProp, lod0Model) },
   { "LOD 1 Model", kFieldTypeString, FieldLocation(sModelLodProp, lod1Model) },
   { "LOD 2 Model", kFieldTypeString, FieldLocation(sModelLodProp, lod2Model) },
   { "LOD 0->1 Dist", kFieldTypeFloat, FieldLocation(sModelLodProp, lod01Dist) },
   { "LOD 1->2 Dist", kFieldTypeFloat, FieldLocation(sModelLodProp, lod12Dist) },
};

static sStructDesc g_ModelLodStructDesc = StructDescBuild(sModelLodProp, kStructFlagNone, g_aModelLodFieldDesc);

#define MODEL_LOD_OBJ_WORDS 256
static ulong g_aModelLodObjs[MODEL_LOD_OBJ_WORDS];

class cModelLodOps : public cClassDataOps<sModelLodProp>
{
public:
   STDMETHOD_(sDatum, New)()
   {
      sModelLodProp *pProp = new sModelLodProp;
      memset(pProp, 0, sizeof(*pProp));
      pProp->lod01Dist = MODEL_LOD_DEFAULT_01_DIST;
      pProp->lod12Dist = MODEL_LOD_DEFAULT_12_DIST;
      return pProp;
   }
};

class cModelLodStore : public cHashPropertyStore<cModelLodOps>
{
};

typedef cSpecificProperty<IModelLodProperty, &IID_IModelLodProperty, sModelLodProp *, cModelLodStore> cBaseModelLodProperty;

class cModelLodProperty : public cBaseModelLodProperty
{
public:
   cModelLodProperty()
      : cBaseModelLodProperty(&g_ModelLodDesc)
   {
      SetRebuildConcretes(TRUE);
   }

   STANDARD_DESCRIBE_TYPE(cModelLodProperty);

   void OnListenMsg(ePropertyListenMsg type, ObjID obj, uPropListenerValue val)
   {
      if (obj > 0)
      {
         if (type & kListenPropRebuildConcrete)
         {
            if (type & kListenPropRebuildConcreteRelevant)
               g_aModelLodObjs[obj / 32] |= 1 << (obj & 31);
            else
               g_aModelLodObjs[obj / 32] &= ~(1 << (obj & 31));
         }
         else if (type & (kListenPropSet | kListenPropLoad))
            g_aModelLodObjs[obj / 32] |= 1 << (obj & 31);
         else if (type & kListenPropUnset)
            g_aModelLodObjs[obj / 32] &= ~(1 << (obj & 31));
      }
      cBaseModelLodProperty::OnListenMsg(type, obj, val);
   }

protected:
   void CreateEditor()
   {
      AutoAppIPtr_(StructDescTools, pTools);
      pTools->Register(&g_ModelLodStructDesc);
      cPropertyBase::CreateEditor(this);
   }
};

class cModelLodStateProp : public cGenericIntProperty
{
public:
   cModelLodStateProp(const sPropertyDesc *desc)
      : cGenericIntProperty(desc, kPropertyImplVeryDense)
   {
   }

   void OnListenMsg(ePropertyListenMsg msg, ObjID obj, uPropListenerValue val)
   {
      cGenericIntProperty::OnListenMsg(msg, obj, val);
      if (msg & (kListenPropModify | kListenPropSet | kListenPropUnset))
         ObjUpdateDetailAttachments(obj);
   }
};

IModelLodProperty *g_pModelLodProp = NULL;
IIntProperty *g_pModelLodStateProp = NULL;

static void ModelLodPropInit()
{
   AutoAppIPtr_(StructDescTools, pTools);
   pTools->Register(&g_ModelLodStructDesc);
   g_pModelLodProp = new cModelLodProperty;
   g_pModelLodStateProp = new cModelLodStateProp(&g_ModelLodStateDesc);
}


void ObjUpdateModelLod(ObjID obj)
{
   float d;

   if (obj <= 0)
      return;
   if (!(g_aModelLodObjs[obj / 32] & (1 << (obj & 31))))
      return;

   sModelLodProp *pLod = NULL;
   sModelLodProp *pProp = g_pModelLodProp->Get(obj, &pLod) ? pLod : NULL;
   if (!pProp)
      return;

   Position *pPos = ObjPosGet(obj);
   if (!pPos)
      return;
   if (!pProp->lod0Model[0] || !pProp->lod1Model[0])
      return;

   float dist2 = mx_dist2_vec(&g_RenderCameraPos.loc.vec, &pPos->loc.vec);
   int state;
   if (!g_pModelLodStateProp->Get(obj, &state))
      state = -1;

   // switch back only once 3 units inside the threshold, so objects don't flicker between models
   int newState = state;
   float limit;
   switch (state)
   {
      case 0:
         limit = pProp->lod01Dist * pProp->lod01Dist * g_fModelLodDistFactor2;
         if (dist2 > limit)
         {
            if (pProp->lod2Model[0])
            {
               limit = pProp->lod12Dist * pProp->lod12Dist * g_fModelLodDistFactor2;
               newState = (dist2 > limit) ? 2 : 1;
            }
            else
               newState = 1;
         }
         break;

      case 1:
      {
         if (pProp->lod2Model[0])
         {
            limit = pProp->lod12Dist * pProp->lod12Dist * g_fModelLodDistFactor2;
            if (dist2 > limit)
            {
               newState = 2;
               break;
            }
         }
         d = pProp->lod01Dist - 3.0;
         limit = d * d * g_fModelLodDistFactor2;
         if (dist2 < limit)
            newState = 0;
         break;
      }

      default:
         if (!pProp->lod2Model[0])
         {
            limit = pProp->lod01Dist * pProp->lod01Dist * g_fModelLodDistFactor2;
            newState = (dist2 < limit) ? 0 : 1;
         }
         else
         {
            d = pProp->lod12Dist - 3.0;
            limit = d * d * g_fModelLodDistFactor2;
            if (dist2 < limit)
            {
               limit = pProp->lod01Dist * pProp->lod01Dist * g_fModelLodDistFactor2;
               newState = (dist2 < limit) ? 0 : 1;
            }
            else if (state < 0)
               newState = 0;
         }
         break;
   }

   if (g_bModelLodForceLow && newState == 0)
      newState = 1;

   if (newState != state)
   {
      g_pModelLodStateProp->Set(obj, newState);
      ObjSetModelName(obj, (&pProp->lod0Model)[newState]);
   }
}

static void BitmapAnimationPropInit()
{
   AutoAppIPtr_(StructDescTools,pTools);
   pTools->Register(&ba_sdesc);
   BitmapFlagsProp = CreateIntegralProperty(&baPropDesc,&ba_tdesc,BA_IMPL);
}

EXTERN BOOL rendobj_bitmap_retire(ObjID obj);
EXTERN void UpdateBitmapAnimations(int time)
{
   sPropertyObjIter iter;
   ObjID obj;
   BitmapFlags flags;

   BitmapFlagsProp->IterStart(&iter);
   while (BitmapFlagsProp->IterNextValue(&iter, &obj, &flags))
   {
      if (OBJ_IS_CONCRETE(obj) && (flags & kKillOnComplete))
      {
         FrameAnimationConfig *cfg = ObjGetFrameAnimationConfig(obj);
         if (cfg && cfg->clamp && !cfg->bounce) // kill on wrap is set
            if (rendobj_bitmap_retire(obj))  // and we can detect the case
            {
#ifdef NEW_NETWORK_ENABLED
               AutoAppIPtr(ObjectNetworking);
               // In multiplayer, all of the machines will be running this
               // destroy in parallel; only the object's owner should actually
               // destroy it.
               if (!pObjectNetworking->ObjIsProxy(obj))
                  DestroyObject(obj);
#else
               DestroyObject(obj);
#endif
            }
      }
   }
   BitmapFlagsProp->IterStop(&iter);
}

////////////////////////////////////////////////////////////
// JOINT POSITIONS
//

class cJointPosOps : public cClassDataOps<sJointPos>
{
};

class cJointPosStore : public cSparseHashPropertyStore<cJointPosOps>
{

};

class cJointPosProperty : public cSpecificProperty<IJointPosProperty,&IID_IJointPosProperty,sJointPos*,cJointPosStore>
{
   typedef cSpecificProperty<IJointPosProperty,&IID_IJointPosProperty,sJointPos*,cJointPosStore> cParent;

public:
   cJointPosProperty(const sPropertyDesc* desc)
      : cParent(desc)
   {

   }

   STANDARD_DESCRIBE_TYPE(sJointPos);

};

// @TBD (justin 10-14-98): Currently, this property is being set locally
// on each machine. This isn't ideal -- we would like at least major
// changes to be reflected the same on all machines. However, this property
// is currently being changed for every tweq joint, every frame, causing
// huge numbers of network messages. We need to make this subtle, so that
// only real, important state changes get sent.
static sPropertyDesc jointPosPropDesc =
{
   PROP_JOINTPOS_TYPE_NAME,
   kPropertyNoInherit|kPropertyInstantiate,
   NULL, // constraints
   0,0, // version
   { "Shape", "Joint Positions" },
   kPropertyChangeLocally,
};

// structure descriptor fun
static sFieldDesc joint_fields [] =
{
   { "Joint 1", kFieldTypeFloat, FieldLocation(sJointPos,el[0]) },
   { "Joint 2", kFieldTypeFloat, FieldLocation(sJointPos,el[1]) },
   { "Joint 3", kFieldTypeFloat, FieldLocation(sJointPos,el[2]) },
   { "Joint 4", kFieldTypeFloat, FieldLocation(sJointPos,el[3]) },
   { "Joint 5", kFieldTypeFloat, FieldLocation(sJointPos,el[4]) },
   { "Joint 6", kFieldTypeFloat, FieldLocation(sJointPos,el[5]) }
};

static sStructDesc jointpos_struct = StructDescBuild(sJointPos,kStructFlagNone,joint_fields);

IJointPosProperty* JointPosProp = NULL;

BOOL JointPosPropInit(void)
{
   AutoAppIPtr_(StructDescTools,pTools);
   pTools->Register(&jointpos_struct);

   JointPosProp=new cJointPosProperty(&jointPosPropDesc);
   return TRUE;
}

static float null_parms[MAX_REND_JOINTS];

float *ObjJointPos(ObjID obj)
{
   Assert_(JointPosProp);
   float *result = null_parms;
   JointPosProp->Get(obj,(sJointPos **)&result);
   return result;
}

void ObjSetJointPos(ObjID obj, float *parms)
{
   Assert_(JointPosProp);
   JointPosProp->Set(obj,(sJointPos *)parms);
   // the default joint array is handed out by ObjJointPos; don't let a caller's edits stick to it
   if (parms == null_parms)
      memset(null_parms, 0, sizeof(null_parms));
}




IIntProperty *g_pIsInvisibleProperty = 0;
static sPropertyDesc _g_IsInvisibleProperty =
{
  "INVISIBLE",
  0,
  NULL, 0, 0,
  { "Renderer", "Invisible" },
   kPropertyChangeLocally,  // netflags
};


//////////////////
// init

void RenderPropsInit(void)
{
   RefProp = new cRefProp(&refPropDesc);
   RendTypePropInit();
   RenderOrderPropInit();
   BlendModePropInit();
   CamOverlayPropInit();
   DistAlphaPropInit();
   ModelLodPropInit();
   JointPosPropInit();
   AlphaRenderPropInit();
   SelfIllumPropInit();
   ObjShadPropInit();
   StatShadPropInit();
   ParticleGroupPropInit();
   FASPropInit();
   RendFlashPropInit();
   BitmapWorldspacePropInit();
   BitmapAnimationPropInit();
   BitmapColorPropInit();

   g_pIsInvisibleProperty = CreateIntProperty(&_g_IsInvisibleProperty,kPropertyImplSparse);
}

void RenderPropsReset(void)
{
   memset(g_aDistAlphaObjs, 0, sizeof(g_aDistAlphaObjs));
   memset(g_ObjShadowBits, 0, sizeof(g_ObjShadowBits));
   memset(g_aModelLodObjs, 0, sizeof(g_aModelLodObjs));
}

void RenderPropsShutdown(void)
{
   SafeRelease(g_pIsInvisibleProperty);
   SafeRelease(JointPosProp);
   SafeRelease(RenderTypeProp);
   SafeRelease(gAlphaRenderProp);
   SafeRelease(gAlphaRefRenderProp);
   SafeRelease(g_pBlendModeProp);
   SafeRelease(g_pRenderOrderProp);
   SafeRelease(g_pCamOverlayProp);
   SafeRelease(g_pModelLodProp);
   SafeRelease(g_pModelLodStateProp);
   SafeRelease(g_pDistAlphaProp);
   SafeRelease(g_pStatShadowProp);
   SafeRelease(g_pObjShadowProp);
   SafeRelease(g_pSelfIlluminationProp);
   ParticleGroupPropTerm();
   SafeRelease(BitmapFlagsProp);
   SafeRelease(g_pBitmapColorProp);
   FASPropShutdown();
   RendFlashPropShutdown();
}
