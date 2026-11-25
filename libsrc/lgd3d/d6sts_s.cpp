// $Header: x:/prj/tech/libsrc/lgd3d/RCS/texture.c 1.45 1998/04/27 15:00:24 KEVIN Exp $
#include <windows.h>
#include <ddraw.h>
#include <d3d.h>
#include <lgd3d.h>
#include <d6states.h>
#include <tdrv.h>
#include <tmgr.h>
#include <lglog.h>
#include <dbg.h>
#include <lgassert.h>
#include <d6hrmsg.h>
#include <d6check.h>
#include <malloc.h>
#include <stddef.h>
#include <string.h>
#include <appagg.h>
#include <wdispapi.h>
#include <wdispcb.h>
#include <cbchain.h>
#include <texture.h>
#include <resmtl.h>
#include <config.h>
#include <lglog.h>
#include <lgassert.h>

cD6States* pcStates = NULL;

extern BOOL g_bLightmapMipmapLinear;
extern DDPIXELFORMAT g_DXTTexFormat[5];

extern "C" {
extern BOOL lgd3d_punt_d3d;
#define PUNT_D3D lgd3d_punt_d3d
BOOL b_SS2_UseSageTexManager = FALSE;



sTexBlendArgs sTexBlendArgsProtos[4][2] = {
    { { D3DTOP_MODULATE, 2, 0, D3DTOP_SELECTARG2, 2, 0 }, { D3DTOP_DISABLE, 2, 1, D3DTOP_DISABLE, 2, 0 } },
    { { D3DTOP_MODULATE, 2, 0, D3DTOP_MODULATE, 2, 0 }, { D3DTOP_DISABLE, 2, 1, D3DTOP_DISABLE, 2, 0 } },
    { { D3DTOP_BLENDDIFFUSEALPHA, 2, 0, D3DTOP_SELECTARG2, 2, 0 }, { D3DTOP_DISABLE, 2, 1, D3DTOP_DISABLE, 2, 0 } },
    { { D3DTOP_MODULATE, 2, 0, D3DTOP_MODULATE, 2, 0 }, { D3DTOP_DISABLE, 2, 1, D3DTOP_DISABLE, 2, 0 } },
};
sTexBlendArgs sMultiTexBlendArgsProtos[4][2] = {
    { { D3DTOP_SELECTARG1, 2, 0, D3DTOP_DISABLE, 2, 0 }, { D3DTOP_MODULATE, 2, 1, D3DTOP_DISABLE, 2, 0 } },
    { { D3DTOP_SELECTARG1, 2, 0, D3DTOP_SELECTARG2, 2, 0 }, { D3DTOP_SELECTARG2, 2, 1, D3DTOP_MODULATE, 2, 1 } },
    { { D3DTOP_MODULATE, 2, 0, D3DTOP_SELECTARG1, 2, 0 }, { D3DTOP_BLENDTEXTUREALPHA, 2, 1, D3DTOP_SELECTARG2, 2, 1 } },
    { { D3DTOP_SELECTARG1, 2, 0, D3DTOP_MODULATE, 2, 0 }, { D3DTOP_MODULATE, 2, 1, D3DTOP_DISABLE, 2, 0 } },
};

extern "C" void lgd3d_set_lightmap_scale(int scale)
{
    if (scale == 4)
        sMultiTexBlendArgsProtos[0][1].eColorOperation = sMultiTexBlendArgsProtos[3][1].eColorOperation = D3DTOP_MODULATE4X;
    else if (scale == 2)
        sMultiTexBlendArgsProtos[0][1].eColorOperation = sMultiTexBlendArgsProtos[3][1].eColorOperation = D3DTOP_MODULATE2X;
    else
        sMultiTexBlendArgsProtos[0][1].eColorOperation = sMultiTexBlendArgsProtos[3][1].eColorOperation = D3DTOP_MODULATE;
}


extern texture_manager* g_tmgr;
extern ushort** grd_pal16_list;
static void GetAvailableTexMem(DWORD *local, DWORD *agp);
static HRESULT WINAPI EnumTextureFormatsCallback(LPDDPIXELFORMAT lpDDPixFmt, LPVOID lpContext);
static ushort* texture_pal_opaque[256];
static ushort* texture_pal_trans[256];
static IDirectDrawPalette* lpDDPalTexture[256];
extern void lgd3d_get_trans_texture_bitmask(grs_rgb_bitmask*);
extern void lgd3d_get_opaque_texture_bitmask(grs_rgb_bitmask*);
extern int mprintf(const char*, ...);
}


extern unsigned char *lgd3d_clut;

#define NONLOCAL_CAPS DDSCAPS_TEXTURE | DDSCAPS_VIDEOMEMORY | DDSCAPS_NONLOCALVIDMEM | DDSCAPS_ALLOCONLOAD
#define LOCAL_CAPS DDSCAPS_TEXTURE | DDSCAPS_VIDEOMEMORY | DDSCAPS_LOCALVIDMEM | DDSCAPS_ALLOCONLOAD
#define MEMORY_TYPE_MASK (DDSCAPS_SYSTEMMEMORY | DDSCAPS_VIDEOMEMORY | DDSCAPS_LOCALVIDMEM | DDSCAPS_NONLOCALVIDMEM)

#define PF_GENERIC   0
#define PF_RGB       1
#define PF_ALPHA     2
#define PF_MASK      3
#define PF_MAX       3
#define PF_TRANS     128
#define PF_ALPHA_1BIT 0x20
#define PF_STAGE_SHIFT 6

#define GBitMask15 0x3e0

extern D3DDEVICEDESC g_sD3DDevDesc;


static ushort default_alpha_pal[256]; static ushort* alpha_pal = NULL;
static int callback_id = 0;
static unsigned short** texture_pal_list[4] = { texture_pal_opaque, texture_pal_opaque, &alpha_pal, texture_pal_trans };
extern "C" BOOL lgd3d_blend_trans = TRUE;

#define SET_RENDER_STATE(dev, state, val) \
    ((LPDIRECT3DDEVICE3)(dev))->SetRenderState((state), (val))
#define SET_TSS(dev, stage, state, val) \
    ((LPDIRECT3DDEVICE3)(dev))->SetTextureStageState((stage), (state), (val))
#define SET_RS(dev, st, val) \
    IDirect3DDevice3_SetRenderState((IDirect3DDevice3*)(dev), (D3DRENDERSTATETYPE)(st), (val))
#define SET_STS(dev, st, ty, val) \
    IDirect3DDevice3_SetTextureStageState((IDirect3DDevice3*)(dev), (st), (D3DTEXTURESTAGESTATETYPE)(ty), (val))
#define D6CheckedSetRS(state, val) \
    { HRESULT hResult = SET_RS(g_lpD3Ddevice, state, val); CheckHResult(hResult, "SetRenderStateForGlobal failed"); }
#define D6CheckedSetTSS(stage, type, val) \
    { HRESULT hResult = SET_STS(g_lpD3Ddevice, stage, type, val); CheckHResult(hResult, "SetTextureStageState failed"); }
#define D6CheckedSetTexture(stage, tex) \
    { HRESULT hResult = ((LPDIRECT3DDEVICE3)g_lpD3Ddevice)->SetTexture(stage, (LPDIRECT3DTEXTURE2)(tex)); CheckHResult(hResult, "SetTexture failed"); }
#define D6CheckedSetTexBlend(stage, b) \
    D6CheckedSetTSS(stage, D3DTSS_COLOROP, (b)->eColorOperation); \
    D6CheckedSetTSS(stage, D3DTSS_COLORARG1, (b)->dwColorArg1); \
    D6CheckedSetTSS(stage, D3DTSS_COLORARG2, (b)->dwColorArg2); \
    D6CheckedSetTSS(stage, D3DTSS_ALPHAOP, (b)->eAlphaOperation); \
    D6CheckedSetTSS(stage, D3DTSS_ALPHAARG1, (b)->dwAlphaArg1); \
    D6CheckedSetTSS(stage, D3DTSS_ALPHAARG2, (b)->dwAlphaArg2)
#define AssertTexId(id) AssertMsg1((id) >= 0 && (id) < LGD3D_MAX_TEXTURES, "Invalid texture id: %i", id)


static inline ULONG ReleaseCOM(void* p)
{
    if (p)
        return ((ULONG(__stdcall*)(void*))(*(void***)p)[2])(p);
    return 0;
}


#define TEX_SIZE_LOGS 13
#define TEX_SIZE_COUNT (TEX_SIZE_LOGS * TEX_SIZE_LOGS * TEX_SIZE_LOGS)

static int init_size_tables(int** out_array);
static void CheckSurfaces(sWinDispDevCallbackInfo *info);
static void InitDefaultTexture(int size);
static void blit_8to16(tdrv_texture_info *info, ushort *dst, int drow, ushort *pal);
static void blit_8to16_trans(tdrv_texture_info *info, ushort *dst, int drow, ushort *pal);
static void blit_8to16_clut(tdrv_texture_info *info, ushort *dst, int drow, ushort *pal);
static void blit_8to16_scale(tdrv_texture_info *info, ushort *dst, int drow, ushort *pal);
static void blit_8to16_clut_scale(tdrv_texture_info *info, ushort *dst, int drow, ushort *pal);
static void blit_8to8(tdrv_texture_info *info, uchar *dst, int drow);
static void blit_8to8_clut(tdrv_texture_info *info, uchar *dst, int drow);
static void blit_8to8_scale(tdrv_texture_info *info, uchar *dst, int drow);
static void blit_8to8_clut_scale(tdrv_texture_info *info, uchar *dst, int drow);
static void blit_16to16(tdrv_texture_info *info, ushort *dst, int drow);
static void blit_16to16_scale(tdrv_texture_info *info, ushort *dst, int drow);
static void blit_32to32(tdrv_texture_info *info, ushort *dst, int drow);
static void blit_32to32_trans(tdrv_texture_info *info, ushort *dst, int drow);
static void blit_32to32_scale(tdrv_texture_info *info, ushort *dst, int drow);
static void blit_32to16(tdrv_texture_info *info, ushort *dst, uint drow);
static void blit_dxt(tdrv_texture_info *info, uchar *dst, uint dpitch);


cD6States::cD6States():
    m_bTexture_RGB(0), m_bUsingLocalMem(0), m_bLocalMem_available(0),
    m_bAGP_available(0), m_bWBuffer(0), m_bSpecular(0), m_bTextureListInitialized(0)
{
    m_bCanDither = 0;
    m_bCanAntialias = 0;
    m_bCanModulate = 0;
    m_bCanModulateAlpha = 0;
    m_texture_size_list = NULL;
    m_psCurrentRS = NULL;
    m_psSetRS = NULL;
    m_bAlphaModulated = 0;
}

int cD6States::Initialize(DWORD dwRequestedFlags)
{
    int i;
    IWinDisplayDevice* pWinDisplayDevice;

    g_bLightmapMipmapLinear = 0;
    config_get_int("lm_mipmap_mode", &g_bLightmapMipmapLinear);
    g_bLightmapMipmapLinear = (g_bLightmapMipmapLinear == 1);

    m_texture_caps = g_sD3DDevDesc.dpcTriCaps.dwTextureCaps;

    m_bWBuffer = (dwRequestedFlags & LGD3DF_WBUFFER) ? 1 : 0;

    EnumerateTextureFormats();

    for (i = 0; i < 0x100; i++)
    {
        texture_pal_opaque[i] = 0;
        texture_pal_trans[i] = 0;
        lpDDPalTexture[i] = 0;
    }

    SetPalSlotFlags(0, 0x100, grd_pal, 0, 3);
    alpha_pal = default_alpha_pal;

    pcStates->SetChromaKey(m_psCurrentRS->chroma_r,
                           m_psCurrentRS->chroma_g,
                           m_psCurrentRS->chroma_b);

    memset(&g_saTextures, 0, sizeof(g_saTextures));
    m_bTextureListInitialized = 1;

    pWinDisplayDevice = (IWinDisplayDevice*)_AppGetAggregated(IID_IWinDisplayDevice);
    pWinDisplayDevice->AddTaskSwitchCallback(CheckSurfaces);
    if (pWinDisplayDevice)
        pWinDisplayDevice->Release();
    pWinDisplayDevice = NULL;

    InitDefaultTexture(0x10);

    InitTextureManager();

    return SetDefaultsStates(dwRequestedFlags);
}

void cD6States::EnumerateTextureFormats()
{
    HRESULT hr;
    D3DDEVICEDESC hal;
    D3DDEVICEDESC hel;
    DDSURFACEDESC2 ddsd;
    IDirectDrawSurface4* pSurf;

    memset(&g_RGBTextureFormat, 0, sizeof(g_RGBTextureFormat));
    memset(&g_TransRGBTextureFormat, 0, sizeof(g_TransRGBTextureFormat));
    memset(&g_PalTextureFormat, 0, sizeof(g_PalTextureFormat));
    memset(&g_8888TexFormat, 0, sizeof(g_8888TexFormat));
    g_b8888supported = 0;
    memset(g_DXTTexFormat, 0, sizeof(g_DXTTexFormat));

    hr = ((LPDIRECT3DDEVICE3)g_lpD3Ddevice)->EnumTextureFormats(EnumTextureFormatsCallback, NULL);
#line 383
    CheckHResult(hr, "EnumTextureFormats failed");

    m_bTexture_RGB = g_bPrefer_RGB;
    g_FormatList[0] = (m_bTexture_RGB != 0) ? &g_RGBTextureFormat : &g_PalTextureFormat;
    if (g_FormatList[0]->dwFlags == 0) {
        m_bTexture_RGB = !m_bTexture_RGB;
        g_FormatList[0] = (m_bTexture_RGB != 0) ? &g_RGBTextureFormat : &g_PalTextureFormat;
        if (g_FormatList[0]->dwFlags == 0) {





            CriticalMsg(D6Msg("Direct3D device does not support 8 bit palettized or 15 or 16 bit RGB textures"));
        }
    }
    g_FormatList[1] = &g_RGBTextureFormat;
    g_FormatList[2] = &g_AlphaTextureFormat;
    g_FormatList[3] = &g_TransRGBTextureFormat;
    g_FormatList[4] = &g_8888TexFormat;
    g_FormatList[5] = &g_8888TexFormat;

    if (bSpewOn != 0) {
        mprintf("Using %s textures\n", (m_bTexture_RGB != 0) ? "16 bit RGB" : "Palettized");
    }

    if (g_AlphaTextureFormat.dwFlags == 0) {
        if (bSpewOn != 0) {
            mprintf("no alpha texture format available.\n");
        }
    }

    memset(&hal, 0, sizeof(hal));
    hal.dwSize = sizeof(hal);
    memset(&hel, 0, sizeof(hel));
    hel.dwSize = sizeof(hel);
    hr = ((LPDIRECT3DDEVICE3)g_lpD3Ddevice)->GetCaps(&hal, &hel);
#line 419
    CheckHResult(hr, "Failed to obtain device caps");
#ifndef SHIP
    if (hal.dwFlags & 2)
        ;
    else
#line 421
        CriticalMsg("No HAL device!");
#endif

    memset(&ddsd, 0, sizeof(ddsd));
    memcpy(&ddsd.ddpfPixelFormat, g_FormatList[0], sizeof(ddsd.ddpfPixelFormat));
    ddsd.dwHeight = 0x100;
    ddsd.dwWidth = 0x100;
    m_bAGP_available = 0;
    m_bLocalMem_available = 0;

    if (hal.dwDevCaps & D3DDEVCAPS_TEXTURENONLOCALVIDMEM) {
        ddsd.dwSize = sizeof(ddsd);
        ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT;
        ddsd.ddsCaps.dwCaps = NONLOCAL_CAPS;
        hr = ((LPDIRECTDRAW4)g_lpDD_ext)->CreateSurface(&ddsd, &pSurf, NULL);
        if ((hr == 0) && pSurf) {
            if (pSurf) {
                ((IUnknown*)pSurf)->Release();
            }
            pSurf = NULL;
            m_bAGP_available = 1;
            m_DeviceSurfaceCaps = NONLOCAL_CAPS;
            if (bSpewOn != 0) {
                mprintf("nonlocal videomemory textures available.\n");
            }
        }
    }
    if (hal.dwDevCaps & D3DDEVCAPS_TEXTUREVIDEOMEMORY) {
        ddsd.dwSize = sizeof(ddsd);
        ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT;
        ddsd.ddsCaps.dwCaps = LOCAL_CAPS;
        hr = ((LPDIRECTDRAW4)g_lpDD_ext)->CreateSurface(&ddsd, &pSurf, NULL);
        if ((hr == 0) && pSurf) {
            if (pSurf) {
                ((IUnknown*)pSurf)->Release();
            }
            pSurf = NULL;
            m_bLocalMem_available = 1;
            m_DeviceSurfaceCaps = LOCAL_CAPS;
            if (bSpewOn != 0) {
                mprintf("local videomemory textures available.\n");
            }
        }
    }
    if ((m_bAGP_available == 0) && (m_bLocalMem_available == 0)) {
        if (bSpewOn != 0) {
            mprintf("No local or nonlocal texture memory! Using system memory textures.\n");
        }
        m_DeviceSurfaceCaps = DDSCAPS_TEXTURE | DDSCAPS_SYSTEMMEMORY | DDSCAPS_ALLOCONLOAD;
    }
    m_bUsingLocalMem = m_bLocalMem_available;
}

int cD6States::EnableMTMode(DWORD dwMTOn)
{
    return 1;
}

void cD6States::SetLightMapMode(ulong flag)
{
}

void cD6States::InitTextureManager()
{
    int nMaxTextures;

   if (g_tmgr!=NULL) {
      g_tmgr->shutdown();
      g_tmgr = NULL;
   }

    g_tmgr = (texture_manager*)get_dopey_texture_manager(pcStates);

    nMaxTextures = 0x1000;
    config_get_int("max_hw_textures", &nMaxTextures);
    if (nMaxTextures < 0x400)
        nMaxTextures = 0x400;
    else if (nMaxTextures > LGD3D_MAX_TEXTURES)
        nMaxTextures = LGD3D_MAX_TEXTURES;

    g_tmgr->init(default_bm, nMaxTextures, m_texture_size_list, init_size_tables(&m_texture_size_list), 1);
}





DWORD cD6States::GetTextureLevel()
{
    return 0;
}

void cD6States::SetPointerToCurrentStates(char* pData)
{
    m_psCurrentRS = (sRenderStates*)pData;
}

void cD6States::SetPointerToSetStates(char* pData)
{
    m_psSetRS = (sRenderStates*)pData;
}



//  render states / texture stage states to their defaults


void cD6States::SetCommonDefaultStates(DWORD dwRequestedFlags, int bMultiTexture)
{
    DWORD dwPasses;
    HRESULT hR;

    memset(m_psCurrentRS, 0, sizeof(sRenderStates));
    memset(m_psSetRS, 0, sizeof(sRenderStates));

    SetTrilinearFiltering(g_bTrilinearFiltering);

    m_psSetRS->dwCullMode = D3DCULL_CCW;
    m_psCurrentRS->dwCullMode = D3DCULL_CCW;
    D6CheckedSetRS(D3DRENDERSTATE_CULLMODE, m_psCurrentRS->dwCullMode);
    D6CheckedSetRS(D3DRENDERSTATE_ALPHAFUNC, D3DCMP_GREATER);
    D6CheckedSetRS(D3DRENDERSTATE_ALPHAREF, g_nAlphaTestRef);
    if (g_nAlphaTestMode)
        D6CheckedSetRS(D3DRENDERSTATE_ALPHATESTENABLE, m_psCurrentRS->bAlphaTestOn);

    m_bCanDither = (dwRequestedFlags & LGD3DF_CAN_DO_DITHER) != 0;
    m_psCurrentRS->bDitheringOn = (m_bCanDither && (dwRequestedFlags & LGD3DF_DITHER)) ? 1 : 0;





#line 543
    D6CheckedSetRS(D3DRENDERSTATE_DITHERENABLE, m_psCurrentRS->bDitheringOn);

    m_bCanAntialias = (dwRequestedFlags & LGD3DF_CAN_DO_ANTIALIAS) != 0;
    m_psCurrentRS->bAntialiasingOn = (m_bCanAntialias && (dwRequestedFlags & LGD3DF_ANTIALIAS)) ? 1 : 0;




    D6CheckedSetRS(D3DRENDERSTATE_ANTIALIAS, (m_psCurrentRS->bAntialiasingOn ? 2 : 0));

    m_psCurrentRS->bUsePalette = 1;
    m_psCurrentRS->nAlphaColor = 0xff;
    pcRenderBuffer->PassAlphaColor(m_psCurrentRS->nAlphaColor);
    m_psCurrentRS->eShadeMode = D3DSHADE_GOURAUD;




    D6CheckedSetRS(D3DRENDERSTATE_SHADEMODE, m_psCurrentRS->eShadeMode);

    if (g_bUseDepthBuffer) {
        m_psCurrentRS->eZenable = m_bWBuffer ? D3DZB_USEW : D3DZB_TRUE;

        D6CheckedSetRS(D3DRENDERSTATE_ZENABLE, m_psCurrentRS->eZenable);

    m_psCurrentRS->bZWriteEnable = 0;
    D6CheckedSetRS(D3DRENDERSTATE_ZWRITEENABLE, m_psCurrentRS->bZWriteEnable);

    m_psCurrentRS->eZCompareFunc = D3DCMP_ALWAYS;
    D6CheckedSetRS(D3DRENDERSTATE_ZFUNC, m_psCurrentRS->eZCompareFunc);
    }

    m_psCurrentRS->bFogOn = 0;
    m_psCurrentRS->dwFogColor = 0;
    m_psCurrentRS->eFogMode = D3DFOG_LINEAR;
    m_psCurrentRS->fFogTableDensity = 0.025f;
    m_psCurrentRS->fFogStart = 10000.0f;
    m_psCurrentRS->fFogEnd = 10000.0f;
    m_psCurrentRS->dcFogSpecular = 0xff000000;
    pcRenderBuffer->PassFogSpecularColor(m_psCurrentRS->dcFogSpecular);

    if (g_bUseTableFog || g_bUseVertexFog) {



        D6CheckedSetRS(D3DRENDERSTATE_FOGENABLE, m_psCurrentRS->bFogOn);

#line 587
        D6CheckedSetRS(D3DRENDERSTATE_FOGCOLOR, m_psCurrentRS->dwFogColor);
        D6CheckedSetRS(D3DRENDERSTATE_FOGTABLEDENSITY, *(DWORD*)&m_psCurrentRS->fFogTableDensity);
        if (g_bUseTableFog)
            D6CheckedSetRS(D3DRENDERSTATE_FOGTABLEMODE, m_psCurrentRS->eFogMode);
    }

    m_psCurrentRS->naTextureId[0] = -1;
    m_psCurrentRS->naTextureId[1] = -1;
    D6CheckedSetTexture(0, NULL);

    m_psCurrentRS->bPerspectiveCorr = 1;
    D6CheckedSetRS(D3DRENDERSTATE_TEXTUREPERSPECTIVE, m_psCurrentRS->bPerspectiveCorr);

    m_psCurrentRS->baChromaKeying[0] = 0;
    D6CheckedSetRS(D3DRENDERSTATE_COLORKEYENABLE, m_psCurrentRS->baChromaKeying[0]);

    m_psCurrentRS->eWrap[0] = D3DTADDRESS_WRAP;
    D6CheckedSetTSS(0, D3DTSS_ADDRESS, m_psCurrentRS->eWrap[0]);

    m_psCurrentRS->eMagTexFilter = D3DTFN_LINEAR;
    m_psCurrentRS->eMinTexFilter = D3DTFN_LINEAR;
    D6CheckedSetTSS(0, D3DTSS_MAGFILTER, m_psCurrentRS->eMagTexFilter);
    D6CheckedSetTSS(0, D3DTSS_MINFILTER, m_psCurrentRS->eMinTexFilter);

    m_psCurrentRS->eLightMapMagFilter = D3DTFN_LINEAR;
    m_psCurrentRS->eLightMapMinFilter = D3DTFN_LINEAR;
    D6CheckedSetTSS(1, D3DTSS_MAGFILTER, m_psCurrentRS->eLightMapMagFilter);
    D6CheckedSetTSS(1, D3DTSS_MINFILTER, m_psCurrentRS->eLightMapMinFilter);

    m_psCurrentRS->dwTexBlendMode[1] = 0;
    m_psCurrentRS->baTextureWithAlpha[0] = 0;
    m_psCurrentRS->baTextureWithAlpha[1] = 0;


    D6CheckedSetRS(D3DRENDERSTATE_SPECULARENABLE, this->m_bSpecular);
    D6CheckedSetRS(D3DRENDERSTATE_STENCILENABLE, 0);

    m_psSetRS->dwNoLightMapLevels = 2;

    m_psCurrentRS->saTexBlend[0] = sTexBlendArgsProtos[0][0];
    m_psCurrentRS->saTexBlend[1] = sTexBlendArgsProtos[0][1];
#line 634
    D6CheckedSetTSS(0, D3DTSS_TEXCOORDINDEX, 0);
    D6CheckedSetTexBlend(0, m_psCurrentRS->saTexBlend);

    if (bMultiTexture) {
        D6CheckedSetTSS(1, D3DTSS_TEXCOORDINDEX, 1);
        D6CheckedSetTexBlend(1, &m_psCurrentRS->saTexBlend[1]);
    }

    hR = IDirect3DDevice3_ValidateDevice(g_lpD3Ddevice, &dwPasses);
    m_bCanModulate = (hR == 0);

    m_psCurrentRS->saTexBlend[0] = sTexBlendArgsProtos[1][0];
    m_psCurrentRS->saTexBlend[1] = sTexBlendArgsProtos[1][1];




    D6CheckedSetTSS(0, D3DTSS_TEXCOORDINDEX, 0);
    D6CheckedSetTexBlend(0, m_psCurrentRS->saTexBlend);

    if (bMultiTexture) {
        D6CheckedSetTSS(1, D3DTSS_TEXCOORDINDEX, 1);
        D6CheckedSetTexBlend(1, &m_psCurrentRS->saTexBlend[1]);
    }

    hR = IDirect3DDevice3_ValidateDevice(g_lpD3Ddevice, &dwPasses);
    m_bCanModulateAlpha = (hR == 0);

    if (m_bCanModulate == 0 && m_bCanModulateAlpha == 0) {
        SetLGD3DErrorCode(LGD3D_EC_VD_MPASS_MT, hR);
#ifndef SHIP
        if (bSpewOn) {
#line 663
            CriticalLGD3DError(LGD3D_EC_VD_MPASS_MT, hR);
        } else {
            WarnLGD3DError(LGD3D_EC_VD_MPASS_MT, hR);
        }
#endif
        lgd3d_g_bInitialized = 0;
    } else if (dwRequestedFlags & LGD3DF_MODULATEALPHA) {
        m_psCurrentRS->dwTexBlendMode[0] = (m_bCanModulateAlpha != 0);
    } else {
        m_psCurrentRS->dwTexBlendMode[0] = (m_bCanModulate == 0);
    }
}


int cD6States::SetDefaultsStates(DWORD dwRequestedFlags)
{
    DWORD dwPasses;
    HRESULT hR;

    SetCommonDefaultStates(dwRequestedFlags, 0);

    memcpy(m_psCurrentRS->saTexBlend,
        sTexBlendArgsProtos[m_psCurrentRS->dwTexBlendMode[0]],
        sizeof(m_psCurrentRS->saTexBlend));
#line 717
    D6CheckedSetTSS(0, D3DTSS_TEXCOORDINDEX, 0);
    D6CheckedSetTexBlend(0, m_psCurrentRS->saTexBlend);

    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, 1);

    if ((dwRequestedFlags & LGD3DF_MULTITEXTURE_COLOR) != 0) {

        D6CheckedSetRS(D3DRENDERSTATE_SRCBLEND, D3DBLEND_DESTCOLOR);
        D6CheckedSetRS(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ZERO);

        hR = IDirect3DDevice3_ValidateDevice(g_lpD3Ddevice, &dwPasses);
        if (hR != 0) {
            SetLGD3DErrorCode(LGD3D_EC_VD_MPASS_MT, hR);
#ifndef SHIP
            if (bSpewOn == 0) {
                WarnLGD3DError(LGD3D_EC_VD_MPASS_MT, hR);
            }
            else {
#line 729
                CriticalLGD3DError(LGD3D_EC_VD_MPASS_MT, hR);
            }
#endif
            lgd3d_g_bInitialized = 0;
            return 0;
        }
    }

    m_psCurrentRS->eSrcAlpha = D3DBLEND_SRCALPHA;
#line 734
    D6CheckedSetRS(D3DRENDERSTATE_SRCBLEND, m_psCurrentRS->eSrcAlpha);
    m_psCurrentRS->eDstAlpha = D3DBLEND_INVSRCALPHA;

    D6CheckedSetRS(D3DRENDERSTATE_DESTBLEND, m_psCurrentRS->eDstAlpha);
    m_bAlphaModulated = FALSE;

    hR = IDirect3DDevice3_ValidateDevice(g_lpD3Ddevice, &dwPasses);
    if (hR != 0) {
        SetLGD3DErrorCode(LGD3D_EC_VD_S_DEFAULT, hR);
#ifndef SHIP
        if (bSpewOn == 0) {
            WarnLGD3DError(LGD3D_EC_VD_S_DEFAULT, hR);
        }
        else {
#line 741
            CriticalLGD3DError(LGD3D_EC_VD_S_DEFAULT, hR);
        }
#endif
        lgd3d_g_bInitialized = 0;
        return 0;
    }

    m_psCurrentRS->saTexBlend[0] = sTexBlendArgsProtos[m_psCurrentRS->dwTexBlendMode[0]][0];
    m_psCurrentRS->saTexBlend[1] = sTexBlendArgsProtos[m_psCurrentRS->dwTexBlendMode[0]][1];
#line 749
    D6CheckedSetTSS(0, D3DTSS_TEXCOORDINDEX, 0);
    D6CheckedSetTexBlend(0, m_psCurrentRS->saTexBlend);

    m_psCurrentRS->bAlphaOn = 0;
    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, m_psCurrentRS->bAlphaOn);

    memcpy(m_psSetRS, m_psCurrentRS, sizeof(sRenderStates));
    g_dwRSChangeFlags = 0;
    return 1;
}

void cD6States::synchronize()
{
    pcRenderBuffer->FlushPrimitives();
}

void cD6States::start_frame(int n)
{
    pcRenderer->StartFrame(n);
}

void cD6States::end_frame()
{
    pcRenderer->EndFrame();
}

void cD6States::release_texture_a(int n)
{
    sTextureData* pEntry;

#line 1349
    AssertMsg(n >= 0 && n <= 0x3ff, "Texture id out of range");

    pEntry = &g_saTextures[n];

    if (n == m_psCurrentRS->naTextureId[0]) {
        pcRenderBuffer->FlushPrimitives();
    }

    if (pEntry->lpTexture) {
        ((IUnknown*)pEntry->lpTexture)->Release();
    }
    pEntry->lpTexture = NULL;
    if (g_saTextures[n].lpSurface) {
        ((IUnknown*)g_saTextures[n].lpSurface)->Release();
    }
    g_saTextures[n].lpSurface = NULL;
    g_saTextures[n].pTdrvBitmap = NULL;
}

int cD6States::load_texture_a(tdrv_texture_info* info)
{
    int id;
    sTextureData* pEntry;

    if (((m_texture_caps & D3DPTEXTURECAPS_SQUAREONLY) == 0) || (info->w == info->h)) {
        id = info->id;
        if ((id < 0) || (id > 0x3ff)) {
#line 1388
            CriticalMsg("Texture id out of range");
        }
        pEntry = &g_saTextures[id];
        if (id == m_psCurrentRS->naTextureId[0]) {
            pcRenderBuffer->FlushPrimitives();
        }
        if (pEntry->lpTexture) {
            ((IUnknown*)pEntry->lpTexture)->Release();
        }
        pEntry->lpTexture = NULL;
        if (g_saTextures[id].lpSurface) {
            ((IUnknown*)g_saTextures[id].lpSurface)->Release();
        }
        g_saTextures[id].lpSurface = NULL;
        id = reload_texture_a(info);
    } else {
        id = -1;
    }
    return id;
}

int cD6States::reload_texture_a(tdrv_texture_info* info)
{
    DDPIXELFORMAT* pFormat;
    int result;
    IDirectDrawSurface4* pSysmem;
    DDSURFACEDESC2 ddsd;
    sTextureData* pData;
    IDirectDrawSurface4** ppDeviceSurface;

    result = info->id;
    pData = &g_saTextures[result];
    ppDeviceSurface = &g_saTextures[result].lpSurface;

    pFormat = g_FormatList[((unsigned char*)&info->cookie)[2] & 7];
    if (pFormat->dwFlags == 0) {
        return -1;
    }

    memset(&ddsd, 0, sizeof(ddsd));
    ddsd.dwSize = sizeof(ddsd);
    ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT | DDSD_TEXTURESTAGE;
    ddsd.ddsCaps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_SYSTEMMEMORY;
    ddsd.dwHeight = info->h;
    ddsd.dwWidth = info->w;
    memcpy(&ddsd.ddpfPixelFormat, pFormat, sizeof(DDPIXELFORMAT));

    result = this->CreateDDSurface(*(d3d_cookie*)&info->cookie, &ddsd, &pSysmem);
#line 1446
    CheckHResult(result, "CreateDDSurface() failed.");

    if (pSysmem == NULL) {
#line 1447
        CriticalMsg("NULL SysmemSurface");
    }

    if (pData->lpTexture == NULL) {
        ddsd.ddsCaps.dwCaps = DDSCAPS_TEXTURE;
        ddsd.ddsCaps.dwCaps2 = DDSCAPS2_TEXTUREMANAGE;
        ddsd.dwTextureStage = (((unsigned char*)&info->cookie)[2] & 0x40) != 0;
        result = this->CreateDDSurface(*(d3d_cookie*)&info->cookie, &ddsd, ppDeviceSurface);



        CheckHResult(result, "CreateDDSurface() failed.");
        result = ((IDirectDrawSurface4*)*ppDeviceSurface)->QueryInterface(IID_IDirect3DTexture2, (void**)&pData->lpTexture);

        CheckHResult(result, "Failed to obtain D3D texture interface.");
    }

    result = pSysmem->Lock(NULL, &ddsd, 0, NULL);



    CheckHResult(result, "Failed to lock sysmem surface.");

    this->LoadSurface(info, &ddsd);

    result = pSysmem->Unlock(NULL);
    CheckHResult(result, "Failed to unlock sysmem surface.");

    result = ((IDirectDrawSurface4*)*ppDeviceSurface)->Blt(NULL, pSysmem, NULL, DDBLT_WAIT, NULL);

    CheckHResult(result, "Failed to blit sysmem surface.");

    if (pSysmem) {
        ((IUnknown*)pSysmem)->Release();
    }

    g_saTextures[info->id].pTdrvBitmap = info->bm;
    g_saTextures[info->id].TdrvCookie.value = info->cookie;

    return 0;
}

int cD6States::load_texture(tdrv_texture_info* info)
{
    return reload_texture(info);
}


void cD6States::release_texture(int n)
{
    DDSCAPS2 caps;
    sTextureData* pEntry;

#line 914
    AssertMsg(n >= 0 && n < LGD3D_MAX_TEXTURES, "Texture id out of range");

    pEntry = &g_saTextures[n];

    if (n == m_psCurrentRS->naTextureId[0]) {
        pcRenderBuffer->FlushPrimitives();
    }

    if (pEntry->lpSurface == NULL) {
        Warning(("texture %i already released", n));
    }

    if ((pEntry->lpSurface && (m_bLocalMem_available != 0)) &&
        (m_bUsingLocalMem == 0) &&
        (((IDirectDrawSurface4*)pEntry->lpSurface)->GetCaps(&caps), (caps.dwCaps & DDSCAPS_LOCALVIDMEM) != 0))
    {
        if (bSpewOn != 0) {
            mprintf("Using Local vidmem textures\n");
        }
        m_DeviceSurfaceCaps = LOCAL_CAPS;
        m_bUsingLocalMem = 1;
    }

    if (pEntry->lpTexture) {
        ((IUnknown*)pEntry->lpTexture)->Release();
    }
    pEntry->lpTexture = NULL;
    if (pEntry->lpSurface) {
        ((IUnknown*)pEntry->lpSurface)->Release();
    }
    pEntry->lpSurface = NULL;
    pEntry->pTdrvBitmap = NULL;
}

#ifndef DDLOCK_DISCARDCONTENTS
#define DDLOCK_DISCARDCONTENTS 0x00002000L
#endif
#ifndef DDSCAPS2_MIPMAPSUBLEVEL
#define DDSCAPS2_MIPMAPSUBLEVEL 0x00010000L
#endif

#define D6_AVG2(a, b, m) ((((a) & (m)) + ((b) & (m))) >> 1 & (m))
#define D6_AVG4(a, b, c, d, m) ((((a) & (m)) + ((b) & (m)) + ((c) & (m)) + ((d) & (m))) >> 2 & (m))

static __forceinline ushort D6Avg2_1555(ushort a, ushort b)
{
    return D6_AVG2(a, b, 0x1f) | D6_AVG2(a, b, 0x3e0) | D6_AVG2(a, b, 0x7c00) | D6_AVG2(a, b, 0x8000);
}

static __forceinline ushort D6Avg4_1555(ushort a, ushort b, ushort c, ushort d)
{
    return D6_AVG4(a, b, c, d, 0x1f) | D6_AVG4(a, b, c, d, 0x3e0) | D6_AVG4(a, b, c, d, 0x7c00)
         | D6_AVG4(a, b, c, d, 0x8000);
}

static __forceinline ushort D6Avg2_4444(ushort a, ushort b)
{
    return D6_AVG2(a, b, 0xf000) | D6_AVG2(a, b, 0xf00) | D6_AVG2(a, b, 0xf0) | D6_AVG2(a, b, 0xf);
}

static __forceinline ushort D6Avg4_4444(ushort a, ushort b, ushort c, ushort d)
{
    return D6_AVG4(a, b, c, d, 0xf000) | D6_AVG4(a, b, c, d, 0xf00) | D6_AVG4(a, b, c, d, 0xf0)
         | D6_AVG4(a, b, c, d, 0xf);
}

static __forceinline ushort D6Avg2_565(ushort a, ushort b)
{
    return D6_AVG2(a, b, 0x1f) | D6_AVG2(a, b, 0x7e0) | D6_AVG2(a, b, 0xf800);
}

static __forceinline ushort D6Avg4_565(ushort a, ushort b, ushort c, ushort d)
{
    return D6_AVG4(a, b, c, d, 0x1f) | D6_AVG4(a, b, c, d, 0x7e0) | D6_AVG4(a, b, c, d, 0xf800);
}

#define D6_SAMPLE16(name, avg2, avg4)                                                          \
static ushort name(ushort* p, int pitch, BOOL bShrinkX, BOOL bShrinkY)                         \
{                                                                                               \
    ushort b;                                                                                   \
    if (!bShrinkX)                                                                              \
        b = *(ushort*)((uchar*)p + pitch);                                                      \
    else if (bShrinkY)                                                                          \
        return avg4(p[0], p[1], *(ushort*)((uchar*)p + pitch), *(ushort*)((uchar*)p + pitch + 2)); \
    else                                                                                        \
        b = p[1];                                                                               \
    return avg2(p[0], b);                                                                       \
}

D6_SAMPLE16(D6Sample1555, D6Avg2_1555, D6Avg4_1555)
D6_SAMPLE16(D6Sample4444, D6Avg2_4444, D6Avg4_4444)
D6_SAMPLE16(D6Sample565, D6Avg2_565, D6Avg4_565)

static __forceinline HRESULT D6LockMipPair(IDirectDrawSurface4* pCurMip, IDirectDrawSurface4* pPrevMip,
                             DDSURFACEDESC2* pCur, DDSURFACEDESC2* pPrev)
{
    memset(pPrev, 0, offsetof(DDSURFACEDESC2, dwTextureStage));
    memset(pCur, 0, offsetof(DDSURFACEDESC2, dwTextureStage));
    pPrev->dwSize = sizeof(*pPrev);
    pCur->dwSize = sizeof(*pCur);
    HRESULT hr = pPrevMip->Lock(NULL, pPrev, DDLOCK_READONLY | DDLOCK_WAIT, NULL);
    if (hr) {
#line 3448
        CheckHResult(hr, "pPrevMip->Lock");
        return hr;
    }
    hr = pCurMip->Lock(NULL, pCur, DDLOCK_WRITEONLY | DDLOCK_DISCARDCONTENTS | DDLOCK_WAIT, NULL);
    if (hr) {
#line 3456
        CheckHResult(hr, "pCurMip->Lock");
        pPrevMip->Unlock(NULL);
    }
    return hr;
}

static HRESULT D6GenerateMip8888(IDirectDrawSurface4* pCurMip, IDirectDrawSurface4* pPrevMip)
{
    DDSURFACEDESC2 prev, cur;
    HRESULT hr = D6LockMipPair(pCurMip, pPrevMip, &cur, &prev);
    if (hr)
        return hr;
    uchar* src = (uchar*)prev.lpSurface;
    uchar* dst = (uchar*)cur.lpSurface;
    DWORD x, y, c;
    uchar p[4];
    y = cur.dwHeight;
    if (prev.dwHeight > cur.dwHeight) {
        if (prev.dwWidth > cur.dwWidth) {
            while (y--) {
                uchar* s = src;
                DWORD* d = (DWORD*)dst;
                x = cur.dwWidth;
                while (x--) {
                    uchar* a = s;
                    uchar* b = s + prev.lPitch;
                    for (c = 0; c < 4; c++, a++, b++)
                        p[c] = ((DWORD)a[0] + a[4] + b[0] + b[4]) >> 2;
                    *d++ = *(DWORD*)p;
                    s += 8;
                }
                src += prev.lPitch * 2;
                dst += cur.lPitch;
            }
        } else {
            while (y--) {
                uchar* s = src;
                DWORD* d = (DWORD*)dst;
                x = cur.dwWidth;
                while (x--) {
                    uchar* a = s;
                    uchar* b = s + prev.lPitch;
                    for (c = 0; c < 4; c++, a++, b++)
                        p[c] = ((DWORD)a[0] + b[0]) >> 1;
                    *d++ = *(DWORD*)p;
                    s += 4;
                }
                src += prev.lPitch * 2;
                dst += cur.lPitch;
            }
        }
    } else {
        while (y--) {
            uchar* s = src;
            DWORD* d = (DWORD*)dst;
            x = cur.dwWidth;
            while (x--) {
                uchar* a = s;
                for (c = 0; c < 4; c++, a++)
                    p[c] = ((DWORD)a[0] + a[4]) >> 1;
                *d++ = *(DWORD*)p;
                s += 8;
            }
            src += prev.lPitch;
            dst += cur.lPitch;
        }
    }
    pCurMip->Unlock(NULL);
    pPrevMip->Unlock(NULL);
    return 0;
}

#define D6_GENERATE_MIP16(name, sample)                                                         \
static HRESULT name(IDirectDrawSurface4* pCurMip, IDirectDrawSurface4* pPrevMip)                \
{                                                                                               \
    DDSURFACEDESC2 cur, prev;                                                                   \
    HRESULT hr = D6LockMipPair(pCurMip, pPrevMip, &cur, &prev);                                 \
    if (hr)                                                                                     \
        return hr;                                                                              \
    uchar* src = (uchar*)prev.lpSurface;                                                        \
    uchar* dst = (uchar*)cur.lpSurface;                                                         \
    DWORD x, y;                                                                                 \
    y = cur.dwHeight;                                                                           \
    if (cur.dwHeight < prev.dwHeight) {                                                         \
        if (cur.dwWidth < prev.dwWidth) {                                                       \
            while (y--) {                                                                       \
                ushort* s = (ushort*)src;                                                       \
                ushort* d = (ushort*)dst;                                                       \
                x = cur.dwWidth;                                                                \
                while (x--) {                                                                   \
                    *d++ = sample(s, prev.lPitch, TRUE, TRUE);                                  \
                    s += 2;                                                                     \
                }                                                                               \
                src += prev.lPitch * 2;                                                         \
                dst += cur.lPitch;                                                              \
            }                                                                                   \
        } else {                                                                                \
            while (y--) {                                                                       \
                ushort* s = (ushort*)src;                                                       \
                ushort* d = (ushort*)dst;                                                       \
                x = cur.dwWidth;                                                                \
                while (x--) {                                                                   \
                    *d++ = sample(s, prev.lPitch, FALSE, TRUE);                                 \
                    s++;                                                                        \
                }                                                                               \
                src += prev.lPitch * 2;                                                         \
                dst += cur.lPitch;                                                              \
            }                                                                                   \
        }                                                                                       \
    } else {                                                                                    \
        while (y--) {                                                                           \
            ushort* s = (ushort*)src;                                                           \
            ushort* d = (ushort*)dst;                                                           \
            x = cur.dwWidth;                                                                    \
            while (x--) {                                                                       \
                *d++ = sample(s, prev.lPitch, TRUE, FALSE);                                     \
                s += 2;                                                                         \
            }                                                                                   \
            src += prev.lPitch;                                                                 \
            dst += cur.lPitch;                                                                  \
        }                                                                                       \
    }                                                                                           \
    pCurMip->Unlock(NULL);                                                                      \
    pPrevMip->Unlock(NULL);                                                                     \
    return 0;                                                                                   \
}

D6_GENERATE_MIP16(D6GenerateMip1555, D6Sample1555)
D6_GENERATE_MIP16(D6GenerateMip4444, D6Sample4444)
D6_GENERATE_MIP16(D6GenerateMip565, D6Sample565)

static HRESULT D6GenerateMipLevel(DDPIXELFORMAT* pf, IDirectDrawSurface4* pCurMip, IDirectDrawSurface4* pPrevMip,
                                  int nMipmapMode)
{
    if (nMipmapMode > 1) {
        if (pf->dwRGBBitCount == 32) {
            if (!D6GenerateMip8888(pCurMip, pPrevMip))
                return 0;
        } else if (pf->dwRGBBitCount == 16) {
            if (pf->dwRGBAlphaBitMask == 0x8000) {
                if (!D6GenerateMip1555(pCurMip, pPrevMip))
                    return 0;
            } else if (pf->dwRGBAlphaBitMask == 0xf000) {
                if (!D6GenerateMip4444(pCurMip, pPrevMip))
                    return 0;
            } else if (pf->dwGBitMask == 0x7e0) {
                if (!D6GenerateMip565(pCurMip, pPrevMip))
                    return 0;
            }
        }
    }
    return pCurMip->Blt(NULL, pPrevMip, NULL, DDBLT_WAIT, NULL);
}

int cD6States::reload_texture(tdrv_texture_info* info)
{
    grs_bitmap* bm;
    sTextureData* psTexData;
    DDPIXELFORMAT* pixel_format;
    IDirectDrawSurface4* SysmemSurface;
    IDirect3DTexture2* SysmemTexture;
    HRESULT LastError;
    DDSURFACEDESC2 ddsd;
    IDirect3DTexture2** pDeviceTexture;
    IDirectDrawSurface4** pDeviceSurface;
    d3d_cookie cookie;
    DWORD dwFlags;
    DWORD dwCaps;
    BOOL bAutoMip;
    int nFilterMode;
    DWORD nLevels;

    bm = info->bm;
    psTexData = &g_saTextures[info->id];
    pDeviceTexture = (IDirect3DTexture2**)&psTexData->lpTexture;
    pDeviceSurface = &psTexData->lpSurface;
    cookie.value = info->cookie;
    if (bm->type == BMT_DXT) {
        int nDXT = ((*(ushort*)&bm->exflags >> 8) & 0xf) - 1;
        if ((unsigned)nDXT > 4)
            nDXT = 4;
        pixel_format = &g_DXTTexFormat[nDXT];
    } else
        pixel_format = g_FormatList[cookie.flags & 7];
    if ((cookie.flags & 7) == 4 && !g_b8888supported && bm->type != BMT_DXT)
        pixel_format = g_FormatList[2];
    dwFlags = 0;
    if (!pixel_format->dwFlags)
        return -1;

    bAutoMip = g_nMipmapMode && (bm->flags & BMF_MIPMAP)
               && !(bm->extra && (*(DWORD*)bm->extra & kMtlNoMipmap))
               && !(bm->exflags & BMEF_MIPMAPPED);
    nFilterMode = g_nMipmapMode;
    if (bAutoMip && (bm->flags & BMF_DYNAMIC) && g_nMipmapMode && g_bLightmapMipmapLinear)
        nFilterMode = 1;

    dwCaps = DDSCAPS_TEXTURE;
    memset(&ddsd, 0, offsetof(DDSURFACEDESC2, dwTextureStage));
    ddsd.dwSize = sizeof(ddsd);
    ddsd.dwHeight = info->h;
    ddsd.dwWidth = info->w;
    memcpy(&ddsd.ddpfPixelFormat, pixel_format, sizeof(ddsd.ddpfPixelFormat));
    if (!bAutoMip || (info->w <= 1 && info->h <= 1)) {
        if ((bm->exflags & BMEF_MIPMAPPED) && bm->mips) {
            ddsd.dwMipMapCount = bm->mips + 1;
            dwFlags = DDSD_MIPMAPCOUNT;
            dwCaps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX;
        }
    } else {
        int w = info->w;
        int h = info->h;
        int n = 1;
        for (; w > 1 || h > 1; w >>= 1, h >>= 1)
            n++;
        ddsd.dwMipMapCount = n;
        dwFlags = DDSD_MIPMAPCOUNT;
        dwCaps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX;
    }
    ddsd.dwFlags = dwFlags | DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT;
    ddsd.ddsCaps.dwCaps = dwCaps | DDSCAPS_SYSTEMMEMORY;
    nLevels = ddsd.dwMipMapCount;

    LastError = CreateDDSurface(cookie, &ddsd, &SysmemSurface);

#line 987
    CheckHResult(LastError, "CreateDDSurface() failed");
    AssertMsg(SysmemSurface, "NULL SysmemSurface");

    ddsd.dwSize = sizeof(ddsd);
    ddsd.dwFlags = dwFlags | DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT | DDSD_TEXTURESTAGE;
    ddsd.dwTextureStage = (cookie.flags >> PF_STAGE_SHIFT) & 1;
    if (*pDeviceTexture) {
        DDSURFACEDESC2 cur;
        memset(&cur, 0, offsetof(DDSURFACEDESC2, dwTextureStage));
        cur.dwSize = sizeof(cur);
        (*pDeviceSurface)->GetSurfaceDesc(&cur);
        if (cur.ddpfPixelFormat.dwRGBBitCount != ddsd.ddpfPixelFormat.dwRGBBitCount
            || cur.ddpfPixelFormat.dwGBitMask != ddsd.ddpfPixelFormat.dwGBitMask
            || cur.ddpfPixelFormat.dwFourCC != ddsd.ddpfPixelFormat.dwFourCC) {
            if (*pDeviceTexture)
                (*pDeviceTexture)->Release();
            *pDeviceTexture = NULL;
        }
    }
    if (!*pDeviceTexture)
    {
        ddsd.ddsCaps.dwCaps = m_DeviceSurfaceCaps | dwCaps;
        LastError = CreateDDSurface(cookie, &ddsd, pDeviceSurface);
        if (LastError && m_bUsingLocalMem && m_bAGP_available)
        {
            if (bSpewOn)
                mprintf("using nonlocal vidmem textures...\n");
            m_bUsingLocalMem = 0;
            m_DeviceSurfaceCaps = NONLOCAL_CAPS;
            ddsd.ddsCaps.dwCaps = dwCaps | NONLOCAL_CAPS;
            LastError = CreateDDSurface(cookie, &ddsd, pDeviceSurface);
        }
        if (LastError)
        {
            if (bSpewOn)
                mprintf("couldn't load texture: error %i.\n");
            if (SysmemSurface)
                SysmemSurface->Release();
            *pDeviceSurface = NULL;
            return -1;
        }
        if (bSpewOn && (m_DeviceSurfaceCaps ^ ddsd.ddsCaps.dwCaps) & MEMORY_TYPE_MASK)
            mprintf("device texture not created in requested memory location\nRequested %x Received %x\n");
        LastError = (*pDeviceSurface)->QueryInterface(IID_IDirect3DTexture2, (void**)pDeviceTexture);
#line 1043
        CheckHResult(LastError, "Failed to obtain D3D texture interface for device surface.");
    }

    LastError = SysmemSurface->Lock(NULL, &ddsd, DDLOCK_WAIT | DDLOCK_WRITEONLY | DDLOCK_DISCARDCONTENTS, NULL);

    CheckHResult(LastError, "Failed to lock sysmem surface.");
    if (info->bm->type == BMT_DXT)
        ddsd.dwLinearSize = info->bm->row;
    LoadSurface(info, &ddsd);
    LastError = SysmemSurface->Unlock(NULL);

    CheckHResult(LastError, "Failed to unlock sysmem surface.");
    if (nLevels > 1) {
        DDSCAPS2 caps;
        IDirectDrawSurface4* pPrev;
        IDirectDrawSurface4* pCur;
        if (!bAutoMip) {
            tdrv_texture_info sub = *info;
            pPrev = SysmemSurface;
            pCur = NULL;
            pPrev->AddRef();
            for (DWORD i = 1; i < nLevels; i++) {
                grs_bitmap* pLevel = &bm[i];
                caps.dwCaps = DDSCAPS_MIPMAP;
                caps.dwCaps2 = DDSCAPS2_MIPMAPSUBLEVEL;
                caps.dwCaps3 = 0;
                caps.dwCaps4 = 0;
                LastError = pPrev->GetAttachedSurface(&caps, &pCur);
                if (LastError) {
                    pPrev->Release();
                    break;
                }
                sub.bm = pLevel;
                sub.w = pLevel->w;
                sub.h = pLevel->h;
                sub.bits = pLevel->bits;
                pCur->Lock(NULL, &ddsd, DDLOCK_WAIT | DDLOCK_WRITEONLY | DDLOCK_DISCARDCONTENTS, NULL);
                if (info->bm->type == BMT_DXT)
                    ddsd.dwLinearSize = pLevel->row;
                LoadSurface(&sub, &ddsd);
                pCur->Unlock(NULL);
                pPrev->Release();
                pPrev = pCur;
            }
            if (pCur)
                pCur->Release();
        } else {
            pPrev = SysmemSurface;
            caps.dwCaps = DDSCAPS_MIPMAP;
            caps.dwCaps2 = DDSCAPS2_MIPMAPSUBLEVEL;
            caps.dwCaps3 = 0;
            caps.dwCaps4 = 0;
            for (DWORD i = 0; i < nLevels - 1; i++) {
                LastError = pPrev->GetAttachedSurface(&caps, &pCur);
                if (LastError)
                    break;
                LastError = D6GenerateMipLevel(pixel_format, pCur, pPrev, nFilterMode);
                if (LastError)
                    break;
                if (i)
                    pPrev->Release();
                pPrev = pCur;
            }
            if (pPrev != SysmemSurface)
                pPrev->Release();
        }
    }
    SysmemTexture = NULL;
    LastError = SysmemSurface->QueryInterface(IID_IDirect3DTexture2, (void**)&SysmemTexture);
    LastError = (*pDeviceTexture)->Load(SysmemTexture);
#line 1061
    CheckHResult(LastError, "Failed to load device texture from sysmem texture.");

    if (SysmemTexture)
        SysmemTexture->Release();
    SysmemTexture = NULL;
    if (SysmemSurface)
        SysmemSurface->Release();
    SysmemSurface = NULL;

    psTexData->pTdrvBitmap = info->bm;
    psTexData->TdrvCookie.value = info->cookie;
    return 0;
}


void cD6States::cook_info(tdrv_texture_info* info)
{
    d3d_cookie cook = {0};
    int i;
    int w;
    int h;


    if (grd_canvas->gc.fill_type == FILL_BLEND) {
        if (info->bm->type == BMT_FLAT32)
            cook.flags = 4;
        else if (info->bm->type == BMT_DXT && gr_test_bitmap_format(info->bm, BMF_RGB_8888))
            cook.flags = 4;
        else
            cook.flags = 2;
    } else switch (info->bm->type) {
        case BMT_FLAT8:
            cook.palette = info->bm->align;
            if ((info->bm->flags & BMF_TRANS) != 0) {
                if (texture_pal_trans[cook.palette] &&
                    g_TransRGBTextureFormat.dwFlags != 0 &&
                    (m_psCurrentRS->dwTexBlendMode[0] != 0 || m_psCurrentRS->nAlphaColor >= 0xff)) {
                    cook.flags = 3;
                    if (g_TransRGBTextureFormat.dwRGBAlphaBitMask == 0x8000)
                        cook.flags |= PF_ALPHA_1BIT;
                } else {
                    cook.flags = 0x80;
                }
            } else {
                cook.flags = 0;
            }
            break;
        case BMT_FLAT16:
            if (gr_test_bitmap_format(info->bm, BMF_RGB_4444)) {
                cook.flags = 2;
            } else if ((info->bm->flags & BMF_TRANS) != 0) {
                if (g_TransRGBTextureFormat.dwFlags != 0 &&
                    (m_psCurrentRS->dwTexBlendMode[0] != 0 || m_psCurrentRS->nAlphaColor >= 0xff)) {
                    cook.flags = 3;
                    if (g_TransRGBTextureFormat.dwRGBAlphaBitMask == 0x8000)
                        cook.flags |= PF_ALPHA_1BIT;
                } else {
                    cook.flags = 0x81;
                }
            } else {
                cook.flags = 1;
            }
            break;
        case BMT_FLAT32:
        case BMT_DXT:
            cook.flags = 4;
            if (!gr_test_bitmap_format(info->bm, BMF_RGB_8888)) {
                if ((info->bm->flags & BMF_TRANS) != 0 && gr_test_bitmap_format(info->bm, BMF_RGB_INDEX))
                    cook.flags = (texture_pal_trans[info->bm->align] &&
                                  (m_psCurrentRS->dwTexBlendMode[0] != 0 || m_psCurrentRS->nAlphaColor >= 0xff))
                                 ? (4 | PF_ALPHA_1BIT) : (PF_TRANS | 5);
                else
                    cook.flags = 5;
            }
            break;
    }

    calc_size(info, cook);

    w = info->w;
    h = info->h;
    cook.hlog = 0;
    cook.wlog = 0;
    for (i = 2; i <= w; i += i) cook.wlog++;
    for (i = 2; i <= h; i += i) cook.hlog++;
#line 1167
    AssertMsg(!(info->h != (1 << cook.hlog) || info->w != (1 << cook.wlog)), "hlog/wlog does not match texture width/height");
    info->cookie = cook.value;
}
void cD6States::unload_texture(int n)
{
#line 1178
    AssertMsg(n >= 0 && n < LGD3D_MAX_TEXTURES, "Texture id out of range");
    g_saTextures[n].pTdrvBitmap = NULL;
}
HRESULT cD6States::CreateDDSurface(d3d_cookie dwCookie, DDSURFACEDESC2* pddsd, IDirectDrawSurface4** ppSurface)
{
    DWORD dwResult;
    IDirectDrawSurface4* pSurface;
    DWORD chroma_key;
    DDCOLORKEY ddck;


    dwResult = g_lpDD_ext->CreateSurface(pddsd, ppSurface, NULL);
    if (dwResult == 0) {
        pSurface = *ppSurface;
        if ((pddsd->ddpfPixelFormat.dwFlags & DDPF_PALETTEINDEXED8) != 0) {
            dwResult = pSurface->SetPalette(
                lpDDPalTexture[dwCookie.palette]);
#line 1203
            CheckHResult(dwResult, "SetPalette failed while creating surface.");
            chroma_key = 0;
        } else {
            chroma_key = m_psCurrentRS->chroma_key;
        }
        if ((dwCookie.flags & PF_TRANS) != 0) {
            ddck.dwColorSpaceLowValue = chroma_key;
            ddck.dwColorSpaceHighValue = chroma_key;
            dwResult = pSurface->SetColorKey(
                DDCKEY_SRCBLT, &ddck);



            CheckHResult(dwResult, "SetColorKey failed while creating surface.");
        }
        dwResult = 0;
    }
    return dwResult;
}

void cD6States::LoadSurface(tdrv_texture_info* info, DDSURFACEDESC2* ddsd)
{
    uchar* src;
    grs_bitmap* bm;
    uchar zero_save;
    d3d_cookie cookie;

    bm = info->bm;
    zero_save = 0;
    cookie.value = info->cookie;

    if (texture_clut && (bm->flags & BMF_TRANS)) {
        zero_save = *texture_clut;
        *texture_clut = 0;
    }

    if (ddsd->ddpfPixelFormat.dwFlags & DDPF_PALETTEINDEXED8) {
        uchar* dst;
        dst = (uchar*)ddsd->lpSurface;
        if (info->scale_w | info->scale_h) {
            if (texture_clut)
                blit_8to8_clut_scale(info, dst, ddsd->lPitch);
            else
                blit_8to8_scale(info, dst, ddsd->lPitch);
        } else {
            if (texture_clut)
                blit_8to8_clut(info, dst, ddsd->lPitch);
            else
                blit_8to8(info, dst, ddsd->lPitch);
        }
    } else {
        int drow;
        ushort* dst;
        uchar type;
        dst = (ushort*)ddsd->lpSurface;
        drow = ddsd->lPitch / 2;

        if (bm->type == BMT_FLAT8) {
            ushort* pal;
            ushort zero_save;
            pal = texture_pal_list[cookie.flags & PF_MASK][cookie.palette];

            if (pal == NULL)
                pal = grd_pal16_list[cookie.palette];

            if (cookie.flags & PF_TRANS) {
                zero_save = *pal;
                *pal = (ushort)m_psCurrentRS->chroma_key;
            }
            type = cookie.flags & 7;





            AssertMsg(pal, "Hey! trying to use NULL 16 bit palette to load texture!");

            if (info->scale_w | info->scale_h) {
                if (type != 2 && texture_clut)
                    blit_8to16_clut_scale(info, dst, drow, pal);
                else
                    blit_8to16_scale(info, dst, drow, pal);
            } else {
                if (type != 2 && texture_clut)
                    blit_8to16_clut(info, dst, drow, pal);
                else if (type == 3)
                    blit_8to16_trans(info, dst, drow, pal);
                else
                    blit_8to16(info, dst, drow, pal);
            }
            if (cookie.flags & PF_TRANS)
                *pal = zero_save;
        } else if (bm->type == BMT_FLAT32) {
            if (g_b8888supported) {
                if (info->scale_w | info->scale_h)
                    blit_32to32_scale(info, dst, drow);
                else if (cookie.flags & PF_ALPHA_1BIT)
                    blit_32to32_trans(info, dst, drow);
                else
                    blit_32to32(info, dst, drow);
            } else
                blit_32to16(info, dst, drow);
        } else if (bm->type == BMT_DXT) {
            blit_dxt(info, (uchar*)dst, ddsd->lPitch);
        } else {
            if (info->scale_w | info->scale_h)
                blit_16to16_scale(info, dst, drow);
            else
                blit_16to16(info, dst, drow);
        }
    }

    if (zero_save)
        *texture_clut = zero_save;
}


int cD6States::get_texture_id()
{
    return m_psCurrentRS->naTextureId[0];
}

void cD6States::TurnOffTexuring(int bTexOff)
{
    HRESULT hr;

    if (bTexOff) {
        hr = ((LPDIRECT3DDEVICE3)(g_lpD3Ddevice))->SetTexture(0, NULL);
#line 1507
        CheckHResult(hr, "SetTexture failed");
        m_psSetRS->naTextureId[0] = -1;
        g_bTexSuspended = 1;
        if (g_nAlphaTestMode && m_psSetRS->bAlphaTestOn) {
            hr = SET_RS(g_lpD3Ddevice, D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
            CheckHResult(hr, "SetRenderStateForGlobal failed");
            m_psSetRS->bAlphaTestOn = FALSE;
        }
    } else {
        SetTextureNow();
    }
}

void cD6States::SetDithering(BOOL bOn)
{
    if (m_bCanDither) {
        m_psCurrentRS->bDitheringOn = bOn;
        if (m_psSetRS->bDitheringOn != m_psCurrentRS->bDitheringOn) {
            pcRenderBuffer->FlushPrimitives();
            {
                HRESULT hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_DITHERENABLE, m_psCurrentRS->bDitheringOn);

#line 1534
                CheckHResult(hr, "SetRenderStateForGlobal failed");
            }
            m_psSetRS->bDitheringOn = m_psCurrentRS->bDitheringOn;
        }
    }
}

void cD6States::SetAntialiasing(int bOn)
{
    if (m_bCanAntialias) {
        m_psCurrentRS->bAntialiasingOn = bOn;
        if (m_psSetRS->bAntialiasingOn != m_psCurrentRS->bAntialiasingOn) {
            pcRenderBuffer->FlushPrimitives();
            DWORD dwVal = (m_psCurrentRS->bAntialiasingOn ? -1 : 0) & 2;
            HRESULT hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_ANTIALIAS, dwVal);
#line 1558
            CheckHResult(hr, "SetRenderStateForGlobal failed");
            m_psSetRS->bAntialiasingOn = m_psCurrentRS->bAntialiasingOn;
        }
    }
}

void cD6States::SetTextureLevel(int n)
{

}

void cD6States::EnableDepthBuffer(int val)
{
    pcRenderBuffer->FlushPrimitives();
    D3DZBUFFERTYPE eZenable = val ? D3DZB_TRUE : D3DZB_FALSE;
    m_psCurrentRS->eZenable = eZenable;
    m_psSetRS->eZenable = eZenable;
    if (PUNT_D3D) {
    } else {
        HRESULT hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_ZENABLE, m_psCurrentRS->eZenable);
#line 1575
        CheckHResult(hr, "SetRenderStateForGlobal failed");
    }
}

void cD6States::SetZWrite(BOOL val)
{
    pcRenderBuffer->FlushPrimitives();
    m_psCurrentRS->bZWriteEnable = val;
    m_psSetRS->bZWriteEnable = val;

    if (!PUNT_D3D) {
        HRESULT hr;
        hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_ZWRITEENABLE, m_psCurrentRS->bZWriteEnable);




        CheckHResult(hr, "SetRenderStateForGlobal failed");
    }
}

int cD6States::EnableSpecular(BOOL enable)
{
    int old = m_bSpecular;
    m_bSpecular = enable;
    HRESULT hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_SPECULARENABLE, m_bSpecular);
#line 2380
    CheckHResult(hr, "SetRenderStateForGlobal failed");
    return old;
}

void cD6States::SetZCompare(BOOL val)
{
    pcRenderBuffer->FlushPrimitives();
    m_psCurrentRS->eZCompareFunc = val ? D3DCMP_LESSEQUAL : D3DCMP_ALWAYS;
    m_psSetRS->eZCompareFunc = m_psCurrentRS->eZCompareFunc;

    if (PUNT_D3D) {
    } else {
        HRESULT hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_ZFUNC, m_psCurrentRS->eZCompareFunc);
#line 1609
        CheckHResult(hr, "SetRenderStateForGlobal failed");
    }
}

int cD6States::SetSmoothShading(BOOL bSmooth)
{
    int old = IsSmoothShadingOn();
    if (bSmooth != old) {
        pcRenderBuffer->FlushPrimitives();
        m_psCurrentRS->eShadeMode = bSmooth ? D3DSHADE_GOURAUD : D3DSHADE_FLAT;
        m_psSetRS->eShadeMode = m_psCurrentRS->eShadeMode;
        if (!PUNT_D3D) {
            HRESULT hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_SHADEMODE, m_psCurrentRS->eShadeMode);
#line 1903
            CheckHResult(hr, "SetRenderStateForGlobal failed");
        }
    }
    return old;
}

void cD6States::SetFogDensity(float density)
{
        if (g_bUseTableFog || g_bUseVertexFog) {

        pcRenderBuffer->FlushPrimitives();
        if (!g_bWFog)
            density = density * 0.5 * z_far;
        m_psSetRS->fFogTableDensity = m_psCurrentRS->fFogTableDensity = density;
        if (PUNT_D3D) {
        } else {
            HRESULT hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_FOGTABLEDENSITY, *(DWORD*)&m_psCurrentRS->fFogTableDensity);
#line 1633
            CheckHResult(hr, "SetRenderStateForGlobal failed");
        }

            }
}

int cD6States::UseLinearTableFog(BOOL bUseIt)
{
    int old;
    if (!g_bUseTableFog)
        return 0;

    old = (m_psCurrentRS->eFogMode == D3DFOG_LINEAR);
    if (old != bUseIt) {
        pcRenderBuffer->FlushPrimitives();
        m_psCurrentRS->eFogMode = bUseIt ? D3DFOG_LINEAR : D3DFOG_EXP;
        m_psSetRS->eFogMode = m_psCurrentRS->eFogMode;
        HRESULT hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_FOGTABLEMODE, m_psCurrentRS->eFogMode);
#line 1657
        CheckHResult(hr, "SetRenderStateForGlobal failed");
    }
    return old;
}





float cD6States::LinearWorldIntoFogCoef(float param)
{
    float fParam = param;
    if (g_bWFog)
        return fParam;




    AssertMsg(z_far > z_near, "Z far and near values are incorrect");
    return (float)((z_far - (z_far * z_near) / fParam) / (z_far - z_near));
}

void cD6States::SetFogStartAndEnd(float fStart, float fEnd)
{


    if (g_bUseTableFog || g_bUseVertexFog) {
        float start = LinearWorldIntoFogCoef(fStart);
        float end = LinearWorldIntoFogCoef(fEnd);
        m_psSetRS->fFogStart = m_psCurrentRS->fFogStart = start;
        HRESULT hr = ((LPDIRECT3DDEVICE3)(g_lpD3Ddevice))->SetRenderState(D3DRENDERSTATE_FOGTABLESTART, *(DWORD*)&m_psCurrentRS->fFogStart);
#line 1698
        CheckHResult(hr, "SetRenderStateForGlobal failed");
        m_psSetRS->fFogEnd = m_psCurrentRS->fFogEnd = end;
        hr = ((LPDIRECT3DDEVICE3)(g_lpD3Ddevice))->SetRenderState(D3DRENDERSTATE_FOGTABLEEND, *(DWORD*)&m_psCurrentRS->fFogEnd);

        CheckHResult(hr, "SetRenderStateForGlobal failed");
    }
}

void cD6States::SetLinearFogDistance(float param)
{
    float start;
    float end;

    if (g_bWFog)
    {
        SetFogStartAndEnd(1.0f, param);
    }
    else
    {
        end = param;
        if (z_far < param)
            end = (float)z_far;
        if (z_near <= param)
            start = (float)((param - z_near) * 0.2 + z_near);
        else
            start = (float)z_near;
        SetFogStartAndEnd(start, end);
    }
}


void cD6States::SetAlphaColor(float alpha)
{
    int val = (int)(alpha * 255);
    if ((unsigned)val > 0xFF)
        val = (val < 0) ? 0 : 0xFF;
    if (m_psCurrentRS->nAlphaColor != val) {
        pcRenderBuffer->FlushPrimitives();
        m_psCurrentRS->nAlphaColor = val;
        m_psSetRS->nAlphaColor = val;
        pcRenderBuffer->PassAlphaColor(val);
        if (m_psSetRS->bAlphaTestOn) {
            int nAlphaRef = m_psSetRS->bAlphaOn ? m_psSetRS->nAlphaColor * g_nAlphaTestRef / 255 : g_nAlphaTestRef;
            SET_RS(g_lpD3Ddevice, D3DRENDERSTATE_ALPHAREF, nAlphaRef);
        }
    }
}

void cD6States::EnableAlphaBlending(BOOL enable)
{
    if (enable != m_psCurrentRS->bAlphaOn || enable != m_psSetRS->bAlphaOn) {
        pcRenderBuffer->FlushPrimitives();
        m_psCurrentRS->bAlphaOn = enable;
        m_psSetRS->bAlphaOn = enable;
        if (PUNT_D3D) {
        } else {
            HRESULT hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_ALPHABLENDENABLE, m_psCurrentRS->bAlphaOn);
#line 1776
            CheckHResult(hr, "SetRenderStateForGlobal failed");
            if (m_psSetRS->bAlphaTestOn) {
                int nAlphaRef = m_psSetRS->bAlphaOn ? m_psSetRS->nAlphaColor * g_nAlphaTestRef / 255 : g_nAlphaTestRef;
                SET_RS(g_lpD3Ddevice, D3DRENDERSTATE_ALPHAREF, nAlphaRef);
            }
        }
    }
}

static const bool s_abBlendReadsDest[24] = {
    false, false, false, false, false, false, false, true, true, true, true
};

BOOL BlendIsModulated(int nSrc, int nDst)
{
    if (nSrc == D3DBLEND_SRCALPHA && nDst == D3DBLEND_INVSRCALPHA)
        return FALSE;
    if (nDst == D3DBLEND_ZERO && !s_abBlendReadsDest[nSrc])
        return FALSE;
    return TRUE;
}

void cD6States::SetAlphaModulateHack(uint mode)
{
    static D3DBLEND table[] = {
        D3DBLEND_ZERO, D3DBLEND_ONE, D3DBLEND_SRCCOLOR, D3DBLEND_DESTCOLOR
    };
    static D3DBLEND tableEx[] = {
        D3DBLEND_ZERO, D3DBLEND_ONE, D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA,
        D3DBLEND_SRCCOLOR, D3DBLEND_INVSRCCOLOR, D3DBLEND_DESTCOLOR, D3DBLEND_INVDESTCOLOR
    };
    pcRenderBuffer->FlushPrimitives();
    if (mode & ALPHA_MODULATE_RAW) {
        m_psCurrentRS->eSrcAlpha = (D3DBLEND)(mode & 0xff);
        m_psSetRS->eSrcAlpha = m_psCurrentRS->eSrcAlpha;
        m_psCurrentRS->eDstAlpha = (D3DBLEND)(((int)mode >> 8) & 0xff);
    } else if (mode & ALPHA_MODULATE_EXTENDED) {
        m_psCurrentRS->eSrcAlpha = tableEx[mode & 7];
        m_psSetRS->eSrcAlpha = m_psCurrentRS->eSrcAlpha;
        m_psCurrentRS->eDstAlpha = tableEx[((int)mode >> 3) & 7];
    } else {
        m_psCurrentRS->eSrcAlpha = table[mode & 3];
        m_psSetRS->eSrcAlpha = m_psCurrentRS->eSrcAlpha;
        m_psCurrentRS->eDstAlpha = table[((int)mode >> 2) & 3];
    }
    m_psSetRS->eDstAlpha = m_psCurrentRS->eDstAlpha;
    if (PUNT_D3D) {
    } else {
        HRESULT hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_SRCBLEND, m_psCurrentRS->eSrcAlpha);
#line 1811
        CheckHResult(hr, "SetRenderStateForGlobal failed");
        hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_DESTBLEND, m_psCurrentRS->eDstAlpha);
#line 1812
        CheckHResult(hr, "SetRenderStateForGlobal failed");
    }
    if (m_psCurrentRS->eSrcAlpha == D3DBLEND_SRCALPHA && m_psCurrentRS->eDstAlpha == D3DBLEND_INVSRCALPHA)
        m_bAlphaModulated = FALSE;
    else
        m_bAlphaModulated = m_psCurrentRS->eDstAlpha != D3DBLEND_ZERO || s_abBlendReadsDest[m_psCurrentRS->eSrcAlpha];
}

void cD6States::ResetDefaultAlphaModulate()
{
    pcRenderBuffer->FlushPrimitives();
    m_psCurrentRS->eSrcAlpha = D3DBLEND_SRCALPHA;
    m_psSetRS->eSrcAlpha = D3DBLEND_SRCALPHA;
    m_psCurrentRS->eDstAlpha = D3DBLEND_INVSRCALPHA;
    m_psSetRS->eDstAlpha = D3DBLEND_INVSRCALPHA;
    if (PUNT_D3D) {
    } else {
        HRESULT hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_SRCBLEND, m_psCurrentRS->eSrcAlpha);
#line 1832
        CheckHResult(hr, "SetRenderStateForGlobal failed");
        hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_DESTBLEND, m_psCurrentRS->eDstAlpha);
#line 1833
        CheckHResult(hr, "SetRenderStateForGlobal failed");
    }
    m_bAlphaModulated = FALSE;
}

void cD6States::EnableFog(BOOL enable)
{
    if ((g_bUseTableFog || g_bUseVertexFog) && m_psCurrentRS->bFogOn != enable) {
        pcRenderBuffer->FlushPrimitives();
        m_psCurrentRS->bFogOn = enable;
        m_psSetRS->bFogOn = enable;
        HRESULT hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_FOGENABLE, m_psCurrentRS->bFogOn);
#line 1926
        CheckHResult(hr, "SetRenderStateForGlobal failed");
    }
}

void cD6States::SetFogSpecularLevel(float level)
{
    DWORD dwVal = ((int)((1.0f - level) * 255.0f)) << 24;
    if (m_psCurrentRS->dcFogSpecular != (int)dwVal) {
        pcRenderBuffer->FlushPrimitives();
        m_psCurrentRS->dcFogSpecular = dwVal;
        m_psSetRS->dcFogSpecular = dwVal;
        pcRenderBuffer->PassFogSpecularColor(m_psCurrentRS->dcFogSpecular);
    }
}

void cD6States::SetFogColor(int r, int g, int b)
{
    if (g_bUseTableFog || g_bUseVertexFog) {
        pcRenderBuffer->FlushPrimitives();
        if (r > 0xFF) r = 0xFF; else if (r < 0) r = 0;
        if (g > 0xFF) g = 0xFF; else if (g < 0) g = 0;
        if (b > 0xFF) b = 0xFF; else if (b < 0) b = 0;
        m_psCurrentRS->dwFogColor = (r << 16) | (g << 8) | b;
        m_psSetRS->dwFogColor = m_psCurrentRS->dwFogColor;
        if (!PUNT_D3D) {
            HRESULT hr = SET_RENDER_STATE(g_lpD3Ddevice, D3DRENDERSTATE_FOGCOLOR, m_psCurrentRS->dwFogColor);
#line 1986
            CheckHResult(hr, "SetRenderStateForGlobal failed");
        }
    }
}

DWORD cD6States::get_color()
{
    DWORD color;

    if (m_psCurrentRS->bUsePalette != 0) {
        int index;
        index = grd_canvas->gc.fcolor & 0xff;
        switch (grd_canvas->gc.fill_type) {
        default:
            Warning(("lgd3d: unsupported fill type (%i)", grd_canvas->gc.fill_type));
        case FILL_NORM:
            break;
        case FILL_CLUT:
            index = (uint)((uchar*)grd_canvas->gc.fill_parm)[index];
            break;
        case FILL_SOLID:
            index = grd_canvas->gc.fill_parm;
        }
        if (lgd3d_clut) {
            index = lgd3d_clut[index];
        }
        int i = index * 3;
        color = (m_psCurrentRS->nAlphaColor << 24) | (grd_pal[i] << 16) | (grd_pal[i + 1] << 8) | grd_pal[i + 2];
    } else {
        switch (grd_canvas->gc.fill_type) {
        default:
            Warning(("lgd3d: unsupported fill type (%i)", grd_canvas->gc.fill_type));
        case FILL_NORM:
            color = grd_canvas->gc.fcolor;
            break;
        case FILL_SOLID:
            color = grd_canvas->gc.fill_parm;
        }
        color = (m_psCurrentRS->nAlphaColor << 24) | (color & 0xffffff);
    }
    return color;
}





void cD6States::GetTexBlendingModes(ulong* p0, ulong* p1)
{
    if (p0) *p0 = m_psCurrentRS->saTexBlend[1].dwColorArg2;
    if (p1) *p1 = m_psCurrentRS->saTexBlend[1].eAlphaOperation;
}

void cD6States::SetTextureMapMode(ulong flag)
{
    if (flag >= 3)
    {
        Warning(("cD6States::SetTextureMapMode -- invalid mode %d", flag));
        return;
    }
    ulong local_flag = flag;
    ulong mode;
    if (local_flag != 0)
    {
        if (local_flag != 1)
        {
            mode = local_flag;
        }
        else
        {
            if (m_bCanModulateAlpha != 0)
                mode = local_flag;
            else
                mode = 0;
        }
    }
    else
    {
        if (m_bCanModulate != 0)
            mode = local_flag;
        else
            mode = 1;
    }
    m_psCurrentRS->dwTexBlendMode[0] = mode;
}

void cD6States::SetTextureNow()
{
    HRESULT hr;
    g_bTexSuspended = 0;
    int n = m_psCurrentRS->naTextureId[0];
    if (n != -1) {
        sTextureData *pEntry = &g_saTextures[n];
        hr = ((LPDIRECT3DDEVICE3)(g_lpD3Ddevice))->SetTexture(0, (LPDIRECT3DTEXTURE2)pEntry->lpTexture);
#line 2055
        CheckHResult(hr, "SetTexture failed");
    }
}


static void UpdateAlphaTest(cD6States* pStates, BOOL bTexAlpha)
{
    BOOL bSetRef = bTexAlpha;

    pStates->m_psCurrentRS->bAlphaTestOn = bTexAlpha;
    if (pStates->m_psSetRS->bAlphaTestOn != pStates->m_psCurrentRS->bAlphaTestOn) {
        D6CheckedSetRS(D3DRENDERSTATE_ALPHATESTENABLE, pStates->m_psCurrentRS->bAlphaTestOn);
        pStates->m_psSetRS->bAlphaTestOn = pStates->m_psCurrentRS->bAlphaTestOn;
        if (bTexAlpha) {
            bSetRef = FALSE;
            D6CheckedSetRS(D3DRENDERSTATE_ALPHAREF, pStates->m_psCurrentRS->nAlphaColor * g_nAlphaTestRef / 255);
        }
    }
    if (pStates->m_psSetRS->bAlphaTestOn && g_nAlphaTestMode != 2 && pStates->m_psCurrentRS->nAlphaColor >= 0xff) {
        if (pStates->m_psSetRS->bAlphaOn && g_nAlphaTestRef && !pStates->m_bAlphaModulated) {
            D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
            pStates->m_psSetRS->bAlphaOn = FALSE;
            if (bSetRef)
                D6CheckedSetRS(D3DRENDERSTATE_ALPHAREF, g_nAlphaTestRef);
        }
    } else if (!pStates->m_psSetRS->bAlphaOn) {
        D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
        pStates->m_psSetRS->bAlphaOn = TRUE;
        if (bSetRef)
            D6CheckedSetRS(D3DRENDERSTATE_ALPHAREF, pStates->m_psCurrentRS->nAlphaColor * g_nAlphaTestRef / 255);
    }
}

void cD6States::set_texture_id(int n)
{
    int pixel_flags;
    sTextureData* psTD;

    if (PUNT_D3D) {
    } else {
        m_psCurrentRS->naTextureId[0] = n;
        if (m_psSetRS->naTextureId[0] == m_psCurrentRS->naTextureId[0]) {
            if (m_psCurrentRS->baTextureWithAlpha[0] != 0) {
                if (g_nAlphaTestMode)
                    UpdateAlphaTest(this, (g_saTextures[m_psCurrentRS->naTextureId[0]].TdrvCookie.flags & (PF_TRANS | PF_ALPHA_1BIT)) != 0);
                else if (m_psSetRS->bAlphaOn == 0) {
#line 2189
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, 1);
                    m_psSetRS->bAlphaOn = 1;
                }
            } else {
                if (m_psSetRS->bAlphaOn != m_psCurrentRS->bAlphaOn) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, m_psCurrentRS->bAlphaOn);
                    m_psSetRS->bAlphaOn = m_psCurrentRS->bAlphaOn;
                }
                if (g_nAlphaTestMode && m_psSetRS->bAlphaTestOn) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
                    m_psSetRS->bAlphaTestOn = FALSE;
                }
            }
        } else {
            pcRenderBuffer->FlushPrimitives();
            if (m_psCurrentRS->naTextureId[0] == -2) {
                g_tmgr->set_texture_callback();
            } else {
            if (m_psCurrentRS->naTextureId[0] == -1) {
#line 2083
                D6CheckedSetTexture(0, NULL);
                m_psSetRS->naTextureId[0] = -1;
                if (m_psSetRS->bAlphaOn != m_psCurrentRS->bAlphaOn) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, m_psCurrentRS->bAlphaOn);
                    m_psSetRS->bAlphaOn = m_psCurrentRS->bAlphaOn;
                }
                if (g_nAlphaTestMode && m_psSetRS->bAlphaTestOn) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
                    m_psSetRS->bAlphaTestOn = FALSE;
                }
                goto sync_state;
            }



            AssertTexId(m_psCurrentRS->naTextureId[0]);

            psTD = &g_saTextures[m_psCurrentRS->naTextureId[0]];
            pixel_flags = psTD->TdrvCookie.flags;
            m_psCurrentRS->baChromaKeying[0] = (pixel_flags & PF_TRANS) != 0;
            if (m_psCurrentRS->baChromaKeying[0] != 0) {
                m_psCurrentRS->eMagTexFilter = D3DTFN_POINT;
                m_psCurrentRS->eMinTexFilter = D3DTFN_POINT;
            } else {
                m_psCurrentRS->eMagTexFilter = (D3DTEXTUREMINFILTER)g_dwTexMagFilter;
                m_psCurrentRS->eMinTexFilter = (D3DTEXTUREMINFILTER)g_dwTexMinFilter;
            }
            if (m_psSetRS->baChromaKeying[0] != m_psCurrentRS->baChromaKeying[0]) {
#line 2123
                D6CheckedSetRS(D3DRENDERSTATE_COLORKEYENABLE, m_psCurrentRS->baChromaKeying[0]);
                m_psSetRS->baChromaKeying[0] = m_psCurrentRS->baChromaKeying[0];

                D6CheckedSetTSS(0, D3DTSS_MAGFILTER, m_psCurrentRS->eMagTexFilter);
                m_psSetRS->eMagTexFilter = m_psCurrentRS->eMagTexFilter;

                D6CheckedSetTSS(0, D3DTSS_MAGFILTER, m_psCurrentRS->eMinTexFilter);
                m_psSetRS->eMinTexFilter = m_psCurrentRS->eMinTexFilter;
            }

            pixel_flags &= 7;
            m_psCurrentRS->baTextureWithAlpha[0] = (pixel_flags == 2 || pixel_flags == 3 || pixel_flags == 4) ? 1 : 0;
            if (m_psCurrentRS->baTextureWithAlpha[0] != 0) {
                if (g_nAlphaTestMode)
                    UpdateAlphaTest(this, (g_saTextures[m_psCurrentRS->naTextureId[0]].TdrvCookie.flags & (PF_TRANS | PF_ALPHA_1BIT)) != 0);
                else if (m_psSetRS->bAlphaOn == 0) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, 1);
                    m_psSetRS->bAlphaOn = 1;
                }
            } else {
                if (m_psSetRS->bAlphaOn != m_psCurrentRS->bAlphaOn) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, m_psCurrentRS->bAlphaOn);
                    m_psSetRS->bAlphaOn = m_psCurrentRS->bAlphaOn;
                }
                if (g_nAlphaTestMode && m_psSetRS->bAlphaTestOn) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
                    m_psSetRS->bAlphaTestOn = FALSE;
                }
            }

            if ((m_psSetRS->dwTexBlendMode[0] == m_psCurrentRS->dwTexBlendMode[0]) &&
                (m_psSetRS->baTextureWithAlpha[0] == m_psCurrentRS->baTextureWithAlpha[0]))
                goto tss_done;
            m_psCurrentRS->saTexBlend[0] = sTexBlendArgsProtos[m_psCurrentRS->dwTexBlendMode[0]][0];
            if ((m_psCurrentRS->dwTexBlendMode[0] == 0) && (m_psCurrentRS->baTextureWithAlpha[0] != 0)) {
                m_psCurrentRS->saTexBlend[0].eAlphaOperation = D3DTOP_SELECTARG1;
            }



            D6CheckedSetTSS(0, D3DTSS_TEXCOORDINDEX, 0);
            D6CheckedSetTexBlend(0, m_psCurrentRS->saTexBlend);
            m_psSetRS->saTexBlend[0] = m_psCurrentRS->saTexBlend[0];
            m_psSetRS->dwTexBlendMode[0] = m_psCurrentRS->dwTexBlendMode[0];
            m_psSetRS->baTextureWithAlpha[0] = m_psCurrentRS->baTextureWithAlpha[0];
tss_done:
            SetTextureNow();
sync_state:
            m_psSetRS->naTextureId[0] = m_psCurrentRS->naTextureId[0];
            }
        }
    }
}

void cD6States::EnablePalette(BOOL enable)
{
    pcRenderBuffer->FlushPrimitives();
    m_psCurrentRS->bUsePalette = enable;
}

void cD6States::SetPalSlotFlags(uint start, uint n, uchar* pal, int slot, int flags)
{
    {
        grs_rgb_bitmask bitmask;
        if ((flags & 2) != 0 && (lgd3d_get_trans_texture_bitmask(&bitmask), bitmask.red != 0)) {
            if (texture_pal_trans[slot] == NULL) {
                texture_pal_trans[slot] = (ushort*)(*gr_malloc)(0x200);
            }
            lgd3d_get_trans_texture_bitmask(&bitmask);
            gr_make_pal16(start, n, texture_pal_trans[slot], pal, &bitmask);
            {
                texture_pal_trans[slot][0] &= (ushort)(~bitmask.alpha);
                for (int i = 1; i < 0x100; i++) {
                    texture_pal_trans[slot][i] |= bitmask.alpha;
                }
            }
        }
        if ((flags & 1) != 0 || ((flags & 2) != 0 && bitmask.red == 0)) {
            if (pcStates->m_bTexture_RGB != 0) {
                if (texture_pal_opaque[slot] == NULL) {
                    texture_pal_opaque[slot] = (ushort*)(*gr_malloc)(0x200);
                }
                lgd3d_get_opaque_texture_bitmask(&bitmask);
                gr_make_pal16(start, n, texture_pal_opaque[slot], pal, &bitmask);
            } else {
                SetTexturePalette(start, n, pal, slot);
            }
        }
    }
}

void cD6States::SetTexturePalette(uint start, uint n, uchar *pal, int slot)
{
   PALETTEENTRY         peColorTable[256];
   HRESULT              hRes;
   int i;

   if (lpDDPalTexture[slot] == NULL)
   {
      hRes = ((LPDIRECTDRAW)g_lpDD_ext)->CreatePalette(DDPCAPS_8BIT | DDPCAPS_ALLOW256,
                                 peColorTable,
                                 &lpDDPalTexture[slot],
                                 NULL);
#line 2284
      CheckHResult(hRes, "CreatePalette failed.");
   }

   for (i = 0; i < (int)n; i++) {
      peColorTable[i].peFlags = D3DPAL_READONLY | PC_RESERVED;
      peColorTable[i].peRed = pal[3*i];
      peColorTable[i].peGreen = pal[3*i+1];
      peColorTable[i].peBlue = pal[3*i+2];
   }

   hRes = lpDDPalTexture[slot]->SetEntries(0, start, n, peColorTable);



   CheckHResult(hRes, "SetEntries failed.");
}


extern "C" int g_nAlphaTestMode = 1;
int g_nAlphaTestRef = 127;
DWORD g_dwTexMagFilter = D3DTFG_LINEAR;
DWORD g_dwTexMinFilter = D3DTFN_LINEAR;
DWORD g_dwLightMapMagFilter = D3DTFG_LINEAR;
DWORD g_dwLightMapMinFilter = D3DTFN_LINEAR;
int g_nTexFilterMode = 1;
int g_nLightMapFilterMode = 1;
BOOL g_bTrilinearFiltering;

void cD6States::SetAlphaTestRef(int nRef)
{
    if (nRef < 0)
        nRef = 0;
    else if (nRef > 255)
        nRef = 255;
    if (g_nAlphaTestRef == nRef)
        return;
    if (g_nAlphaTestMode) {
        if (m_psSetRS->bAlphaTestOn || m_psCurrentRS->bAlphaTestOn)
            pcRenderBuffer->FlushPrimitives();
        g_nAlphaTestRef = nRef;
        if (m_psSetRS->bAlphaTestOn) {
            int nAlphaRef = m_psSetRS->bAlphaOn ? m_psSetRS->nAlphaColor * nRef / 255 : nRef;
            HRESULT hr = SET_RS(g_lpD3Ddevice, D3DRENDERSTATE_ALPHAREF, nAlphaRef);
#line 255
            CheckHResult(hr, "SetRenderStateForGlobal failed");
        }
        return;
    }
    g_nAlphaTestRef = nRef;
}

void cD6States::ResetAlphaTest()
{
    if (m_psSetRS->bAlphaTestOn) {
        pcRenderBuffer->FlushPrimitives();
        m_psSetRS->bAlphaTestOn = FALSE;
        HRESULT hr = SET_RS(g_lpD3Ddevice, D3DRENDERSTATE_ALPHATESTENABLE, m_psSetRS->bAlphaTestOn);
#line 288
        CheckHResult(hr, "SetRenderStateForGlobal failed");
    }
}

void cD6States::SetTrilinearFiltering(BOOL bOn)
{
    HRESULT hr;
    g_bTrilinearFiltering = bOn;
    if (bOn) {
        hr = SET_STS(g_lpD3Ddevice, 0, D3DTSS_MIPFILTER, D3DTFP_LINEAR);
#line 493
        CheckHResult(hr, "SetTextureStageState failed");
        hr = SET_STS(g_lpD3Ddevice, 1, D3DTSS_MIPFILTER, D3DTFP_LINEAR);
        CheckHResult(hr, "SetTextureStageState failed");
    } else {
        hr = SET_STS(g_lpD3Ddevice, 0, D3DTSS_MIPFILTER, D3DTFP_POINT);
#line 498
        CheckHResult(hr, "SetTextureStageState failed");
        hr = SET_STS(g_lpD3Ddevice, 1, D3DTSS_MIPFILTER, D3DTFP_POINT);
        CheckHResult(hr, "SetTextureStageState failed");
    }
}

void cD6States::SetMipmapBias(float fBias)
{
    if (fBias < -16.0f)
        fBias = -16.0f;
    else if (fBias > 16.0f)
        fBias = 16.0f;
    HRESULT hr = SET_STS(g_lpD3Ddevice, 0, D3DTSS_MIPMAPLODBIAS, *(DWORD*)&fBias);
#line 510
    CheckHResult(hr, "SetTextureStageState failed");
    hr = SET_STS(g_lpD3Ddevice, 1, D3DTSS_MIPMAPLODBIAS, *(DWORD*)&fBias);
    CheckHResult(hr, "SetTextureStageState failed");
}

void cD6States::SetTextureMipmapBias(float fBias)
{
    if (fBias < -16.0f)
        fBias = -16.0f;
    else if (fBias > 16.0f)
        fBias = 16.0f;
    HRESULT hr = SET_STS(g_lpD3Ddevice, 0, D3DTSS_MIPMAPLODBIAS, *(DWORD*)&fBias);
#line 521
    CheckHResult(hr, "SetTextureStageState failed");
}

void cD6States::ApplyTextureFilter()
{
    m_psCurrentRS->eMagTexFilter = (D3DTEXTUREMINFILTER)g_dwTexMagFilter;
    m_psSetRS->eMagTexFilter = (D3DTEXTUREMINFILTER)g_dwTexMagFilter;
    m_psCurrentRS->eMinTexFilter = (D3DTEXTUREMINFILTER)g_dwTexMinFilter;
    m_psSetRS->eMinTexFilter = (D3DTEXTUREMINFILTER)g_dwTexMinFilter;
    HRESULT hr = SET_STS(g_lpD3Ddevice, 0, D3DTSS_MAGFILTER, m_psCurrentRS->eMagTexFilter);
#line 648
    CheckHResult(hr, "SetTextureStageState failed");
    hr = SET_STS(g_lpD3Ddevice, 0, D3DTSS_MINFILTER, m_psCurrentRS->eMinTexFilter);
    CheckHResult(hr, "SetTextureStageState failed");
}

void cD6States::ApplyLightmapFilter()
{
    m_psCurrentRS->eLightMapMagFilter = (D3DTEXTUREMINFILTER)g_dwLightMapMagFilter;
    m_psSetRS->eLightMapMagFilter = (D3DTEXTUREMINFILTER)g_dwLightMapMagFilter;
    m_psCurrentRS->eLightMapMinFilter = (D3DTEXTUREMINFILTER)g_dwLightMapMinFilter;
    m_psSetRS->eLightMapMinFilter = (D3DTEXTUREMINFILTER)g_dwLightMapMinFilter;
    HRESULT hr = SET_STS(g_lpD3Ddevice, 1, D3DTSS_MAGFILTER, m_psCurrentRS->eLightMapMagFilter);
#line 657
    CheckHResult(hr, "SetTextureStageState failed");
    hr = SET_STS(g_lpD3Ddevice, 1, D3DTSS_MINFILTER, m_psCurrentRS->eLightMapMinFilter);
    CheckHResult(hr, "SetTextureStageState failed");
}

void cD6States::SetTextureFilterMode(int nMode)
{
    g_nTexFilterMode = nMode;
    switch (nMode) {
    case 0:
        g_dwTexMagFilter = D3DTFG_POINT;
        g_dwTexMinFilter = D3DTFN_POINT;
        break;
    case 1:
        g_dwTexMagFilter = D3DTFG_LINEAR;
        g_dwTexMinFilter = D3DTFN_LINEAR;
        break;
    default: {
        g_dwTexMagFilter = D3DTFG_ANISOTROPIC;
        g_dwTexMinFilter = D3DTFN_ANISOTROPIC;
        if ((DWORD)nMode > g_sD3DDevDesc.dwMaxAnisotropy)
            nMode = g_sD3DDevDesc.dwMaxAnisotropy;
        HRESULT hr = SET_STS(g_lpD3Ddevice, 0, D3DTSS_MAXANISOTROPY, nMode);
#line 681
        CheckHResult(hr, "SetTextureStageState failed");
        break;
    }
    }
    ApplyTextureFilter();
}

void cD6States::SetLightmapFilterMode(int nMode)
{
    g_nLightMapFilterMode = nMode;
    switch (nMode) {
    case 0:
        g_dwLightMapMagFilter = D3DTFG_POINT;
        g_dwLightMapMinFilter = D3DTFN_POINT;
        break;
    case 1:
        g_dwLightMapMagFilter = D3DTFG_LINEAR;
        g_dwLightMapMinFilter = D3DTFN_LINEAR;
        break;
    default: {
        g_dwLightMapMagFilter = D3DTFG_ANISOTROPIC;
        g_dwLightMapMinFilter = D3DTFN_ANISOTROPIC;
        if ((DWORD)nMode > g_sD3DDevDesc.dwMaxAnisotropy)
            nMode = g_sD3DDevDesc.dwMaxAnisotropy;
        HRESULT hr = SET_STS(g_lpD3Ddevice, 1, D3DTSS_MAXANISOTROPY, nMode);
#line 707
        CheckHResult(hr, "SetTextureStageState failed");
        break;
    }
    }
    ApplyLightmapFilter();
}

void cD6States::SetCullMode(DWORD dwCull)
{
    if (m_psCurrentRS->dwCullMode != dwCull) {
        pcRenderBuffer->FlushPrimitives();
        m_psCurrentRS->dwCullMode = dwCull;
        m_psSetRS->dwCullMode = dwCull;
        HRESULT hr = SET_RS(g_lpD3Ddevice, D3DRENDERSTATE_CULLMODE, dwCull);
#line 948
        CheckHResult(hr, "SetRenderStateForGlobal failed");
    }
}

void cD6States::SetColorWriteEnable(DWORD dwMask)
{
    HRESULT hr = SET_RS(g_lpD3Ddevice, D3DRENDERSTATE_COLORWRITEENABLE, dwMask);
#line 1573
    CheckHResult(hr, "SetRenderStateForGlobal failed");
}

cImStates* cImStates::m_Instance = NULL;

void cD6States::SetAlphaPalette(ushort* pal)
{
    if (alpha_pal == pal)
        return;
    pcRenderBuffer->FlushPrimitives();
    alpha_pal = pal;
}

void cD6States::SetChromaKey(int r, int g, int b)
{
    pcRenderBuffer->FlushPrimitives();
    m_psCurrentRS->chroma_r = r;
    m_psCurrentRS->chroma_g = g;
    m_psCurrentRS->chroma_b = b;
    if (g_RGBTextureFormat.dwRBitMask == 0x1f) {
        r = m_psCurrentRS->chroma_b;
        b = m_psCurrentRS->chroma_r;
    }
    m_psCurrentRS->chroma_key = b >> 3;
    if (g_RGBTextureFormat.dwGBitMask == GBitMask15)
        m_psCurrentRS->chroma_key |= ((g >> 3) << 5) | ((r >> 3) << 10);
    else
        m_psCurrentRS->chroma_key |= ((g >> 2) << 5) | ((r >> 3) << 11);
}

BOOL cD6States::SetTexWrapping(DWORD dwLevel, BOOL bSetSmooth)
{
    int old = (m_psCurrentRS->eWrap[dwLevel] == D3DTADDRESS_WRAP);
    if (old != bSetSmooth) {
        pcRenderBuffer->FlushPrimitives();
        m_psCurrentRS->eWrap[dwLevel] = bSetSmooth ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP;
        m_psSetRS->eWrap[dwLevel] = bSetSmooth ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP;
        if (!PUNT_D3D) {
            HRESULT hr = ((LPDIRECT3DDEVICE3)(g_lpD3Ddevice))->SetTextureStageState(dwLevel, D3DTSS_ADDRESS, m_psCurrentRS->eWrap[dwLevel]);
#line 2360
            CheckHResult(hr, "SetTextureStageState failed");
        }
    }
    return old;
}

cD6States* cImStates::Instance()
{
    if (m_Instance == NULL)
        m_Instance = new cImStates();
    return m_Instance;
}





cMSStates* cMSStates::m_Instance = NULL;

cD6States* cImStates::DeInstance()
{
    if (m_Instance) {
        m_Instance->ReleaseAllTextures();
        delete m_Instance;
        m_Instance = NULL;
    }
    return m_Instance;
}

cImStates::cImStates() {}

void cImStates::ReleaseAllTextures()
{
    IWinDisplayDevice* pDev;
    sTextureData* psTD;
    int i;

    if (m_bTextureListInitialized != 0) {
        if (g_tmgr) {
            g_tmgr->shutdown();
            g_tmgr = NULL;
        }
        pDev = (IWinDisplayDevice*)_AppGetAggregated(IID_IWinDisplayDevice);
        pDev->RemoveTaskSwitchCallback(callback_id);
        if (pDev)
            pDev->Release();
        pDev = NULL;
        psTD = g_saTextures;
        i = 0;
        for (; i < 1024; i++, psTD++) {
            if (psTD->lpTexture) {
                psTD->lpTexture->Release();
            }
            psTD->lpTexture = NULL;
            if (psTD->lpSurface) {
                psTD->lpSurface->Release();
            }
            psTD->lpSurface = NULL;
        }
        m_bTextureListInitialized = 0;
    }
}

cImStates::~cImStates()
{
    int j;

    if (default_bm) {
        gr_close_bitmap(default_bm);
        (*gr_free)(default_bm);
        default_bm = NULL;
    }
    for (j = 0; j < 0x100; j++) {
        if (texture_pal_opaque[j]) {
            (*gr_free)(texture_pal_opaque[j]);
            texture_pal_opaque[j] = NULL;
        }
        if (texture_pal_trans[j]) {
            (*gr_free)(texture_pal_trans[j]);
            texture_pal_trans[j] = NULL;
        }
        if (lpDDPalTexture[j]) {
            ((IUnknown*)lpDDPalTexture[j])->Release();
        }
        lpDDPalTexture[j] = NULL;
    }
    if (m_texture_size_list != 0) {
        free(m_texture_size_list);
        m_texture_size_list = 0;
    }
}

cD6States* cMSStates::Instance()
{
    if (m_Instance == NULL)
        m_Instance = new cMSStates();
    return m_Instance;
}

cD6States* cMSStates::DeInstance()
{
    if (m_Instance) {
        m_Instance->ReleaseAllTextures();
        delete m_Instance;
        m_Instance = NULL;
    }
    return m_Instance;
}

cMSStates::cMSStates():
    m_dwCurrentTexLevel(0), m_bTexturePending(0), m_LastLightMapBm(NULL)
{
}
void cMSStates::SetTextureLevel(int level)
{
    m_dwCurrentTexLevel = level;
}

cMSStates::~cMSStates()
{
    int j;

    if (default_bm) {
        gr_close_bitmap(default_bm);
        (*gr_free)(default_bm);
        default_bm = NULL;
    }
    for (j = 0; j < 0x100; j++) {
        if (texture_pal_opaque[j]) {
            (*gr_free)(texture_pal_opaque[j]);
            texture_pal_opaque[j] = NULL;
        }
        if (texture_pal_trans[j]) {
            (*gr_free)(texture_pal_trans[j]);
            texture_pal_trans[j] = NULL;
        }
        if (lpDDPalTexture[j]) {
            ((IUnknown*)lpDDPalTexture[j])->Release();
        }
        lpDDPalTexture[j] = NULL;
    }
    if (m_texture_size_list != 0) {
        free(m_texture_size_list);
        m_texture_size_list = 0;
    }
}

int cMSStates::Initialize(DWORD dwRequestedFlags)
{
    g_bPrefer_RGB = 1;
    return cD6States::Initialize(dwRequestedFlags);
}
int cMSStates::SetDefaultsStates(DWORD dwRequestedFlags)
{
    DWORD dwPasses;
    HRESULT hR;

    this->SetCommonDefaultStates(dwRequestedFlags, 1);

    m_psCurrentRS->eSrcAlpha = D3DBLEND_SRCALPHA;
    m_psCurrentRS->eDstAlpha = D3DBLEND_INVSRCALPHA;
    m_psCurrentRS->bAlphaOn = 0;
    m_psCurrentRS->bAlphaTestOn = 0;

#line 2656
    D6CheckedSetRS(D3DRENDERSTATE_SRCBLEND, m_psCurrentRS->eSrcAlpha);
    D6CheckedSetRS(D3DRENDERSTATE_DESTBLEND, m_psCurrentRS->eDstAlpha);
    m_bAlphaModulated = 0;
    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, m_psCurrentRS->bAlphaOn);

    D6CheckedSetTSS(1, D3DTSS_MAGFILTER, m_psCurrentRS->eLightMapMagFilter);
    D6CheckedSetTSS(1, D3DTSS_MINFILTER, m_psCurrentRS->eLightMapMinFilter);

    m_psCurrentRS->eWrap[1] = D3DTADDRESS_CLAMP;
    D6CheckedSetTSS(1, D3DTSS_ADDRESS, m_psCurrentRS->eWrap[1]);


    AssertMsg(dwRequestedFlags & LGD3DF_MULTI_TEXTURING, "Error 666");



    dwPasses = 0;
    if (dwRequestedFlags & LGD3DF_MULTITEXTURE_COLOR) {
        memcpy(m_psCurrentRS->saTexBlend, sMultiTexBlendArgsProtos, sizeof(m_psCurrentRS->saTexBlend));
#line 2684
        for (int i = 0; i < 2; i++) {
            D6CheckedSetTSS(i, D3DTSS_TEXCOORDINDEX, i);
            D6CheckedSetTexBlend(i, &m_psCurrentRS->saTexBlend[i]);
        }

        hR = IDirect3DDevice3_ValidateDevice(g_lpD3Ddevice, &dwPasses);
        if (hR != 0) {
            SetLGD3DErrorCode(LGD3D_EC_VD_SPASS_MT, hR);
#ifndef SHIP
            if (bSpewOn != 0) {
#line 2692
                CriticalLGD3DError(LGD3D_EC_VD_SPASS_MT, hR);
            } else {
                WarnLGD3DError(LGD3D_EC_VD_SPASS_MT, hR);
            }
#endif
            lgd3d_g_bInitialized = 0;
            return 0;
        }
    }

    if (dwRequestedFlags & LGD3DF_MT_BLENDDIFFUSE) {
        memcpy(m_psCurrentRS->saTexBlend, sMultiTexBlendArgsProtos[2], sizeof(m_psCurrentRS->saTexBlend));
#line 2701
        for (int i = 0; i < 2; i++) {
            D6CheckedSetTSS(i, D3DTSS_TEXCOORDINDEX, i);
            D6CheckedSetTexBlend(i, &m_psCurrentRS->saTexBlend[i]);
        }

        hR = IDirect3DDevice3_ValidateDevice(g_lpD3Ddevice, &dwPasses);
        if (hR != 0) {
            return 0;
        }
        m_psCurrentRS->dwTexBlendMode[1] = 2;
    }

    memcpy(m_psCurrentRS->saTexBlend,
        sTexBlendArgsProtos[m_psCurrentRS->dwTexBlendMode[0]],
        sizeof(m_psCurrentRS->saTexBlend));




    for (int i = 0; i < 2; i++) {
        D6CheckedSetTSS(i, D3DTSS_TEXCOORDINDEX, i);
        D6CheckedSetTexBlend(i, &m_psCurrentRS->saTexBlend[i]);
    }

    memcpy(m_psSetRS, m_psCurrentRS, sizeof(sRenderStates));
    g_dwRSChangeFlags = 0;
    return 1;
}
void cMSStates::set_texture_id(int n)
{
    m_bTexturePending = 1;
    if (m_psSetRS->naTextureId[m_dwCurrentTexLevel] == n)
        m_psCurrentRS->naTextureId[m_dwCurrentTexLevel] = n;
    else {
        pcRenderBuffer->FlushPrimitives();
        m_psCurrentRS->naTextureId[m_dwCurrentTexLevel] = n;
        if (m_dwCurrentTexLevel == 1)
            m_LastLightMapBm = g_saTextures[n].pTdrvBitmap;
        if (m_psCurrentRS->naTextureId[m_dwCurrentTexLevel] == -2)
            g_tmgr->set_texture_callback();
    }
}

int cMSStates::EnableMTMode(DWORD dwMTOn)
{
    int dwLevel;
    sTexBlendArgs (*sTexArgs)[2];
    int bSetTexture;
    DWORD dwNoLMLevels;
    sTextureData* psTD;
    int pixel_flags;

    if (!m_bTexturePending) {
        if (m_psCurrentRS->naTextureId[0] != -1) {
            if (!m_psCurrentRS->baTextureWithAlpha[0] && !m_psCurrentRS->baTextureWithAlpha[1]) {
                if (m_psSetRS->bAlphaOn != m_psCurrentRS->bAlphaOn) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, m_psCurrentRS->bAlphaOn);
                    m_psSetRS->bAlphaOn = m_psCurrentRS->bAlphaOn;
                }
                if (g_nAlphaTestMode && m_psSetRS->bAlphaTestOn && !m_bAlphaModulated) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
                    m_psSetRS->bAlphaTestOn = FALSE;
                }
            } else if (g_nAlphaTestMode) {
                if ((m_psCurrentRS->baTextureWithAlpha[0] && (g_saTextures[m_psCurrentRS->naTextureId[0]].TdrvCookie.flags & (PF_TRANS | PF_ALPHA_1BIT))) ||
                    (m_psCurrentRS->baTextureWithAlpha[1] && (g_saTextures[m_psCurrentRS->naTextureId[1]].TdrvCookie.flags & (PF_TRANS | PF_ALPHA_1BIT))))
                    UpdateAlphaTest(this, TRUE);
                else
                    UpdateAlphaTest(this, FALSE);
            } else
                if (!m_psSetRS->bAlphaOn) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
                    m_psSetRS->bAlphaOn = TRUE;
                }
        }
        return TRUE;
    }

    m_bTexturePending = FALSE;
    if (dwMTOn) {
        dwNoLMLevels = 1;
        sTexArgs = sMultiTexBlendArgsProtos;
    } else {
        dwNoLMLevels = 0;
        sTexArgs = sTexBlendArgsProtos;
    }
    m_psCurrentRS->dwNoLightMapLevels = dwNoLMLevels;
    bSetTexture = FALSE;
    if (dwMTOn) {
        if (m_psCurrentRS->naTextureId[0] == -1) {
            Warning(("\nMulti texturing with no textures?!\n\n"));
            return FALSE;
        }
        if (m_psCurrentRS->naTextureId[1] == -1) {
            lgd3d_set_texture_level(1);
            if (g_tmgr)
                g_tmgr->set_texture(m_LastLightMapBm);
            lgd3d_set_texture_level(0);
        }
        if (m_psSetRS->naTextureId[0] != m_psCurrentRS->naTextureId[0]
            || m_psSetRS->naTextureId[1] != m_psCurrentRS->naTextureId[1]) {
            DWORD dwAlphaTestMask = 0;
            bSetTexture = TRUE;
            for (dwLevel = 0; dwLevel < 2; ++dwLevel) {
                if (m_psSetRS->naTextureId[dwLevel] != m_psCurrentRS->naTextureId[dwLevel]) {
                    psTD = &g_saTextures[m_psCurrentRS->naTextureId[dwLevel]];
                    m_psCurrentRS->baChromaKeying[dwLevel] = (psTD->TdrvCookie.flags & PF_TRANS) != 0;
                    if (m_psSetRS->baChromaKeying[dwLevel] != m_psCurrentRS->baChromaKeying[dwLevel]) {
                        D6CheckedSetRS(D3DRENDERSTATE_COLORKEYENABLE, m_psCurrentRS->baChromaKeying[dwLevel]);
                        m_psSetRS->baChromaKeying[dwLevel] = m_psCurrentRS->baChromaKeying[dwLevel];
                        if (dwLevel == 0) {
                            if (m_psCurrentRS->baChromaKeying[0]) {
                                m_psSetRS->eMagTexFilter = m_psCurrentRS->eMagTexFilter = D3DTFN_POINT;
                                m_psSetRS->eMinTexFilter = m_psCurrentRS->eMinTexFilter = D3DTFN_POINT;
                            } else {
                                m_psSetRS->eMagTexFilter = m_psCurrentRS->eMagTexFilter = (D3DTEXTUREMINFILTER)g_dwTexMagFilter;
                                m_psSetRS->eMinTexFilter = m_psCurrentRS->eMinTexFilter = (D3DTEXTUREMINFILTER)g_dwTexMinFilter;
                            }
                            D6CheckedSetTSS(0, D3DTSS_MAGFILTER, m_psCurrentRS->eMagTexFilter);
                            D6CheckedSetTSS(0, D3DTSS_MINFILTER, m_psCurrentRS->eMinTexFilter);
                        }
                    }
                }
                if (g_saTextures[m_psCurrentRS->naTextureId[dwLevel]].TdrvCookie.flags & (PF_TRANS | PF_ALPHA_1BIT))
                    dwAlphaTestMask |= 1 << dwLevel;
            }
            m_psCurrentRS->bAlphaTestOn = dwAlphaTestMask != 0;
            pixel_flags = g_saTextures[m_psCurrentRS->naTextureId[0]].TdrvCookie.flags & 7;
            m_psCurrentRS->baTextureWithAlpha[0] = pixel_flags == 2 || pixel_flags == 3 || pixel_flags == 4;
        }
        if (m_psSetRS->dwNoLightMapLevels == m_psCurrentRS->dwNoLightMapLevels
            && m_psSetRS->dwTexBlendMode[dwNoLMLevels] == m_psCurrentRS->dwTexBlendMode[dwNoLMLevels]
            && m_psSetRS->baTextureWithAlpha[0] == m_psCurrentRS->baTextureWithAlpha[0]) {
            if (!bSetTexture)
                return TRUE;
        } else {
            memcpy(m_psCurrentRS->saTexBlend, sTexArgs[m_psCurrentRS->dwTexBlendMode[dwNoLMLevels]], sizeof(m_psCurrentRS->saTexBlend));
            m_psSetRS->saTexBlend[0] = m_psCurrentRS->saTexBlend[0];
            m_psSetRS->saTexBlend[1] = m_psCurrentRS->saTexBlend[1];
            m_psSetRS->dwTexBlendMode[dwNoLMLevels] = m_psCurrentRS->dwTexBlendMode[dwNoLMLevels];
            m_psSetRS->baTextureWithAlpha[0] = m_psCurrentRS->baTextureWithAlpha[0];
        }

        if (g_nAlphaTestMode) {
            BOOL bAlphaTest = m_psCurrentRS->bAlphaTestOn;
            if (m_psSetRS->bAlphaTestOn != bAlphaTest) {
                D6CheckedSetRS(D3DRENDERSTATE_ALPHATESTENABLE, bAlphaTest);
                m_psSetRS->bAlphaTestOn = m_psCurrentRS->bAlphaTestOn;
                if (bAlphaTest) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHAREF, m_psCurrentRS->nAlphaColor * g_nAlphaTestRef / 255);
                    bAlphaTest = FALSE;
                }
            }
            if (!m_psSetRS->bAlphaTestOn || g_nAlphaTestMode == 2) {
                if (m_psSetRS->bAlphaOn != m_psCurrentRS->bAlphaOn) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, m_psCurrentRS->bAlphaOn);
                    m_psSetRS->bAlphaOn = m_psCurrentRS->bAlphaOn;
                    if (bAlphaTest) {
                        D6CheckedSetRS(D3DRENDERSTATE_ALPHAREF, m_psSetRS->bAlphaOn ? m_psCurrentRS->nAlphaColor * g_nAlphaTestRef / 255 : g_nAlphaTestRef)
                    }
                }
            } else if (m_psSetRS->bAlphaOn && !m_bAlphaModulated) {
                D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
                m_psSetRS->bAlphaOn = FALSE;
                if (bAlphaTest)
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHAREF, g_nAlphaTestRef);
            }
        } else
            if (m_psSetRS->bAlphaOn != m_psCurrentRS->bAlphaOn) {
                D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, m_psCurrentRS->bAlphaOn);
                m_psSetRS->bAlphaOn = m_psCurrentRS->bAlphaOn;
            }

        for (dwLevel = 0; dwLevel < 2; ++dwLevel) {
            D6CheckedSetTSS(dwLevel, D3DTSS_TEXCOORDINDEX, dwLevel);
            D6CheckedSetTexBlend(dwLevel, &m_psCurrentRS->saTexBlend[dwLevel]);
            D6CheckedSetTexture(dwLevel, g_saTextures[m_psCurrentRS->naTextureId[dwLevel]].lpTexture);
            m_psSetRS->naTextureId[dwLevel] = m_psCurrentRS->naTextureId[dwLevel];
        }
        m_psSetRS->dwNoLightMapLevels = m_psCurrentRS->dwNoLightMapLevels;
        return TRUE;
    }

    if (m_psSetRS->naTextureId[0] == m_psCurrentRS->naTextureId[0]) {
        if (m_psCurrentRS->baTextureWithAlpha[0]) {
            if (g_nAlphaTestMode)
                UpdateAlphaTest(this, (g_saTextures[m_psCurrentRS->naTextureId[0]].TdrvCookie.flags & (PF_TRANS | PF_ALPHA_1BIT)) != 0);
            else
                if (!m_psSetRS->bAlphaOn) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
                    m_psSetRS->bAlphaOn = TRUE;
                }
        } else {
            if (g_nAlphaTestMode && m_psSetRS->bAlphaTestOn) {
                D6CheckedSetRS(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
                m_psSetRS->bAlphaTestOn = FALSE;
            }
            if (!m_psSetRS->bAlphaTestOn || g_nAlphaTestMode == 2) {
                if (m_psSetRS->bAlphaOn != m_psCurrentRS->bAlphaOn) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, m_psCurrentRS->bAlphaOn);
                    m_psSetRS->bAlphaOn = m_psCurrentRS->bAlphaOn;
                }
            } else if (m_psSetRS->bAlphaOn && !m_bAlphaModulated) {
                D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
                m_psSetRS->bAlphaOn = FALSE;
            }
        }
    } else if (m_psCurrentRS->naTextureId[0] == -1) {
        D6CheckedSetTexture(0, NULL);
        m_psSetRS->naTextureId[0] = -1;
        m_psCurrentRS->baTextureWithAlpha[0] = FALSE;
        if (m_psSetRS->bAlphaOn != m_psCurrentRS->bAlphaOn) {
            D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, m_psCurrentRS->bAlphaOn);
            m_psSetRS->bAlphaOn = m_psCurrentRS->bAlphaOn;
        }
        if (g_nAlphaTestMode && m_psSetRS->bAlphaTestOn) {
            D6CheckedSetRS(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
            m_psSetRS->bAlphaTestOn = FALSE;
        }
    } else {
        bSetTexture = TRUE;
        psTD = &g_saTextures[m_psCurrentRS->naTextureId[0]];
        m_psCurrentRS->baChromaKeying[0] = (psTD->TdrvCookie.flags & PF_TRANS) != 0;
        if (m_psCurrentRS->baChromaKeying[0]) {
            m_psCurrentRS->eMagTexFilter = D3DTFN_POINT;
            m_psCurrentRS->eMinTexFilter = D3DTFN_POINT;
        } else {
            m_psCurrentRS->eMagTexFilter = (D3DTEXTUREMINFILTER)g_dwTexMagFilter;
            m_psCurrentRS->eMinTexFilter = (D3DTEXTUREMINFILTER)g_dwTexMinFilter;
        }
        if (m_psSetRS->baChromaKeying[0] != m_psCurrentRS->baChromaKeying[0]) {
            D6CheckedSetRS(D3DRENDERSTATE_COLORKEYENABLE, m_psCurrentRS->baChromaKeying[0]);
            m_psSetRS->baChromaKeying[0] = m_psCurrentRS->baChromaKeying[0];

            D6CheckedSetTSS(0, D3DTSS_MAGFILTER, m_psCurrentRS->eMagTexFilter);
            m_psSetRS->eMagTexFilter = m_psCurrentRS->eMagTexFilter;

            D6CheckedSetTSS(0, D3DTSS_MINFILTER, m_psCurrentRS->eMinTexFilter);
            m_psSetRS->eMinTexFilter = m_psCurrentRS->eMinTexFilter;
        }
        pixel_flags = g_saTextures[m_psCurrentRS->naTextureId[0]].TdrvCookie.flags & 7;
        m_psCurrentRS->baTextureWithAlpha[0] = pixel_flags == 2 || pixel_flags == 3 || pixel_flags == 4;
        if (m_psCurrentRS->baTextureWithAlpha[0]) {
            if (g_nAlphaTestMode)
                UpdateAlphaTest(this, (g_saTextures[m_psCurrentRS->naTextureId[0]].TdrvCookie.flags & (PF_TRANS | PF_ALPHA_1BIT)) != 0);
            else
                if (!m_psSetRS->bAlphaOn) {
                    D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
                    m_psSetRS->bAlphaOn = TRUE;
                }
        } else {
            if (m_psSetRS->bAlphaOn != m_psCurrentRS->bAlphaOn) {
                D6CheckedSetRS(D3DRENDERSTATE_ALPHABLENDENABLE, m_psCurrentRS->bAlphaOn);
                m_psSetRS->bAlphaOn = m_psCurrentRS->bAlphaOn;
            }
            if (g_nAlphaTestMode && m_psSetRS->bAlphaTestOn) {
                D6CheckedSetRS(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
                m_psSetRS->bAlphaTestOn = FALSE;
            }
        }
    }

    if (m_psSetRS->dwNoLightMapLevels != m_psCurrentRS->dwNoLightMapLevels
        || m_psSetRS->dwTexBlendMode[0] != m_psCurrentRS->dwTexBlendMode[0]
        || m_psSetRS->baTextureWithAlpha[0] != m_psCurrentRS->baTextureWithAlpha[0]) {
        memcpy(m_psCurrentRS->saTexBlend, sTexArgs[m_psCurrentRS->dwTexBlendMode[0]], sizeof(m_psCurrentRS->saTexBlend));
        if (m_psCurrentRS->dwTexBlendMode[0] == 0 && m_psCurrentRS->baTextureWithAlpha[0])
            m_psCurrentRS->saTexBlend[0].eAlphaOperation = D3DTOP_SELECTARG1;
        m_psSetRS->saTexBlend[0] = m_psCurrentRS->saTexBlend[0];
        m_psSetRS->saTexBlend[1] = m_psCurrentRS->saTexBlend[1];
        m_psSetRS->dwTexBlendMode[0] = m_psCurrentRS->dwTexBlendMode[0];
        m_psSetRS->baTextureWithAlpha[0] = m_psCurrentRS->baTextureWithAlpha[0];
    } else if (!bSetTexture)
        return TRUE;

    for (dwLevel = 0; dwLevel < 2; ++dwLevel) {
        D6CheckedSetTSS(dwLevel, D3DTSS_TEXCOORDINDEX, dwLevel);
        D6CheckedSetTexBlend(dwLevel, &m_psCurrentRS->saTexBlend[dwLevel]);
    }
    m_psSetRS->dwNoLightMapLevels = m_psCurrentRS->dwNoLightMapLevels;
    if (m_psCurrentRS->naTextureId[0] != -1) {
        D6CheckedSetTexture(0, g_saTextures[m_psCurrentRS->naTextureId[0]].lpTexture);
        m_psSetRS->naTextureId[0] = m_psCurrentRS->naTextureId[0];
        m_psCurrentRS->naTextureId[1] = -1;
        D6CheckedSetTexture(1, NULL);
        m_psSetRS->naTextureId[1] = m_psCurrentRS->naTextureId[1];
    }
    return TRUE;
}

void cMSStates::TurnOffTexuring(int bTexOff)
{
    HRESULT hr;
    HRESULT hrDev;

    if (!bTexOff) {
        g_bTexSuspended = 0;
        m_bTexturePending = 1;
        return;
    }
    {
        m_psCurrentRS->dwNoLightMapLevels = 0;
        hr = ((LPDIRECT3DDEVICE3)(g_lpD3Ddevice))->SetTexture(0, NULL);
#line 3097
        CheckHResult(hr, "SetTexture failed");
        m_psSetRS->naTextureId[0] = -1;
        m_psCurrentRS->baTextureWithAlpha[0] = 0;
        if (m_psSetRS->bAlphaOn != m_psCurrentRS->bAlphaOn) {
            hrDev = SET_RS(g_lpD3Ddevice, D3DRENDERSTATE_ALPHABLENDENABLE, m_psCurrentRS->bAlphaOn);

            CheckHResult(hrDev, "SetRenderStateForGlobal failed");
            m_psSetRS->bAlphaOn = m_psCurrentRS->bAlphaOn;
        }
        if (g_nAlphaTestMode && m_psSetRS->bAlphaTestOn) {
            hrDev = SET_RS(g_lpD3Ddevice, D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
            CheckHResult(hrDev, "SetRenderStateForGlobal failed");
            m_psSetRS->bAlphaTestOn = FALSE;
        }
        if ((m_psSetRS->dwNoLightMapLevels != m_psCurrentRS->dwNoLightMapLevels) ||
            (m_psSetRS->dwTexBlendMode[0] != m_psCurrentRS->dwTexBlendMode[0]) ||
            (m_psSetRS->baTextureWithAlpha[0] != m_psCurrentRS->baTextureWithAlpha[0])) {
            int i;
            memcpy(m_psCurrentRS->saTexBlend, sTexBlendArgsProtos[m_psCurrentRS->dwTexBlendMode[0]], sizeof(m_psCurrentRS->saTexBlend));
            if ((m_psCurrentRS->dwTexBlendMode[0] == 0) && (m_psCurrentRS->baTextureWithAlpha[0] != 0)) {
                m_psCurrentRS->saTexBlend[0].eAlphaOperation = D3DTOP_SELECTARG1;
            }
            m_psSetRS->saTexBlend[0] = m_psCurrentRS->saTexBlend[0];
            m_psSetRS->saTexBlend[1] = m_psCurrentRS->saTexBlend[1];
            m_psSetRS->dwTexBlendMode[0] = m_psCurrentRS->dwTexBlendMode[0];
            m_psSetRS->baTextureWithAlpha[0] = m_psCurrentRS->baTextureWithAlpha[0];
            for (i = 0; i < 2; i++) {
#line 3125
                D6CheckedSetTSS(i, D3DTSS_TEXCOORDINDEX, i);
                D6CheckedSetTexBlend(i, &m_psCurrentRS->saTexBlend[i]);
            }
            m_psSetRS->dwNoLightMapLevels = m_psCurrentRS->dwNoLightMapLevels;
        }
        m_bTexturePending = 1;
        g_bTexSuspended = 1;
    }
}

int cMSStates::reload_texture(tdrv_texture_info* info)
{
    DWORD cookie;
    unsigned int cookieType;
    IDirectDrawSurface4** pDeviceSurface;
    IDirect3DTexture2* pDeviceTexture;
    DDSURFACEDESC2 ddsd;
    DWORD LastError;
    IDirect3DTexture2* SysmemTexture;
    IDirectDrawSurface4* SysmemSurface;
    DDPIXELFORMAT* pixel_format;
    sTextureData* psTexData;
    DWORD dwPFFlags;
    IDirectDrawSurface4* DeviceSurface;

    psTexData = &g_saTextures[info->id];
    pDeviceTexture = NULL;
    pDeviceSurface = &psTexData->lpSurface;
    cookie = info->cookie;
    cookieType = ((unsigned char*)&cookie)[2];
    pixel_format = g_FormatList[cookieType & 7];
    if ((cookieType & 7) == 4 && g_b8888supported == 0) {
        pixel_format = g_FormatList[2];
    }

    dwPFFlags = pixel_format->dwFlags;
    if (dwPFFlags == 0) {
        return -1;
    }

    memset(&ddsd, 0, sizeof(ddsd));
    ddsd.dwSize = sizeof(ddsd);
    ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT;
    ddsd.ddsCaps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_SYSTEMMEMORY;
    ddsd.dwHeight = info->h;
    ddsd.dwWidth = info->w;
    memcpy(&ddsd.ddpfPixelFormat, pixel_format, sizeof(DDPIXELFORMAT));

    LastError = this->CreateDDSurface(*(d3d_cookie*)&cookie, &ddsd, &SysmemSurface);





    CheckHResult(LastError, "CreateDDSurface() failed");
    AssertMsg(!(SysmemSurface == NULL), "NULL SysmemSurface");

    SysmemTexture = NULL;
    LastError = SysmemSurface->QueryInterface(IID_IDirect3DTexture2, (void**)&SysmemTexture);
#ifndef SHIP


    CheckHResult(LastError, "Failed to obtain D3D texture interface for sysmem surface");
#endif

    ddsd.dwSize = sizeof(ddsd);
    ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT | DDSD_TEXTURESTAGE;
    ddsd.dwTextureStage = (cookieType >> 6) & 1;
    if (psTexData->lpTexture == NULL) {
        ddsd.ddsCaps.dwCaps = m_DeviceSurfaceCaps;
        LastError = this->CreateDDSurface(*(d3d_cookie*)&cookie, &ddsd, pDeviceSurface);

        if (LastError != 0 && m_bUsingLocalMem != 0 && m_bAGP_available != 0) {
#ifndef SHIP
            if (bSpewOn != 0) {
                mprintf("using nonlocal vidmem textures...\n");
            }
#endif
            m_bUsingLocalMem = 0;
            m_DeviceSurfaceCaps = NONLOCAL_CAPS;
            ddsd.ddsCaps.dwCaps = m_DeviceSurfaceCaps;
            LastError = this->CreateDDSurface(*(d3d_cookie*)&cookie, &ddsd, pDeviceSurface);
        }

        if (LastError != 0) {
#ifndef SHIP
            if (bSpewOn != 0) {
                mprintf("couldn't load texture: error %i.\n", LastError & 0xFFFF);
            }
#endif
            if (SysmemTexture) {
                SysmemTexture->Release();
            }
            SysmemTexture = NULL;
            if (SysmemSurface) {
                SysmemSurface->Release();
            }
            *pDeviceSurface = NULL;
            return -1;
        }

        DeviceSurface = *pDeviceSurface;
        if ((m_DeviceSurfaceCaps & MEMORY_TYPE_MASK) != (ddsd.ddsCaps.dwCaps & MEMORY_TYPE_MASK)) {
#ifndef SHIP
            if (bSpewOn != 0) {
                mprintf("device texture not created in requested memory location\nRequested %x Received %x\n",
                    m_DeviceSurfaceCaps & MEMORY_TYPE_MASK, ddsd.ddsCaps.dwCaps & MEMORY_TYPE_MASK);
            }
#endif
        }

        LastError = DeviceSurface->QueryInterface(IID_IDirect3DTexture2, (void**)&psTexData->lpTexture);



        CheckHResult(LastError, "Failed to obtain D3D texture interface for device surface.");
    }

    LastError = SysmemSurface->Lock(NULL, &ddsd, 0, NULL);

    CheckHResult(LastError, "Failed to lock sysmem surface.");

    this->LoadSurface(info, &ddsd);

    LastError = SysmemSurface->Unlock(NULL);
    CheckHResult(LastError, "Failed to unlock sysmem surface.");

    LastError = ((IDirect3DTexture2*)psTexData->lpTexture)->Load(SysmemTexture);





    CheckHResult(LastError, "Failed to load device texture from sysmem texture.");

    if (SysmemTexture) {
        SysmemTexture->Release();
    }
    SysmemTexture = NULL;
    if (SysmemSurface) {
        SysmemSurface->Release();
    }

    psTexData->pTdrvBitmap = info->bm;
    psTexData->TdrvCookie.value = info->cookie;

    return 0;
}

void cMSStates::cook_info(tdrv_texture_info* info)
{
    if (m_dwCurrentTexLevel == 0) {
        cD6States::cook_info(info);
    } else {
        d3d_cookie cookie;
        int v;
        int w;
        int h;

        cookie.palette = 0;
        if (grd_canvas->gc.fill_type == FILL_BLEND) {
            cookie.flags = PF_ALPHA;
        } else switch (info->bm->type) {
            case BMT_FLAT8:
                cookie.palette = info->bm->align;
                if ((info->bm->flags & BMF_TRANS) != 0) {
                    if (texture_pal_trans[cookie.palette] && g_TransRGBTextureFormat.dwFlags != 0) {
                        cookie.flags = 3;
                    } else {
                        cookie.flags = PF_TRANS;
                    }
                } else {
                    cookie.flags = PF_GENERIC;
                }
                break;
            case BMT_FLAT16:
                if (gr_test_bitmap_format(info->bm, BMF_RGB_4444)) {
                    cookie.flags = PF_ALPHA;
                } else if ((info->bm->flags & BMF_TRANS) != 0) {
                    if (g_TransRGBTextureFormat.dwFlags != 0) {
                        cookie.flags = 3;
                    } else {
                        cookie.flags = PF_TRANS | PF_RGB;
                    }
                } else {
                    cookie.flags = PF_RGB;
                }
                break;
            case BMT_FLAT32:
                cookie.flags = 4;
                break;
        }
        cookie.flags |= 0x40;
        calc_size(info, cookie);
        w = info->w;
        h = info->h;
        cookie.hlog = 0;
        cookie.wlog = 0;
        for (v = 2; v <= w; v += v) cookie.wlog++;
        for (v = 2; v <= h; v += v) cookie.hlog++;
#ifndef SHIP
        if (info->h == (1 << cookie.hlog) && info->w == (1 << cookie.wlog)) {
            ;
        } else {
#line 3369
            CriticalMsg("hlog/wlog does not match texture width/height");
        }
#endif
        info->cookie = cookie.value;
    }
}

void cMSStates::SetLightMapMode(ulong flag)
{
    if (flag >= 4) {
        Warning(("cMSStates::SetLightMapMode -- invalid mode", flag));
    } else {
        m_psCurrentRS->dwTexBlendMode[1] = flag;
    }
}

void calc_size(tdrv_texture_info* info, d3d_cookie cookie)
{
    int w;
    int h;
    int w_power;
    int h_power;
    int mips;
    int si;
    grs_bitmap* bm;

    bm = info->bm;
    info->scale_h = 0;
    info->scale_w = 0;

    if (!(bm->flags & BMF_POW2) && (LogGetOptions() & kLogToAll))
        LogMsg2("FATAL: trying to set non-power-of-two sized texture in lgd3d (%dx%d)", bm->w, bm->h);

    for (w_power = 0, w = 1; w_power < TEX_SIZE_LOGS - 1; w_power++, w += w)
        if (w == bm->w)
            break;

    for (h_power = 0, h = 1; h_power < TEX_SIZE_LOGS - 1; h_power++, h += h)
        if (h == bm->h)
            break;

    si = w_power * TEX_SIZE_LOGS + h_power;
    if (bm->exflags & BMEF_MIPMAPPED)
        mips = bm->mips;
    else
    {
        if (!(bm->flags & BMF_MIPMAP) || (bm->extra && (((sMaterial*)bm->extra)->flags & kMtlNoMipmap)))
            goto done;
        mips = (w_power < h_power) ? h_power : w_power;
    }
    si += mips * TEX_SIZE_LOGS * TEX_SIZE_LOGS;

done:
    info->w = bm->w << info->scale_w;
    info->h = bm->h << info->scale_h;
    info->size_index = si;
}


static void GetAvailableTexMem(DWORD *local, DWORD *agp)
{
   DDSCAPS2 ddscaps;
   DWORD total;

#line 3475
   AssertMsg(NULL!=g_lpDD_ext, "No DirectDraw object!");
   memset(&ddscaps, 0, sizeof(ddscaps));
   if (local!=NULL) {
      ddscaps.dwCaps = LOCAL_CAPS;
      IDirectDraw4_GetAvailableVidMem((LPDIRECTDRAW4)g_lpDD_ext, &ddscaps, &total, local);
   } 
   if (agp!=NULL) {
      ddscaps.dwCaps = NONLOCAL_CAPS;
      IDirectDraw4_GetAvailableVidMem((LPDIRECTDRAW4)g_lpDD_ext, &ddscaps, &total, agp);
   } 
}

static void blit_8to16(tdrv_texture_info *info, ushort *dst, int drow, ushort *pal)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      for (j=0; j<bm->w; j++)
         dst[j] = pal[src[j]];
      src += bm->row;
      dst += drow;
   }
}

static void blit_8to16_trans(tdrv_texture_info *info, ushort *dst, int drow, ushort *pal)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src;
   int row, w, h;

   if (bm->exflags & BMEF_NATIVE) {
      blit_8to16(info, dst, drow, pal);
      return;
   }
   src = info->bits;
   row = bm->row;
   w = bm->w;
   h = bm->h;

   for (i=0; i<h; i++) {
      for (j=0; j<w; j++) {
         uint k = src[j];
         if (k != 0)
            dst[j] = pal[k];
         else {
            if (0 < j)
               k = src[j-1];
            if (k == 0) {
               if (0 < i)
                  k = src[j-row];
               if (k == 0) {
                  if (j < w-1)
                     k = src[j+1];
                  if ((k == 0) && (i < h-1))
                     k = src[j+row];
               }
            }
            dst[j] = pal[k] & 0x7fff;
         }
      }
      src += row;
      dst += drow;
   }
}

static void blit_8to16_clut(tdrv_texture_info *info, ushort *dst, int drow, ushort *pal)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      for (j=0; j<bm->w; j++)
         dst[j] = pal[texture_clut[src[j]]];
      src += bm->row;
      dst += drow;
   }
}

static void blit_8to16_scale(tdrv_texture_info *info, ushort *dst, int drow, ushort *pal)
{
   int i, j, k;
   int scale_w = info->scale_w;
   int scale_h = info->scale_h;
   int step_w = 1<<(scale_w-1);
   int step_h = (1<<scale_h)-1;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      if (scale_w>0)
      {
         ulong *base = (ulong *)dst;
         for (j=0; j<bm->w; j++)
         {
            ulong c32 = pal[src[j]];
            c32 += (c32<<16);
            for (k=0; k<step_w; k++)
               base[k] = c32;
            base += step_w;
         }
      } else {
         for (j=0; j<bm->w; j++)
            dst[j] = pal[src[j]];
      }
      for (j=0; j<step_h; j++) {
         memcpy(dst + drow, dst, 2*(bm->w<<scale_w));
         dst += drow;
      }
      src += bm->row;
      dst += drow;
   }
}

static void blit_8to16_clut_scale(tdrv_texture_info *info, ushort *dst, int drow, ushort *pal)
{
   int i, j, k;
   int scale_w = info->scale_w;
   int scale_h = info->scale_h;
   int step_w = 1<<(scale_w-1);
   int step_h = (1<<scale_h)-1;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      if (scale_w>0)
      {
         ulong *base = (ulong *)dst;
         for (j=0; j<bm->w; j++)
         {
            ulong c32 = pal[texture_clut[src[j]]];
            c32 += (c32<<16);
            for (k=0; k<step_w; k++)
               base[k] = c32;
            base += step_w;
         }
      } else {
         for (j=0; j<bm->w; j++)
            dst[j] = pal[texture_clut[src[j]]];
      }
      for (j=0; j<step_h; j++) {
         memcpy(dst + drow, dst, 2*(bm->w<<scale_w));
         dst += drow;
      }
      src += bm->row;
      dst += drow;
   }
}
static void blit_8to8(tdrv_texture_info *info, uchar *dst, int drow)
{
   int i;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      memcpy(dst, src, bm->w);
      src += bm->row;
      dst += drow;
   }
}
static void blit_8to8_clut(tdrv_texture_info *info, uchar *dst, int drow)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      for (j=0; j<bm->w; j++)
         dst[j] = texture_clut[src[j]];
      src += bm->row;
      dst += drow;
   }
}

static void blit_8to8_scale(tdrv_texture_info *info, uchar *dst, int drow)
{
   int i, j, k;
   int scale_w = info->scale_w;
   int scale_h = info->scale_h;
   int step_w = 1<<scale_w;
   int step_h = (1<<scale_h) - 1;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      if (scale_w > 0) {
         uchar *base = dst;
         for (j=0; j<bm->w; j++) {
            uchar c = src[j];
            for (k=0; k<step_w; k++)
               base[k] = c;
            base += step_w;
         }
      } else
         memcpy(dst, src, bm->w);
      for (j = 0; j<step_h; j++) {
         memcpy(dst + drow, dst, bm->w);
         dst += drow;
      }
      src += bm->row;
      dst += drow;
   }
}

static void blit_8to8_clut_scale(tdrv_texture_info *info, uchar *dst, int drow)
{
   int i, j, k;
   int scale_w = info->scale_w;
   int scale_h = info->scale_h;
   int step_w = 1<<scale_w;
   int step_h = (1<<scale_h) - 1;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      uchar *base = dst;
      for (j=0; j<bm->w; j++) {
         uchar c = texture_clut[src[j]];
         for (k=0; k<step_w; k++)
            base[k] = c;
         base += step_w;
      }
      for (j = 0; j<step_h; j++) {
         memcpy(dst + drow, dst, bm->w);
         dst += drow;
      }
      src += bm->row;
      dst += drow;
   }
}

static void blit_16to16(tdrv_texture_info *info, ushort *dst, int drow)
{
   int i;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      memcpy(dst, src, 2*bm->w);
      src += bm->row;
      dst += drow;
   }
}

static void blit_16to16_scale(tdrv_texture_info *info, ushort *dst, int drow)
{
   int i, j, k;
   int scale_w = info->scale_w;
   int scale_h = info->scale_h;
   int step_w = 1<<scale_w;
   int step_h = (1<<scale_h) - 1;
   grs_bitmap *bm = info->bm;
   int srow = bm->row>>1;
   ushort *src = (ushort *)info->bits;

   for (i=0; i<bm->h; i++) {
      if (step_w > 1) {
         ushort *base = dst;
         for (j=0; j<bm->w; j++) {
            ushort c = src[j];
            for (k=0; k<step_w; k++)
               base[k] = c;
            base += step_w;
         }
      } else
         memcpy(dst, src, 2*bm->w);
      for (j = 0; j<step_h; j++) {
         memcpy(dst + drow, dst, 2*bm->w);
         dst += drow;
      }
      src += srow;
      dst += drow;
   }
}

static void blit_32to32(tdrv_texture_info *info, ushort *dst, int drow)
{
   int i;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      memcpy(dst, src, 4*bm->w);
      src += bm->row;
      dst += drow;
   }
}

static void blit_32to32_trans(tdrv_texture_info *info, ushort *dst, int drow)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   ulong *src;
   int row, w, h;

   if (bm->exflags & BMEF_NATIVE) {
      blit_32to32(info, dst, drow);
      return;
   }
   src = (ulong *)info->bits;
   row = bm->row >> 2;
   w = bm->w;
   h = bm->h;

   for (i=0; i<h; i++) {
      ulong *s = src;
      ulong *d = (ulong *)dst;
      for (j=0; j<w; j++, s++, d++) {
         ulong k = *s;
         if (!(k & 0xff000000)) {
            if (0 < j)
               k = s[-1];
            if (!(k & 0xff000000)) {
               if (0 < i)
                  k = *(s - row);
               if (!(k & 0xff000000)) {
                  if (j < w-1)
                     k = s[1];
                  if (!(k & 0xff000000) && (i < h-1))
                     k = s[row];
               }
            }
            k &= 0xffffff;
         }
         *d = k;
      }
      src += row;
      dst += drow;
   }
}

static void blit_32to32_scale(tdrv_texture_info *info, ushort *dst, int drow)
{
   ulong *pDst;
   int i, j, k;
   int scale_w = info->scale_w;
   int scale_h = info->scale_h;
   int step_w = 1<<scale_w;
   int step_h = (1<<scale_h)-1;
   int DstRow = drow>>1;
   grs_bitmap *bm = info->bm;
   ulong *src;
   int srow = bm->row>>2;

   src = (ulong *)info->bits;
   pDst = (ulong *)dst;
   for (i=0; i<bm->h; i++) {
      if (step_w<=1)
         memcpy(pDst, src, 4*bm->w);
      else
      {
         ulong *base = pDst;
         for (j=0; j<bm->w; j++)
         {
            ulong c = src[j];
            for (k=0; k<step_w; k++)
               base[k] = c;
            base += step_w;
         }
      }
      for (j=0; j<step_h; j++) {
         memcpy(pDst + DstRow, pDst, 4*bm->w);
         pDst += DstRow;
      }
      src += srow;
      pDst += DstRow;
   }
}

static void blit_32to16(tdrv_texture_info *info, ushort *dst, uint drow)
{
    grs_bitmap *bm;
    unsigned int* pS;
    unsigned int y;
    int h;
    int w;
    unsigned int x;

    pS = (unsigned int*)info->bits;
    bm = info->bm;
    w = bm->w;
    h = bm->h;
    for (y = 0; y < (unsigned int)h; y++) {
        for (x = 0; x < (unsigned int)w; x++, pS++, dst++) {
            *dst = (unsigned short)((((*pS >> 24) | (*pS >> 8)) & 0xf0) |
                   ((*pS >> 12) & 0xf00) |
                   ((*pS >> 4) & 0xf));
        }
        if (drow > (unsigned int)w) {
            dst = dst + (drow - w);
        }
    }
}





static int FindClosestColor(float r, float g, float b);





static HRESULT WINAPI EnumTextureFormatsCallback(LPDDPIXELFORMAT lpDDPixFmt, LPVOID lpContext)
{
    DDPIXELFORMAT* pf = lpDDPixFmt;

    if (pf->dwFourCC == FOURCC_DXT1) {
        memcpy(&g_DXTTexFormat[0], pf, sizeof(DDPIXELFORMAT));
        return DDENUMRET_OK;
    } else if (pf->dwFourCC == FOURCC_DXT2) {
        memcpy(&g_DXTTexFormat[1], pf, sizeof(DDPIXELFORMAT));
        return DDENUMRET_OK;
    } else if (pf->dwFourCC == FOURCC_DXT3) {
        memcpy(&g_DXTTexFormat[2], pf, sizeof(DDPIXELFORMAT));
        if (g_DXTTexFormat[1].dwFlags == 0)
            memcpy(&g_DXTTexFormat[1], pf, sizeof(DDPIXELFORMAT));
        return DDENUMRET_OK;
    } else if (pf->dwFourCC == FOURCC_DXT4) {
        memcpy(&g_DXTTexFormat[3], pf, sizeof(DDPIXELFORMAT));
        return DDENUMRET_OK;
    } else if (pf->dwFourCC == FOURCC_DXT5) {
        memcpy(&g_DXTTexFormat[4], pf, sizeof(DDPIXELFORMAT));
        if (g_DXTTexFormat[3].dwFlags == 0)
            memcpy(&g_DXTTexFormat[3], pf, sizeof(DDPIXELFORMAT));
        return DDENUMRET_OK;
    }

    if ((pf->dwFlags & DDPF_PALETTEINDEXED8) != 0) {
        if (bSpewOn)
            mprintf("8 bit palette indexed format\n");
    } else if ((pf->dwFlags & DDPF_ALPHA) != 0) {
        if (bSpewOn)
            mprintf("Alpha format: bitdepth %i\n", pf->dwRGBBitCount);
    } else if ((pf->dwFlags & DDPF_RGB) != 0) {
        if (bSpewOn)
            mprintf("RGB format: bitdepth %i\n", pf->dwRGBBitCount);
        if (bSpewOn)
            mprintf("bitmasks: A %x, R %x G %x B %x\n",
                pf->dwRGBAlphaBitMask, pf->dwRBitMask,
                pf->dwGBitMask, pf->dwBBitMask);
    } else {
        if (bSpewOn)
            mprintf("other format: %i\n", pf->dwFlags);
    }

    if ((pf->dwFlags & DDPF_RGB) != 0 && pf->dwRGBBitCount == 16) {
        if (pf->dwRGBAlphaBitMask == 0xF000 &&
            pf->dwRBitMask == 0xF00 &&
            pf->dwGBitMask == 0xF0 &&
            pf->dwBBitMask == 0xF)
        {
            memcpy(&g_AlphaTextureFormat, pf, sizeof(DDPIXELFORMAT));
        } else if (pf->dwRGBAlphaBitMask == 0x8000 && pf->dwGBitMask == 0x3E0) {
            memcpy(&g_TransRGBTextureFormat, pf, sizeof(DDPIXELFORMAT));
        } else if (pf->dwGBitMask == 0x7E0 ||
                   (pf->dwGBitMask == 0x3E0 && g_RGBTextureFormat.dwFlags == 0))
        {
            memcpy(&g_RGBTextureFormat, pf, sizeof(DDPIXELFORMAT));
        }
    } else if ((pf->dwFlags & DDPF_RGB) != 0 && pf->dwRGBBitCount == 32) {
        if (pf->dwRGBAlphaBitMask == 0xFF000000 &&
            pf->dwRBitMask == 0xFF0000 &&
            pf->dwGBitMask == 0xFF00 &&
            pf->dwBBitMask == 0xFF)
        {
            memcpy(&g_8888TexFormat, pf, sizeof(DDPIXELFORMAT));
            g_b8888supported = 1;
        }
    } else if ((pf->dwFlags & DDPF_PALETTEINDEXED8) != 0) {
        memcpy(&g_PalTextureFormat, pf, sizeof(DDPIXELFORMAT));
    }

    return DDENUMRET_OK;
}


static void CheckSurfaces(sWinDispDevCallbackInfo *info)
{
   static void (*chain)(sWinDispDevCallbackInfo *);
   int i;

   switch (info->message) {
   case kWinDispDevCallbackActive:
      for (i=0; i<LGD3D_MAX_TEXTURES; i++) {
         LPDIRECTDRAWSURFACE4 lpTS = g_saTextures[i].lpSurface;
         if ((lpTS == NULL)||
             (lpTS->IsLost() != DDERR_SURFACELOST))
            continue;

         if (lpTS->Restore() != DD_OK)
            Warning(("Could not restore lost surface %i!\n", i));
         if (g_saTextures[i].pTdrvBitmap) {
#line 3967
            AssertMsg(g_tmgr != NULL, "Hmmm.  Should have a non-NULL texture manager here.");
            g_tmgr->unload_texture(g_saTextures[i].pTdrvBitmap);
         }
      }
      break;
   case kWinDispDevCallbackUpdateChain:
      GenericCallbackChainHandler(&callback_id, (callback_chain_func **)&chain, &info->chain_info);
      return;
   }
   if (chain!=NULL)
      chain(info);
}

static void InitDefaultTexture(int size)
{
   grs_bitmap *bm;
   int c0, c1, i, j;

   bm = gr_alloc_bitmap(BMT_FLAT8, 0, size, size);
   c0 = FindClosestColor(180.0, 10.0, 10.0);
   c1 = FindClosestColor(10.0, 180.0, 10.0);
   for (i=0; i<size; i++)
      for (j=0; j<size; j++)
         bm->bits[size*i+j] = ((i+j)&1) ? c0:c1;

   default_bm = bm;
}

static int FindClosestColor(float r, float g, float b)
{
   float best=3*256*256;
   uchar *pal = grd_pal;
   int i, color = -1;

   for (i=0; i<256; i++) {
      float test, dr, dg, db;
      dr = r - pal[0];
      dg = g - pal[1];
      db = b - pal[2];
      pal += 3;
      test = dr*dr + dg*dg + db*db;
      if (test < best) {
         best = test;
         color = i;
      }
   }
#line 4051
   AssertMsg(color>=0,"Couldn't fit color.");
   return color;
}

static int init_size_tables(int** out_array)
{
    int* sizes = (int*)Malloc(TEX_SIZE_COUNT * sizeof(int));
    if (sizes)
        memset(sizes, 0, TEX_SIZE_COUNT * sizeof(int));

    int* p = sizes;
    for (int hlog = 0; hlog < TEX_SIZE_LOGS; hlog++)
    {
        for (int wlog = 0; wlog < TEX_SIZE_LOGS; wlog++, p++)
        {
            int w = 1 << wlog;
            int h = 1 << hlog;
            int total = 0;
            int* q = p;
            do
            {
                total += w * h;
                h >>= 1;
                w >>= 1;
                *q = total;
                if (!h)
                    h = 1;
                if (!w)
                    w = 1;
                q += TEX_SIZE_LOGS * TEX_SIZE_LOGS;
            } while (h > 1 || w > 1);
        }
    }
    *out_array = sizes;
    return TEX_SIZE_COUNT;
}

extern "C" uchar *palmgr_get_pal(int slot);

static void blit_mono_to_a8(tdrv_texture_info *info, uchar *dst, int drow)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;
   int w = bm->w;
   int h = bm->h;
   int skip = bm->row - ((bm->align + w) >> 3);
   int bit0 = 1 << (7 - (bm->align & 7));

   for (i=0; i<h; i++) {
      uchar *d = dst;
      int bit = bit0;
      for (j=0; j<w; j++) {
         int m = *src & bit;
         src += bit & 1;
         bit = ((bit & 1) << 7) + (bit >> 1);
         *d++ = m ? 0xff : 0;
      }
      dst += drow;
      src += skip;
   }
}

static void blit_mono_to_a8l8(tdrv_texture_info *info, uchar *dst, int drow)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;
   int w = bm->w;
   int h = bm->h;
   int skip = bm->row - ((bm->align + w) >> 3);
   int bit0 = 1 << (7 - (bm->align & 7));

   for (i=0; i<h; i++) {
      uchar *d = dst;
      int bit = bit0;
      for (j=0; j<w; j++) {
         *d++ = 0xff;
         int m = *src & bit;
         src += bit & 1;
         bit = ((bit & 1) << 7) + (bit >> 1);
         *d++ = m ? 0xff : 0;
      }
      dst += drow;
      src += skip;
   }
}

static void blit_mono_to_argb(tdrv_texture_info *info, uchar *dst, int drow)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;
   int w = bm->w;
   int h = bm->h;
   int skip = bm->row - ((bm->align + w) >> 3);
   int bit0 = 1 << (7 - (bm->align & 7));

   for (i=0; i<h; i++) {
      uchar *d = dst;
      int bit = bit0;
      for (j=0; j<w; j++) {
         *d++ = 0xff;
         *d++ = 0xff;
         *d++ = 0xff;
         int m = *src & bit;
         src += bit & 1;
         bit = ((bit & 1) << 7) + (bit >> 1);
         *d++ = m ? 0xff : 0;
      }
      dst += drow;
      src += skip;
   }
}

static void blit_8to32(tdrv_texture_info *info, uchar *dst, int dpitch, uchar *pal)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      uchar *d = dst;
      for (j=0; j<bm->w; j++, d += 4) {
         uchar *c = pal + src[j] * 3;
         d[0] = c[2];
         d[1] = c[1];
         d[2] = c[0];
         d[3] = 0xff;
      }
      src += bm->row;
      dst += dpitch * 4;
   }
}

static void blit_8to32_trans(tdrv_texture_info *info, uchar *dst, int dpitch, uchar *pal)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      uchar *d = dst;
      for (j=0; j<bm->w; j++, d += 4) {
         int idx = src[j];
         uchar *c = pal + idx * 3;
         d[0] = c[2];
         d[1] = c[1];
         d[2] = c[0];
         d[3] = idx ? 0xff : 0;
      }
      src += bm->row;
      dst += dpitch * 4;
   }
}

static __forceinline void blit_a8_to_argb(tdrv_texture_info *info, uchar *dst, int drow)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      uchar *d = dst;
      for (j=0; j<bm->w; j++, d += 4) {
         d[0] = 0xff;
         d[1] = 0xff;
         d[2] = 0xff;
         d[3] = src[j];
      }
      dst += drow;
      src += bm->row;
   }
}

static void blit_a8_to_a8l8(tdrv_texture_info *info, uchar *dst, int drow)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      uchar *d = dst;
      uchar *s = src;
      for (j=0; j<bm->w; j++) {
         *d++ = 0xff;
         *d++ = *s++;
      }
      dst += drow;
      src += bm->row;
   }
}

static void blit_a4_to_a8(tdrv_texture_info *info, uchar *dst, int drow)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      uchar *d = dst;
      for (j=0; j<bm->w; j++) {
         int a = src[j];
         *d++ = (a << 4) | a;
      }
      dst += drow;
      src += bm->row;
   }
}

static void blit_a4_to_a8l8(tdrv_texture_info *info, uchar *dst, int drow)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      uchar *d = dst;
      for (j=0; j<bm->w; j++) {
         int a = src[j];
         *d++ = 0xff;
         *d++ = 0xff;
         *d++ = 0xff;
         *d++ = (a << 4) | a;
      }
      dst += drow;
      src += bm->row;
   }
}

static __forceinline void blit_a4_to_argb(tdrv_texture_info *info, uchar *dst, int drow)
{
   int i, j;
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;

   for (i=0; i<bm->h; i++) {
      uchar *d = dst;
      for (j=0; j<bm->w; j++, d += 4) {
         d[0] = 0xff;
         d[1] = 0xff;
         d[2] = 0xff;
         d[3] = (src[j] << 4) | src[j];
      }
      dst += drow;
      src += bm->row;
   }
}

static void blit_dxt(tdrv_texture_info *info, uchar *dst, uint dpitch)
{
   grs_bitmap *bm = info->bm;
   uchar *src = info->bits;
   int rows;

   switch (*(ushort *)&bm->exflags & BMF_RGB_MASK) {
      case BMF_DXT1:
      case BMF_DXT2:
      case BMF_DXT3:
      case BMF_DXT4:
      case BMF_DXT5:
         break;
      default:
         return;
   }
   rows = (bm->h + 3) / 4;
   if (dpitch == bm->row) {
      memcpy(dst, src, rows * dpitch);
      return;
   }
   for (; rows > 0; rows--) {
      memcpy(dst, src, bm->row);
      dst += dpitch;
      src += bm->row;
   }
}

void LoadSurfaceBits(DDSURFACEDESC2 *ddsd, tdrv_texture_info *info)
{
   grs_bitmap *bm = info->bm;
   uchar *dst = (uchar *)ddsd->lpSurface;
   int pitch = ddsd->lPitch;
   int bpp = ddsd->ddpfPixelFormat.dwRGBBitCount;

   if (ddsd->ddpfPixelFormat.dwFlags & DDPF_PALETTEINDEXED8) {
      blit_8to8(info, dst, pitch);
      return;
   }
   if (bm->type == BMT_MONO) {
      if (bpp == 32)
         blit_mono_to_argb(info, dst, pitch);
      else if (bpp == 16)
         blit_mono_to_a8l8(info, dst, pitch);
      else
         blit_mono_to_a8(info, dst, pitch);
   } else if (bm->type == BMT_FLAT8) {
      if ((bm->flags & BMF_RGB_MASK) == BMF_RGB_A8) {
         if (bpp == 32)
            blit_a8_to_argb(info, dst, pitch);
         else if (bpp == 16)
            blit_a8_to_a8l8(info, dst, pitch);
         else
            blit_8to8(info, dst, pitch);
      } else if ((bm->flags & BMF_RGB_MASK) == BMF_RGB_A4) {
         if (bpp == 32)
            blit_a4_to_argb(info, dst, pitch);
         else if (bpp == 16)
            blit_a4_to_a8l8(info, dst, pitch);
         else
            blit_a4_to_a8(info, dst, pitch);
      } else {
         uchar *pal = palmgr_get_pal(bm->align);
         if (bm->flags & BMF_TRANS)
            blit_8to32_trans(info, dst, pitch / 4, pal);
         else
            blit_8to32(info, dst, pitch / 4, pal);
      }
   } else if (bm->type == BMT_FLAT32) {
      blit_32to32(info, (ushort *)dst, pitch / 2);
   } else if (bm->type == BMT_DXT) {
      blit_dxt(info, dst, pitch);
   } else {
      blit_16to16(info, (ushort *)dst, pitch / 2);
   }
}

void cMSStates::SetTextureNow()
{
    cD6States::SetTextureNow();
}
