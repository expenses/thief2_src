#include <lgd3d.h>
#include <d3d.h>
#include <d6states.h>
#include <d6over.h>
#include <stdlib.h>
#include <lgassert.h>
#include <d6hrmsg.h>
#include <d6check.h>
#include <dbg.h>
#include <lglog.h>
#include <lgassert.h>

cD6Renderer* pcRenderer;
cD6Renderer* cD6Renderer::m_RendererInstance = NULL;

#include <d6prim.h>

cD6Renderer* cD6Renderer::Instance(unsigned long mode, unsigned long* pInitFlags)
{
    if (cD6Renderer::m_RendererInstance == NULL)
        cD6Renderer::m_RendererInstance = new cD6Renderer(mode, pInitFlags);
    return cD6Renderer::m_RendererInstance;
}

cD6Renderer* cD6Renderer::DeInstance()
{
    if (m_RendererInstance)
    {
        m_RendererInstance->ReleaseStates();
        delete m_RendererInstance;
        m_RendererInstance = NULL;
    }
    return m_RendererInstance;
}

cD6Renderer::cD6Renderer(unsigned long mode, unsigned long* pInitFlags)
{
    Init(mode, pInitFlags);
}

void cD6Renderer::CreateStates(unsigned long mode, unsigned long* pInitFlags)
{
    if (mode != 0) {
        if (mode == 1) {
            pcRenderBuffer = cMSBuffer::Instance();
            pcStates = cMSStates::Instance();
        }
    } else {
        pcRenderBuffer = cImBuffer::Instance();
        pcStates = cImStates::Instance();
    }
}

void cD6Renderer::Init(unsigned long mode, unsigned long* pInitFlags)
{
    m_bOverlaysOn = 1;
    CreateStates(mode, pInitFlags);
    CreateStatesStack(10, pcStates->GetRenderStatesSize());
    if (pcStates->Initialize(*pInitFlags) == 0)
    {
        if (mode == 1)
        {
            pcStates->DeInstance();
            pcRenderBuffer->DeInstance();
            DeletStatesStack();
            *pInitFlags &= ~LGD3DF_MULTI_TEXTURING;
            CreateStates(0, pInitFlags);
            CreateStatesStack(10, pcStates->GetRenderStatesSize());
            if (pcStates->Initialize(*pInitFlags) != 0)
            {
                Warning(("Can not use multitextures.  Reverting to single texture mode.\n"));
                return;
            }
        }
        lgd3d_g_bInitialized = 0;
        Warning(("Could not Initialize D3D states\n"));
    }
}

void cD6Renderer::ReleaseStates()
{
    pcStates = pcStates->DeInstance();
    pcRenderBuffer = pcRenderBuffer->DeInstance();
    DeletStatesStack();
    if (pcOverlayHandler)
    {
        delete pcOverlayHandler;
        pcOverlayHandler = NULL;
    }
}

HRESULT cD6Renderer::SetTransform(int nWhich, D3DMATRIX* pMatrix)
{
    D3DTRANSFORMSTATETYPE type;
    switch (nWhich) {
        case 0:
            type = D3DTRANSFORMSTATE_WORLD;
            break;
        case 1:
            type = D3DTRANSFORMSTATE_VIEW;
            break;
        case 2:
            type = D3DTRANSFORMSTATE_PROJECTION;
            break;
        default:
            return E_INVALIDARG;
    }
    return g_lpD3Ddevice->SetTransform(type, pMatrix);
}

HRESULT cD6Renderer::Clear(DWORD dwCount, D3DRECT* pRects, DWORD dwFlags, D3DCOLOR dwColor, float dvZ, DWORD dwStencil)
{
    return g_lpViewport->Clear2(dwCount, pRects, dwFlags, dwColor, dvZ, dwStencil);
}

void cD6Renderer::StartFrame(int frame)
{
    IDirect3DDevice3_BeginScene(g_lpD3Ddevice);
    pcRenderBuffer->StartFrame();
    if (g_tmgr)
    {
        g_tmgr->start_frame(frame);
    }
}

void cD6Renderer::EndFrame()
{
    pcRenderBuffer->EndFrame();
    if (m_bOverlaysOn != 0 && pcOverlayHandler)
    {
        pcOverlayHandler->DrawOverlays();
    }
    int result = IDirect3DDevice3_EndScene(g_lpD3Ddevice);
    if (g_tmgr)
    {
        g_tmgr->end_frame();
    }
}

void cD6Renderer::CleanDepthBuffer(int x0, int y0, int x1, int y1)
{
    D3DRECT rect;
    cD6Renderer* pRenderer = pcRenderer;

    pcRenderBuffer->FlushPrimitives();
    DWORD dwFlags = D3DCLEAR_ZBUFFER | (g_sDDPFDepth.dwStencilBitDepth ? D3DCLEAR_STENCIL : 0);
    int xOff = (int)g_fXOffsetBase;
    int yOff = (int)g_fYOffsetBase;
    rect.x1 = xOff;
    rect.y1 = yOff;
    rect.x2 = x1 + xOff;
    rect.y2 = y1 + yOff;
    if (rect.x1 < 0) rect.x1 = 0;
    if (g_dwScreenWidth < rect.x2) rect.x2 = g_dwScreenWidth;
    if (rect.y1 < 0) rect.y1 = 0;
    if (g_dwScreenHeight < rect.y2) rect.y2 = g_dwScreenHeight;
    pRenderer->Clear(1, &rect, dwFlags, 0, 1.0f, 0);
}


void __stdcall cD6Renderer::CleanRenderSurface(double dvZ)
{
    DWORD dwFlags = D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | (g_sDDPFDepth.dwStencilBitDepth ? D3DCLEAR_STENCIL : 0);
    D3DRECT rect;
    rect.x1 = 0;
    rect.y1 = 0;
    rect.x2 = g_dwScreenWidth;
    rect.y2 = g_dwScreenHeight;
    pcRenderer->Clear(1, &rect, dwFlags, 0, (float)dvZ, 0);
}

void __stdcall cD6Renderer::ClearRect(int x0, BOOL bClearZ, DWORD dwColor, double dvZ, int y0, int x1, int y1)
{
    D3DRECT rect;
    cD6Renderer* pRenderer = pcRenderer;
    DWORD dwFlags = bClearZ ? (D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | (g_sDDPFDepth.dwStencilBitDepth ? D3DCLEAR_STENCIL : 0)) : D3DCLEAR_TARGET;
    rect.x1 = x0;
    rect.y1 = y0;
    rect.x2 = x1 - x0;
    rect.y2 = y1 - y0;
    if (x0 < 0) rect.x1 = 0;
    if (g_dwScreenWidth < rect.x2) rect.x2 = g_dwScreenWidth;
    if (y0 < 0) rect.y1 = 0;
    if (g_dwScreenHeight < rect.y2) rect.y2 = g_dwScreenHeight;
    pRenderer->Clear(1, &rect, dwFlags, dwColor, (float)dvZ, 0);
}

void cD6Renderer::CreateStatesStack(unsigned long depth, size_t size)
{
    m_dwEntrySize = size;
    m_dwNoEntries = depth;
#line 192
    m_pStackData = (char*)calloc(1, size * depth);
    m_pSetEntry = (char*)calloc(1, size);
    m_pdwRSCData = (unsigned long*)calloc(1, depth * 4);
    if (m_pStackData == NULL || m_pSetEntry == NULL || m_pdwRSCData == NULL) {
#line 346
        CriticalMsg("Memory Allocation failure!");
    }
    m_dwStackTop = 0;
    m_pCurrentEntry = m_pStackData;
    pcStates->SetPointerToCurrentStates(m_pCurrentEntry);
    pcStates->SetPointerToSetStates(m_pSetEntry);
}

long cD6Renderer::InitViewport(void) {
    D3DVIEWPORT2 Viewport;
    long lResult;

#line 421
    AssertMsg(g_lpViewport, "hey, no_viewport!");

    memset(&Viewport, 0, sizeof(Viewport));
    Viewport.dwSize = sizeof(Viewport);
    Viewport.dwWidth = g_dwScreenWidth;
    Viewport.dwHeight = g_dwScreenHeight;
    Viewport.dvClipX = -1.0f;
    Viewport.dvClipWidth = 2.0f;
    Viewport.dvClipY = -1.0f;
    Viewport.dvClipHeight = 2.0f;
    Viewport.dvMaxZ = 1.0f;

    lResult = g_lpViewport->SetViewport2(&Viewport);
    return lResult;

}

void cD6Renderer::DeletStatesStack()
{
#line 309
    free(m_pSetEntry);
    free(m_pStackData);
    free(m_pdwRSCData);
    m_pSetEntry = NULL;
    m_pStackData = NULL;
    m_pdwRSCData = NULL;
}
