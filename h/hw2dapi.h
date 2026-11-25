#ifndef __HW2DAPI_H
#define __HW2DAPI_H

#include <comtools.h>
#include <dev2d.h>

#ifndef D3DCOLOR_DEFINED
typedef DWORD D3DCOLOR;
#define D3DCOLOR_DEFINED
#endif

typedef struct sHW2DVertex sHW2DVertex;
typedef struct sHW2DVertex2 sHW2DVertex2;
typedef struct sHW2DEntry sHW2DEntry;

F_DECLARE_INTERFACE(IHW2DRenderer);

#undef INTERFACE
#define INTERFACE IHW2DRenderer

DECLARE_INTERFACE_(IHW2DRenderer, IUnknown)
{
    DECLARE_UNKNOWN_PURE();

    STDMETHOD_(void, ColorFill)(THIS_ int x0, int y0, int x1, int y1, D3DCOLOR color) PURE;
    STDMETHOD_(void, ClearDepth)(THIS_ int x0, int y0, int x1, int y1) PURE;
    STDMETHOD_(void, FillRect)(THIS_ int x0, int y0, int x1, int y1, D3DCOLOR color, uint flags) PURE;
    STDMETHOD_(void, DrawLine)(THIS_ int x0, int y0, int x1, int y1, D3DCOLOR color, uint flags) PURE;
    STDMETHOD_(void, DrawPixel)(THIS_ int x, int y, D3DCOLOR color, uint flags) PURE;
    STDMETHOD_(void, Blit)(THIS_ grs_bitmap * pBm, int x, int y, uint flags) PURE;
    STDMETHOD_(void, ScaleBlit)(THIS_ grs_bitmap * pBm, int x, int y, int w, int h, uint flags) PURE;
    STDMETHOD_(void, DrawEllipse)(THIS_ int x, int y, int rx, int ry, D3DCOLOR color, uint flags) PURE;
    STDMETHOD_(void, FillEllipse)(THIS_ int x, int y, int rx, int ry, D3DCOLOR color, uint flags) PURE;
    STDMETHOD_(void, DrawPoly)(THIS_ grs_bitmap * pBm, sHW2DVertex * pVerts, int n, uint flags) PURE;
    STDMETHOD_(void, DrawPolyMT)(THIS_ grs_bitmap * pBm, grs_bitmap * pBm2, sHW2DVertex2 * pVerts, int n,
                                 uint mtOp, uint flags) PURE;
    STDMETHOD_(BOOL, SetBilinear)(THIS_ BOOL bOn) PURE;
    STDMETHOD_(uint, SetZMode)(THIS_ uint mode) PURE;
    STDMETHOD_(double, SetZBias)(THIS_ double bias) PURE;
    STDMETHOD_(BOOL, SetColorWrite)(THIS_ BOOL bOn) PURE;
    STDMETHOD_(void, FlushBatch)(THIS) PURE;
    STDMETHOD_(sHW2DEntry *, Cache)(THIS_ grs_bitmap * pBm) PURE;
    STDMETHOD_(void, Pin)(THIS_ grs_bitmap * pBm) PURE;
    STDMETHOD_(void, AddFont)(THIS_ struct grs_font * pFont) PURE;
    STDMETHOD_(void, Invalidate)(THIS_ grs_bitmap * pBm) PURE;
    STDMETHOD_(void, Discard)(THIS_ grs_bitmap * pBm) PURE;
    STDMETHOD_(void, Update)(THIS_ grs_bitmap * pBm) PURE;
    STDMETHOD_(void, CopyFromScreen)(THIS_ grs_bitmap * pBm, int x, int y) PURE;
    STDMETHOD_(void, MakeTarget)(THIS_ grs_bitmap * pBm) PURE;
    STDMETHOD_(D3DCOLOR, GetPixel)(THIS_ int x, int y) PURE;
    STDMETHOD_(D3DCOLOR, GetBitmapPixel)(THIS_ grs_bitmap * pBm, int x, int y) PURE;
    STDMETHOD_(BOOL, ReadBack)(THIS_ grs_bitmap * pSrc, grs_bitmap * pDest) PURE;
#ifdef __cplusplus
    virtual ~IHW2DRenderer() {}
#endif
};

EXTERN IHW2DRenderer * g_pHW2D;
EXTERN uint g_HW2DBilinear;

#define kHW2DZWrite 1
#define kHW2DZTest  2

#define IHW2DRenderer_ColorFill(p, a, b, c, d, e)       COMCall5(p, ColorFill, a, b, c, d, e)
#define IHW2DRenderer_ClearDepth(p, a, b, c, d)          COMCall4(p, ClearDepth, a, b, c, d)
#define IHW2DRenderer_SetZMode(p, a)                     COMCall1(p, SetZMode, a)
#define IHW2DRenderer_Blit(p, a, b, c, d)                COMCall4(p, Blit, a, b, c, d)
#define IHW2DRenderer_Invalidate(p, a)                   COMCall1(p, Invalidate, a)
#define IHW2DRenderer_CopyFromScreen(p, a, b, c)         COMCall3(p, CopyFromScreen, a, b, c)
#define IHW2DRenderer_Cache(p, a)                        COMCall1(p, Cache, a)
#define IHW2DRenderer_FillRect(p, a, b, c, d, e, f)      COMCall6(p, FillRect, a, b, c, d, e, f)
#define IHW2DRenderer_DrawLine(p, a, b, c, d, e, f)      COMCall6(p, DrawLine, a, b, c, d, e, f)
#define IHW2DRenderer_FillEllipse(p, a, b, c, d, e, f)   COMCall6(p, FillEllipse, a, b, c, d, e, f)
#define IHW2DRenderer_DrawPixel(p, a, b, c, d)           COMCall4(p, DrawPixel, a, b, c, d)
#define IHW2DRenderer_Update(p, a)                       COMCall1(p, Update, a)
#define IHW2DRenderer_AddFont(p, a)                      COMCall1(p, AddFont, a)
#define IHW2DRenderer_GetPixel(p, a, b)                  COMCall2(p, GetPixel, a, b)

#endif
