/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

///////////////////////////////////////////////////////////////////////////////
// $Header: r:/t2repos/thief2/src/script/engscrpt.cpp,v 1.8 1998/11/02 06:21:11 dc Exp $
//
//
//

#include <lg.h>
#include <mprintf.h>
#include <lglog.h>
#include <appagg.h>

#include <scrptapi.h>
#include <scrptsrv.h>

#include <command.h>

#include <engscrpt.h>
#include <config.h>
#include <cfgtool.h>
#include <gen_bind.h>
#include <scrnmode.h>
#include <dev2d.h>
#include <weather.h>
#include <wrtype.h>
#include <port.h>
#include <objcast.h>
#include <rendprop.h>
#include <missrend.h>

// must be last header
#include <dbmem.h>


///////////////////////////////////////////////////////////////////////////////
//
// Message implementations
//

///////////////////////////////////////////////////////////////////////////////
//
// CLASS: cDebugScrSrv
//

#ifdef PLAYTEST
EXTERN void hello_debugger(void);
#endif

DECLARE_SCRIPT_SERVICE_IMPL(cDebugScrSrv, Debug)
{
public:

   STDMETHOD (MPrint)(const string ref s1,
                      const string ref s2,
                      const string ref s3,
                      const string ref s4,
                      const string ref s5,
                      const string ref s6,
                      const string ref s7,
                      const string ref s8)
   {
#ifdef PLAYTEST
      mprintf("%s%s%s%s%s%s%s%s\n",
              (const char *)s1,
              (const char *)s2,
              (const char *)s3,
              (const char *)s4,
              (const char *)s5,
              (const char *)s6,
              (const char *)s7,
              (const char *)s8);
#endif
      return S_OK;
   }

   STDMETHOD (Command)(const string ref s1,
                      const string ref s2,
                      const string ref s3,
                      const string ref s4,
                      const string ref s5,
                      const string ref s6,
                      const string ref s7,
                      const string ref s8)
   {
      char buf[1024];
      sprintf(buf, "%s %s%s%s%s%s%s%s",
              (const char *)s1,
              (const char *)s2,
              (const char *)s3,
              (const char *)s4,
              (const char *)s5,
              (const char *)s6,
              (const char *)s7,
              (const char *)s8);
      CommandExecute(buf);
      return S_OK;
   }
   
   STDMETHOD (Break)()
   {
#ifdef PLAYTEST
      hello_debugger();
#endif
      return S_OK;
   }

   STDMETHOD (Log)(const string ref s1,
                   const string ref s2,
                   const string ref s3,
                   const string ref s4,
                   const string ref s5,
                   const string ref s6,
                   const string ref s7,
                   const string ref s8)
   {
      LogMsg8("OSM: %s%s%s%s%s%s%s%s",
              (const char *)s1,
              (const char *)s2,
              (const char *)s3,
              (const char *)s4,
              (const char *)s5,
              (const char *)s6,
              (const char *)s7,
              (const char *)s8);
      return S_OK;
   }
};

IMPLEMENT_SCRIPT_SERVICE_IMPL(cDebugScrSrv, Debug);

///////////////////////////////////////////////////////////////////////////////
//
// Raycast filters
//

class cIgnoreSelfCastObj : public IBoolProperty
{
public:
   cIgnoreSelfCastObj(ObjID obj1, ObjID obj2) : m_obj1(obj1), m_obj2(obj2) {}

   DECLARE_OBJCAST_FILTER_STUBS()

   STDMETHOD_(BOOL, Get)(ObjID obj, BOOL *pVal) CONSTFUNC
   {
      *pVal = (obj != m_obj1 && obj != m_obj2);
      return TRUE;
   }

   ObjID m_obj1;
   ObjID m_obj2;
};

class cIgnoreSelfCastAndNonRendObj : public IBoolProperty
{
public:
   cIgnoreSelfCastAndNonRendObj(ObjID obj1, ObjID obj2) : m_obj1(obj1), m_obj2(obj2) {}

   DECLARE_OBJCAST_FILTER_STUBS()

   STDMETHOD_(BOOL, Get)(ObjID obj, BOOL *pVal) CONSTFUNC
   {
      if (obj == m_obj1 || obj == m_obj2)
      {
         *pVal = FALSE;
         return TRUE;
      }
      eRenderType type = ObjRenderType(obj);
      *pVal = (type == kRenderNormally || type == kRenderUnlit);
      return TRUE;
   }

   ObjID m_obj1;
   ObjID m_obj2;
};

///////////////////////////////////////////////////////////////////////////////
//
// CLASS: cEngineScrSrv
//

EXTERN BOOL UseD3DDisplay(void);

DECLARE_SCRIPT_SERVICE_IMPL(cEngineScrSrv, Engine)
{
public:

   STDMETHOD_(BOOL, ConfigIsDefined)(const char *name)
   {
      if (name && *name && config_is_defined(name))
         return TRUE;
      return FALSE;
   }

   STDMETHOD_(BOOL, ConfigGetInt)(const char *name, int ref value)
   {
      if (name && *name && config_get_int(name, &value))
         return TRUE;
      return FALSE;
   }

   STDMETHOD_(BOOL, ConfigGetFloat)(const char *name, float ref value)
   {
      if (name && *name && config_get_float(name, &value))
         return TRUE;
      return FALSE;
   }

   STDMETHOD_(BOOL, ConfigGetRaw)(const char *name, string ref value)
   {
      char buf[4096];
      if (name && *name && config_get_raw(name, buf, sizeof(buf)))
      {
         value = buf;
         return TRUE;
      }
      return FALSE;
   }

   STDMETHOD_(float, BindingGetFloat)(const char *name)
   {
      char comval[255];
      if (!name || !*name)
         return 0.0;
      _snprintf_s(comval, sizeof(comval), _TRUNCATE, "echo $%s", name);
      return atof(g_pInputBinder->ProcessCmd(comval));
   }

   STDMETHOD_(BOOL, FindFileInPath)(const char *path_config_var, const char *filename, string ref fullname)
   {
      if (path_config_var && *path_config_var && filename && *filename)
      {
         char buf[256] = "";
         if (find_file_in_config_path(buf, (char *)filename, (char *)path_config_var))
         {
            fullname = buf;
            return TRUE;
         }
      }
      return FALSE;
   }

   STDMETHOD_(BOOL, IsRunningDX6)()
   {
      return !UseD3DDisplay();
   }

   STDMETHOD_(void, GetCanvasSize)(int ref width, int ref height)
   {
      sScrnMode mode;
      ScrnModeGet(&mode);
      width = mode.w;
      height = mode.h;
   }

   STDMETHOD_(float, GetAspectRatio)()
   {
      return gr_mode_aspect(grd_mode);
   }

   STDMETHOD_(void, GetFog)(int ref r, int ref g, int ref b, float ref dist)
   {
      WeatherGetFog(&r, &g, &b, &dist);
   }

   STDMETHOD_(void, SetFog)(int r, int g, int b, float dist)
   {
      WeatherSetFog(r, g, b, dist);
   }

   STDMETHOD_(void, GetFogZone)(int iZone, int ref r, int ref g, int ref b, float ref dist)
   {
      WeatherGetFogZone(iZone, &r, &g, &b, &dist);
   }

   STDMETHOD_(void, SetFogZone)(int iZone, int r, int g, int b, float dist)
   {
      WeatherSetFogZone(iZone, r, g, b, dist);
   }

   STDMETHOD_(void, GetWeather)(int ref precip_type, float ref precip_freq, float ref precip_speed,
                                float ref vis_dist, float ref rend_radius, float ref alpha, float ref brightness,
                                float ref snow_jitter, float ref rain_len, float ref splash_freq,
                                float ref splash_radius, float ref splash_height, float ref splash_duration,
                                string ref texture, vector ref wind)
   {
      char tex[64];
      WeatherGetParams(&precip_type, &precip_freq, &precip_speed, &vis_dist, &rend_radius, &alpha, &brightness,
                       &snow_jitter, &rain_len, &splash_freq, &splash_radius, &splash_height, &splash_duration,
                       tex, &wind);
      texture = tex;
   }

   STDMETHOD_(void, SetWeather)(int precip_type, float precip_freq, float precip_speed,
                                float vis_dist, float rend_radius, float alpha, float brightness,
                                float snow_jitter, float rain_len, float splash_freq,
                                float splash_radius, float splash_height, float splash_duration,
                                const char *texture, const vector ref wind)
   {
      WeatherSetParams(precip_type, precip_freq, precip_speed, vis_dist, rend_radius, alpha, brightness,
                       snow_jitter, rain_len, splash_freq, splash_radius, splash_height, splash_duration,
                       texture, &wind);
   }

   STDMETHOD_(BOOL, PortalRaycast)(const vector ref from, const vector ref to, vector ref hit_location)
   {
      Location fromLoc, toLoc, hitLoc;
      MakeLocationFromVector(&fromLoc, &from);
      MakeLocationFromVector(&toLoc, &to);
      if (!::PortalRaycast(&fromLoc, &toLoc, &hitLoc, 0))
      {
         hit_location = hitLoc.vec;
         return TRUE;
      }
      return FALSE;
   }

   STDMETHOD_(int, ObjRaycast)(const vector ref from, const vector ref to, vector ref hit_location,
                               object ref hit_object, int ShortestOnly, int flags,
                               object ignore1, object ignore2)
   {
      Location fromLoc, toLoc, hitLoc;
      MakeLocationFromVector(&fromLoc, &from);
      MakeLocationFromVector(&toLoc, &to);
      if ((unsigned)ShortestOnly >= kObjCastStopAtAnyHit)
         ShortestOnly = kObjCastStopAtAnyHit;
      if (flags & 1)
         ShortestOnly |= kObjCastNoMesh;
      ObjID obj1 = ignore1;
      ObjID obj2 = ignore2;
      eObjCastResult result;
      if (flags & 2)
      {
         cIgnoreSelfCastAndNonRendObj filter(obj1, obj2);
         result = ::ObjRaycast(&fromLoc, &toLoc, &hitLoc, ShortestOnly, NULL, kObjCastAllObjs, &filter, FALSE);
      }
      else if (obj1 != OBJ_NULL || obj2 != OBJ_NULL)
      {
         cIgnoreSelfCastObj filter(obj1, obj2);
         result = ::ObjRaycast(&fromLoc, &toLoc, &hitLoc, ShortestOnly, NULL, kObjCastAllObjs, &filter, FALSE);
      }
      else
         result = ::ObjRaycast(&fromLoc, &toLoc, &hitLoc, ShortestOnly, NULL, kObjCastAllObjs, NULL, FALSE);
      if (result != kObjCastNone)
      {
         hit_location = hitLoc.vec;
         if (result >= kObjCastMD)
            hit_object = g_ObjCastObjID;
      }
      return result;
   }

   STDMETHOD_(void, SetEnvMapZone)(int iZone, const char *texname)
   {
      EnvMapSetZone(iZone, texname);
   }
};

IMPLEMENT_SCRIPT_SERVICE_IMPL(cEngineScrSrv, Engine);

///////////////////////////////////////////////////////////////////////////////
