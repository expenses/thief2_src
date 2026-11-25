///////////////////////////////////////////////////////////////////////////////
// $Source: x:/prj/tech/libsrc/dispdev/RCS/wdisptls.cpp $
// $Author: TOML $
// $Date: 1997/08/12 14:50:47 $
// $Revision: 1.3 $
//

#include <windows.h>

extern HMONITOR g_hD3DMonitor;
void D3DClipCursorToWindow(HWND hwnd);

// centre a window of the given size on the d3d monitor, else on the primary screen
static void GetCenteredWindowOrigin(int displayWidth, int displayHeight, POINT * pOrigin)
{
    if (g_hD3DMonitor)
    {
        MONITORINFO mi = { 0 };
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfo(g_hD3DMonitor, &mi))
        {
            pOrigin->x = mi.rcMonitor.left + (mi.rcMonitor.right - mi.rcMonitor.left - displayWidth) / 2;
            pOrigin->y = mi.rcMonitor.top + (mi.rcMonitor.bottom - mi.rcMonitor.top - displayHeight) / 2;
            return;
        }
    }
    pOrigin->x = (GetSystemMetrics(SM_CXSCREEN) - displayWidth) / 2;
    pOrigin->y = (GetSystemMetrics(SM_CYSCREEN) - displayHeight) / 2;
}

int AdjustWindow(HWND hwnd, int displayWidth, int displayHeight)
{
    RECT rect;
    POINT origin;
    const long ulWindowStyle   = GetWindowLong(hwnd, GWL_STYLE);
    const long ulWindowExStyle = GetWindowLong(hwnd, GWL_EXSTYLE) & ~WS_EX_CLIENTEDGE;

    GetCenteredWindowOrigin(displayWidth, displayHeight, &origin);
    const int xOrigin = GetPrivateProfileInt("WinShell", "GDIOriginX", origin.x, ".\\lg.ini");
    const int yOrigin = GetPrivateProfileInt("WinShell", "GDIOriginY", origin.y, ".\\lg.ini");

    rect.left   = xOrigin;
    rect.top    = yOrigin;
    rect.right  = rect.left + displayWidth;
    rect.bottom = rect.top + displayHeight;

    AdjustWindowRectEx(&rect, ulWindowStyle, !!GetMenu(hwnd), ulWindowExStyle);

    MoveWindow(hwnd,
               rect.left, rect.top,
               rect.right - rect.left, rect.bottom - rect.top,
               TRUE);

    if (GetActiveWindow() == hwnd && !IsIconic(hwnd))
        D3DClipCursorToWindow(hwnd);

    return 0;
}
