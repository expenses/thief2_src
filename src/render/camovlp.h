/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

#pragma once

#ifndef __CAMOVLP_H
#define __CAMOVLP_H

#include <srgba.h>
#include <property.h>
#include <propface.h>

struct sCamOverlayProp
{
   BOOL active;
   int scaleMode;
   sRGBA filterColor;
   sRGBA maskColor;
   char bitmapName[16];
   int aniFrameTime;
   int cachedBitmap;
};

#undef  INTERFACE
#define INTERFACE ICamOverlayProperty

DECLARE_PROPERTY_INTERFACE(ICamOverlayProperty)
{
   DECLARE_UNKNOWN_PURE();
   DECLARE_PROPERTY_PURE();
   DECLARE_PROPERTY_ACCESSORS(sCamOverlayProp *);
};

extern ICamOverlayProperty *g_pCamOverlayProp;

#endif
