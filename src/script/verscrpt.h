#pragma once
#ifndef __VERSCRPT_H
#define __VERSCRPT_H

DECLARE_SCRIPT_SERVICE(Version, 0x228)
{
   STDMETHOD_(void, GetAppName)(BOOL bTitleOnly, string &result) PURE;
   STDMETHOD_(void, GetVersion)(int &iMajor, int &iMinor) PURE;
   STDMETHOD_(int, IsEditor)() PURE;
   STDMETHOD_(void, GetGame)(string &result) PURE;
   STDMETHOD_(void, GetGamsys)(string &result) PURE;
   STDMETHOD_(void, GetMap)(string &result) PURE;
   STDMETHOD(GetCurrentFM)(string &result) PURE;
   STDMETHOD(GetCurrentFMPath)(string &result) PURE;
   STDMETHOD_(void, FMizeRelativePath)(const char *pszRelPath, string &sResult) PURE;
   STDMETHOD_(void, FMizePath)(const char *pszPath, string &sResult) PURE;
};

#endif
