#include <windows.h>
#include <d3d9.h>

#include <comtools.h>
#include <dddynf.h>
#include <lgassert.h>
#include <memall.h>
#include <dev2d.h>
#include <d6check.h>
#include <lgd3d.h>
#include <dbg.h>
#include <config.h>

#ifndef SHIP
#include <mprintf.h>
#define spew(x) mprint(x)
#else
#define spew(x)
#pragma off(unreferenced)
#endif


#define MAX_DEVICES 10

extern int num_devices;
extern lgd3ds_device_info *psDeviceList[MAX_DEVICES];
extern BOOL no_d3d;
extern int bDepthBuffer;
extern int bWindowed;

int D3DFormatBitDepth(D3DFORMAT fmt);
const char *WhatD3DError(HRESULT error);

#pragma pack(push, 2)
typedef struct lgd3ds_d3d9_enum_info {
   LPGUID   p_ddraw_guid;
   int      device_number;
   char *   p_ddraw_desc;
   short    supported_modes[GRD_MODES];
   int      num_supported;
   ulong    requested_flags;
} lgd3ds_d3d9_enum_info;
#pragma pack(pop)

static int nLastMode;

static void EnumerateAdapters(IDirect3D9 *pD3D, lgd3ds_d3d9_enum_info *info);
static void GetDevices(IDirect3D9 *pD3D, lgd3ds_d3d9_enum_info *info, UINT nAdapter, const GUID *pGuid);
static void c_EnumDisplayModesCallback(lgd3ds_d3d9_enum_info *info, const D3DDISPLAYMODE *pMode);
static BOOL c_EnumDevicesCallback(D3DCAPS9 *pCaps, lgd3ds_d3d9_enum_info *info, const GUID *pGuid);

int lgd3d_enumerate_devices_d3d9(DWORD flags)
{
    if (num_devices < -1)
    {
        lgd3ds_d3d9_enum_info sDEinfo;
        sDEinfo.device_number = 0;
        sDEinfo.requested_flags = flags;
        IDirect3D9 *pD3D = DynDirect3DCreate9(D3D_SDK_VERSION);
        if (!pD3D)
            return -1;
        EnumerateAdapters(pD3D, &sDEinfo);
        pD3D->Release();
        if (sDEinfo.device_number == 0)
            LogMsg("** failed to find any supported hardware 3D devices, make sure hardware acceleration is enabled in the driver/OS");
        num_devices = (no_d3d && sDEinfo.device_number == 0) ? -1 : sDEinfo.device_number;
    }
    return num_devices;
}

#ifdef SHIP
#define EnumSpew(x)
#else
#define EnumSpew(x) mprintf x
#endif

static BOOL IsModeListed(const short *pModes, short mode)
{
   for (; *pModes != -1; pModes++)
      if (*pModes == mode)
         return TRUE;
   return FALSE;
}

static void AddDesktopModes(lgd3ds_d3d9_enum_info *info)
{
   HDC hdc = GetDC(NULL);
   int bpp = GetDeviceCaps(hdc, BITSPIXEL);
   ReleaseDC(NULL, hdc);
   if (info->num_supported >= (int)sizeof(info->supported_modes))
      return;
   BOOL bWindowedOnly = config_is_defined("force_windowed");
   int w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
   int h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
   if (!w)
      w = GetSystemMetrics(SM_CXSCREEN);
   if (!h)
      h = GetSystemMetrics(SM_CYSCREEN);
   for (int mode = GRM_320x400x8; mode < GRD_MODES; mode++)
   {
      grs_mode_info *mi = &grd_mode_info[mode];
      if (!(mi->flags & GRM_IS_SUPPORTED) || mi->w < 640 || mi->h < 480 || mi->w > w || mi->h > h || mi->bitDepth != bpp)
         continue;
      if (IsModeListed(info->supported_modes, (short)mode))
         continue;
      info->supported_modes[info->num_supported++] = (short)mode;
      if (bWindowedOnly)
         mi->flags |= GRM_CAN_FULLSCREEN | GRM_CAN_WINDOW;
      else
         mi->flags = (mi->flags & ~GRM_CAN_FULLSCREEN) | GRM_CAN_WINDOW;
      if (info->num_supported >= (int)sizeof(info->supported_modes))
         return;
   }
}

static void EnumerateAdapters(IDirect3D9 *pD3D, lgd3ds_d3d9_enum_info *info)
{
   GUID guid = {0};
   UINT nAdapters = pD3D->GetAdapterCount();
   LogMsg1("Enumerating D3D9 adapters (%d)...", nAdapters);
   LogIncIndent();
   for (UINT nAdapter = 0; nAdapter < nAdapters; nAdapter++)
   {
      D3DADAPTER_IDENTIFIER9 ident;
      HRESULT hr = pD3D->GetAdapterIdentifier(nAdapter, 0, &ident);
      if (FAILED(hr))
      {
         LogMsg2("Adapter %d skipped, failed to query adapter id (%s)", nAdapter, WhatD3DError(hr));
         continue;
      }
      LogMsg1("Adapter %d", nAdapter);
      LogIncIndent();
      if (LogGetOptions() & kLogToAll)
      {
         LogMsg1("device name: %s", ident.DeviceName);
         LogMsg1("driver     : %s", ident.Driver);
         LogMsg1("descr      : %s", ident.Description);
         LogMsg2("driver ver : 0x%08X-%08X", ident.DriverVersion.HighPart, ident.DriverVersion.LowPart);
         LogMsg1("vendor id  : 0x%08X", ident.VendorId);
         LogMsg1("device id  : 0x%08X", ident.DeviceId);
         LogMsg1("subsys id  : 0x%08X", ident.SubSysId);
         LogMsg(_LogFmt("device guid: %08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X", ident.DeviceIdentifier.Data1,
                        ident.DeviceIdentifier.Data2, ident.DeviceIdentifier.Data3, ident.DeviceIdentifier.Data4[0],
                        ident.DeviceIdentifier.Data4[1], ident.DeviceIdentifier.Data4[2], ident.DeviceIdentifier.Data4[3],
                        ident.DeviceIdentifier.Data4[4], ident.DeviceIdentifier.Data4[5], ident.DeviceIdentifier.Data4[6],
                        ident.DeviceIdentifier.Data4[7]));
         HMONITOR hMonitor = pD3D->GetAdapterMonitor(nAdapter);
         MONITORINFO mi = {0};
         mi.cbSize = sizeof(MONITORINFO);
         if (hMonitor && GetMonitorInfo(hMonitor, &mi))
            LogMsg2("desktop res: %d x %d", mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top);
      }
      info->p_ddraw_desc = ident.Description;
      info->p_ddraw_guid = NULL;
      guid.Data1 = nAdapter;
      GetDevices(pD3D, info, nAdapter, &guid);
      LogDecIndent();
   }
   LogDecIndent();
   LogMsg("Enumeration done");
}

static void GetDevices(IDirect3D9 *pD3D, lgd3ds_d3d9_enum_info *info, UINT nAdapter, const GUID *pGuid)
{
   D3DCAPS9 caps;
   HRESULT hr = pD3D->GetDeviceCaps(nAdapter, D3DDEVTYPE_HAL, &caps);
   if (FAILED(hr))
   {
      LogMsg("Device Validation");
      LogIncIndent();
      if (hr == D3DERR_NOTAVAILABLE)
         LogMsg("** failed, no hardware 3D support, make sure hardware acceleration is enabled in the driver/OS");
      else if (hr == D3DERR_OUTOFVIDEOMEMORY)
         LogMsg("** failed, device out of video memory");
      else
         LogMsg1("** failed, could not query device caps (%s)", WhatD3DError(hr));
      LogDecIndent();
      return;
   }
   info->num_supported = 0;
   bWindowed = TRUE;
   no_d3d = FALSE;
   nLastMode = -1;
   bDepthBuffer = caps.ZCmpCaps != 0;
   const D3DFORMAT formats[] = { D3DFMT_R5G6B5, D3DFMT_X8R8G8B8 };
   LogMsg("Modes");
   LogIncIndent();
   for (UINT i = 0; i < 2; i++)
   {
      D3DFORMAT fmt = formats[i];
      UINT nModes = pD3D->GetAdapterModeCount(nAdapter, fmt);
      for (UINT nMode = 0; nMode < nModes; nMode++)
      {
         D3DDISPLAYMODE mode;
         if (SUCCEEDED(pD3D->EnumAdapterModes(nAdapter, fmt, nMode, &mode)))
            c_EnumDisplayModesCallback(info, &mode);
      }
   }
   LogDecIndent();
   if (info->num_supported > 0)
   {
      AddDesktopModes(info);
      LogMsg("Device Validation");
      LogIncIndent();
      c_EnumDevicesCallback(&caps, info, pGuid);
      LogDecIndent();
   }
   else
   {
      LogMsg("Device Validation");
      LogIncIndent();
      LogMsg("** failed, no supported display modes found");
      LogDecIndent();
   }
}

static void c_EnumDisplayModesCallback(lgd3ds_d3d9_enum_info *info, const D3DDISPLAYMODE *pMode)
{
   int nDepth = D3DFormatBitDepth(pMode->Format);
   if (!nDepth)
      return;
   int mode = gr_mode_from_info(pMode->Width, pMode->Height, nDepth);
   if (mode < 0 || mode == nLastMode)
      return;
   nLastMode = mode;
   int i;
   for (i = 0; i < info->num_supported; i++)
      if (info->supported_modes[i] == mode)
         break;
   if (i >= info->num_supported)
   {
      info->supported_modes[info->num_supported++] = (short)mode;
      LogMsg3("%d x %d x %d", pMode->Width, pMode->Height, nDepth);
   }
}

static BOOL c_EnumDevicesCallback(D3DCAPS9 *pCaps, lgd3ds_d3d9_enum_info *info, const GUID *pGuid)
{
    lgd3ds_device_info* device_info;
    ulong capabilities_flags = 0;
    int malloc_size;

    if (!(pCaps->ShadeCaps & D3DPSHADECAPS_COLORGOURAUDRGB))
    {
        LogMsg("** failed color gouraud shading");
        return FALSE;
    }
    if (!(pCaps->TextureCaps & D3DPTEXTURECAPS_ALPHA))
    {
        LogMsg("** failed alpha blending");
        return FALSE;
    }
    if (!(pCaps->DevCaps & (D3DDEVCAPS_TEXTURESYSTEMMEMORY | D3DDEVCAPS_TEXTUREVIDEOMEMORY)))
    {
        LogMsg("** failed texture wrapping");
        return FALSE;
    }

    if (pCaps->RasterCaps & D3DPRASTERCAPS_ZBUFFERLESSHSR)
        pCaps->RasterCaps &= ~D3DPRASTERCAPS_FOGTABLE;

    if (pCaps->RasterCaps & D3DPRASTERCAPS_FOGTABLE)
        capabilities_flags = LGD3DF_CAN_DO_TABLE_FOG;
    else if (info->requested_flags & LGD3DF_TABLE_FOG)
    {
        LogMsg("** failed table fog");
        return TRUE;
    }

    if (pCaps->RasterCaps & D3DPRASTERCAPS_FOGVERTEX)
        capabilities_flags |= LGD3DF_CAN_DO_VERTEX_FOG;
    else if (info->requested_flags & LGD3DF_VERTEX_FOG)
    {
        LogMsg("** failed vertex fog");
        return TRUE;
    }

    if (pCaps->ShadeCaps & D3DPSHADECAPS_ALPHAGOURAUDBLEND)
        capabilities_flags |= LGD3DF_CAN_DO_ITERATE_ALPHA;

    if (bDepthBuffer)
    {
        capabilities_flags |= LGD3DF_CAN_DO_ZBUFFER;
        if (pCaps->RasterCaps & D3DPRASTERCAPS_WBUFFER)
            capabilities_flags |= LGD3DF_CAN_DO_WBUFFER;
    }

    if (bWindowed)
        capabilities_flags |= LGD3DF_CAN_DO_WINDOWED;

    if (pCaps->MaxTextureBlendStages >= 2 && pCaps->MaxSimultaneousTextures >= 2
        && (pCaps->FVFCaps & D3DFVFCAPS_TEXCOORDCOUNTMASK) >= 2)
        capabilities_flags |= LGD3DF_CAN_DO_SINGLE_PASS_MT;
    else
        LogMsg("no multi-texture");

    if (pCaps->RasterCaps & D3DPRASTERCAPS_DITHER)
        capabilities_flags |= LGD3DF_CAN_DO_DITHER;

    if (info->device_number >= MAX_DEVICES)
    {
        LogMsg("** too many devices enumerated, can't add this");
        return TRUE;
    }
    malloc_size = sizeof(lgd3ds_device_info) + strlen(info->p_ddraw_desc) + 1
        + sizeof(D3DCAPS9) + (info->num_supported + 1) * sizeof(short);
    if (info->p_ddraw_guid)
    {
        device_info = (lgd3ds_device_info*)Malloc(malloc_size + sizeof(GUID));
        device_info->p_ddraw_guid = (GUID*)((char*)device_info + malloc_size);
        *device_info->p_ddraw_guid = *info->p_ddraw_guid;
    }
    else
    {
        device_info = (lgd3ds_device_info*)Malloc(malloc_size);
        device_info->p_ddraw_guid = NULL;
    }

    device_info->device_guid = *pGuid;
    device_info->supported_modes = (short*)(device_info + 1);
    if (info->num_supported > 0)
        memcpy(device_info->supported_modes, info->supported_modes, info->num_supported * sizeof(short));
    device_info->supported_modes[info->num_supported] = -1;
    D3DCAPS9 *pDesc = (D3DCAPS9*)(device_info->supported_modes + info->num_supported + 1);
    device_info->device_desc = (DevDesc*)pDesc;
    *pDesc = *pCaps;
    device_info->p_ddraw_desc = (char*)(pDesc + 1);
    strcpy(device_info->p_ddraw_desc, info->p_ddraw_desc);
    device_info->flags = capabilities_flags;

    psDeviceList[info->device_number++] = device_info;
    LogMsg2("validated ok, device added (%d, %X)", info->device_number - 1, capabilities_flags);
    return FALSE;
}
