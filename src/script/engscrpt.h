/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

///////////////////////////////////////////////////////////////////////////////
// $Header: r:/t2repos/thief2/src/script/engscrpt.h,v 1.29 1998/08/11 14:12:29 mahk Exp $
//
//

#pragma once

#ifndef __ENGSCRPT_H
#define __ENGSCRPT_H

#include <scrptapi.h>
#include <scrptsrv.h>
#include <objscrt.h>

#include <objscrm.h>
#include <objscrpt.h>
#include <linkscpt.h>
#include <propscpt.h>
#include <pupscrpt.h>
#include <arscrp.h>
#include <arscrs.h>
#include <contscrs.h>
#include <contscrm.h>
#include <simscrm.h>
#include <antxscpt.h>
#include <datascrs.h>


///////////////////////////////////////////////////////////////////////////////
//
// UTILITIES
//

///////////////////////////////////////////////////////////////////////////////
//
// SERVICES
//

///////////////////////////////////////
//
// Debugging and other non-ship functions
//

DECLARE_SCRIPT_SERVICE(Debug, 0xd7)
{
   STDMETHOD (MPrint)(const string ref,
                      const string ref = NULL_STRING,
                      const string ref = NULL_STRING,
                      const string ref = NULL_STRING,
                      const string ref = NULL_STRING,
                      const string ref = NULL_STRING,
                      const string ref = NULL_STRING,
                      const string ref = NULL_STRING) PURE;

   STDMETHOD (Command)(const string ref,
                       const string ref = NULL_STRING,
                       const string ref = NULL_STRING,
                       const string ref = NULL_STRING,
                       const string ref = NULL_STRING,
                       const string ref = NULL_STRING,
                       const string ref = NULL_STRING,
                       const string ref = NULL_STRING) PURE;

   STDMETHOD (Break)() PURE;

   STDMETHOD (Log)(const string ref,
                   const string ref = NULL_STRING,
                   const string ref = NULL_STRING,
                   const string ref = NULL_STRING,
                   const string ref = NULL_STRING,
                   const string ref = NULL_STRING,
                   const string ref = NULL_STRING,
                   const string ref = NULL_STRING) PURE;
};

///////////////////////////////////////
//
// Engine configuration, display, fog, weather and raycasts
//

DECLARE_SCRIPT_SERVICE(Engine, 0x229)
{
   STDMETHOD_(BOOL, ConfigIsDefined)(const char *name) PURE;
   STDMETHOD_(BOOL, ConfigGetInt)(const char *name, int ref value) PURE;
   STDMETHOD_(BOOL, ConfigGetFloat)(const char *name, float ref value) PURE;
   STDMETHOD_(BOOL, ConfigGetRaw)(const char *name, string ref value) PURE;
   STDMETHOD_(float, BindingGetFloat)(const char *name) PURE;
   STDMETHOD_(BOOL, FindFileInPath)(const char *path_config_var, const char *filename, string ref fullname) PURE;
   STDMETHOD_(BOOL, IsRunningDX6)() PURE;
   STDMETHOD_(void, GetCanvasSize)(int ref width, int ref height) PURE;
   STDMETHOD_(float, GetAspectRatio)() PURE;
   STDMETHOD_(void, GetFog)(int ref r, int ref g, int ref b, float ref dist) PURE;
   STDMETHOD_(void, SetFog)(int r, int g, int b, float dist) PURE;
   STDMETHOD_(void, GetFogZone)(int iZone, int ref r, int ref g, int ref b, float ref dist) PURE;
   STDMETHOD_(void, SetFogZone)(int iZone, int r, int g, int b, float dist) PURE;
   STDMETHOD_(void, GetWeather)(int ref precip_type, float ref precip_freq, float ref precip_speed,
                                float ref vis_dist, float ref rend_radius, float ref alpha, float ref brightness,
                                float ref snow_jitter, float ref rain_len, float ref splash_freq,
                                float ref splash_radius, float ref splash_height, float ref splash_duration,
                                string ref texture, vector ref wind) PURE;
   STDMETHOD_(void, SetWeather)(int precip_type, float precip_freq, float precip_speed,
                                float vis_dist, float rend_radius, float alpha, float brightness,
                                float snow_jitter, float rain_len, float splash_freq,
                                float splash_radius, float splash_height, float splash_duration,
                                const char *texture, const vector ref wind) PURE;
   STDMETHOD_(BOOL, PortalRaycast)(const vector ref from, const vector ref to, vector ref hit_location) PURE;
   STDMETHOD_(int, ObjRaycast)(const vector ref from, const vector ref to, vector ref hit_location,
                               object ref hit_object, int ShortestOnly, int flags,
                               object ignore1, object ignore2) PURE;
   STDMETHOD_(void, SetEnvMapZone)(int iZone, const char *texname) PURE;
};

///////////////////////////////////////////////////////////////////////////////
//
// MESSAGES
//

///////////////////////////////////////////////////////////////////////////////
//
// Base scripts
//

/////////
// here is where we put headers for script stuff which will be part of the engine
// root script message map, but who have header/script stuff in their own header
#include <twqscrpt.h>  // IMPLEMENTS TweqComplete
#include <lockscpt.h>  // implements NowLocked, NowUnlocked
#include <sndscrpt.h>  // SoundDone and SchemaDone
#include <frobscrp.h>  // frob message maps
#include <keyscpt.h>   // implements the key service, no messages, though
#include <litscrpt.h>  // animated light control
#include <bodscrpt.h>
#include <quesscpt.h>  // quest data change messages

#ifdef SCRIPT

///////////////////////////////////////
//
// SCRIPT: EngineRootScript
//

////////////////////////////////////////
//
// Services
//

BEGIN_ROOT_SCRIPT(EngineRootScript)

   MESSAGE_DEFS:

      SCRIPT_DEFINE_MESSAGE_DEFAULT_(TweqComplete,sTweqMsg)
      SCRIPT_DEFINE_MESSAGE_DEFAULT(NowLocked)
      SCRIPT_DEFINE_MESSAGE_DEFAULT(NowUnlocked)
      SCRIPT_DEFINE_MESSAGE_DEFAULT_(SoundDone, sSoundDoneMsg)
      SCRIPT_DEFINE_MESSAGE_DEFAULT_(SchemaDone, sSchemaDoneMsg)
      SCRIPT_DEFINE_MESSAGE_DEFAULT_(QuestChange, sQuestMsg)
      SCRIPT_DEFINE_MESSAGE_DEFAULT_(Sim,sSimMsg)
      
      BODY_MESSAGE_DEFAULTS()
      OBJSYS_MESSAGE_DEFAULTS()
      FROB_MESSAGE_DEFINES()      
      CONTAINER_MESSAGE_DEFAULTS()

      SCRIPT_BEGIN_MESSAGE_MAP()
         SCRIPT_MSG_MAP_ENTRY(TweqComplete)
         SCRIPT_MSG_MAP_ENTRY(NowLocked)
         SCRIPT_MSG_MAP_ENTRY(NowUnlocked)
         SCRIPT_MSG_MAP_ENTRY(SoundDone)
         SCRIPT_MSG_MAP_ENTRY(SchemaDone)
         SCRIPT_MSG_MAP_ENTRY(QuestChange)
         SCRIPT_MSG_MAP_ENTRY(Sim)
  
         CONTAINER_MESSAGE_MAP_ENTRIES() 
         BODY_MESSAGE_MAP_ENTRIES()
         OBJSYS_MESSAGE_MAP_ENTRIES()
         FROB_MSG_MAP()
      SCRIPT_END_MESSAGE_MAP()

END_SCRIPT(EngineRootScript)

#endif

///////
// i think we want to have scripts which derive from EngRoot include here
// room script messages and message map - derives from the EngineRootScript
 

///////////////////////////////////////////////////////////////////////////////

#endif // __ENGSCRPT_H
