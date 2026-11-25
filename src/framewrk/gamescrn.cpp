/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

// $Header: r:/t2repos/thief2/src/framewrk/gamescrn.cpp,v 1.5 2000/02/19 13:16:17 toml Exp $
#include <gamescrn.h>
#include <scrnmode.h>
#include <family.h>
#include <dev2d.h>

EXTERN grs_mode_info g_DesktopModeInfo;
#include <memall.h>
#include <dbmem.h>   // must be last header! 

static sScrnMode gGameScrnMode = 
{
   kScrnModeAllValid,
   640, 480, 
   8, // will get auto-switched to 16 in hardware 
   kScrnModeFullScreen|kScrnMode2dDriver|kScrnMode3dDriver
};

//
// Set/Get screen mode 
//

const sScrnMode* GetGameScreenMode(void)
{
   return &gGameScrnMode; 
}

static tScrnConstraintFunc constrain = NULL; 

const sScrnMode* SetGameScreenMode(const sScrnMode* mode)
{
   sScrnMode* target = ScrnModeCopy(&gGameScrnMode,mode,mode->valid_fields); 
   ScrnModeValidate(target); 
   if (constrain)
      constrain(target); 

   gGameScrnMode.flags |= kScrnModePersistent;
   g_DesktopModeInfo.w = gGameScrnMode.w;
   g_DesktopModeInfo.h = gGameScrnMode.h;
   g_DesktopModeInfo.bitDepth = gGameScrnMode.bitdepth;
   g_DesktopModeInfo.flags = gGameScrnMode.flags;

   family_reload_water(); 
   return &gGameScrnMode; 
}


void ConstrainGameScreenMode(tScrnConstraintFunc func)
{
   constrain = func; 
}

