#include <string.h>
#include <stdio.h>

#include <lg.h>
#include <config.h>
#include <datapath.h>
#include <lgsprntf.h>
#include <appname.h>

#include <scrptapi.h>
#include <scrptbas.h>
#include <scrptsrv.h>

#include <version.h>
#include <verscrpt.h>

#include <dbmem.h>


EXTERN char g_szFMName[];
extern char gCurrGameFile[];
extern char g_dbPatchMission[];


DECLARE_SCRIPT_SERVICE_IMPL(cVersionSrv, Version)
{
public:
   STDMETHOD_(void, GetAppName)(BOOL bTitleOnly, string &result)
   {
      const char *pszName;
      if (bTitleOnly)
         pszName = APP_TITLE;
      else
      {
         pszName = AppName();
      }
      result = pszName;
   }

   STDMETHOD_(void, GetVersion)(int &iMajor, int &iMinor)
   {
      const Version *v = AppVersion();
      iMajor = v->num.major;
      iMinor = v->num.minor;
   }

   STDMETHOD_(int, IsEditor)()
   {
      return FALSE;
   }

   STDMETHOD_(void, GetGame)(string &result)
   {
      char buf[64];
      config_get_raw("game", buf, sizeof(buf));
      buf[sizeof(buf) - 1] = '\0';
      result = buf;
   }

   STDMETHOD_(void, GetGamsys)(string &result)
   {
      result = *gCurrGameFile ? gCurrGameFile : NULL;
   }

   STDMETHOD_(void, GetMap)(string &result)
   {
      char buf[256];
      strncpy(buf, g_dbPatchMission, sizeof(buf));
      buf[sizeof(buf) - 1] = '\0';
      result = buf;
   }

   STDMETHOD(GetCurrentFM)(string &result)
   {
      const char *pszFM = *g_szFMName ? g_szFMName : NULL;
      if (!pszFM)
      {
         result = "";
         return S_FALSE;
      }
      result = pszFM;
      return S_OK;
   }

   STDMETHOD(GetCurrentFMPath)(string &result)
   {
      const char *pszPath = *g_szFMPath ? g_szFMPath : NULL;
      if (!pszPath)
      {
         result = "";
         return S_FALSE;
      }
      result = pszPath;
      return S_OK;
   }

   STDMETHOD_(void, FMizeRelativePath)(const char *pszPath, string &sResult)
   {
      char buf[_MAX_PATH * 2];
      if (!pszPath)
         pszPath = "";
      sResult = FMPathPrepend(pszPath, buf);
   }

   STDMETHOD_(void, FMizePath)(const char *pszPath, string &sResult)
   {
      char buf[_MAX_PATH * 2];
      const char *pszOut = pszPath ? pszPath : "";
      bool bFull = *pszOut && (pszOut[1] == ':' || *pszOut == '\\' || *pszOut == '/');
      sResult = bFull ? pszOut : FMPathPrepend(pszOut, buf);
   }
};

IMPLEMENT_SCRIPT_SERVICE_IMPL(cVersionSrv, Version);
