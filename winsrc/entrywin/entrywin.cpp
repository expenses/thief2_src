///////////////////////////////////////////////////////////////////////////////
// $Source: x:/prj/tech/winsrc/entrywin/RCS/entrywin.cpp $
// $Author: TOML $
// $Date: 1996/12/12 15:44:01 $
// $Revision: 1.4 $
//
//
// Main entry point for windowed Windows applications
//

#ifdef _WIN32

#include <windows.h>
#include <dbghelp.h>
#include <string.h>
#include <lg.h>

EXTERN int LGAPI _AppMain(int argc, const char *argv[]);

extern "C"
{
int _g_referenceEntryPoint = 0;
int g_iCrashDump;
}

#define CRASH_DUMP_FILE "crash.dmp"

typedef BOOL (WINAPI *tMiniDumpWriteDump)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                                          PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);

static tMiniDumpWriteDump g_pfnMiniDumpWriteDump;

static BOOL WriteCrashDump(EXCEPTION_POINTERS *pExceptionInfo, MINIDUMP_TYPE type)
{
    HANDLE hFile = CreateFile(CRASH_DUMP_FILE, GENERIC_WRITE, FILE_SHARE_WRITE, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
    {
        OutputDebugString("CRASH HANDLER: failed to create minidump file '" CRASH_DUMP_FILE "'\r\n");
        return FALSE;
    }

    MINIDUMP_EXCEPTION_INFORMATION info = { 0 };
    info.ThreadId = GetCurrentThreadId();
    info.ExceptionPointers = pExceptionInfo;
    info.ClientPointers = FALSE;

    BOOL bResult = g_pfnMiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), hFile, type, &info, NULL, NULL);
    if (bResult)
        OutputDebugString("CRASH HANDLER: saved minidump to '" CRASH_DUMP_FILE "'\r\n");
    else
        OutputDebugString("CRASH HANDLER: failed to save minidump to '" CRASH_DUMP_FILE "'\r\n");
    CloseHandle(hFile);
    return bResult;
}

static LONG WINAPI CrashDumpExceptionFilter(EXCEPTION_POINTERS *pExceptionInfo)
{
    HMODULE hDbgHelp = LoadLibrary("dbghelp.dll");
    if (hDbgHelp)
    {
        if (g_iCrashDump == 1)
            g_iCrashDump = 2;
        if (g_iCrashDump >= 2)
        {
            g_pfnMiniDumpWriteDump = (tMiniDumpWriteDump)GetProcAddress(hDbgHelp, "MiniDumpWriteDump");
            if (g_pfnMiniDumpWriteDump)
                WriteCrashDump(pExceptionInfo, (MINIDUMP_TYPE)(g_iCrashDump - 2));
        }
    }
    ClipCursor(NULL);
    return EXCEPTION_CONTINUE_SEARCH;
}

#pragma optimize("", off)
EXTERN void ExitCrashDump(const char *pszMsg)
{
    int *pCrash;
    int iCrash;
    if (g_iCrashDump > 0)
    {
        char szMsg[516];
        strcpy(szMsg, pszMsg ? pszMsg : "(null)");
        pCrash = NULL;
        iCrash = *pCrash;
    }
}
#pragma optimize("", on)

static LONG WINAPI DefaultExceptionFilter(EXCEPTION_POINTERS *pExceptionInfo)
{
    ClipCursor(NULL);
    return EXCEPTION_CONTINUE_SEARCH;
}

int PASCAL WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR pszCmdLine, int fShow)
{
    // Turn Windows command line into classic arguments    @TBD (toml 04-24-96):  won't do quoted arguments correctly
    int argc = 1;
    const char *argv[32];

    argv[0] = "";
    argv[1] = strtok(_strdup(pszCmdLine), " ");
    while (argv[argc] != NULL && argc < 31 )
        argv[++argc] = strtok(NULL, " ");

    g_iCrashDump = GetPrivateProfileInt("DebugOptions", "CrashDump", 0, ".\\lg.ini");
    if (g_iCrashDump > 0)
        SetUnhandledExceptionFilter(CrashDumpExceptionFilter);
    else
        SetUnhandledExceptionFilter(DefaultExceptionFilter);

    return _AppMain(argc, argv);

}

#endif
