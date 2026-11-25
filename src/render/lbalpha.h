// Light-based transparency property data

#pragma once

#ifndef _LBALPHA_H_
#define _LBALPHA_H_

#include <property.h>
#include <litprop.h>

class cLightBasedAlpha
{
public:
   cLightBasedAlpha()
      : active(FALSE), minAlpha(0.0), maxAlpha(1.0), minLight(0), maxLight(100)
   {
   }

   BOOL active;
   float minAlpha;
   float maxAlpha;
   int minLight;
   int maxLight;
};

#undef  INTERFACE
#define INTERFACE ILightBasedAlphaProperty

DECLARE_PROPERTY_INTERFACE(ILightBasedAlphaProperty)
{
   DECLARE_UNKNOWN_PURE();
   DECLARE_PROPERTY_PURE();
   DECLARE_PROPERTY_ACCESSORS(cLightBasedAlpha *);
};

#endif // _LBALPHA_H_
