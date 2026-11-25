#pragma once
#ifndef __DRKSET_H
#define __DRKSET_H

#include <filevar.h>

struct sDarkSettingsVar
{
   BOOL bCustomMetaPropActionTargets;
   int reserved[7];
};

extern sFileVarDesc gDarkSettingsVarDesc;

class cDarkSettingsVar : public cFileVar<sDarkSettingsVar,&gDarkSettingsVarDesc>
{
   void Reset();
};

extern cDarkSettingsVar gDarkSettingsVar;

#endif
