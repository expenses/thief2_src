/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

///////////////////////////////////////////////////////////////////////////////
// $Header: r:/t2repos/thief2/libsrc/script/scrptmod.cpp,v 1.4 2000/02/22 19:49:47 toml Exp $
//
// This normally wouldn't want to be in its own file, but for the dependence on
// windows.h
//

#include <windows.h>
#include <scrptman.h>
#include <allocapi.h>
#include <filespec.h>
#include <str.h>
#include <lglog.h>
#include <stdio.h>
#include <string.h>

///////////////////////////////////////////////////////////////////////////////

EXTERN BOOL g_bDark1;
extern class cDark1ScriptMan * g_pDark1ScriptMan;

typedef DWORD (WINAPI *tGetFileVersionInfoSize)(LPCSTR, LPDWORD);
typedef BOOL (WINAPI *tGetFileVersionInfo)(LPCSTR, DWORD, DWORD, LPVOID);
typedef BOOL (WINAPI *tVerQueryValue)(LPCVOID, LPCSTR, LPVOID *, PUINT);

static HMODULE s_hVersionDll;
static tGetFileVersionInfoSize s_pfnGetFileVersionInfoSize;
static tGetFileVersionInfo s_pfnGetFileVersionInfo;
static tVerQueryValue s_pfnVerQueryValue;

static const char *s_apszMonths[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

static void GetModuleVersionString(HMODULE hModule, cAnsiStr &str)
{
   char szPath[MAX_PATH];
   char szVer[512];

   if (!hModule)
   {
      str = "";
      return;
   }

   if (!s_hVersionDll)
   {
      s_hVersionDll = LoadLibrary("version.dll");
      if (s_hVersionDll)
      {
         s_pfnGetFileVersionInfoSize = (tGetFileVersionInfoSize)GetProcAddress(s_hVersionDll, "GetFileVersionInfoSizeA");
         s_pfnGetFileVersionInfo = (tGetFileVersionInfo)GetProcAddress(s_hVersionDll, "GetFileVersionInfoA");
         s_pfnVerQueryValue = (tVerQueryValue)GetProcAddress(s_hVersionDll, "VerQueryValueA");
      }
   }

   if (!GetModuleFileName(hModule, szPath, MAX_PATH))
   {
      str = "";
      return;
   }

   szVer[0] = '\0';
   if (s_pfnGetFileVersionInfoSize && s_pfnGetFileVersionInfo && s_pfnVerQueryValue)
   {
      DWORD dwHandle = 0;
      DWORD dwSize = s_pfnGetFileVersionInfoSize(szPath, &dwHandle);
      if (dwSize)
      {
         char *pData = new char[dwSize];
         VS_FIXEDFILEINFO *pInfo;
         UINT nLen;
         if (s_pfnGetFileVersionInfo(szPath, dwHandle, dwSize, pData)
             && s_pfnVerQueryValue(pData, "\\", (void **)&pInfo, &nLen)
             && nLen
             && pInfo->dwSignature == VS_FFI_SIGNATURE)
         {
            sprintf(szVer, "FileVer=%u.%u.%u.%u ; ProductVer=%u.%u.%u.%u",
                    HIWORD(pInfo->dwFileVersionMS), LOWORD(pInfo->dwFileVersionMS),
                    HIWORD(pInfo->dwFileVersionLS), LOWORD(pInfo->dwFileVersionLS),
                    HIWORD(pInfo->dwProductVersionMS), LOWORD(pInfo->dwProductVersionMS),
                    HIWORD(pInfo->dwProductVersionLS), LOWORD(pInfo->dwProductVersionLS));
         }
         delete [] pData;
      }
   }

   HANDLE hFile = CreateFile(szPath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
   if (hFile != INVALID_HANDLE_VALUE)
   {
      FILETIME ftOther, ftWrite;
      SYSTEMTIME st;
      if (GetFileTime(hFile, &ftOther, &ftOther, &ftWrite) && FileTimeToSystemTime(&ftWrite, &st))
      {
         if (szVer[0])
            strcat(szVer, " ; ");
         sprintf(szVer + strlen(szVer), "FileModDate=%04d-%s-%02d", st.wYear, s_apszMonths[(UINT)(st.wMonth - 1) % 12], st.wDay);
      }
      CloseHandle(hFile);
   }

   str = szVer;
}

BOOL cScriptMan::LoadModule(const cFileSpec & fsModule, sScrModuleInfo * pInfo)
{
   LGALLOC_AUTO_CREDIT();

   IScriptMan * pScriptMan = this;
   if (g_bDark1)
      pScriptMan = (IScriptMan *)g_pDark1ScriptMan;

   if ((pInfo->hModule = (HANDLE)LoadLibrary(fsModule.GetName())) != 0)
   {
      tScriptModuleInitFunc pfnInit
         = (tScriptModuleInitFunc)GetProcAddress((HINSTANCE)pInfo->hModule,
                                                 "_ScriptModuleInit@20");
      if (pfnInit && (*pfnInit)(fsModule.GetFileName(), pScriptMan, m_pfnPrint,
                                g_pMalloc, &pInfo->pModule))
      {
         if (LogGetOptions() & kLogToAll)
         {
            cAnsiStr version;
            GetModuleVersionString((HMODULE)pInfo->hModule, version);
            LogMsg2("Loaded script module \"%s\" [%s]", fsModule.GetFileName(), (const char *)version);
         }
         return TRUE;
      }
      FreeLibrary((HINSTANCE)pInfo->hModule);
      pInfo->hModule = NULL;
      LogMsg1("Failed to load script module \"%s\" (init failed)", fsModule.GetFileName());
   }
   else
      LogMsg2("Failed to load script module \"%s\" (error code %u)", fsModule.GetFileName(), GetLastError());

   pInfo->pModule = NULL;
   return FALSE;
}

///////////////////////////////////////

void cScriptMan::FreeModule(sScrModuleInfo * pInfo)
{
   SafeRelease(pInfo->pModule);
   if (pInfo->hModule)
   {
      FreeLibrary((HINSTANCE)pInfo->hModule);
      pInfo->hModule = NULL;
   }
}

///////////////////////////////////////////////////////////////////////////////
