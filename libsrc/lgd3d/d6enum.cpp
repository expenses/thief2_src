// $Header: x:/prj/tech/libsrc/lgd3d/RCS/enum.cpp 1.7 1998/02/16 15:08:00 KEVIN Exp $
#include <windows.h>
#include <ddraw.h>
#include <d3d.h>

#include <comtools.h>
#include <dddynf.h>
#include <lgassert.h>
#include <memall.h>
#include <dev2d.h>
#include <d6check.h>
#include <lgd3d.h>
#include <setup.h>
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
#define TEXTURE_FLAGS (              \
   D3DDEVCAPS_TEXTURENONLOCALVIDMEM| \
   D3DDEVCAPS_TEXTURESYSTEMMEMORY|   \
   D3DDEVCAPS_TEXTUREVIDEOMEMORY)

typedef struct lgd3ds_device_enum_info {
   LPGUID   p_ddraw_guid;
   int      device_number;
   char *   p_ddraw_desc;
   short    supported_modes[GRD_MODES];
   int      num_supported;
   ulong    requested_flags;
} lgd3ds_device_enum_info;

int num_devices = -2;
lgd3ds_device_info *psDeviceList[MAX_DEVICES];
BOOL no_d3d = TRUE;
static BOOL enumerated_d3d9;
int bDepthBuffer;
int bWindowed;

static BOOL PASCAL c_DDEnumCallback(LPGUID lpGUID, char *lpDriverDescription, char *lpDriverName, void *lpContext);
static void GetDevices(lgd3ds_device_enum_info *info);
static HRESULT WINAPI c_EnumDisplayModesCallback(LPDDSURFACEDESC pSD, LPVOID data);
static HRESULT WINAPI c_EnumDevicesCallback(LPGUID lpGuid, LPSTR lpDeviceDescription, LPSTR lpDeviceName, LPD3DDEVICEDESC pDeviceDesc, LPD3DDEVICEDESC lpD3DHELDeviceDesc, LPVOID lpUserArg);

int lgd3d_enumerate_devices_d3d9(DWORD flags);
extern "C" void lgd3d_unenumerate_devices(void);

int lgd3d_enumerate_devices(void)
{
    return lgd3d_enumerate_devices_capable_of(0);
}

int lgd3d_enumerate_devices_capable_of(DWORD flags)
{
    if (num_devices < -1)
    {
        if (config_is_defined("use_d3d_display"))
        {
            if (LoadDirect3D9())
            {
                if (!enumerated_d3d9)
                {
                    lgd3d_unenumerate_devices();
                    enumerated_d3d9 = TRUE;
                }
                return lgd3d_enumerate_devices_d3d9(flags);
            }
            return num_devices;
        }
        if (enumerated_d3d9 == TRUE)
        {
            lgd3d_unenumerate_devices();
            enumerated_d3d9 = FALSE;
        }
        if (!LoadDirectDraw())
        {
            num_devices = -1;
            return -1;
        }
        {
            lgd3ds_device_enum_info sDEinfo;
            sDEinfo.device_number = 0;
            sDEinfo.requested_flags = flags;
            LogMsg("Enumerating DX6 adapters...");
            LogIncIndent();
            DynDirectDrawEnumerate(c_DDEnumCallback, &sDEinfo);
            LogDecIndent();
            LogMsg("Enumeration done");
            if (sDEinfo.device_number == 0)
                LogMsg("** failed to find any supported hardware 3D devices, make sure hardware acceleration is enabled in the driver/OS");
            if (no_d3d && sDEinfo.device_number == 0)
                num_devices = -1;
            else
                num_devices = sDEinfo.device_number;
        }
    }
    return num_devices;
}

extern "C" void lgd3d_unenumerate_devices(void)
{
   int i;
   for (i = 0; i < num_devices; i++) {

      Free(psDeviceList[i]);
      psDeviceList[i] = NULL;
   }
   num_devices = -2;
}


lgd3ds_device_info *lgd3d_get_device_info(int device_number)
{
#line 144
   AssertMsg1(num_devices > device_number, "Invalid device number: %d", device_number);
   return psDeviceList[device_number];
}

#ifdef SHIP
#define EnumSpew(x)
#else
#define EnumSpew(x) mprintf x
#endif

static BOOL PASCAL c_DDEnumCallback(LPGUID lpGUID, char *lpDriverDescription, char *lpDriverName, void *lpContext)
{
   lgd3ds_device_enum_info *info = (lgd3ds_device_enum_info *)lpContext;

   LogMsg1("Adapter \"%s\"", lpDriverName);
   LogIncIndent();
   if (LogGetOptions() & kLogToAll)
   {
      LogMsg1("descr     : %s", lpDriverDescription);
      if (lpGUID)
         LogMsg(_LogFmt("ddraw guid: %08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X", lpGUID->Data1, lpGUID->Data2,
                        lpGUID->Data3, lpGUID->Data4[0], lpGUID->Data4[1], lpGUID->Data4[2], lpGUID->Data4[3],
                        lpGUID->Data4[4], lpGUID->Data4[5], lpGUID->Data4[6], lpGUID->Data4[7]));
   }
   info->p_ddraw_guid = lpGUID;
   info->p_ddraw_desc = lpDriverDescription;
   GetDevices(info);
   LogDecIndent();

   return DDENUMRET_OK;
}

static BOOL IsModeListed(const short *pModes, short mode)
{
   for (; *pModes != -1; pModes++)
      if (*pModes == mode)
         return TRUE;
   return FALSE;
}

static void AddDesktopModes(lgd3ds_device_enum_info *info)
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

static void GetDevices(lgd3ds_device_enum_info *info)
{
   LPDIRECT3D3 lpd3d;
   LPDIRECTDRAW4 lpdd4;
   LPDIRECTDRAW lpdd;
   DDCAPS ddcaps;

   if (DynDirectDrawCreate(info->p_ddraw_guid, &lpdd, NULL) < 0)
   {
      LogMsg("** failed to create ddraw object");
      return;
   }
   if (lpdd->QueryInterface(IID_IDirectDraw4, (void**)&lpdd4) < 0)
      LogMsg("** failed to obtain ddraw4 interface");
   else
   {
      memset(&ddcaps, 0, sizeof(ddcaps));
      ddcaps.dwSize = sizeof(ddcaps);
      if (lpdd4->GetCaps(&ddcaps, NULL) < 0 || !(ddcaps.dwCaps & DDCAPS_3D))
         LogMsg("** not a 3D adapter");
      else
      {
         bDepthBuffer = (ddcaps.ddsCaps.dwCaps & DDSCAPS_ZBUFFER) != 0;
         bWindowed = (ddcaps.dwCaps2 & DDCAPS2_CANRENDERWINDOWED) != 0;
         if (lpdd4->QueryInterface(IID_IDirect3D3, (void**)&lpd3d) < 0 || !lpd3d)
            LogMsg("** failed to obtain D3D interface");
         else
         {
            no_d3d = FALSE;
            LogMsg("Modes");
            LogIncIndent();
            info->num_supported = 0;
            ((IDirectDraw*)lpdd4)->EnumDisplayModes(0, NULL, info, c_EnumDisplayModesCallback);
            LogDecIndent();
            if (info->num_supported > 0)
            {
               AddDesktopModes(info);
               LogMsg("Enumerating 3D devices...");
               LogIncIndent();
               lpd3d->EnumDevices(c_EnumDevicesCallback, info);
               LogDecIndent();
               LogMsg("Enumeration done");
            }
            else
               LogMsg("** failed, no supported display modes found");
            if (lpd3d)
               lpd3d->Release();
            lpd3d = NULL;
         }
      }
      if (lpdd4)
         lpdd4->Release();
      lpdd4 = NULL;
   }
   if (lpdd)
      lpdd->Release();
   lpdd = NULL;
}


static HRESULT WINAPI c_EnumDisplayModesCallback(LPDDSURFACEDESC pSD, LPVOID data)
{
   lgd3ds_device_enum_info *info = (lgd3ds_device_enum_info *)data;
   int mode = gr_mode_from_info(pSD->dwWidth, pSD->dwHeight, 
      pSD->ddpfPixelFormat.dwRGBBitCount);

   if (mode < 0)
      return D3DENUMRET_OK;

   // first make sure we haven't already listed this mode as supported
   int i;
   for (i=0; i<info->num_supported; i++)
      if (info->supported_modes[i] == mode) break;

   if (i<info->num_supported)
      return D3DENUMRET_OK;

   info->supported_modes[info->num_supported++] = (short )mode;
   LogMsg3("%d x %d x %d", pSD->dwWidth, pSD->dwHeight, pSD->ddpfPixelFormat.dwRGBBitCount);
   return D3DENUMRET_OK;
}

static HRESULT WINAPI c_EnumDevicesCallback(LPGUID lpGuid, LPSTR lpDeviceDescription, LPSTR lpDeviceName, LPD3DDEVICEDESC pDeviceDesc, LPD3DDEVICEDESC lpD3DHELDeviceDesc, LPVOID lpUserArg)
{
    lgd3ds_device_enum_info* info = (lgd3ds_device_enum_info*)lpUserArg;
    lgd3ds_device_info* device_info;
    ulong capabilities_flags = 0;
    int malloc_size;
    BOOL bLog = LogGetOptions() & kLogToAll;

    if (bLog)
    {
        LogMsg1("Device \"%s\"", lpDeviceName);
        LogIncIndent();
        LogMsg1("descr      : %s", lpDeviceDescription);
        LogMsg(_LogFmt("device guid: %08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X", lpGuid->Data1, lpGuid->Data2,
                       lpGuid->Data3, lpGuid->Data4[0], lpGuid->Data4[1], lpGuid->Data4[2], lpGuid->Data4[3],
                       lpGuid->Data4[4], lpGuid->Data4[5], lpGuid->Data4[6], lpGuid->Data4[7]));
        LogMsg("Device Validation");
        LogDecIndent();
    }

    if (pDeviceDesc->dcmColorModel == 0)
    {
        if (!bLog)
            return D3DENUMRET_OK;
        LogIncIndent();
        LogIncIndent();
        LogMsg("** failed, no HW support");
        LogDecIndent();
        LogDecIndent();
        return D3DENUMRET_OK;
    }
    if (!(pDeviceDesc->dwDeviceRenderBitDepth & (DDBD_16 | DDBD_32)))
    {
        if (!bLog)
            return D3DENUMRET_OK;
        LogIncIndent();
        LogIncIndent();
        LogMsg("** failed, no 16-bit/32-bit support");
        LogDecIndent();
        LogDecIndent();
        return D3DENUMRET_OK;
    }
    if (!(pDeviceDesc->dcmColorModel & D3DCOLOR_RGB))
    {
        if (!bLog)
            return D3DENUMRET_OK;
        LogIncIndent();
        LogIncIndent();
        LogMsg("** failed, no RGB support");
        LogDecIndent();
        LogDecIndent();
        return D3DENUMRET_OK;
    }
    if (!(pDeviceDesc->dpcTriCaps.dwShadeCaps & D3DPSHADECAPS_COLORGOURAUDRGB))
    {
        if (!bLog)
            return D3DENUMRET_OK;
        LogIncIndent();
        LogIncIndent();
        LogMsg("** failed color gouraud shading");
        LogDecIndent();
        LogDecIndent();
        return D3DENUMRET_OK;
    }
    if (!(pDeviceDesc->dpcTriCaps.dwTextureCaps & D3DPTEXTURECAPS_ALPHA))
    {
        if (!bLog)
            return D3DENUMRET_OK;
        LogIncIndent();
        LogIncIndent();
        LogMsg("** failed alpha blending");
        LogDecIndent();
        LogDecIndent();
        return D3DENUMRET_OK;
    }
    if (!(pDeviceDesc->dwDevCaps & TEXTURE_FLAGS))
    {
        if (!bLog)
            return D3DENUMRET_OK;
        LogIncIndent();
        LogIncIndent();
        LogMsg("** failed texture mapping");
        LogDecIndent();
        LogDecIndent();
        return D3DENUMRET_OK;
    }

    if (pDeviceDesc->dpcTriCaps.dwRasterCaps & D3DPRASTERCAPS_ZBUFFERLESSHSR)
        pDeviceDesc->dpcTriCaps.dwRasterCaps &= ~D3DPRASTERCAPS_FOGTABLE;

    if (pDeviceDesc->dpcTriCaps.dwRasterCaps & D3DPRASTERCAPS_FOGTABLE)
        capabilities_flags = LGD3DF_CAN_DO_TABLE_FOG;
    else if (info->requested_flags & LGD3DF_TABLE_FOG)
    {
        if (!bLog)
            return D3DENUMRET_OK;
        LogIncIndent();
        LogIncIndent();
        LogMsg("** failed table fog");
        LogDecIndent();
        LogDecIndent();
        return D3DENUMRET_OK;
    }

    if (pDeviceDesc->dpcTriCaps.dwRasterCaps & D3DPRASTERCAPS_FOGVERTEX)
        capabilities_flags |= LGD3DF_CAN_DO_VERTEX_FOG;
    else if (info->requested_flags & LGD3DF_VERTEX_FOG)
    {
        if (!bLog)
            return D3DENUMRET_OK;
        LogIncIndent();
        LogIncIndent();
        LogMsg("** failed vertex fog");
        LogDecIndent();
        LogDecIndent();
        return D3DENUMRET_OK;
    }

    if (pDeviceDesc->dpcTriCaps.dwShadeCaps & D3DPSHADECAPS_ALPHAGOURAUDBLEND)
        capabilities_flags |= LGD3DF_CAN_DO_ITERATE_ALPHA;

    if (bDepthBuffer)
    {
        capabilities_flags |= LGD3DF_CAN_DO_ZBUFFER;
        if (pDeviceDesc->dpcTriCaps.dwRasterCaps & D3DPRASTERCAPS_WBUFFER)
            capabilities_flags |= LGD3DF_CAN_DO_WBUFFER;
    }

    if (bWindowed)
        capabilities_flags |= LGD3DF_CAN_DO_WINDOWED;

    if (pDeviceDesc->wMaxTextureBlendStages >= 2 && pDeviceDesc->wMaxSimultaneousTextures >= 2
        && (pDeviceDesc->dwFVFCaps & D3DFVFCAPS_TEXCOORDCOUNTMASK) >= 2)
        capabilities_flags |= LGD3DF_CAN_DO_SINGLE_PASS_MT;
    else if (bLog)
    {
        LogIncIndent();
        LogIncIndent();
        LogMsg("no multi-texture");
        LogDecIndent();
        LogDecIndent();
    }

    if (pDeviceDesc->dpcTriCaps.dwRasterCaps & D3DPRASTERCAPS_DITHER)
        capabilities_flags |= LGD3DF_CAN_DO_DITHER;

    if (pDeviceDesc->dpcTriCaps.dwRasterCaps & D3DPRASTERCAPS_ANTIALIASSORTINDEPENDENT)
        capabilities_flags |= LGD3DF_CAN_DO_ANTIALIAS;

    if (info->device_number >= MAX_DEVICES)
    {
        if (!bLog)
            return D3DENUMRET_OK;
        LogIncIndent();
        LogIncIndent();
        LogMsg("** too many devices enumerated, can't add this");
        LogDecIndent();
        LogDecIndent();
        return D3DENUMRET_OK;
    }
    malloc_size = sizeof(lgd3ds_device_info) + strlen(info->p_ddraw_desc) + 1
        + sizeof(D3DDEVICEDESC) + (info->num_supported + 1) * sizeof(short);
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

    device_info->device_guid = *lpGuid;
    device_info->supported_modes = (short*)(device_info + 1);
    if (info->num_supported > 0)
        memcpy(device_info->supported_modes, info->supported_modes, info->num_supported * sizeof(short));
    device_info->supported_modes[info->num_supported] = -1;
    device_info->device_desc = (DevDesc*)(device_info->supported_modes + info->num_supported + 1);
    *device_info->device_desc = *pDeviceDesc;
    device_info->p_ddraw_desc = (char*)(device_info->device_desc + 1);
    strcpy(device_info->p_ddraw_desc, info->p_ddraw_desc);
    device_info->flags = capabilities_flags;

    psDeviceList[info->device_number++] = device_info;
    if (!bLog)
        return D3DENUMRET_OK;
    LogIncIndent();
    LogIncIndent();
    LogMsg2("validated ok, device added (%d, %X)", info->device_number - 1, capabilities_flags);
    LogDecIndent();
    LogDecIndent();
    return D3DENUMRET_OK;
}

