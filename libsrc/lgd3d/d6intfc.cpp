



#include <windows.h>
#include <ddraw.h>
#include <d3d.h>

#include <mprintf.h>
#include <stdio.h>
#include <math.h>
#include <memall.h>
#include <tmpalloc.h>
#include <d3dmacs.h>
#include <r3ds.h>
#include <r3d.h>
#include <g2.h>
#include <lgassert.h>
#include <d6hrmsg.h>
#include <d6check.h>
#include <lgd3d.h>
#include <d6states.h>
#include <tmgr.h>
#include <tdrv.h>
#define USE_D3D2_API 1

#include <comtools.h>
#include <appagg.h>
#include <wdispapi.h>
#include <dbg.h>
#include <setup.h>
#include <texture.h>
#include <dev2d.h>
#include <resmtl.h>
extern "C" BOOL g_bWD3D9Device;
extern "C" void setwbnf(double znear, double zfar);
cD6Frame* D8_CreateFrame(unsigned long dwWidth, unsigned long dwHeight, lgd3ds_device_info* psDeviceInfo);
#define LGD3D_INIT_ASSERT_LINE 603


#ifdef SHIP
static void __stdcall _LogWriteMsgFileLine(const char *, const char *, unsigned) {}
#else
extern void __stdcall _LogWriteMsgFileLine(const char *, const char *, unsigned);
#endif
#define DebugMsg(msg) _LogWriteMsgFileLine(msg, __FILE__, __LINE__)

#ifdef MONO_SPEW
#define put_mono(c) \
do { \
   uchar *p_mono = (uchar *)0xb0080; \
   *p_mono = c;                      \
} while (0)
#else
#define put_mono(c)
#endif

float g_fMaxZ = 1.0f;
extern "C" BOOL lgd3d_z_normal = TRUE;

static DWORD dwZBiasStackPtr = 0;
static double drZBiasStock[8];
static double drZBiasTable[17] =
{
   0.0,
   1.0/131072, 1.0/65536, 1.0/32768, 1.0/16384, 1.0/8192, 1.0/4096, 1.0/2048, 1.0/1024,
   1.0/512, 1.0/256, 1.0/32, 1.0/16, 1.0/8, 1.0/4, 1.0/2, 1.0,
};

struct ILGSurface;
typedef struct grs_rgb_bitmask grs_rgb_bitmask;
struct r3ixs_info;

#define CheckHResult(hRes, msg)
#define start(s)
#define end()

#define VTABLE_RELEASE(ptr) \
    (*(void(**)(void*))((int**)ptr)[0][2])(ptr)

#define VTABLE_CALL3(ptr, slot) \
    (*(void(**)(void*, int, void*))((int**)ptr)[0][slot / 4])

extern "C" void (*lgd3d_release_ip_func)(void) = NULL;











inline BOOL cD6Renderer::SwitchOverlaysOnOff(BOOL bOverlaysOn)
{
    BOOL old = m_bOverlaysOn;
    m_bOverlaysOn = bOverlaysOn;
    return old;
}



BOOL cD6States::GetTexWrapping(DWORD dwLevel)
{
    return m_psCurrentRS->eWrap[dwLevel] == 1;
}


int (*lgd3d_draw_poly_func)(int n, r3s_phandle *pl);
int (*lgd3d_draw_poly_indexed_func)(int n, r3s_phandle *pl, r3ixs_info *info);



extern "C" {



void lgd3d_set_RGB(void)
{
}

void lgd3d_set_hardware(void)
{
}

void lgd3d_set_software(void)
{
}

void lgd3d_texture_set_RGB(bool is_RGB)
{
    g_bPrefer_RGB = is_RGB;
}



BOOL lgd3d_is_RGB(void)
{
    return TRUE;
}

BOOL lgd3d_is_hardware(void)
{
    return TRUE;
}



int lgd3d_init(lgd3ds_device_info* device_info)
{
    if (pcFrame)
    {
#ifdef WARN_ON
        Warning(("lgd3d_init():: library already initialized!\n"));
#endif
#line LGD3D_INIT_ASSERT_LINE
        AssertMsg(lgd3d_g_bInitialized == 1, "Missuse of the variable\"lgd3d_g_bInitialized\"\n");
        return 1;
    }
    else
    {
        z2d = g_fMaxZ;
        lgd3d_g_bInitialized = 1;
        w2d = 1.0;
        if (g_bWD3D9Device)
            pcFrame = D8_CreateFrame(grd_cap->w, grd_cap->h, device_info);
        else
            pcFrame = new cD6Frame(grd_cap->w, grd_cap->h, device_info);
        if (lgd3d_g_bInitialized)
            setwbnf(z_near, z_far);
        if (!lgd3d_g_bInitialized)
            lgd3d_shutdown();
        return lgd3d_g_bInitialized;
    }
}

int lgd3d_attach_to_lgsurface(ILGSurface* pILGSurface)
{
    if (!pILGSurface)
    {
#ifdef WARN_ON
        Warning(("lgd3d_attach_to_lgsurface::called with NULL"));
#endif
        return 0;
    }
    if (lgd3d_g_bInitialized)
        lgd3d_shutdown();
    lgd3d_g_bInitialized = 1;
    pcFrame = new cD6Frame(pILGSurface);
    if (!lgd3d_g_bInitialized)
        lgd3d_shutdown();
    return lgd3d_g_bInitialized;
}

void lgd3d_clean_render_surface(BOOL bDepthBuffToo)
{
    pcRenderer->CleanRenderSurface(bDepthBuffToo);
}

void lgd3d_shutdown(void)
{
    if (pcFrame) {
        pcFrame->ReleaseRenderer();
#line 161
        delete pcFrame;
    }
    pcFrame = NULL;
    lgd3d_g_bInitialized = 0;
}

void lgd3d_start_frame(int frame)
{
    if (!pcFrame) return;
    pcRenderer->StartFrame(frame);
}

void lgd3d_end_frame(void)
{
    if (!pcFrame) return;
    pcRenderer->EndFrame();
}

BOOL lgd3d_overlays_master_switch(BOOL bOverlaysOn)
{
    return pcRenderer->SwitchOverlaysOnOff(bOverlaysOn);
}

void lgd3d_release_indexed_primitives(void)
{
    pcRenderBuffer->EndIndexedRun();
}

extern "C++" int lgd3d_rgb_indexed_poly(int n, r3s_point** vpl, r3ixs_info* info)
{
    return pcRenderBuffer->RGB_PolyInd(n, vpl, (r3ixs_info*)info);
}

extern "C++" int lgd3d_rgba_indexed_poly(int n, r3s_point** vpl, r3ixs_info* info)
{
    return pcRenderBuffer->RGBA_PolyInd(n, vpl, (r3ixs_info*)info);
}



void lgd3d_blit()
{
}



int lgd3d_indexed_poly(int n, r3s_point** vpl, r3ixs_info* info)
{
    return pcRenderBuffer->PolyInd(n, vpl, (r3ixs_info*)info);
}

void lgd3d_zclear(void)
{
    Warning(("zclear not yet implemented"));
}

typedef float D3DMATRIX_FLAT[16];

static inline void set1(D3DMATRIX_FLAT mat);

int lgd3d_indexed_spoly(int n, r3s_point** vpl, r3ixs_info* info)
{
    return pcRenderBuffer->SPolyInd(n, vpl, (r3ixs_info*)info);
}

void lgd3d_get_znearfar(double* pdZNear, double* pdZFar)
{
    if (pdZNear) *pdZNear = z_near;
    if (pdZFar) *pdZFar = z_far;
}

extern "C++" int lgd3d_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info)
{
    return pcRenderBuffer->TrifanInd(n, vpl, (r3ixs_info*)info);
}

int lgd3d_lit_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info)
{
    return pcRenderBuffer->LitTrifanInd(n, vpl, (r3ixs_info*)info);
}


void lgd3d_tmap_setup(grs_bitmap *bm)
{
    if (!pcFrame) return;
    g_tmgr->set_texture(bm);
    lgd3d_draw_poly_func = lgd3d_trifan;
    lgd3d_draw_poly_indexed_func = lgd3d_indexed_trifan;
}

static int lgd3d_rgblit_trifan(int n, r3s_point **ppl);
static int lgd3d_rgblit_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info);
static int lgd3d_rgbalit_trifan(int n, r3s_point **ppl);
static int lgd3d_rgbalit_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info);
static int lgd3d_rgbafoglit_trifan(int n, r3s_point **ppl);
static int lgd3d_rgbafoglit_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info);
static int lgd3d_diffspecular_trifan(int n, r3s_point **ppl);
static int lgd3d_diffspecular_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info);
static int lgd3d_rgb_poly(int n, r3s_point **ppl);
static int lgd3d_rgba_poly(int n, r3s_point **ppl);

void lgd3d_rgblit_tmap_setup(grs_bitmap *bm)
{
    if (!pcFrame) return;
    g_tmgr->set_texture(bm);
    lgd3d_draw_poly_func = lgd3d_rgblit_trifan;
    lgd3d_draw_poly_indexed_func = lgd3d_rgblit_indexed_trifan;
}

int lgd3d_get_depth_buffer_state(void)
{
    if (pcFrame)
        return pcStates->GetDepthBufferState();
    return -1;
}

static int lgd3d_rgblit_trifan(int n, r3s_point **ppl)
{
    return pcRenderBuffer->RGBlitTrifan(n, ppl);
}

static int lgd3d_rgblit_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info)
{
    return pcRenderBuffer->RGBlitTrifanInd(n, vpl, (r3ixs_info*)info);
}


int lgd3d_set_shading(BOOL bSmoothShading)
{
    if (pcFrame)
        return pcStates->SetSmoothShading(bSmoothShading);
    return -1;
}

BOOL lgd3d_is_smooth_shading_on(void)
{
    if (pcFrame)
        return pcStates->IsSmoothShadingOn();
    return -1;
}


int lgd3d_is_alpha_blending_on(void)
{
    if (pcFrame)
        return pcStates->IsAlphaBlendingOn();
    return -1;
}

int lgd3d_set_cull_mode(int mode)
{
    if (mode == -1)
        mode = 1;
    DWORD cull_modes[3] = { D3DCULL_NONE, D3DCULL_CCW, D3DCULL_CW };
    if (pcFrame && (unsigned)mode < 3)
    {
        DWORD old = pcStates->GetCullMode();
        pcStates->SetCullMode(cull_modes[mode]);
        return (old == D3DCULL_NONE) ? 0 : ((old == D3DCULL_CCW) ? 1 : 2);
    }
    return -1;
}

void lgd3d_rgbalit_tmap_setup(grs_bitmap* bm)
{
    if (!pcFrame) return;
    g_tmgr->set_texture(bm);
    lgd3d_draw_poly_func = lgd3d_rgbalit_trifan;
    lgd3d_draw_poly_indexed_func = lgd3d_rgbalit_indexed_trifan;
}

static int lgd3d_rgbalit_trifan(int n, r3s_point **ppl)
{
    return pcRenderBuffer->RGBAlitTrifan(n, ppl);
}

static int lgd3d_rgbalit_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info)
{
    return pcRenderBuffer->RGBAlitTrifanInd(n, vpl, (r3ixs_info*)info);
}

void lgd3d_rgbafoglit_tmap_setup(grs_bitmap* bm)
{
    if (!pcFrame) return;
    g_tmgr->set_texture(bm);
    lgd3d_draw_poly_func = lgd3d_rgbafoglit_trifan;
    lgd3d_draw_poly_indexed_func = lgd3d_rgbafoglit_indexed_trifan;
}

static int lgd3d_rgbafoglit_trifan(int n, r3s_point **ppl)
{
    return pcRenderBuffer->RGBAFogLitTrifan(n, ppl);
}

static int lgd3d_rgbafoglit_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info)
{
    return pcRenderBuffer->RGBAFogLitTrifanInd(n, vpl, (r3ixs_info*)info);
}

void lgd3d_diffspecular_tmap_setup(grs_bitmap* bm)
{
    if (!pcFrame) return;
    g_tmgr->set_texture(bm);
    lgd3d_draw_poly_func = lgd3d_diffspecular_trifan;
    lgd3d_draw_poly_indexed_func = lgd3d_diffspecular_indexed_trifan;
}

static int lgd3d_diffspecular_trifan(int n, r3s_point **ppl)
{
    return pcRenderBuffer->DiffuseSpecularLitTrifan(n, ppl);
}

static int lgd3d_diffspecular_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info)
{
    return pcRenderBuffer->DiffuseSpecularLitTrifanInd(n, vpl, (r3ixs_info*)info);
}


BOOL lgd3d_enable_specular(BOOL bUseIt)
{
    return pcStates->EnableSpecular(bUseIt);
}


void lgd3d_set_fog_level(float fl)
{
    if (!pcFrame) return;
    pcStates->SetFogSpecularLevel(fl);
}

void lgd3d_lit_tmap_setup(grs_bitmap *bm)
{
    if (!pcFrame) return;
    g_tmgr->set_texture(bm);
    lgd3d_draw_poly_func = lgd3d_lit_trifan;
    lgd3d_draw_poly_indexed_func = lgd3d_lit_indexed_trifan;
}

void lgd3d_poly_setup(grs_bitmap* bm)
{
    if (!pcFrame) return;
    pcStates->set_texture_id(0xffffffff);
    lgd3d_draw_poly_func = lgd3d_poly;
    lgd3d_draw_poly_indexed_func = lgd3d_indexed_poly;
}

void lgd3d_set_fog_density(float density)
{
    if (!pcFrame) return;
    pcStates->SetFogDensity(density);
}

void lgd3d_spoly_setup(grs_bitmap* bm)
{
    if (!pcFrame) return;
    pcStates->set_texture_id(0xffffffff);
    lgd3d_draw_poly_func = lgd3d_spoly;
    lgd3d_draw_poly_indexed_func = lgd3d_indexed_spoly;
}

void lgd3d_rgb_poly_setup(grs_bitmap* bm)
{
    if (!pcFrame) return;
    pcStates->set_texture_id(0xffffffff);
    lgd3d_draw_poly_func = lgd3d_rgb_poly;
    lgd3d_draw_poly_indexed_func = lgd3d_rgb_indexed_poly;
}

void lgd3d_set_fog_start_end(float fStart, float fEnd)
{
    if (!pcFrame) return;
    pcStates->SetFogStartAndEnd(fStart, fEnd);
}

static int lgd3d_rgb_poly(int n, r3s_point **ppl)
{
    return pcRenderBuffer->Poly(n, ppl);
}

void lgd3d_rgba_poly_setup(grs_bitmap* bm)
{
    if (!pcFrame) return;
    pcStates->set_texture_id(0xffffffff);
    lgd3d_draw_poly_func = lgd3d_rgba_poly;
    lgd3d_draw_poly_indexed_func = lgd3d_rgba_indexed_poly;
}

void lgd3d_get_texblending_modes(ulong* pulLevel0Mode, ulong* pulLevel1Mode)
{
    if (!pcFrame) return;
    pcStates->GetTexBlendingModes(pulLevel0Mode, pulLevel1Mode);
}

void lgd3d_hack_light(r3s_point* p, float r)
{
    if (!pcFrame) return;
    pcRenderBuffer->HackLight(p, r);
}

static int lgd3d_rgba_poly(int n, r3s_point **ppl)
{
    return pcRenderBuffer->RGBA_Poly(n, ppl);
}


BOOL lgd3d_get_texture_wrapping(DWORD dwLevel)
{
    if (pcFrame)
        return pcStates->GetTexWrapping(dwLevel);
    return -1;
}


int lgd3d_draw_point(r3s_point *p)
{
    return pcRenderBuffer->DrawPoint(p);
}


void lgd3d_set_pal(uint start, uint n, uchar* pal_data)
{
    lgd3d_set_pal_slot(start, n, pal_data, 0);
}

void lgd3d_set_zwrite(int bOn)
{
    if (!pcFrame) return;
    pcStates->SetZWrite(bOn);
}

void lgd3d_set_zcompare(int bOn)
{
    if (!pcFrame) return;
    pcStates->SetZCompare(bOn);
}

void lgd3d_set_znearfar(double znear, double zfar)
{
    z_near = znear;
    z_far = zfar;
    inv_z_far = 1.0 / z_far;
    z1 = zfar / (zfar - znear);
    z2 = z1 * znear;
    z1 = z1 - zbias;
    setwbnf(znear, zfar);
}

extern "C" void setwbnf(double znear, double zfar)
{
    D3DMATRIX_FLAT mat1, mat2, mat3;
    if (!pcRenderer)
        return;
    set1(mat1);
    set1(mat2);
    set1(mat3);
    if (!(zfar > znear))
        return;
    pcRenderer->SetTransform(0, (D3DMATRIX*)&mat1);
    pcRenderer->SetTransform(1, (D3DMATRIX*)&mat2);
    float t;
    t = (float)(zfar / (zfar - znear));
    mat3[10] = t;
    mat3[14] = (float)(-znear * t);
    mat3[11] = 1.0f;
    mat3[15] = 0.0f;
    pcRenderer->SetTransform(2, (D3DMATRIX*)&mat3);
}

void lgd3d_get_alpha_texture_bitmask(grs_rgb_bitmask* bitmask)
{
    extern DDPIXELFORMAT g_AlphaTextureFormat;
    if (g_AlphaTextureFormat.dwFlags == 0) {
        g_AlphaTextureFormat.dwBBitMask = 0;
        g_AlphaTextureFormat.dwGBitMask = g_AlphaTextureFormat.dwBBitMask;
        g_AlphaTextureFormat.dwRBitMask = g_AlphaTextureFormat.dwGBitMask;
        g_AlphaTextureFormat.dwRGBAlphaBitMask = g_AlphaTextureFormat.dwRBitMask;
    }
    ((DWORD*)bitmask)[3] = g_AlphaTextureFormat.dwRGBAlphaBitMask;
    ((DWORD*)bitmask)[0] = g_AlphaTextureFormat.dwRBitMask;
    ((DWORD*)bitmask)[1] = g_AlphaTextureFormat.dwGBitMask;
    ((DWORD*)bitmask)[2] = g_AlphaTextureFormat.dwBBitMask;
}

void lgd3d_set_texture_clut(uchar* clut)
{
    texture_clut = clut;
    if (g_tmgr)
        g_tmgr->set_clut(clut);
}

uchar* lgd3d_set_clut(uchar* clut)
{
    uchar *old_clut = lgd3d_clut;
    lgd3d_clut = clut;
    lgd3d_set_texture_clut(clut);
    return old_clut;
}

void lgd3d_set_pal_slot(uint start, uint n, uchar* pal_data, int slot)
{
    lgd3d_set_pal_slot_flags(start, n, pal_data, slot, 3);
}

void lgd3d_set_pal_slot_flags(uint start, uint n, uchar* pal, int slot, int flags)
{
    if (!pcFrame) return;
    pcStates->SetPalSlotFlags(start, n, pal, slot, flags);
}

void lgd3d_get_trans_texture_bitmask(grs_rgb_bitmask* bitmask)
{
    extern DDPIXELFORMAT g_TransRGBTextureFormat;
    if (g_TransRGBTextureFormat.dwFlags == 0)
        g_TransRGBTextureFormat.dwBBitMask = g_TransRGBTextureFormat.dwGBitMask = g_TransRGBTextureFormat.dwRBitMask = g_TransRGBTextureFormat.dwRGBAlphaBitMask = 0;
    bitmask->alpha = g_TransRGBTextureFormat.dwRGBAlphaBitMask;
    bitmask->red = g_TransRGBTextureFormat.dwRBitMask;
    bitmask->green = g_TransRGBTextureFormat.dwGBitMask;
    bitmask->blue = g_TransRGBTextureFormat.dwBBitMask;
}

void lgd3d_get_opaque_texture_bitmask(grs_rgb_bitmask* bitmask)
{
    extern DDPIXELFORMAT g_RGBTextureFormat;
    if (g_RGBTextureFormat.dwFlags == 0)
        g_RGBTextureFormat.dwBBitMask = g_RGBTextureFormat.dwGBitMask = g_RGBTextureFormat.dwRBitMask = g_RGBTextureFormat.dwRGBAlphaBitMask = 0;
    bitmask->alpha = g_RGBTextureFormat.dwRGBAlphaBitMask;
    bitmask->red = g_RGBTextureFormat.dwRBitMask;
    bitmask->green = g_RGBTextureFormat.dwGBitMask;
    bitmask->blue = g_RGBTextureFormat.dwBBitMask;
}

void lgd3d_set_fog_color(int r, int g, int b)
{
    if (!pcFrame) return;
    pcStates->SetFogColor(r, g, b);
}

void lgd3d_get_offsets(int* x, int* y)
{
    if (x) *x = (int)g_XOffset;
    if (y) *y = (int)g_YOffset;
}

void lgd3d_set_fog_enable(BOOL enable)
{
    if (!pcFrame) return;
    pcStates->EnableFog(enable);
}


BOOL lgd3d_set_poly_mode(ePolyMode eNewMode)
{
    if (pcFrame)
        return pcRenderBuffer->SetPolyMode(eNewMode);
    return 0;
}

int cD6Primitives::GetPolyMode()
{
    return m_ePolyMode;
}

ePolyMode lgd3d_get_poly_mode()
{
    if (pcFrame)
        return (ePolyMode)pcRenderBuffer->GetPolyMode();
    return (ePolyMode)0;
}

int lgd3d_use_linear_table_fog(int bUseIt)
{
    return pcStates->UseLinearTableFog(bUseIt);
}

void lgd3d_set_linear_fog_distance(float fDistance)
{
    if (!pcFrame) return;
    pcStates->SetLinearFogDistance(fDistance);
}

void lgd3d_set_alpha(float alpha)
{
    if (!pcFrame) return;
    pcStates->SetAlphaColor(alpha);
}

float lgd3d_get_alpha(void)
{
    if (pcFrame) {
        int nAlpha = pcStates->GetAlphaColor();
        return (nAlpha >= 255) ? 1.0 : nAlpha / 255.0;
    }
    return 1.0f;
}

void lgd3d_set_blend(BOOL blend_enable)
{
    if (!pcFrame) return;
    pcStates->EnableAlphaBlending(blend_enable);
}

void lgd3d_blend_multiply(int blend_mode)
{
    if (!pcFrame) return;
    pcStates->SetAlphaModulateHack(blend_mode);
}

int lgd3d_g2utrifan(int n, g2s_point **vpl)
{
    return pcRenderBuffer->g2UTrifan(n, vpl);
}

void lgd3d_clear_z_rect(int x0, int y0, int x1, int y1)
{
    if (!pcFrame) return;
    pcRenderer->CleanDepthBuffer(x0, y0, x1, y1);
}

void lgd3d_blend_normal(void)
{
    if (!pcFrame) return;
    pcStates->ResetDefaultAlphaModulate();
}


void lgd3d_set_offsets(int x, int y)
{
    g_fXOffsetBase = (float)x;
    g_fYOffsetBase = (float)y;
    g_XOffset = (float)x - g_fTexelCenterX;
    g_YOffset = (float)y - g_fTexelCenterY;
}

BOOL lgd3d_set_texture_wrapping_for_bitmap(grs_bitmap* bm)
{
    if (pcFrame)
    {
        if (bm && bm->extra)
            return pcStates->SetTexWrapping(0, !(((sMaterial*)bm->extra)->flags & kMtlUVClamp));
        return pcStates->SetTexWrapping(0, TRUE);
    }
    return -1;
}

void lgd3d_set_z(float z)
{
    if (lgd3d_z_normal)
    {
        z2d = z;
        if (z2d >= 1.0)
            z2d = g_fMaxZ;
    }
    else
    {
        z2d = z1 - (z2 / z);
        if (z2d >= 1.0)
            z2d = g_fMaxZ;
        else if (z2d < 0.0)
            z2d = 0.0;
    }
    w2d = 1.0 / z;
}

void lgd3d_disable_palette(void)
{
    if (!pcFrame) return;
    pcStates->EnablePalette(FALSE);
}

void lgd3d_enable_palette(void)
{
    if (!pcFrame) return;
    pcStates->EnablePalette(TRUE);
}

void lgd3d_hack_light_extra(r3s_point* p, float r, grs_bitmap* bm)
{
    if (!pcFrame) return;
    pcRenderBuffer->HackLightExtra(p, r, bm);
}

void lgd3d_draw_line(r3s_point *p0, r3s_point *p1)
{
    if (!pcFrame) return;
    pcRenderBuffer->DrawLine(p0, p1);
}

extern int lgd3d_indexed_poly(int n, r3s_point** vpl, r3ixs_info* info);
extern int lgd3d_indexed_spoly(int n, r3s_point** vpl, r3ixs_info* info);
extern int lgd3d_lit_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info);
extern "C++" int lgd3d_rgb_indexed_poly(int n, r3s_point** vpl, r3ixs_info* info);
extern "C++" int lgd3d_rgba_indexed_poly(int n, r3s_point** vpl, r3ixs_info* info);
extern "C++" int lgd3d_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info);
extern int lgd3d_rgblit_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info);
extern int lgd3d_rgbalit_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info);
extern int lgd3d_rgbafoglit_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info);
extern int lgd3d_diffspecular_indexed_trifan(int n, r3s_point** vpl, r3ixs_info* info);


int lgd3d_trifan(int n, r3s_point **ppl)
{
    return pcRenderBuffer->Trifan(n, ppl);
}

int lgd3d_lit_trifan(int n, r3s_point **ppl)
{
    return pcRenderBuffer->LitTrifan(n, ppl);
}

int lgd3d_poly(int n, r3s_point **ppl)
{
    return pcRenderBuffer->RGB_Poly(n, ppl);
}

int lgd3d_spoly(int n, r3s_point **ppl)
{
    return pcRenderBuffer->SPoly(n, ppl);
}

int lgd3d_g2upoly(int n, g2s_point **vpl)
{
    return pcRenderBuffer->g2UPoly(n, vpl);
}

int lgd3d_g2tex_poly(int n, g2s_point **vpl, int alpha)
{
    return pcRenderBuffer->g2TexPoly(n, vpl, alpha);
}

int lgd3d_g2tex_clip_poly(int n, g2s_point **vpl, int alpha)
{
    return pcRenderBuffer->g2TexClipPoly(n, vpl, alpha);
}

int lgd3d_g2poly(int n, g2s_point **vpl)
{
    return pcRenderBuffer->g2Poly(n, vpl);
}

int lgd3d_g2trifan(int n, g2s_point **vpl)
{
    return pcRenderBuffer->g2Trifan(n, vpl);
}

void lgd3d_set_light_map_method(ulong flag)
{
    pcStates->SetLightMapMode(flag);
}

int lgd3d_TrifanMTD(int n, r3s_point** ppl, LGD3D_tex_coord** pptc)
{
    return pcRenderBuffer->TrifanMTD(n, ppl, pptc);
}

void lgd3d_set_texture_level(int n)
{
    if (!pcFrame) return;
    pcStates->SetTextureLevel(n);
}




double lgd3d_set_zbias(double new_bias)
{
    double old_bias = zbias;
    z1 = z_far / (z_far - z_near) - new_bias;
    zbias = new_bias;
    return old_bias;
}

void lgd3d_set_zbias_table(int nScale, double fRange)
{
    if (nScale < 1)
        nScale = 1;
    for (int i = 1; i <= 10; i++)
    {
        nScale <<= 1;
        drZBiasTable[i] = (double)nScale / fRange;
    }
}

void lgd3d_pop_zbias(void)
{
    if (dwZBiasStackPtr <= 0) {
#line 504
        CriticalMsg("Z-Bias stack underflow!");
        return;
    }
    lgd3d_set_zbias(drZBiasStock[dwZBiasStackPtr--]);
}

void lgd3d_push_zbias_i(int nZBias)
{
    if (dwZBiasStackPtr >= 7) {
#line 512
        CriticalMsg("Z-Bias stack overflow!");
        return;
    }
    drZBiasStock[++dwZBiasStackPtr] = zbias;
#line 520
    AssertMsg1(nZBias >= 0 && nZBias <= 16, "Z-Bias value %i is out of the [0,16] range", nZBias);
    lgd3d_set_zbias(drZBiasTable[nZBias]);
}

int lgd3d_set_alpha_test_ref(int nRef)
{
    int nOld = g_nAlphaTestRef;
    if (pcStates)
        pcStates->SetAlphaTestRef(nRef);
    else
        g_nAlphaTestRef = nRef;
    return nOld;
}


void lgd3d_set_chromakey(int r, int g, int b)
{
    if (!pcFrame) return;
    pcStates->SetChromaKey(r, g, b);
}

void lgd3d_set_alpha_pal(ushort* pal)
{
    if (!pcFrame) return;
    pcStates->SetAlphaPalette(pal);
}

void lgd3d_clear(int c)
{
    if (!pcStates) return;
    pcRenderBuffer->Clear(c);
}

void lgd3d_flush(void)
{
    if (pcRenderBuffer)
        pcRenderBuffer->FlushPrimitives();
}

int lgd3d_is_zwrite_on(void)
{
    if (pcFrame)
        return pcStates->IsZWriteOn();
    return -1;
}

int lgd3d_is_zcompare_on(void)
{
    if (pcFrame)
        return pcStates->IsZCompareOn();
    return -1;
}

int lgd3d_is_fog_on(void)
{
    if (pcFrame)
        return pcStates->IsFogOn();
    return -1;
}


void lgd3d_set_dithering(int bOn)
{
    if (!pcFrame) return;
    pcStates->SetDithering(bOn);
}

int lgd3d_is_dithering_on(void)
{
    return pcStates->GetDitheringState();
}


void lgd3d_set_texture_map_method(ulong flag)
{
    pcStates->SetTextureMapMode(flag);
}


void lgd3d_set_antialiasing(int bOn)
{
    if (!pcFrame) return;
    pcStates->SetAntialiasing(bOn);
}

int lgd3d_is_antialiasing_on(void)
{
    return pcStates->GetAntialiasingState();
}

int lgd3d_LitTrifanMTD(int n, r3s_point** ppl, LGD3D_tex_coord** pptc)
{
    return pcRenderBuffer->LitTrifanMTD(n, ppl, pptc);
}

int lgd3d_RGBlitTrifanMTD(int n, r3s_point** ppl, LGD3D_tex_coord** pptc)
{
    return pcRenderBuffer->RGBlitTrifanMTD(n, ppl, pptc);
}

int lgd3d_RGBAlitTrifanMTD(int n, r3s_point** ppl, LGD3D_tex_coord** pptc)
{
    return pcRenderBuffer->RGBAlitTrifanMTD(n, ppl, pptc);
}

int lgd3d_RGBAFoglitTrifanMTD(int n, r3s_point** ppl, LGD3D_tex_coord** pptc)
{
    return pcRenderBuffer->RGBAFogLitTrifanMTD(n, ppl, pptc);
}

int lgd3d_DiffuseSpecularMTD(int n, r3s_point** ppl, LGD3D_tex_coord** pptc)
{
    return pcRenderBuffer->DiffuseSpecularLitTrifanMTD(n, ppl, pptc);
}

int lgd3d_g2UTrifanMTD(int n, g2s_point** vpl, LGD3D_tex_coord** vptc)
{
    return pcRenderBuffer->g2UTrifanMTD(n, vpl, vptc);
}

int lgd3d_g2TrifanMTD(int n, g2s_point** vpl, LGD3D_tex_coord** vptc)
{
    return pcRenderBuffer->g2TrifanMTD(n, vpl, vptc);
}


typedef float D3DMATRIX_FLAT[16];

static void set1(D3DMATRIX_FLAT mat)
{
    mat[7] = 0.0f;
    mat[6] = 0.0f;
    mat[4] = 0.0f;
    mat[3] = 0.0f;
    mat[2] = 0.0f;
    mat[1] = 0.0f;
    mat[14] = 0.0f;
    mat[13] = 0.0f;
    mat[12] = 0.0f;
    mat[11] = 0.0f;
    mat[9] = 0.0f;
    mat[8] = 0.0f;
    mat[15] = 1.0f;
    mat[10] = 1.0f;
    mat[5] = 1.0f;
    mat[0] = 1.0f;
}

static DWORD MtlLayerIncidenceRGB(sMtlTexLayer *pLayer, const mxs_vector *pEye, const mxs_vector *pNormal, const mxs_vector *pPoint)
{
   mxs_vector pt, norm;
   float r, g, b, dist;
   double ang;
   double x, fx, fl;
   uchar *p;

   if (pLayer->rgbFunc != kMtlFuncIncidence)
      return pLayer->packedColor;

   if (!(pLayer->apLUT[1]->flags & BMF_NO_MIPMAP))
   {
      r = pLayer->rgb[0];
      g = pLayer->rgb[1];
      b = pLayer->rgb[2];

      mx_trans_mul_vec(&pt, &r3d_state.cur_con->trans.o2w.t, pPoint);
      mx_mat_mul_vec(&norm, &r3d_state.cur_con->trans.o2w.t.mat, pNormal);
      mx_normeq_vec(&norm);
      mx_sub_vec(&pt, pEye, &pt);
      dist = mx_normeq_vec(&pt);

      ang = acos(mx_dot_vec(&pt, &norm)) / 1.5707963267948966;
      if (ang > 1.0)
         ang = 1.0;

      x = ang * (pLayer->apLUT[1]->w - 1);
      fl = floor(x);
      fx = x - fl;
      p = pLayer->apLUT[1]->bits + (int)fl * 4;

      if (pLayer->apLUT[1]->h > 1)
      {
         double y, fy, fly;
         int row;
         double s = dist / ((sMtlIncidence *)&pLayer->waves[kMtlWaveRGB])->scale;
         if (s > 1.0)
            s = 1.0;
         y = (pLayer->apLUT[1]->h - 1) * s;
         fly = floor(y);
         fy = y - fly;
         row = pLayer->apLUT[1]->row;
         p += (int)fly * row;
         if (fy != 0.0)
         {
            double fx1 = 1.0 - fx;
            double fy1 = 1.0 - fy;
            b *= (float)((p[row] / 255.0) * fx1 + (p[row + 4] / 255.0) * fx) * fy + (float)((p[0] / 255.0) * fx1 + (p[4] / 255.0) * fx) * fy1;
            g *= (float)((p[5] / 255.0) * fx + (p[1] / 255.0) * fx1) * fy1 + (float)((p[row + 5] / 255.0) * fx + (p[row + 1] / 255.0) * fx1) * fy;
            r *= (float)((p[row + 6] / 255.0) * fx + (p[row + 2] / 255.0) * fx1) * fy + (float)((p[2] / 255.0) * fx1 + (p[6] / 255.0) * fx) * fy1;
            goto done;
         }
      }

      if (fx != 0.0)
      {
         double fx1 = 1.0 - fx;
         b *= (p[0] / 255.0) * fx1 + (p[4] / 255.0) * fx;
         g *= (p[5] / 255.0) * fx + (p[1] / 255.0) * fx1;
         r *= (p[2] / 255.0) * fx1 + (p[6] / 255.0) * fx;
      }
      else
      {
         b *= p[0] / 255.0;
         g *= p[1] / 255.0;
         r *= p[2] / 255.0;
      }
   done:
      return ((DWORD)(r * 255.0) << 16) | ((DWORD)(g * 255.0) << 8) | (DWORD)(b * 255.0);
   }
   return 0xffffff;
}

static float MtlLayerIncidenceAlpha(sMtlTexLayer *pLayer, const mxs_vector *pEye, const mxs_vector *pNormal, const mxs_vector *pPoint)
{
   mxs_vector pt, norm;
   float a, dist, fScale;
   double f;
   double ang;
   double x, fx, fl;
   uchar *p;
   int nAlpha;

   a = pLayer->alpha;
   if (pLayer->alphaFunc == kMtlFuncIncidence && !(pLayer->apLUT[0]->flags & BMF_NO_MIPMAP))
   {
      mx_trans_mul_vec(&pt, &r3d_state.cur_con->trans.o2w.t, pPoint);
      mx_mat_mul_vec(&norm, &r3d_state.cur_con->trans.o2w.t.mat, pNormal);
      mx_normeq_vec(&norm);
      mx_sub_vec(&pt, pEye, &pt);
      dist = mx_normeq_vec(&pt);

      ang = acos(mx_dot_vec(&pt, &norm)) / 1.5707963267948966;
      if (ang > 1.0)
         ang = 1.0;

      x = (pLayer->apLUT[0]->w - 1) * ang;
      fl = floor(x);
      fx = x - fl;
      p = pLayer->apLUT[0]->bits + (int)fl * 4;

      if (pLayer->apLUT[0]->h > 1)
      {
         double y, fy, fly;
         int row;
         double s = dist / ((sMtlIncidence *)&pLayer->waves[kMtlWaveAlpha])->scale;
         if (s > 1.0)
            s = 1.0;
         y = (pLayer->apLUT[0]->h - 1) * s;
         fly = floor(y);
         fy = y - fly;
         row = pLayer->apLUT[0]->row;
         p += (int)fly * row;
         if (fy != 0.0)
         {
            double fx1 = 1.0 - fx;
            f = (1.0 - fy) * (float)((p[0] / 255.0) * fx1 + (p[4] / 255.0) * fx)
              + (float)((p[row + 4] / 255.0) * fx + (p[row] / 255.0) * fx1) * fy;
            goto scale;
         }
      }
      if (fx == 0.0)
         f = p[0] / 255.0;
      else
         f = (1.0 - fx) * (p[0] / 255.0) + (p[4] / 255.0) * fx;
   scale:
      a *= f;
   }
done:
   if (pLayer->flags & kMtlLayerReplaceAlpha)
      return a;
   nAlpha = pcStates->GetAlphaColor();
   if (nAlpha < 255)
      return (nAlpha / 255.0) * a;
   return a * 1.0;
}

static void MtlDrawPolyColors(int n, r3s_phandle *vlist, float *uv, DWORD color)
{
   DWORD colors[50];
   float r = (color >> 16) & 0xff;
   float g = (color >> 8) & 0xff;
   float b = color & 0xff;
   int i;

   color &= 0xff000000;
   uint mode = r3d_state.cur_con->prim.poly_flags & R3_PL_LIGHT_MASK;
   if (mode == R3_PL_GOURAUD)
   {
         for (i = 0; i < n; i++)
         {
            float l = ((g2s_point *)&vlist[i]->grp)->i;
            if (l > 1.0)
               l = 1.0;
            colors[i] = ((((int)(l * r) << 8) | (int)(l * g)) << 8) | (int)(l * b) | color;
         }
   }
   else if (mode == R3_PL_RGB_GOURAUD)
   {
         for (i = 0; i < n; i++)
         {
            g2s_point *p = (g2s_point *)&vlist[i]->grp;
            int cr = p->r * r;
            int cg, cb;
            if (cr > 255)
               cr = 255;
            cg = p->g * g;
            if (cg > 255)
               cg = 255;
            cb = p->b * b;
            if (cb > 255)
               cb = 255;
            colors[i] = (((cr << 8) | cg) << 8) | cb | color;
         }
   }
   else
   {
         float a = color >> 24;
         for (i = 0; i < n; i++)
         {
            g2s_point *p = (g2s_point *)&vlist[i]->grp;
            int cr = p->r * r;
            int cg, cb, ca;
            if (cr > 255)
               cr = 255;
            cg = p->g * g;
            if (cg > 255)
               cg = 255;
            cb = p->b * b;
            if (cb > 255)
               cb = 255;
            ca = p->a * a;
            if (ca > 255)
               ca = 255;
            colors[i] = (((((ca << 8) | cr) << 8) | cg) << 8) | cb;
         }
   }
   pcRenderBuffer->TexTrifanColors(n, vlist, uv, colors);
}

static const DWORD g_aMtlBlendToD3D[] =
{
   D3DBLEND_ZERO, D3DBLEND_ONE, D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA, D3DBLEND_SRCCOLOR,
   D3DBLEND_INVSRCCOLOR, D3DBLEND_DESTALPHA, D3DBLEND_INVDESTALPHA, D3DBLEND_DESTCOLOR, D3DBLEND_INVDESTCOLOR,
};

static void MtlXformUV(const sMtlTexLayer *pLayer, float u, float v, float *pUV)
{
   pUV[0] = u * pLayer->xform.m[0][0] + v * pLayer->xform.m[0][1] + pLayer->xform.m[0][2];
   pUV[1] = v * pLayer->xform.m[1][1] + pLayer->xform.m[1][0] * u + pLayer->xform.m[1][2];
}

static __forceinline void MtlEyeDir(const mxs_vector *pInvScale, r3s_phandle p, const mxs_vector *pEye, mxs_vector *pDir)
{
   mxs_vector wp;
   wp.x = p->p.x * pInvScale->x;
   wp.y = p->p.y * pInvScale->y;
   wp.z = p->p.z * pInvScale->z;
   mx_trans_tmul_vec(&wp, &r3d_state.cur_con->trans.w2v.t, &wp);
   mx_sub_vec(pDir, &wp, pEye);
}

int lgd3d_draw_material(sMaterial *pMtl, int n, r3s_phandle *vlist, LGD3D_tex_coord **lmlist,
                        const mxs_vector *pNormal, const mxs_vector *pPoint)
{
   sRenderStates *pRS;
   BOOL bAlphaOn;
   DWORD srcBlend, dstBlend, lmMode;
   int tex0, tex1;
   BOOL bWrap;
   ulong lightMode;
   mxs_vector eye;
   int lastBias;
   BOOL bMT;
   int i, j;
   float uv[3 * 50];

   if (!pMtl->nLayers || n < 3)
      return 0;
   if (n > 50)
      n = 50;

   pcRenderBuffer->FlushPrimitives();
   if ((pMtl->flags & kMtlAnimated) && lgd3d_mtl_frame_time)
      MtlMaterialAnimate(pMtl);

   pRS = pcStates->m_psCurrentRS;
   bAlphaOn = pRS->bAlphaOn;
   dstBlend = pRS->eDstAlpha;
   tex0 = pRS->naTextureId[0];
   tex1 = pRS->naTextureId[1];
   srcBlend = pRS->eSrcAlpha;
   lmMode = pRS->dwTexBlendMode[1];
   bWrap = (pRS->eWrap[0] == D3DTADDRESS_WRAP);
   lightMode = r3d_state.cur_con->prim.poly_flags & R3_PL_LIGHT_MASK;

   pcStates->SetTextureLevel(1);
   if (g_tmgr)
      g_tmgr->set_texture(NULL);
   pcStates->SetTextureLevel(0);

   eye = r3d_state.cur_con->trans.view_trans.t.vec;
   bMT = FALSE;
   lastBias = 0;

   for (i = 0; i < pMtl->nLayers; i++)
   {
      sMtlTexLayer *pLayer = &pMtl->layers[i];
      grs_bitmap *pBm;
      BOOL bCube;
      BOOL bLayerMT;
      DWORD color;
      float alpha;

      if (pLayer->flags & (kMtlLayerTexture | kMtlLayerLightmap))
      {
         if (pLayer->flags & kMtlLayerLightmap)
         {
            if (tex1 < 0)
               continue;
            pBm = g_saTextures[tex1].pTdrvBitmap;
         }
         else
            pBm = (tex0 >= 0) ? g_saTextures[tex0].pTdrvBitmap : NULL;
      }
      else
         pBm = pLayer->pBitmap;

      if (pLayer->flags & kMtlLayerLocEnvTex)
      {
         if (lgd3d_mtl_env_texture)
            pBm = lgd3d_mtl_env_texture;
         else if (pLayer->flags & kMtlLayerLocEnvTex2)
            continue;
      }

      if (g_tmgr)
         g_tmgr->set_texture(pBm);

      if (pLayer->mipmapBias != lastBias)
      {
         lastBias = pLayer->mipmapBias;
         pcStates->SetTextureMipmapBias(lastBias ? (float)lastBias : g_fMipmapBias);
      }

      bCube = FALSE;
      if (pBm)
      {
         bCube = pBm->exflags & BMEF_CUBEMAP;
         if (bCube)
            pcStates->SetTexWrapping(0, FALSE);
         else
            pcStates->SetTexWrapping(0, !pLayer->bUVClamp);
      }

      bLayerMT = FALSE;
      if ((pLayer->flags & kMtlLayerReplaceAlpha) && !bCube && lmlist && g_saTextures[tex1].pTdrvBitmap)
      {
         bLayerMT = TRUE;
         bMT = TRUE;
         pcStates->SetTextureLevel(1);
         if (g_tmgr)
            g_tmgr->set_texture(g_saTextures[tex1].pTdrvBitmap);
         pcStates->SetTextureLevel(0);
         pcStates->SetLightMapMode((pLayer->flags & kMtlLayerAdditive) ? 3 : lmMode);
      }
      else if (bMT)
      {
         bMT = FALSE;
         pcStates->SetTextureLevel(1);
         if (g_tmgr)
            g_tmgr->set_texture(NULL);
         pcStates->SetTextureLevel(0);
      }

      if (pLayer->flags & kMtlLayerTranslucent)
      {
         pcStates->EnableAlphaBlending(TRUE);
         pcStates->SetAlphaModulateHack(ALPHA_MODULATE_RAW | (g_aMtlBlendToD3D[pLayer->dstBlend] << 8)
                                        | g_aMtlBlendToD3D[pLayer->srcBlend]);
      }
      else
         pcStates->EnableAlphaBlending(FALSE);

      alpha = MtlLayerIncidenceAlpha(pLayer, &eye, pNormal, pPoint);
      color = MtlLayerIncidenceRGB(pLayer, &eye, pNormal, pPoint);
      color = (color & 0xffffff) | ((int)(alpha * 255.0) << 24);

      switch (pLayer->uvSource)
      {
         case kMtlUVLightmap:
            if (!lmlist)
               goto texture_uv;
            for (j = 0; j < n; j++)
               MtlXformUV(pLayer, lmlist[j]->u, lmlist[j]->v, &uv[j * 2]);
            break;

         case kMtlUVEnvironment:
         case kMtlUVProjection:
         {
            mxs_vector norm, inv, dir;
            BOOL bReflect = (pLayer->uvSource == kMtlUVEnvironment);
            mx_mat_mul_vec(&norm, &r3d_state.cur_con->trans.o2w.t.mat, pNormal);
            mx_normeq_vec(&norm);
            inv.x = 1.0 / r3d_state.cur_con->trans.cspace_vec.x;
            inv.y = 1.0 / r3d_state.cur_con->trans.cspace_vec.y;
            inv.z = 1.0 / r3d_state.cur_con->trans.cspace_vec.z;
            if (bCube)
            {
               for (j = 0; j < n; j++)
               {
                  MtlEyeDir(&inv, vlist[j], &eye, &dir);
                  if (bReflect)
                  {
                     mxs_vector r;
                     float d = mx_dot_vec(&dir, &norm);
                     d += d;
                     mx_scale_vec(&r, &norm, d);
                     mx_subeq_vec(&dir, &r);
                  }
                  uv[j * 3] = dir.x * pLayer->xform.m[0][1] - dir.y * pLayer->xform.m[0][0];
                  uv[j * 3 + 1] = dir.z;
                  uv[j * 3 + 2] = dir.x * pLayer->xform.m[1][1] - pLayer->xform.m[1][0] * dir.y;
               }
               pcRenderBuffer->CubeTexTrifan(n, vlist, uv, color);
               goto drawn;
            }
            else
            {
               int iu, iv;
               if (fabs(norm.x) < fabs(norm.z))
               {
                  iu = 0;
                  iv = (fabs(norm.z) < fabs(norm.y)) ? 2 : 1;
               }
               else
               {
                  iu = 2;
                  iv = (fabs(norm.x) < fabs(norm.y)) ? 0 : 1;
               }
               for (j = 0; j < n; j++)
               {
                  MtlEyeDir(&inv, vlist[j], &eye, &dir);
                  mx_normeq_vec_safe(&dir);
                  if (bReflect)
                  {
                     mxs_vector r;
                     float d = mx_dot_vec(&dir, &norm);
                     d += d;
                     mx_scale_vec(&r, &norm, d);
                     mx_subeq_vec(&dir, &r);
                  }
                  MtlXformUV(pLayer, dir.el[iu] * 0.5 + 0.5, 0.5 - dir.el[iv] * 0.5, &uv[j * 2]);
               }
            }
            break;
         }

         default:
         texture_uv:
            for (j = 0; j < n; j++)
            {
               g2s_point *p = (g2s_point *)&vlist[j]->grp;
               MtlXformUV(pLayer, p->u, p->v, &uv[j * 2]);
            }
            break;
      }

      if (bLayerMT)
         pcRenderBuffer->TexTrifanMT(n, vlist, uv, lmlist, color);
      else if (lightMode && (pLayer->flags & kMtlLayerReplaceAlpha))
         MtlDrawPolyColors(n, vlist, uv, color);
      else
         pcRenderBuffer->TexTrifan(n, vlist, uv, color);
   drawn:
      pcRenderBuffer->FlushPrimitives();
   }

   pcStates->SetAlphaModulateHack(ALPHA_MODULATE_RAW | (dstBlend << 8) | srcBlend);
   pcStates->EnableAlphaBlending(bAlphaOn);
   if (tex1 >= 0)
   {
      pcStates->SetTextureLevel(1);
      if (g_tmgr)
         g_tmgr->set_texture(g_saTextures[tex1].pTdrvBitmap);
   }
   pcStates->SetTextureLevel(0);
   if (g_tmgr)
      g_tmgr->set_texture((tex0 >= 0) ? g_saTextures[tex0].pTdrvBitmap : NULL);
   pcStates->SetTexWrapping(0, bWrap);
   pcStates->SetLightMapMode(lmMode);
   if (lastBias)
      pcStates->SetTextureMipmapBias(g_fMipmapBias);
   return 0;
}

BOOL lgd3d_set_texture_wrapping(DWORD dwLevel, BOOL bSetSmooth)
{
    if (pcFrame)
        return pcStates->SetTexWrapping(dwLevel, bSetSmooth);
    return -1;
}

void lgd3d_reset_z(void)
{
    z2d = g_fMaxZ;
    w2d = 1.0;
}

void lgd3d_hack_light_alpha(r3s_point* p, float r, int alpha, grs_bitmap* bm, float angle)
{
    if (!pcFrame) return;
    cD6Primitives::do_quad_light_alpha(p, r, alpha, bm, angle);
}

} // extern "C"
