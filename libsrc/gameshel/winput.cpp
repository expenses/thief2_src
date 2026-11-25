///////////////////////////////////////////////////////////////////////////////
// $Source: x:/prj/tech/libsrc/gameshel/RCS/winput.cpp $
// $Author: DAVET $
// $Date: 1997/10/29 09:46:06 $
// $Revision: 1.19 $
//
// Low-level Input
//

#include <windows.h>
#include <lg.h>
#include <comtools.h>

#include <indevapi.h>
#include <winput.h>
#include <wgshell.h>

#include <mouse.h>
#include <grd.h>
#include <kb.h>
#include <nec98.h>
#include <config.h>
#include <lglog.h>

#ifndef DEBUG_MOUSE
#define DEBUG_MOUSE 0
#else
#pragma message("DEBUG_MOUSE is enabled")
#endif

#ifndef DEBUG_KEYBOARD
#define DEBUG_KEYBOARD 0
#else
#pragma message("DEBUG_KEYBOARD is enabled")
#endif

///////////////////////////////////////////////////////////////////////////////
//
// CLASS: cWinInputDevices
//

//
// Pre-fab COM implementations
//
IMPLEMENT_DELEGATION(cWinInputDevices);
IMPLEMENT_CONNECTION_POINT(cWinInputDevices, IPrimaryInputDevicesSink);

///////////////////////////////////////

// raw mouse input (user32 on XP and later), loaded at run time
typedef struct sRawInputDevice
{
    USHORT usUsagePage;
    USHORT usUsage;
    DWORD dwFlags;
    HWND hwndTarget;
} sRawInputDevice;

#define RAW_USAGE_PAGE_GENERIC  1
#define RAW_USAGE_GENERIC_MOUSE 2

#define RAW_INPUT_COMMAND_INPUT 0x10000003
#define RAW_INPUT_TYPE_MOUSE    0
#define RAW_MOUSE_MOVE_ABSOLUTE 1

#define KBM_SCROLL  1
#define KBM_NUMLOCK 2

#pragma pack(push, 1)
typedef struct sRawInputHeader
{
    DWORD dwType;
    DWORD dwSize;
    HANDLE hDevice;
    WPARAM wParam;
} sRawInputHeader;

typedef struct sRawMouse
{
    USHORT usFlags;
    USHORT usButtonFlags;
    USHORT usButtonData;
    ULONG ulRawButtons;
    LONG lLastX;
    LONG lLastY;
    ULONG ulExtraInformation;
} sRawMouse;

typedef struct sRawInputBuffer
{
    sRawInputHeader header;
    union
    {
        sRawMouse mouse;
        struct
        {
            USHORT usPad;
            sRawMouse mouse;
        } shifted;
    } u;
} sRawInputBuffer;
#pragma pack(pop)

extern "C" int kbd_modifier_state;

typedef BOOL (WINAPI *tRegisterRawInputDevices)(const sRawInputDevice *pDevices, UINT nDevices, UINT cbSize);
typedef UINT (WINAPI *tGetRawInputData)(HANDLE hRawInput, UINT uiCommand, LPVOID pData, PUINT pcbSize, UINT cbSizeHeader);

static BOOL gm_fRawInputChecked;
static HMODULE gm_hUser32;
static tRegisterRawInputDevices gm_pfnRegisterRawInputDevices;
static tGetRawInputData gm_pfnGetRawInputData;
BOOL g_bRawMouseInput;
int gm_RawMouseDX;
int gm_RawMouseDY;
float g_RawMouseSensScale[2] = { 1.0, 1.0 };

cWinInputDevices::cWinInputDevices(cWinGameShell * pOuter, IUnknown * pOuterUnknown)
 : m_pOuter(pOuter),
   m_fNEC98KeyBoard(IsJapaneseNec98())
{
    INIT_DELEGATION(pOuterUnknown);

    if (gm_fRawInputChecked)
        return;
    gm_fRawInputChecked = TRUE;

    if (!config_is_nonzero("use_raw_mouse_input"))
        return;

    gm_hUser32 = LoadLibrary("user32.dll");
    if (!gm_hUser32)
        return;

    gm_pfnRegisterRawInputDevices = (tRegisterRawInputDevices)GetProcAddress(gm_hUser32, "RegisterRawInputDevices");
    gm_pfnGetRawInputData = (tGetRawInputData)GetProcAddress(gm_hUser32, "GetRawInputData");
    if (!gm_pfnRegisterRawInputDevices || !gm_pfnGetRawInputData)
        LogMsg("WARNING: could not enable raw mouse input, not supported by OS");
    else
    {
        sRawInputDevice device;
        device.usUsagePage = RAW_USAGE_PAGE_GENERIC;
        device.usUsage = RAW_USAGE_GENERIC_MOUSE;
        device.dwFlags = 0;
        device.hwndTarget = NULL;
        if (gm_pfnRegisterRawInputDevices(&device, 1, sizeof(device)))
        {
            g_bRawMouseInput = TRUE;
            int cnt = 2;
            if (config_get_value("raw_mouse_sens_scale", CONFIG_FLOAT_TYPE, (config_valptr)g_RawMouseSensScale, &cnt) && cnt == 1)
                g_RawMouseSensScale[1] = g_RawMouseSensScale[0];
        }
        else
            LogMsg(_LogFmt("WARNING: failed to enable raw mouse input (%d), using normal mouse input", GetLastError()));
    }

    if (!g_bRawMouseInput)
    {
        gm_pfnRegisterRawInputDevices = NULL;
        gm_pfnGetRawInputData = NULL;
        FreeLibrary(gm_hUser32);
        gm_hUser32 = NULL;
    }
}

///////////////////////////////////////
//
// This routine figures out if we are running on a NEC-PC98 keyboard. 
//

BOOL cWinInputDevices::IsJapaneseNec98()
{
        int  ktype,stype;

        ktype=GetKeyboardType(0);  
        stype=GetKeyboardType(1);
        if(ktype==7)   // actually, 7 here refers to an OEM keyboard  
                if((0x0d01<=stype)&&(stype<=0x0d04)){  // PC-98 Series
                   return TRUE;                 // Japanese Keyboard 
                }
        return FALSE;

}

///////////////////////////////////////
//
// Handle a message from owning cWinGameShell instance
//

#define WM_MOUSEWHEEL 0x020A
#define WHEEL_DELTA 120

static uchar uMouseFlags[] =
{
    MOUSE_MOTION,                  // WM_MOUSEMOVE/WM_MOUSEFIRST
    MOUSE_LDOWN,                   // WM_LBUTTONDOWN
    MOUSE_LUP,                     // WM_LBUTTONUP
    0,                             // WM_LBUTTONDBLCLK (we shouldn't be
                                   // getting these because the game
                                   // wndclass.style should not have
                                   // the CS_DBLCLK flag set)
    MOUSE_RDOWN,                   // WM_RBUTTONDOWN
    MOUSE_RUP,                     // WM_RBUTTONUP
    0,
    MOUSE_CDOWN,                   // WM_MBUTTONDOWN
    MOUSE_CUP,                     // WM_MBUTTONUP
    0,                             // WM_MBUTTONDBLCLK
    0,                             // WM_MOUSEWHEEL
    0,
    0,
    0,
    0
};

inline BOOL cWinInputDevices::DispatchMouseEvent(UINT msg, WPARAM wParam, LPARAM lParam)
{
    sInpMouseEvent mouseEvent;
    return WinMouseToLGMouse(msg, wParam, lParam, mouseEvent) && DispatchMouseEvent(mouseEvent);
}

BOOL cWinInputDevices::ProcessMessage(UINT msg, WPARAM wParam, LPARAM lParam, long & RetVal)
{
    if (!m_Sinks.Count())
        return FALSE;

    // If it's a keyboard event...
    if (msg >= WM_KEYFIRST && msg <= WM_KEYLAST)
    {
        kbs_event event;
        BOOL bPassKeyToGame = (m_pOuter->GetHwnd() == GetActiveWindow());

        // And it's interesting...
        switch (msg)
        {
            case WM_SYSKEYDOWN:
            case WM_KEYDOWN:
            {
                if (wParam == VK_NUMLOCK)
                {
                    kbd_modifier_state &= ~KBM_NUMLOCK;
                    if (GetKeyState(VK_NUMLOCK) & 1)
                        kbd_modifier_state |= KBM_NUMLOCK;
                    break;
                }
                if (wParam == VK_SCROLL)
                {
                    kbd_modifier_state &= ~KBM_SCROLL;
                    if (GetKeyState(VK_SCROLL) & 1)
                        kbd_modifier_state |= KBM_SCROLL;
                    break;
                }
            }
                // Fall through...
            case WM_SYSKEYUP:
            case WM_KEYUP:
                if (bPassKeyToGame && WinKeyToLGKey(msg, wParam, lParam, event))
                {
                    DebugMsgEx3(KEYBOARD, "Received keyboard event (%s). Sending to game as (0x%x, 0x%x)...", LogStrWinMsg(m_pOuter->GetHwnd(), msg, wParam, lParam), event.code, event.state);

                    // Dispatch event...
                    CONNECTION_POINT_ITERATE()
                    {
                        if (pSink->OnKey(&event) != NOERROR)
                            break;
                    }
                }
                else
                    DebugMsgEx1(KEYBOARD, "Received keyboard event (%s)", LogStrWinMsg(m_pOuter->GetHwnd(), msg, wParam, lParam));
        }
    }
    else if (msg == WM_MOUSEWHEEL)
    {
        sInpMouseEvent mouseEvent;
        int x, y, buttons;
        memset(&mouseEvent, 0, sizeof(sInpMouseEvent));
        mouseEvent.wheel = (short)HIWORD(wParam) / WHEEL_DELTA;
        if (mouseEvent.wheel == 0)
            return FALSE;
        GetMouseState(&x, &y, &buttons);
        mouseEvent.x = (short) x;
        mouseEvent.y = (short) y;
        mouseEvent.type = uMouseFlags[WM_MOUSEWHEEL - WM_MOUSEFIRST];
        mouseEvent.timestamp = m_pOuter->WindowsTimeToGameTime(GetMessageTime());
        DispatchMouseEvent(mouseEvent);
        return FALSE;
    }
    else if (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST)
    {
        DispatchMouseEvent(msg, wParam, lParam);
        
        if (m_pOuter->CaptureMouseWhileDown())
        {
            switch (msg)
            {
                case WM_LBUTTONDOWN:
                case WM_RBUTTONDOWN:
                case WM_MBUTTONDOWN:
                {
                    if (GetCapture() != m_pOuter->GetHwnd())
                    {
                        SetCapture(m_pOuter->GetHwnd());
                    }
                    break;
                }

                case WM_LBUTTONUP:
                case WM_LBUTTONDBLCLK:
                case WM_RBUTTONUP:
                case WM_RBUTTONDBLCLK:
                case WM_MBUTTONUP:
                case WM_MBUTTONDBLCLK:
                {
                    if (GetCapture() == m_pOuter->GetHwnd())
                    {
                        ReleaseCapture();
                    }
                    break;
                }
            }
        }

    }
    // It's not a key or mouse, but is it still interesting?
    else
    {
        switch (msg)
        {
            case WM_SYSCOMMAND:
            {
                // This prevents Windows from raising menus by the
                // keyboard during the game.  This may be bad if we
                // ever really use Windows menus
                if (wParam == SC_KEYMENU)
                {
                    RetVal = 0;
                    return TRUE;
                }
                break;
            }
            
            case WM_INPUT:
            {
                if (g_bRawMouseInput)
                {
                    UINT cbSize = 0;
                    gm_pfnGetRawInputData((HANDLE)lParam, RAW_INPUT_COMMAND_INPUT, NULL, &cbSize, sizeof(sRawInputHeader));
                    sRawInputBuffer raw;
                    if (cbSize <= sizeof(raw) && gm_pfnGetRawInputData((HANDLE)lParam, RAW_INPUT_COMMAND_INPUT, &raw, &cbSize, sizeof(sRawInputHeader)) == cbSize && raw.header.dwType == RAW_INPUT_TYPE_MOUSE)
                    {
                        const sRawMouse * pMouse = (cbSize < sizeof(raw)) ? &raw.u.mouse : &raw.u.shifted.mouse;
                        if (!(pMouse->usFlags & RAW_MOUSE_MOVE_ABSOLUTE))
                        {
                            gm_RawMouseDX += pMouse->lLastX;
                            gm_RawMouseDY += pMouse->lLastY;
                        }
                    }
                }
                break;
            }

            case WM_SETCURSOR:
            {
                // If we're not in the client area...
                if (LOWORD(lParam) != HTCLIENT && GetCapture() != m_pOuter->GetHwnd())
                {
                    // ...fake the game into hiding the cursor
                    // @TBD (toml 01-10-97): when input library is reworked, cursor hiding should be formalized
                    sInpMouseEvent mouseEvent;
                    int x = 4000, y = 4000;
                    memset(&mouseEvent, 0, sizeof(sInpMouseEvent));
                    if (uMouseFlags[0] == 0)
                        return FALSE;
                    m_pOuter->ClientToGamePoint(x, y);
                    mouseEvent.x = (short) x;
                    mouseEvent.y = (short) y;
                    mouseEvent.type = uMouseFlags[0];
                    mouseEvent.timestamp = m_pOuter->WindowsTimeToGameTime(GetMessageTime());
                    DispatchMouseEvent(mouseEvent);
                }
                break;
            }
        }
    }

    return FALSE;
}

///////////////////////////////////////

inline int cWinInputDevices::GetAsyncMouseButtonState()
{
    return MouseMakeButtons((GetAsyncKeyState(VK_LBUTTON) & 0x8000),
                            (GetAsyncKeyState(VK_MBUTTON) & 0x8000),
                            (GetAsyncKeyState(VK_RBUTTON) & 0x8000));
}

///////////////////////////////////////
//
// Query mouse state, relative to game display surface
//

STDMETHODIMP_(BOOL) cWinInputDevices::GetMouseState(int * x, int * y, int * pButtons)
{
    BEGIN_DEBUG_MSG_EX(MOUSE, "cWinInputDevices::GetMouseState()");
    POINT point;

    if (GetForegroundWindow() == m_pOuter->GetHwnd() && GetCursorPos(&point) && ScreenToClient(m_pOuter->GetHwnd(), &point))
    {
        *x = (int) point.x;
        *y = (int) point.y;
        m_pOuter->ClientToGamePoint(*x, *y);
        *pButtons = GetAsyncMouseButtonState();
        return TRUE;
    }

    return FALSE;
    END_DEBUG;
}

///////////////////////////////////////
//
// Set mouse position, relative to game display surface
//

STDMETHODIMP_(BOOL) cWinInputDevices::SetMousePos(int x, int y)
{
    BEGIN_DEBUG_MSG_EX(MOUSE, "cWinInputDevices::SetMousePos()");
    POINT point;
    m_pOuter->GameToClientPoint(x, y);
    point.x = x;
    point.y = y;

    if (GetForegroundWindow() == m_pOuter->GetHwnd() && ClientToScreen(m_pOuter->GetHwnd(), &point))
        return SetCursorPos(point.x, point.y);
    return FALSE;
    END_DEBUG;
}

STDMETHODIMP_(BOOL) cWinInputDevices::GetMousePosF(float * x, float * y)
{
    POINT point;

    if (GetForegroundWindow() == m_pOuter->GetHwnd() && GetCursorPos(&point) && ScreenToClient(m_pOuter->GetHwnd(), &point))
    {
        if (g_bRawMouseInput)
        {
            *x = g_RawMouseSensScale[0] * (float) gm_RawMouseDX + (grd_canvas->bm.w >> 1);
            *y = g_RawMouseSensScale[1] * (float) gm_RawMouseDY + (grd_canvas->bm.h >> 1);
            gm_RawMouseDX = 0;
            gm_RawMouseDY = 0;
            return TRUE;
        }
        *x = (float) point.x;
        *y = (float) point.y;
        m_pOuter->ClientToGamePoint(*x, *y);
        return TRUE;
    }
    return FALSE;
}

///////////////////////////////////////

BOOL cWinInputDevices::DispatchMouseEvent(sInpMouseEvent & mouseEvent)
{
    BEGIN_DEBUG_MSG_EX(MOUSE, "Posting mouse event");
    CONNECTION_POINT_ITERATE()
    {
        if (pSink->OnMouse(&mouseEvent) != NOERROR)
            break;
    }
    return TRUE;
    END_DEBUG;
}

///////////////////////////////////////
//
// Function to convert Windows message to Looking Glass keyboard events
//

// Simple crackers to easily interpret the window message
inline BOOL WasKeyDown(LPARAM lParam)
{
    return (lParam & 0x40000000);
}

inline BOOL IsExtendedKey(LPARAM lParam)
{
    return (lParam & 0x01000000);
}

inline uchar GetLGKeyState(LPARAM lParam)
{
    return (lParam & 0x80000000) ? KBS_UP : KBS_DOWN;
}

inline uchar GetKeyRepeatCount(LPARAM lParam)
{
    return (uchar)(lParam & 0x0000FFFF);
}

inline BOOL IsAltDown(LPARAM lParam)
{
    return (bool)(lParam & 0x20000000);
}

inline uchar GetKeyScanCode(LPARAM lParam)
{
    return ((uchar)((lParam & 0x00FF0000) >> 16));
}

// Cracking function
BOOL cWinInputDevices::WinKeyToLGKey(UINT msg, WPARAM /*wParam*/, LPARAM lParam, sInpKeyEvent & Result)
{
    BOOL bKeyIsRepeating;
    switch (msg)
    {
        // These are messages we're interested in
        case WM_SYSKEYDOWN:
        case WM_KEYDOWN:
            bKeyIsRepeating = WasKeyDown(lParam);
            break;

        case WM_SYSKEYUP:
        case WM_KEYUP:
            bKeyIsRepeating = FALSE;
            break;

        // All others are not interesting (e.g., WM_CHAR)
        default:
            return FALSE;
    }

    // Translate scan code to the asctab format (i.e., winscancode_to_lgscancode())
    Result.code = GetKeyScanCode(lParam);
    // if running on a NEC98 we remap the key to what a Plain Old 101 
    // keyboard would have produced. 

    if (m_fNEC98KeyBoard) 
    {
        uchar tempCode = Result.code;
        Result.code=(uchar) nec2pc[Result.code];
    }
    if (Result.code == KBC_LSHIFT) Result.code = KBC_RSHIFT;
    if (IsAltDown(lParam))
        Result.code |= KBC_SHIFT_PREFIX;
    if (IsExtendedKey(lParam))
        Result.code |= 0x80;   // Set the extended bit as the DOS input library likes it
    Result.state = GetLGKeyState(lParam);

    return TRUE;
}

///////////////////////////////////////
//
// Function to convert Windows message to mouse events. Does no x/y adjustment
//

BOOL cWinInputDevices::WinMouseToLGMouse(UINT msg, WPARAM wParam, LPARAM lParam, sInpMouseEvent & Result)
{
    memset(&Result, 0, sizeof(sInpMouseEvent));

    if (msg - WM_MOUSEFIRST >= 0xF)
        return FALSE;


    int x, y;
    if (uMouseFlags[msg - WM_MOUSEFIRST] == 0)
    {
        if (msg == WM_XBUTTONDOWN || msg == WM_XBUTTONUP)
        {
            UINT xbutton = HIWORD(wParam) - 1;
            if (xbutton >= 4)
                return FALSE;
            Result.pad[0] = (msg == WM_XBUTTONDOWN ? 1 : 2) << (xbutton * 2);
        }
        else if (msg != WM_MOUSEWHEEL)
            return FALSE;
    }

    if (msg == WM_MOUSEWHEEL)
    {
        int buttons;
        Result.wheel = (short)HIWORD(wParam) / WHEEL_DELTA;
        if (Result.wheel == 0)
            return FALSE;
        GetMouseState(&x, &y, &buttons);
    }
    else
    {
        // Scale mouse coordinates and make the lgMouseEvent
        x = LOWORD(lParam);
        y = HIWORD(lParam);
        m_pOuter->ClientToGamePoint(x, y);
    }

    Result.x = (short) x;
    Result.y = (short) y;
    Result.type = uMouseFlags[msg - WM_MOUSEFIRST];
    Result.timestamp = m_pOuter->WindowsTimeToGameTime(GetMessageTime());

    Result.buttons = 0;

    switch(msg)
    {
        case WM_LBUTTONDOWN:
            Result.buttons = MouseMakeButtons(1, 0, 0);
            break;

        case WM_MBUTTONDOWN:
            Result.buttons = MouseMakeButtons(0, 1, 0);
            break;

        case WM_RBUTTONDOWN:
            Result.buttons = MouseMakeButtons(0, 0, 1);
            break;
    }
    return TRUE;
}

///////////////////////////////////////
