#include <windows.h>
#include <d3d9.h>
#include <lg.h>
#include <ddraw.h>
#include <math.h>

#include <comtools.h>
#include <dispapi.h>
#include <appagg.h>

#include <dev2d.h>
#include <fonts.h>
#include <comdfcn.h>

#include <wdisp.h>
#include <wdspprov.h>
#include <wdspmode.h>

#include <wdispd3d.h>
#include <wd3dmode.h>
#include <wd3dhw2d.h>

IHW2DRenderer * g_pHW2D;
extern "C" BOOL g_b2DTexFilter = TRUE;
uint g_HW2DBilinear;
static sHW2DVertex2 g_HW2DPolyVerts[HW2D_MAX_POLY_VERTS + 1];

BOOL D8_CreateBitmapTexture(IDirect3DDevice9 * pDevice, IDirect3DTexture9 ** ppTexture, DWORD dwFlags, grs_bitmap * pBm);
extern "C" double r3d_hw2d_znear;
extern "C" double r3d_hw2d_zfar;

DEFINE_LG_GUID_UNCONDITIONAL(IID_IHW2DRenderer, 0x3a1);

static uchar * BitmapEnd(grs_bitmap * pBm)
{
    if (pBm->type != BMT_MONO)
    {
        if (pBm->type == BMT_DXT)
            return pBm->bits + ((pBm->h + 3) / 4) * pBm->row;
        return pBm->bits + (pBm->h - 1) * pBm->row + pBm->bpp * pBm->w;
    }
    return pBm->bits + (pBm->h - 1) * pBm->row + (pBm->w >> 3);
}

///////////////////////////////////////

cD3DHW2DCache::cD3DHW2DCache(cD3DModeOps * pModeOps, int nCacheSize)
  : m_pModeOps(pModeOps),
    m_nCacheSize(nCacheSize)
{
    if (!g_pHW2D)
        g_pHW2D = this;
    m_bActive = FALSE;
    m_State = 0;
    m_ZMode = 0;
    m_ZBias = 0.0;
    m_bColorWrite = TRUE;
    m_bFirst = FALSE;
    m_pCanvasBits = NULL;
    m_CanvasRowBytes = 0;
    memset(&m_Viewport, 0, sizeof(m_Viewport));
    m_Viewport.MaxZ = 1.0f;
    m_pCurEntry = NULL;
    m_CurBits = 0;
    m_CurW = 0;
    m_CurH = 0;
    m_bFullTexture = TRUE;
    m_pCurEntry2 = NULL;
    m_pSavedTarget = NULL;
    m_pSavedDepth = NULL;
    m_pDepthStencil = NULL;
    m_bStencil = FALSE;
    m_pReadSurface = NULL;
    m_ReadW = 0;
    m_ReadH = 0;
    m_pEntries = NULL;
    m_nFree = 0;
    m_nBytes = 0;
    m_nFrame = 0;
    m_nPurgeFrame = 0;
    m_nPrimType = 0;
    m_nBatched = 0;
    m_Quad[0].x = 0.0f;
    m_Quad[0].y = 0.0f;
    m_Quad[0].z = 1.0f;
    m_Quad[0].rhw = 1.0f;
    m_Quad[0].color = 0;
    m_Quad[0].u = 0.0f;
    m_Quad[0].v = 0.0f;
    m_Quad[1].x = 0.0f;
    m_Quad[1].y = 0.0f;
    m_Quad[1].z = 1.0f;
    m_Quad[1].rhw = 1.0f;
    m_Quad[1].color = 0;
    m_Quad[1].u = 1.0f;
    m_Quad[1].v = 0.0f;
    m_Quad[2].x = 0.0f;
    m_Quad[2].y = 0.0f;
    m_Quad[2].z = 1.0f;
    m_Quad[2].rhw = 1.0f;
    m_Quad[2].color = 0;
    m_Quad[2].u = 1.0f;
    m_Quad[2].v = 1.0f;
    m_Quad[3].x = 0.0f;
    m_Quad[3].y = 0.0f;
    m_Quad[3].z = 1.0f;
    m_Quad[3].rhw = 1.0f;
    m_Quad[3].color = 0;
    m_Quad[3].u = 0.0f;
    m_Quad[3].v = 1.0f;
}

cD3DHW2DCache::~cD3DHW2DCache()
{
    if (g_pHW2D == this)
        g_pHW2D = NULL;
    m_nBatched = 0;
    Flush();
    FreeAllEntries();
    SafeRelease(m_pSavedTarget);
    SafeRelease(m_pSavedDepth);
    SafeRelease(m_pDepthStencil);
    SafeRelease(m_pReadSurface);
}

STDMETHODIMP cD3DHW2DCache::QueryInterface(REFIID id, void ** ppI)
{
    if (id == IID_IHW2DRenderer)
    {
        *ppI = this;
        return S_OK;
    }
    return E_FAIL;
}

STDMETHODIMP_(ULONG) cD3DHW2DCache::AddRef()
{
    return 1;
}

STDMETHODIMP_(ULONG) cD3DHW2DCache::Release()
{
    return 1;
}

///////////////////////////////////////

void cD3DHW2DCache::FlushQuads()
{
    if (m_nBatched)
    {
        m_pModeOps->m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLELIST, m_nBatched, m_Batch, sizeof(sHW2DVertex));
        m_nBatched = 0;
    }
}

STDMETHODIMP_(void) cD3DHW2DCache::FlushBatch()
{
    FlushQuads();
}

void cD3DHW2DCache::AddQuad()
{
    if (m_nPrimType != 0)
    {
        FlushQuads();
        m_nPrimType = 0;
    }
    sHW2DVertex * pV = &m_Batch[m_nBatched * 3];
    m_nBatched += 2;
    pV[0] = m_Quad[0];
    pV[1] = m_Quad[1];
    pV[2] = m_Quad[2];
    pV[3] = m_Quad[0];
    pV[4] = m_Quad[2];
    pV[5] = m_Quad[3];
    if (m_nBatched >= HW2D_MAX_TRIS)
        FlushQuads();
}

void cD3DHW2DCache::AddLineQuad()
{
    if (m_nPrimType != 1)
    {
        FlushQuads();
        m_nPrimType = 1;
    }
    sHW2DVertex * pV = &m_Batch[m_nBatched * 3];
    m_nBatched += 2;
    pV[0] = m_Quad[0];
    pV[1] = m_Quad[1];
    pV[2] = m_Quad[2];
    pV[3] = m_Quad[0];
    pV[4] = m_Quad[2];
    pV[5] = m_Quad[3];
    if (m_nBatched >= HW2D_MAX_TRIS)
        FlushQuads();
}

void cD3DHW2DCache::AddFan(sHW2DVertex * pVerts, int n)
{
    if (m_nPrimType == 2)
    {
        if (m_nBatched + n - 2 >= HW2D_MAX_TRIS)
            FlushQuads();
    }
    else
    {
        FlushQuads();
        m_nPrimType = 2;
    }

    int nBatched = m_nBatched;
    sHW2DVertex * pV = &m_Batch[nBatched * 3];
    m_nBatched = nBatched + n - 2;
    float dx = (double) m_Viewport.X - m_pModeOps->m_fTexelOffsetX;
    float dy = (double) m_Viewport.Y - m_pModeOps->m_fTexelOffsetY;

    pV[0] = pVerts[0];
    pV[0].x += dx;
    pV[0].y += dy;
    pV[1] = pVerts[1];
    pV[1].x += dx;
    pV[1].y += dy;
    pV[2] = pVerts[2];
    pV[2].x += dx;
    pV[2].y += dy;
    pVerts += 3;
    for (int i = n - 3; i > 0; i--)
    {
        pV[3] = pV[0];
        pV[4] = pV[2];
        pV[5] = *pVerts++;
        pV[5].x += dx;
        pV[5].y += dy;
        pV += 3;
    }
}

///////////////////////////////////////

__declspec(noinline) void cD3DHW2DCache::Link(sHW2DEntry * pEntry)
{
    m_nFree++;
    m_nBytes += pEntry->nBytes;
    if (m_pEntries)
    {
        pEntry->pNext = m_pEntries;
        pEntry->pPrev = NULL;
        m_pEntries->pPrev = pEntry;
        m_pEntries = pEntry;
    }
    else
    {
        m_pEntries = pEntry;
        pEntry->pNext = NULL;
        pEntry->pPrev = NULL;
    }
}

void cD3DHW2DCache::Unlink(sHW2DEntry * pEntry)
{
    if (!(pEntry->flags & kHW2DEntryLocked))
    {
        m_nFree--;
        m_nBytes -= pEntry->nBytes;
    }
    if (pEntry == m_pCurEntry)
    {
        FlushQuads();
        SetTextureCoords(NULL, NULL);
    }
    if (pEntry->pPrev)
    {
        pEntry->pPrev->pNext = pEntry->pNext;
        if (pEntry->pNext)
            pEntry->pNext->pPrev = pEntry->pPrev;
    }
    else
    {
        m_pEntries = m_pEntries->pNext;
        if (m_pEntries)
            m_pEntries->pPrev = NULL;
    }
}

void cD3DHW2DCache::Touch(sHW2DEntry * pEntry)
{
    if (pEntry->pPrev)
    {
        pEntry->pPrev->pNext = pEntry->pNext;
        if (pEntry->pNext)
            pEntry->pNext->pPrev = pEntry->pPrev;
        pEntry->pNext = m_pEntries;
        pEntry->pPrev = NULL;
        m_pEntries->pPrev = pEntry;
        m_pEntries = pEntry;
    }
    pEntry->nFrame = m_nFrame;
}

void cD3DHW2DCache::FreeAllEntries()
{
    while (m_pEntries)
    {
        sHW2DEntry * pEntry = m_pEntries;
        m_pEntries = pEntry->pNext;
        SafeRelease(pEntry->pTexture[0]);
        SafeRelease(pEntry->pTexture[1]);
        delete pEntry;
    }
    m_nBytes = m_nFree = 0;
}

void cD3DHW2DCache::Trim()
{
    sHW2DEntry * pHead = m_pEntries;
    sHW2DEntry * pEntry;
    if (!pHead)
        return;

    int nLimit = m_nCacheSize;
    if (m_nBytes > nLimit)
    {
        m_nPurgeFrame = m_nFrame;
        pEntry = pHead->pNext;
        if (!pEntry)
            return;
        int nGoal = nLimit - HW2D_TRIM_SLACK;
        while (pEntry->pNext)
            pEntry = pEntry->pNext;
        while (pEntry->pPrev)
        {
            if (!(pEntry->flags & kHW2DEntryLocked))
            {
                sHW2DEntry * pDel = pEntry;
                pEntry = pEntry->pPrev;
                FreeEntry(pDel);
                if (m_nBytes <= nGoal)
                    return;
            }
            else
                pEntry = pEntry->pPrev;
        }
    }
    else if (m_nFrame - m_nPurgeFrame >= HW2D_TRIM_AGE)
    {
        int nFrame = m_nFrame;
        m_nPurgeFrame = nFrame;
        pEntry = pHead;
        while (pEntry && pEntry->nFrame >= nFrame - HW2D_TRIM_AGE)
            pEntry = pEntry->pNext;
        if (!pEntry)
            return;
        do
        {
            sHW2DEntry * pNext = pEntry->pNext;
            if (!(pEntry->flags & kHW2DEntryLocked))
                FreeEntry(pEntry);
            pEntry = pNext;
        } while (pEntry);
    }
}

void cD3DHW2DCache::FreeEntry(sHW2DEntry * pEntry)
{
    Unlink(pEntry);
    SafeRelease(pEntry->pTexture[0]);
    SafeRelease(pEntry->pTexture[1]);
    delete pEntry;
}

void cD3DHW2DCache::Purge()
{
    if (!m_pEntries)
        return;

    m_nPurgeFrame = m_nFrame;
    sHW2DEntry * pEntry = m_pEntries->pNext;
    if (!pEntry)
        return;
    while (pEntry->pNext)
        pEntry = pEntry->pNext;
    while (pEntry->pPrev)
    {
        if (!(pEntry->flags & kHW2DEntryLocked))
        {
            sHW2DEntry * pCur = pEntry;
            pEntry = pEntry->pPrev;
            FreeEntry(pCur);
        }
        else
            pEntry = pEntry->pPrev;
    }
}

void cD3DHW2DCache::FlushAll()
{
    Purge();
}

void cD3DHW2DCache::NewEntry(sHW2DEntry * pEntry, grs_bitmap * pBm, uchar * pEnd, DWORD flags)
{
    *(ushort *) &pBm->exflags |= 4;
    pEntry->pBits = pBm->bits;
    pEntry->pEnd = pEnd;
    pEntry->pBitmap = pBm;
    pEntry->w = pBm->w;
    pEntry->h = pBm->h;
    pEntry->pTexture[0] = NULL;
    pEntry->pTexture[1] = NULL;
    pEntry->nFrame = m_nFrame;
    if (pBm->type == BMT_FLAT8)
        pEntry->nBytes = pBm->w * pBm->h * 4;
    else if (pBm->type == BMT_DXT)
        pEntry->nBytes = ((pBm->h + 3) / 4) * pBm->row;
    else
        pEntry->nBytes = pBm->w * pBm->h * (pBm->bpp ? pBm->bpp : 1);
    pEntry->flags = flags;
}

sHW2DEntry * cD3DHW2DCache::FindEntry(grs_bitmap * pBm)
{
    for (sHW2DEntry * pEntry = m_pEntries; pEntry; pEntry = pEntry->pNext)
        if (pBm == pEntry->pBitmap)
            return pEntry;
    return NULL;
}

STDMETHODIMP_(sHW2DEntry *) cD3DHW2DCache::Cache(grs_bitmap * pBm)
{
    if (!pBm)
        return NULL;

    uchar * pBits = pBm->bits;
    uchar * pEnd = BitmapEnd(pBm);
    sHW2DEntry * pEntry;
    for (pEntry = m_pEntries; pEntry; pEntry = pEntry->pNext)
    {
        if (pBits >= pEntry->pBits && pEnd <= pEntry->pEnd)
        {
            if (!(pEntry->flags & kHW2DEntryStale))
            {
                Touch(pEntry);
                if (pEntry->pBitmap == pBm && (pEntry->flags & (kHW2DEntryTarget | kHW2DEntryDirty)) == (kHW2DEntryTarget | kHW2DEntryDirty))
                {
                    MakeTarget(pBm);
                    return m_pEntries;
                }
                return pEntry;
            }
            break;
        }
        if (pBits <= pEntry->pBits && pEnd >= pEntry->pEnd)
            break;
    }
    if (pEntry)
    {
        Unlink(pEntry);
        SafeRelease(pEntry->pTexture[0]);
        SafeRelease(pEntry->pTexture[1]);
    }
    else
    {
        pEntry = new sHW2DEntry;
        if (pBm->exflags & 8)
        {
            NewEntry(pEntry, pBm, pEnd, kHW2DEntryTarget | kHW2DEntryDirty);
            Link(pEntry);
            MakeTarget(pBm);
            return m_pEntries;
        }
    }
    NewEntry(pEntry, pBm, pEnd, 0);
    D8_CreateBitmapTexture(m_pModeOps->m_pDevice, &pEntry->pTexture[0], 0, pBm);
    if (!pEntry->pTexture[0])
        pEntry->nBytes = 0;
    Link(pEntry);
    return pEntry;
}

sHW2DEntry * cD3DHW2DCache::CacheExact(grs_bitmap * pBm)
{
    sHW2DEntry * pEntry;

    if (!pBm)
        return NULL;
    for (pEntry = m_pEntries; pEntry; pEntry = pEntry->pNext)
    {
        if (pEntry->pBitmap == pBm)
        {
            if (pEntry->flags & kHW2DEntryStale)
            {
                FreeEntry(pEntry);
                break;
            }
            Touch(pEntry);
            if ((pEntry->flags & (kHW2DEntryTarget | kHW2DEntryDirty)) == (kHW2DEntryTarget | kHW2DEntryDirty))
            {
                MakeTarget(pBm);
                return m_pEntries;
            }
            return pEntry;
        }
    }
    pEntry = new sHW2DEntry;
    NewEntry(pEntry, pBm, BitmapEnd(pBm), 0);
    D8_CreateBitmapTexture(m_pModeOps->m_pDevice, &pEntry->pTexture[0], 0, pBm);
    if (!pEntry->pTexture[0])
        pEntry->nBytes = 0;
    Link(pEntry);
    return pEntry;
}

STDMETHODIMP_(void) cD3DHW2DCache::Pin(grs_bitmap * pBm)
{
    sHW2DEntry * pEntry = cD3DHW2DCache::Cache(pBm);
    if (pEntry && !(pEntry->flags & kHW2DEntryLocked))
    {
        pEntry->flags |= kHW2DEntryLocked;
        m_nFree--;
        m_nBytes -= pEntry->nBytes;
    }
}

STDMETHODIMP_(void) cD3DHW2DCache::AddFont(grs_font * pFont)
{
    grs_bitmap bm;

    if (!pFont)
        return;
    for (sHW2DEntry * pEntry = m_pEntries; pEntry; pEntry = pEntry->pNext)
    {
        if (pEntry->pBitmap == (grs_bitmap *) pFont)
        {
            if (!(pEntry->flags & kHW2DEntryStale))
            {
                Touch(pEntry);
                return;
            }
            FreeEntry(pEntry);
            break;
        }
    }

    int type, w;
    if (pFont->id > 0 && (pFont->id <= 2 || pFont->id == 0xcccc))
    {
        type = BMT_FLAT8;
        w = pFont->w;
    }
    else
    {
        type = BMT_MONO;
        w = pFont->w * 8;
    }
    gr_init_bitmap(&bm, (uchar *) pFont + pFont->buf, type, BMF_TRANS, w, pFont->h);
    if (pFont->id == 0xcccc)
        bm.align = pFont->pal_id;
    switch (pFont->id)
    {
    case 1:
        bm.flags |= 0xf00;
        break;
    case 2:
        bm.flags = (bm.flags & ~0x100) | 0xe00;
        break;
    }

    sHW2DEntry * pEntry = new sHW2DEntry;
    DWORD flags = kHW2DEntryFont;
    if (pFont->id != 0xcccc)
    {
        flags = kHW2DEntryFont | kHW2DEntryAlpha;
        if (!pFont->id)
            flags = kHW2DEntryFont | kHW2DEntryAlpha | kHW2DEntryRawFont;
    }
    NewEntry(pEntry, &bm, bm.bits + bm.h * bm.row, flags);
    pEntry->pBitmap = (grs_bitmap *) pFont;
    pEntry->nBytes = (pFont->id == 0xcccc) ? bm.w * bm.h * 4 : bm.h * bm.row;
    D8_CreateBitmapTexture(m_pModeOps->m_pDevice, &pEntry->pTexture[0], 0, &bm);
    if (!pEntry->pTexture[0])
        pEntry->nBytes = 0;
    Link(pEntry);
    pEntry->flags |= kHW2DEntryLocked;
    m_nFree--;
    m_nBytes -= pEntry->nBytes;
    gr_close_bitmap(&bm);
}

STDMETHODIMP_(void) cD3DHW2DCache::Invalidate(grs_bitmap * pBm)
{
    if (!pBm)
        return;

    ushort exfl = *(ushort *) &pBm->exflags;
    if (exfl & 4)
    {
        sHW2DEntry * pEntry = FindEntry(pBm);
        *(ushort *) &pBm->exflags = exfl & ~4;
        if (!pEntry)
            return;
        if (!(pEntry->flags & (kHW2DEntryUploaded | kHW2DEntryTarget)))
        {
            FreeEntry(pEntry);
            return;
        }
        if (pEntry->flags & kHW2DEntryLocked)
        {
            pEntry->flags &= ~kHW2DEntryLocked;
            m_nFree++;
            m_nBytes += pEntry->nBytes;
        }
        if (pEntry->flags & kHW2DEntryTarget)
            pEntry->flags |= kHW2DEntryDirty;
        pEntry->flags |= kHW2DEntryStale;
        return;
    }

    uchar * pBits = pBm->bits;
    uchar * pEnd = BitmapEnd(pBm);
    sHW2DEntry * pEntry = m_pEntries;
    while (pEntry)
    {
        sHW2DEntry * pNext = pEntry->pNext;
        if ((pBits >= pEntry->pBits && pEnd <= pEntry->pEnd) || (pBits <= pEntry->pBits && pEnd >= pEntry->pEnd))
        {
            if (!(pEntry->flags & (kHW2DEntryUploaded | kHW2DEntryTarget)))
                FreeEntry(pEntry);
            else
            {
                if (pEntry->flags & kHW2DEntryLocked)
                {
                    pEntry->flags &= ~kHW2DEntryLocked;
                    m_nFree++;
                    m_nBytes += pEntry->nBytes;
                }
                if (pEntry->flags & kHW2DEntryTarget)
                    pEntry->flags |= kHW2DEntryDirty;
                pEntry->flags |= kHW2DEntryStale;
            }
        }
        pEntry = pNext;
    }
}

STDMETHODIMP_(void) cD3DHW2DCache::Discard(grs_bitmap * pBm)
{
    if (!pBm)
        return;
    sHW2DEntry * pEntry = FindEntry(pBm);
    if (pEntry)
        FreeEntry(pEntry);
}

STDMETHODIMP_(void) cD3DHW2DCache::Update(grs_bitmap * pBm)
{
    if (!pBm)
        return;

    ushort exfl = *(ushort *) &pBm->exflags;
    if (exfl & 4)
    {
        sHW2DEntry * pEntry = FindEntry(pBm);
        if (!pEntry)
        {
            *(ushort *) &pBm->exflags = exfl & ~4;
            return;
        }
        if (pEntry->flags & kHW2DEntryTarget)
        {
            pEntry->flags |= kHW2DEntryDirty;
            return;
        }
        *(ushort *) &pBm->exflags = exfl & ~4;
        if (pEntry->flags & kHW2DEntryUploaded)
        {
            if (pEntry->flags & kHW2DEntryLocked)
            {
                pEntry->flags &= ~kHW2DEntryLocked;
                m_nFree++;
                m_nBytes += pEntry->nBytes;
            }
            pEntry->flags |= kHW2DEntryStale;
        }
        else
            FreeEntry(pEntry);
        return;
    }

    uchar * pBits = pBm->bits;
    uchar * pEnd = BitmapEnd(pBm);
    sHW2DEntry * pNext;
    for (sHW2DEntry * pEntry = m_pEntries; pEntry; pEntry = pNext)
    {
        pNext = pEntry->pNext;
        if ((pBits >= pEntry->pBits && pEnd <= pEntry->pEnd) || (pBits <= pEntry->pBits && pEnd >= pEntry->pEnd))
        {
            if (pEntry->flags & kHW2DEntryTarget)
            {
                pEntry->flags |= kHW2DEntryDirty;
                return;
            }
            if (pEntry->flags & kHW2DEntryUploaded)
            {
                if (pEntry->flags & kHW2DEntryLocked)
                {
                    pEntry->flags &= ~kHW2DEntryLocked;
                    m_nFree++;
                    m_nBytes += pEntry->nBytes;
                }
                pEntry->flags |= kHW2DEntryStale;
            }
            else
                FreeEntry(pEntry);
        }
    }
}

///////////////////////////////////////

void cD3DHW2DCache::GetCanvasOrigin(int * pX, int * pY)
{
    cD3DModeOps * pOps = m_pModeOps;
    uchar * pBase = pOps->m_pDisplayDevice->m_pModeInfo ? pOps->m_pDisplayDevice->m_pModeInfo->vbase : HW2D_NO_CANVAS_BITS;
    grs_canvas * pCanvas = grd_canvas;
    DWORD offset = pCanvas->bm.bits - pBase;
    DWORD rowBytes = pCanvas->bm.row;
    DWORD row = offset / rowBytes;
    *pY = row;
    *pX = (offset - row * rowBytes) / pCanvas->bm.bpp;
}

void cD3DHW2DCache::SetViewport()
{
    if ((uchar *) m_pCanvasBits != grd_canvas->bm.bits)
    {
        FlushQuads();
        m_pCanvasBits = grd_canvas->bm.bits;
        m_Viewport.Width = grd_canvas->bm.w;
        m_Viewport.Height = grd_canvas->bm.h;
        GetCanvasOrigin((int *) &m_Viewport.X, (int *) &m_Viewport.Y);
        m_pModeOps->m_pDevice->SetViewport(&m_Viewport);
        return;
    }
    if (m_Viewport.Width != (DWORD) grd_canvas->bm.w || m_Viewport.Height != (DWORD) grd_canvas->bm.h)
    {
        FlushQuads();
        m_Viewport.Width = grd_canvas->bm.w;
        m_Viewport.Height = grd_canvas->bm.h;
        m_pModeOps->m_pDevice->SetViewport(&m_Viewport);
    }
}

void cD3DHW2DCache::SetTexture(sHW2DEntry * pEntry)
{
    if (m_pCurEntry == pEntry)
        return;
    m_pCurEntry = pEntry;
    FlushQuads();
    if (!pEntry)
    {
        m_pModeOps->m_pDevice->SetTexture(0, NULL);
        return;
    }
    m_pModeOps->m_pDevice->SetTexture(0, pEntry->pTexture[pEntry->flags & kHW2DEntryFlip]);
    m_CurBits = 0;
    m_CurW = 0;
    m_CurH = 0;
}

void cD3DHW2DCache::SetTexture2(sHW2DEntry * pEntry)
{
    if (m_pCurEntry2 == pEntry)
        return;
    m_pCurEntry2 = pEntry;
    FlushQuads();
    if (!pEntry)
    {
        m_pModeOps->m_pDevice->SetTexture(1, NULL);
        return;
    }
    m_pModeOps->m_pDevice->SetTexture(1, pEntry->pTexture[pEntry->flags & kHW2DEntryFlip]);
}

void cD3DHW2DCache::SetTextureCoords(sHW2DEntry * pEntry, grs_bitmap * pBm)
{
    if (m_pCurEntry != pEntry)
    {
        m_pCurEntry = pEntry;
        FlushQuads();
        if (!pEntry)
        {
            m_pModeOps->m_pDevice->SetTexture(0, NULL);
            return;
        }
        m_pModeOps->m_pDevice->SetTexture(0, pEntry->pTexture[pEntry->flags & kHW2DEntryFlip]);
    }
    else
    {
        if (!pEntry)
            return;
        if ((int) pBm->bits == m_CurBits && pBm->w == m_CurW && pBm->h == m_CurH && !(pEntry->flags & kHW2DEntryRawFont))
            return;
    }

    m_CurBits = (int) pBm->bits;
    m_CurW = pBm->w;
    m_CurH = pBm->h;
    int texW = pEntry->w;
    int texH = pEntry->h;
    if (pBm->bits == pEntry->pBits && pBm->w == texW && pBm->h == texH)
    {
        if (!m_bFullTexture)
        {
            m_bFullTexture = TRUE;
            m_Quad[0].u = 0.0f;
            m_Quad[0].v = 0.0f;
            m_Quad[1].u = 1.0f;
            m_Quad[1].v = 0.0f;
            m_Quad[2].u = 1.0f;
            m_Quad[2].v = 1.0f;
            m_Quad[3].u = 0.0f;
            m_Quad[3].v = 1.0f;
        }
        return;
    }

    m_bFullTexture = FALSE;
    DWORD row, col;
    if (!(pEntry->flags & kHW2DEntryFont))
    {
        if (pBm->type == BMT_MONO)
        {
            row = (DWORD) (pBm->bits - pEntry->pBits) / pBm->row;
            col = pBm->align + ((pBm->bits - pEntry->pBits) - pBm->row * row) * 8;
        }
        else if (pBm->type == BMT_DXT)
        {
            col = (DWORD) (pBm->bits - pEntry->pBits) % pBm->row;
            row = ((DWORD) (pBm->bits - pEntry->pBits) / pBm->row) * 4;
            col = ((pBm->flags & 0xf00) == 0x100) ? (col >> 3) * 4 : (col >> 4) * 4;
        }
        else
        {
            grs_bitmap * pTexBm = pEntry->pBitmap;
            DWORD rowBytes = pTexBm->row;
            row = (DWORD) (pBm->bits - pEntry->pBits) / rowBytes;
            col = ((pBm->bits - pEntry->pBits) - rowBytes * row) / pTexBm->bpp;
        }
    }
    else if (!(pEntry->flags & kHW2DEntryRawFont))
    {
        DWORD fontRow = ((grs_font *) pEntry->pBitmap)->w;
        row = (DWORD) (pBm->bits - pEntry->pBits) / fontRow;
        col = (pBm->bits - pEntry->pBits) - fontRow * row;
    }
    else
    {
        DWORD fontRow = ((grs_font *) pEntry->pBitmap)->w;
        row = (DWORD) (pBm->bits - pEntry->pBits) / fontRow;
        col = pBm->align + ((pBm->bits - pEntry->pBits) - fontRow * row) * 8;
    }

    float fTexW = (float) texW;
    float fTexH = (float) texH;
    double u0 = (double) col / fTexW;
    double v0 = (double) row / fTexH;
    float u1 = (float) pBm->w / fTexW + u0;
    float v1 = (float) pBm->h / fTexH + v0;
    m_Quad[0].u = u0;
    m_Quad[0].v = v0;
    m_Quad[1].u = u1;
    m_Quad[1].v = v0;
    m_Quad[2].u = u1;
    m_Quad[2].v = v1;
    m_Quad[3].u = u0;
    m_Quad[3].v = v1;
}

void cD3DHW2DCache::SetState(uint flags)
{
    if (flags == m_State)
        return;
    FlushQuads();
    uint changed = m_State ^ flags;
    m_State = flags;

    if (changed & (kHW2DBlendMask | kHW2DAlphaTest))
    {
        switch (flags & kHW2DBlendMask)
        {
            case 0:
            case 1:
            case 4:
                m_pModeOps->m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
                m_pModeOps->m_pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, (flags >> 5) & 1);
                m_pModeOps->m_pDevice->SetRenderState(D3DRS_ALPHAREF, ((flags & kHW2DPolygon) && (flags & kHW2DAlphaTest)) ? 0x7f : 0);
                break;
            case kHW2DBlendAlpha:
                m_pModeOps->m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
                m_pModeOps->m_pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, (flags >> 5) & 1);
                m_pModeOps->m_pDevice->SetRenderState(D3DRS_ALPHAREF, ((flags & kHW2DPolygon) && (flags & kHW2DAlphaTest)) ? 0x7f : 0);
                m_pModeOps->m_pDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
                m_pModeOps->m_pDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCCOLOR);
                break;
            case kHW2DBlendAdd:
                m_pModeOps->m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
                m_pModeOps->m_pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
                m_pModeOps->m_pDevice->SetRenderState(D3DRS_ALPHAREF, 0);
                m_pModeOps->m_pDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
                m_pModeOps->m_pDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
                break;
        }
    }

    if (changed & (kHW2DTextured | kHW2DAlphaTest | kHW2DAlphaTexture | kHW2DDiffuse))
    {
        DWORD alphaArg;
        if (!(flags & kHW2DDiffuse))
        {
            if (changed & kHW2DDiffuse)
            {
                m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
                m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            }
            if (!(flags & (kHW2DTextured | kHW2DAlphaTest | kHW2DAlphaTexture | kHW2DDiffuse)))
                goto untextured;
            m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_COLORARG1, ~(flags >> 5) & 2);
            alphaArg = (flags >> 4) & 2;
        }
        else if (!(flags & (kHW2DTextured | kHW2DAlphaTest | kHW2DAlphaTexture | kHW2DDiffuse)))
        {
            m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
untextured:
            SetTextureCoords(NULL, NULL);
            m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
            alphaArg = D3DTA_DIFFUSE;
        }
        else
        {
            if (flags & kHW2DAlphaTexture)
            {
                m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
                m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
            }
            else
            {
                m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            }
            if (flags & kHW2DAlphaTest)
            {
                m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                alphaArg = D3DTA_TEXTURE;
            }
            else
            {
                m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                alphaArg = D3DTA_DIFFUSE;
            }
        }
        m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, alphaArg);
    }

    if (changed & kHW2DMultiTex)
    {
        if (!(flags & kHW2DMultiTex))
        {
            SetTexture2(NULL);
            m_pModeOps->m_pDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            m_pModeOps->m_pDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            m_pModeOps->m_pDevice->SetFVF(HW2D_FVF);
        }
        else
        {
            m_pModeOps->m_pDevice->SetTextureStageState(1, D3DTSS_COLOROP, ((flags >> 10) & 3) + D3DTOP_MODULATE);
            m_pModeOps->m_pDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, (flags & kHW2DMTModulate2) ? D3DTOP_DISABLE : D3DTOP_MODULATE);
            m_pModeOps->m_pDevice->SetFVF(HW2D_FVF2);
        }
    }
    else if (changed & (kHW2DMTOpMask | kHW2DMTModulate2))
    {
        m_pModeOps->m_pDevice->SetTextureStageState(1, D3DTSS_COLOROP, ((flags >> 10) & 3) + D3DTOP_MODULATE);
        m_pModeOps->m_pDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, (flags & kHW2DMTModulate2) ? D3DTOP_DISABLE : D3DTOP_MODULATE);
    }

    if (changed & kHW2DFiltered)
    {
        DWORD filter = (flags & kHW2DFiltered) ? D3DTEXF_LINEAR : D3DTEXF_POINT;
        m_pModeOps->m_pDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, filter);
        m_pModeOps->m_pDevice->SetSamplerState(0, D3DSAMP_MINFILTER, filter);
    }
    if (changed & kHW2DWrap)
    {
        DWORD address = (flags & kHW2DWrap) ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP;
        m_pModeOps->m_pDevice->SetSamplerState(0, D3DSAMP_ADDRESSU, address);
        m_pModeOps->m_pDevice->SetSamplerState(0, D3DSAMP_ADDRESSV, address);
    }
    if ((changed & kHW2DPolygon) && !(changed & (kHW2DBlendMask | kHW2DAlphaTest)))
    {
        DWORD ref = ((flags & kHW2DPolygon) && (flags & kHW2DAlphaTest) && flags != kHW2DBlendAdd) ? 0x7f : 0;
        m_pModeOps->m_pDevice->SetRenderState(D3DRS_ALPHAREF, ref);
    }
}

BOOL cD3DHW2DCache::Begin(uint flags)
{
    if (!m_bActive)
    {
        IDirect3DSurface9 * pTarget;
        if (m_pModeOps->m_pMSAASurface)
        {
            pTarget = m_pModeOps->m_pMSAASurface;
            pTarget->AddRef();
        }
        else if (FAILED(m_pModeOps->m_pSecondaryTexture->GetSurfaceLevel(0, &pTarget)))
            return FALSE;

        m_pModeOps->m_pDevice->GetRenderTarget(0, &m_pSavedTarget);
        HRESULT hr = m_pModeOps->m_pDevice->SetRenderTarget(0, pTarget);
        SafeRelease(pTarget);
        if (FAILED(hr))
        {
            SafeRelease(m_pSavedTarget);
            return FALSE;
        }
        m_pModeOps->m_pDevice->GetDepthStencilSurface(&m_pSavedDepth);
        m_pModeOps->m_pDevice->SetDepthStencilSurface(m_pDepthStencil);

        Trim();
        m_nFrame++;
        m_bActive = TRUE;
        m_State = 0;
        m_pCurEntry = NULL;
        m_CurBits = 0;
        m_CurW = 0;
        m_CurH = 0;
        m_pCurEntry2 = NULL;

        m_pModeOps->m_pSavedStateBlock->Capture();
        m_pModeOps->m_pBlitStateBlock->Apply();
        m_pModeOps->m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        m_pModeOps->m_pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
        m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        m_pModeOps->m_pDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        m_pModeOps->m_pDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        m_pModeOps->m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        if ((m_pModeOps->m_ModeInfo.flags & kGrModeIsNative) && m_bFirst && m_pModeOps->m_n2DSurfMode != kD3D2DRenderTargetMSAA)
            m_pModeOps->m_pDevice->SetRenderState(D3DRS_ANTIALIASEDLINEENABLE, TRUE);
        m_pModeOps->m_pDevice->SetRenderState(D3DRS_COLORWRITEENABLE, m_bColorWrite ? 0xffffffff : 7);

        m_pCanvasBits = m_pModeOps->m_pDisplayDevice->m_pModeInfo ? m_pModeOps->m_pDisplayDevice->m_pModeInfo->vbase : HW2D_NO_CANVAS_BITS;
        m_CanvasRowBytes = grd_canvas->bm.row;
        m_Viewport.X = 0;
        m_Viewport.Y = 0;
        m_Viewport.Width = m_pModeOps->m_SecondaryDesc.Width;
        m_Viewport.Height = m_pModeOps->m_SecondaryDesc.Height;
        m_pModeOps->m_pDevice->SetViewport(&m_Viewport);

        uint zMode = m_ZMode;
        m_ZMode = !zMode;
        SetZMode(zMode);
        float zBias = m_ZBias;
        m_ZBias += 1.0;
        SetZBias(zBias);

        if (g_pDev2dDisplayDevice)
            g_pDev2dDisplayDevice->SetMonitor((tGrDispBits **) &m_pCanvasBits, (ushort *) &m_CanvasRowBytes, kGrDispPtrMonitorOn);
        if (!(m_pModeOps->m_fState & kD3D2DDirty))
            m_pModeOps->m_pDevice->BeginScene();
    }
    SetViewport();
    SetState(flags);
    return TRUE;
}

void cD3DHW2DCache::EndCanvas(grs_canvas *)
{
    Flush();
}

BOOL cD3DHW2DCache::Flush()
{
    if (!m_bActive)
        return FALSE;

    FlushQuads();
    m_bActive = FALSE;
    if (g_pDev2dDisplayDevice)
        g_pDev2dDisplayDevice->SetMonitor((tGrDispBits **) &m_pCanvasBits, NULL, kGrDispPtrMonitorOff);
    m_pModeOps->m_pSavedStateBlock->Apply();
    if (!(m_pModeOps->m_fState & kD3D2DDirty))
        m_pModeOps->m_pDevice->EndScene();
    m_pModeOps->m_pDevice->SetRenderTarget(0, m_pSavedTarget);
    m_pModeOps->m_pDevice->SetDepthStencilSurface(m_pSavedDepth);
    SafeRelease(m_pSavedTarget);
    SafeRelease(m_pSavedDepth);
    return TRUE;
}

void cD3DHW2DCache::BeginCanvas(grs_canvas *)
{
    Begin(m_State);
}

STDMETHODIMP_(D3DCOLOR) cD3DHW2DCache::GetPixel(int, int)
{
    return 0;
}

STDMETHODIMP_(D3DCOLOR) cD3DHW2DCache::GetBitmapPixel(grs_bitmap *, int, int)
{
    return 0;
}

BOOL cD3DHW2DCache::CreateDepthStencil()
{
    D3DFORMAT fmt = m_pModeOps->FindDepthStencilFormat(m_pModeOps->m_SecondaryDesc.Format);
    cD3DModeOps * pOps = m_pModeOps;

    pOps->m_pDevice->CreateDepthStencilSurface(pOps->m_nTexWidth, pOps->m_nTexHeight, fmt,
                                               pOps->m_SecondaryDesc.MultiSampleType,
                                               pOps->m_SecondaryDesc.MultiSampleQuality, FALSE, &m_pDepthStencil, NULL);
    if (m_pDepthStencil)
    {
        m_bStencil = (fmt == D3DFMT_D24S8 || fmt == D3DFMT_D24X4S4 || fmt == D3DFMT_D15S1);
        m_pModeOps->m_pDevice->SetDepthStencilSurface(m_pDepthStencil);
        float zBias = m_ZBias;
        m_ZBias += 1.0;
        SetZBias(zBias);
        return TRUE;
    }
    return FALSE;
}

///////////////////////////////////////

void cD3DHW2DCache::SetQuad(int x0, int y0, int x1, int y1, D3DCOLOR color)
{
    float left = (float)(int)(x0 + m_Viewport.X) - m_pModeOps->m_fTexelOffsetX;
    float top = (float)(int)(y0 + m_Viewport.Y) - m_pModeOps->m_fTexelOffsetY;
    float right = (float)(int)(x1 + m_Viewport.X) - m_pModeOps->m_fTexelOffsetX;
    float bottom = (float)(int)(y1 + m_Viewport.Y) - m_pModeOps->m_fTexelOffsetY;

    for (int i = 0; i < 4; i++)
        m_Quad[i].color = color;

    m_Quad[0].x = left;
    m_Quad[0].y = top;
    m_Quad[1].x = right;
    m_Quad[1].y = top;
    m_Quad[2].x = right;
    m_Quad[2].y = bottom;
    m_Quad[3].x = left;
    m_Quad[3].y = bottom;
}

void cD3DHW2DCache::SetLine(int x0, int y0, int x1, int y1, D3DCOLOR color)
{
    float fx0 = (float)(int)(m_Viewport.X + x0);
    float fy0 = (float)(int)(m_Viewport.Y + y0);
    float fx1 = (float)(int)(m_Viewport.X + x1);
    float fy1 = (float)(int)(m_Viewport.Y + y1);
    int dx = (int)(fx1 - fx0);
    if (dx < 0)
        dx = -dx;
    int dy = (int)(fy1 - fy0);
    if (dy < 0)
        dy = -dy;

    m_Quad[0].color = color;
    m_Quad[1].color = color;
    m_Quad[2].color = color;
    m_Quad[3].color = color;

    if (dy > dx)
    {
        if (fy0 > fy1)
        {
            m_Quad[0].x = fx1;
            m_Quad[0].y = fy1;
            m_Quad[1].x = fx1 + 1;
            m_Quad[1].y = fy1;
            m_Quad[2].x = fx0 + 1;
            m_Quad[2].y = fy0;
            m_Quad[3].x = fx0;
            m_Quad[3].y = fy0;
        }
        else
        {
            m_Quad[0].x = fx0;
            m_Quad[0].y = fy0;
            m_Quad[1].x = fx0 + 1;
            m_Quad[1].y = fy0;
            m_Quad[2].x = fx1 + 1;
            m_Quad[2].y = fy1;
            m_Quad[3].x = fx1;
            m_Quad[3].y = fy1;
        }
    }
    else
    {
        if (fx0 > fx1)
        {
            m_Quad[0].x = fx1;
            m_Quad[0].y = fy1 + 0.5;
            m_Quad[1].x = fx1;
            m_Quad[1].y = fy1 - 0.5;
            m_Quad[2].x = fx0;
            m_Quad[2].y = fy0 - 0.5;
            m_Quad[3].x = fx0;
            m_Quad[3].y = fy0 + 0.5;
        }
        else
        {
            m_Quad[0].x = fx0;
            m_Quad[0].y = fy0 + 0.5;
            m_Quad[1].x = fx0;
            m_Quad[1].y = fy0 - 0.5;
            m_Quad[2].x = fx1;
            m_Quad[2].y = fy1 - 0.5;
            m_Quad[3].x = fx1;
            m_Quad[3].y = fy1 + 0.5;
        }
    }
}

STDMETHODIMP_(void) cD3DHW2DCache::ColorFill(int x0, int y0, int x1, int y1, D3DCOLOR color)
{
    if (!Begin(kHW2DBlendAlpha + 2))
        return;
    FlushQuads();

    RECT rect;
    rect.left = m_Viewport.X + x0;
    rect.top = m_Viewport.Y + y0;
    rect.right = m_Viewport.X + x1;
    rect.bottom = m_Viewport.Y + y1;
    if (m_pModeOps->m_pMSAASurface)
    {
        m_pModeOps->m_pDevice->ColorFill(m_pModeOps->m_pMSAASurface, &rect, color);
        return;
    }
    IDirect3DSurface9 * pSurf;
    if (SUCCEEDED(m_pModeOps->m_pSecondaryTexture->GetSurfaceLevel(0, &pSurf)))
    {
        m_pModeOps->m_pDevice->ColorFill(pSurf, &rect, color);
        SafeRelease(pSurf);
    }
}

STDMETHODIMP_(void) cD3DHW2DCache::ClearDepth(int x0, int y0, int x1, int y1)
{
    if (!m_pDepthStencil)
        return;
    FlushQuads();

    D3DRECT rect;
    if (x1 > x0 && y1 > y0)
    {
        rect.x1 = x0;
        rect.y1 = y0;
        rect.x2 = x1;
        rect.y2 = y1;
    }
    else
    {
        int x, y;
        GetCanvasOrigin(&x, &y);
        rect.x1 = x;
        rect.y1 = y;
        rect.x2 = grd_canvas->bm.w + x;
        rect.y2 = grd_canvas->bm.h + y;
    }
    m_pModeOps->m_pDevice->Clear(1, &rect, (m_bStencil ? D3DCLEAR_STENCIL : 0) | D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
}

STDMETHODIMP_(void) cD3DHW2DCache::FillRect(int x0, int y0, int x1, int y1, D3DCOLOR color, uint flags)
{
    if (!Begin(flags))
        return;
    FlushQuads();
    SetQuad(x0, y0, x1, y1, color);
    m_pModeOps->m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, m_Quad, sizeof(sHW2DVertex));
}

STDMETHODIMP_(void) cD3DHW2DCache::DrawLine(int x0, int y0, int x1, int y1, D3DCOLOR color, uint flags)
{
    if (!Begin(flags))
        return;
    if (x0 != x1 && y0 != y1)
        SetLine(x0, y0, x1, y1, color);
    else
        SetQuad(x0, y0, x1 + 1, y1 + 1, color);
    AddLineQuad();
}

STDMETHODIMP_(void) cD3DHW2DCache::DrawPixel(int x, int y, D3DCOLOR color, uint flags)
{
    if (!Begin(flags))
        return;
    FlushQuads();
    SetQuad(x, y, x + 1, y + 1, color);
    m_pModeOps->m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, m_Quad, sizeof(sHW2DVertex));
}

STDMETHODIMP_(void) cD3DHW2DCache::Blit(grs_bitmap * pBm, int x, int y, uint flags)
{
    if (pBm)
        ScaleBlit(pBm, x, y, pBm->w, pBm->h, flags);
}

STDMETHODIMP_(void) cD3DHW2DCache::ScaleBlit(grs_bitmap * pBm, int x, int y, int w, int h, uint flags)
{
    sHW2DEntry * pEntry = cD3DHW2DCache::Cache(pBm);
    if (!pEntry)
        return;

    flags |= (!(pBm->flags & BMF_TRANS) && (pBm->flags & 0xf00) != 0x600 && !(pEntry->flags & kHW2DEntryFont))
        ? kHW2DTextured
        : (g_HW2DBilinear ? kHW2DBlendAdd : 0) | kHW2DAlphaTest;
    if ((pEntry->flags & kHW2DEntryAlpha) || pBm->type == BMT_MONO)
        flags |= kHW2DAlphaTexture;
    if (pBm->w != w || pBm->h != h)
        flags |= kHW2DFiltered;

    if (!Begin(flags))
        return;
    SetTextureCoords(pEntry, pBm);
    if (pEntry->flags & kHW2DEntryAlpha)
        SetQuad(x, y, x + w, y + h, GR_565_TO_8888((ulong)grd_canvas->gc.fcolor));
    else
        SetQuad(x, y, x + w, y + h, 0xFFFFFFFF);
    AddQuad();
}

static __forceinline int EllipseSegments(int rx, int ry)
{
    int n = (int)((rx > ry ? rx : ry) * 2.0 * 3.14159265 / 10.0 + 0.5);
    if (n < 8)
        return 8;
    if (n > 64)
        return 64;
    return (n + 1) & ~1;
}

STDMETHODIMP_(void) cD3DHW2DCache::DrawEllipse(int x, int y, int rx, int ry, D3DCOLOR color, uint flags)
{
    sHW2DVertex verts[65];
    int n;
    int i;

    if (!Begin(flags))
        return;
    FlushQuads();

    n = EllipseSegments(rx, ry);
    double dx = rx;
    double dy = ry;
    double cx = (double)(m_Viewport.X + x);
    double cy = (double)(m_Viewport.Y + y);
    double step = 1.0 / n * 6.283185307179586;
    sHW2DVertex * pV = verts;
    for (i = 0; i <= n / 2; i++, pV++)
    {
        double a = i * step;
        pV->x = (float)(floor(sin(a) * dx + 0.5) + cx);
        pV->y = (float)(cos(a) * dy + cy);
        pV->z = 1.0f;
        pV->rhw = 1.0f;
        pV->color = color;
    }
    for (; i < n; i++, pV++)
    {
        pV->x = (float)(cx + cx - pV[2 * (n / 2) - 2 * i].x);
        pV->y = pV[2 * (n / 2) - 2 * i].y;
        pV->z = 1.0f;
        pV->rhw = 1.0f;
        pV->color = color;
    }
    *pV = verts[0];
    m_pModeOps->m_pDevice->DrawPrimitiveUP(D3DPT_LINESTRIP, n, verts, sizeof(sHW2DVertex));
}

STDMETHODIMP_(void) cD3DHW2DCache::FillEllipse(int x, int y, int rx, int ry, D3DCOLOR color, uint flags)
{
    sHW2DVertex verts[65];
    int n;
    int i;

    if (!Begin(m_State))
        return;
    FlushQuads();

    n = EllipseSegments(rx, ry);
    float cx = (double)(m_Viewport.X + x) - m_pModeOps->m_fTexelOffsetX;
    float cy = (double)(m_Viewport.Y + y) - m_pModeOps->m_fTexelOffsetY;
    double inv = 1.0 / n;
    sHW2DVertex * pV = verts;
    for (i = 0; i <= n / 2; i++, pV++)
    {
        double a = i * (6.283185307179586 * inv);
        pV->x = (float)(floor(sin(a) * rx + 0.5) + cx);
        pV->y = (float)(cos(a) * ry + cy);
        pV->z = 1.0f;
        pV->rhw = 1.0f;
        pV->color = color;
    }
    for (; i < n; i++, pV++)
    {
        pV->x = (float)(cx + cx - pV[2 * (n / 2) - 2 * i].x);
        pV->y = pV[2 * (n / 2) - 2 * i].y;
        pV->z = 1.0f;
        pV->rhw = 1.0f;
        pV->color = color;
    }
    m_pModeOps->m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, n - 2, verts, sizeof(sHW2DVertex));
}

STDMETHODIMP_(void) cD3DHW2DCache::DrawPoly(grs_bitmap * pBm, sHW2DVertex * pVerts, int n, uint flags)
{
    if (n <= 0)
        return;
    if (n > HW2D_MAX_POLY_VERTS)
        n = HW2D_MAX_POLY_VERTS;

    if (pBm)
    {
        sHW2DEntry * pEntry = CacheExact(pBm);
        if (!pEntry)
            return;
        BOOL bTrans = (pBm->flags & BMF_TRANS) || (pBm->flags & 0xf00) == 0x600;
        flags |= (bTrans ? kHW2DAlphaTest : kHW2DTextured) | g_HW2DBilinear | kHW2DDiffuse | kHW2DPolygon;
        if (pBm->type == BMT_MONO)
            flags |= kHW2DAlphaTexture;
        if (!Begin(flags))
            return;
        SetTexture(pEntry);
    }
    else
    {
        if (!Begin((flags & kHW2DBlendMask) | kHW2DPolygon))
            return;
    }

    if (n >= 3)
    {
        AddFan(pVerts, n);
        return;
    }

    FlushQuads();
    double dx = (double) m_Viewport.X - m_pModeOps->m_fTexelOffsetX;
    double dy = (double) m_Viewport.Y - m_pModeOps->m_fTexelOffsetY;
    sHW2DVertex * pOut = (sHW2DVertex *) g_HW2DPolyVerts;
    for (int i = 0; i < n; i++)
    {
        *pOut = *pVerts++;
        pOut->x += dx;
        pOut->y += dy;
        pOut++;
    }
    if (n > 2)
        m_pModeOps->m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, n - 2, g_HW2DPolyVerts, sizeof(sHW2DVertex));
    else if (n == 2)
        m_pModeOps->m_pDevice->DrawPrimitiveUP(D3DPT_LINELIST, 1, g_HW2DPolyVerts, sizeof(sHW2DVertex));
    else
        m_pModeOps->m_pDevice->DrawPrimitiveUP(D3DPT_POINTLIST, 1, g_HW2DPolyVerts, sizeof(sHW2DVertex));
}

STDMETHODIMP_(void) cD3DHW2DCache::DrawPolyMT(grs_bitmap * pBm, grs_bitmap * pBm2, sHW2DVertex2 * pVerts, int n,
                                              uint mtOp, uint flags)
{
    if (n <= 0)
        return;
    if (n > HW2D_MAX_POLY_VERTS)
        n = HW2D_MAX_POLY_VERTS;

    sHW2DEntry * pEntry = CacheExact(pBm);
    if (!pEntry)
        return;
    sHW2DEntry * pEntry2 = CacheExact(pBm2);

    BOOL bTrans = (pBm->flags & BMF_TRANS) || (pBm->flags & 0xf00) == 0x600;
    flags |= (bTrans ? kHW2DAlphaTest : kHW2DTextured) | ((mtOp & 7) << 10) | g_HW2DBilinear | kHW2DMultiTex | kHW2DDiffuse | kHW2DPolygon;
    if (pBm->type == BMT_MONO)
        flags |= kHW2DAlphaTexture;
    if (!Begin(flags))
        return;

    FlushQuads();
    SetTexture(pEntry);
    SetTexture2(pEntry2);

    double dx = (double) m_Viewport.X - m_pModeOps->m_fTexelOffsetX;
    double dy = (double) m_Viewport.Y - m_pModeOps->m_fTexelOffsetY;
    sHW2DVertex2 * pOut = g_HW2DPolyVerts;
    for (int i = 0; i < n; i++)
    {
        *pOut = *pVerts++;
        pOut->x += dx;
        pOut->y += dy;
        pOut++;
    }
    if (n > 2)
        m_pModeOps->m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, n - 2, g_HW2DPolyVerts, sizeof(sHW2DVertex2));
    else if (n == 2)
        m_pModeOps->m_pDevice->DrawPrimitiveUP(D3DPT_LINELIST, 1, g_HW2DPolyVerts, sizeof(sHW2DVertex2));
    else
        m_pModeOps->m_pDevice->DrawPrimitiveUP(D3DPT_POINTLIST, 1, g_HW2DPolyVerts, sizeof(sHW2DVertex2));
}

///////////////////////////////////////

STDMETHODIMP_(BOOL) cD3DHW2DCache::SetBilinear(BOOL bOn)
{
    BOOL bWas = g_HW2DBilinear != 0;
    g_HW2DBilinear = bOn ? kHW2DBilinear : 0;
    return bWas;
}

STDMETHODIMP_(uint) cD3DHW2DCache::SetZMode(uint mode)
{
    uint old = m_ZMode;
    D3DMATRIX mat;

    if (old == mode)
        return mode;
    m_ZMode = mode;
    if (!m_bActive)
        return old;

    FlushQuads();
    if (mode)
    {
        if (!m_pDepthStencil && !CreateDepthStencil())
            return 0;
        m_pModeOps->m_pDevice->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
        m_pModeOps->m_pDevice->SetRenderState(D3DRS_ZWRITEENABLE, mode & 1);
        m_pModeOps->m_pDevice->SetRenderState(D3DRS_ZFUNC, (mode & 2) ? D3DCMP_LESSEQUAL : D3DCMP_ALWAYS);
        if (!old)
        {
            mat._12 = mat._13 = mat._14 = 0.0f;
            mat._34 = mat._22 = mat._11 = 1.0f;
            mat._21 = mat._23 = mat._24 = 0.0f;
            mat._31 = mat._32 = 0.0f;
            mat._44 = mat._41 = mat._42 = 0.0f;
            double q = r3d_hw2d_zfar / (r3d_hw2d_zfar - r3d_hw2d_znear);
            mat._33 = q;
            mat._43 = -(r3d_hw2d_znear * q);
            m_pModeOps->m_pDevice->SetTransform(D3DTS_PROJECTION, &mat);
        }
    }
    else if (m_pDepthStencil)
    {
        m_pModeOps->m_pDevice->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
        m_pModeOps->m_pDevice->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        m_pModeOps->m_pDevice->SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
        if (old)
        {
            mat._12 = mat._13 = mat._14 = 0.0f;
            mat._11 = mat._22 = mat._33 = mat._44 = 1.0f;
            mat._21 = mat._23 = mat._24 = 0.0f;
            mat._31 = mat._32 = mat._34 = 0.0f;
            mat._41 = mat._42 = mat._43 = 0.0f;
            m_pModeOps->m_pDevice->SetTransform(D3DTS_PROJECTION, &mat);
        }
    }
    return old;
}

STDMETHODIMP_(double) cD3DHW2DCache::SetZBias(double bias)
{
    if (m_ZBias == bias)
        return bias;
    double old = m_ZBias;
    m_ZBias = bias;
    if (m_bActive && m_pDepthStencil)
    {
        FlushQuads();
        float fBias = (float) bias;
        m_pModeOps->m_pDevice->SetRenderState(D3DRS_DEPTHBIAS, *(DWORD *) &fBias);
    }
    return old;
}

STDMETHODIMP_(BOOL) cD3DHW2DCache::SetColorWrite(BOOL bOn)
{
    BOOL old = m_bColorWrite;
    if (old == (bOn != 0))
        return bOn;
    m_bColorWrite = (bOn != 0);
    if (m_bActive)
    {
        FlushQuads();
        m_pModeOps->m_pDevice->SetRenderState(D3DRS_COLORWRITEENABLE, bOn ? 0xffffffff : 7);
    }
    return old;
}

///////////////////////////////////////

STDMETHODIMP_(void) cD3DHW2DCache::CopyFromScreen(grs_bitmap * pBm, int x, int y)
{
    FlushQuads();

    sHW2DEntry * pEntry = NULL;
    if (pBm)
    {
        for (pEntry = m_pEntries; pEntry; pEntry = pEntry->pNext)
        {
            if (pEntry->pBitmap != pBm)
                continue;
            Touch(pEntry);
            if (pEntry->pTexture[0] && pEntry->pBitmap->w == pEntry->w && pEntry->pBitmap->h == pEntry->h &&
                (pEntry->flags & kHW2DEntryUploaded))
            {
                pEntry->flags ^= kHW2DEntryFlip;
                if (pEntry->pBits != pBm->bits)
                {
                    uchar * pOld = pEntry->pBits;
                    pEntry->pBits = pBm->bits;
                    pEntry->pEnd = pBm->bits + (pEntry->pEnd - pOld);
                }
                break;
            }
            FreeEntry(pEntry);
            pEntry = NULL;
            break;
        }
    }
    if (!pEntry)
    {
        pEntry = new sHW2DEntry;
        NewEntry(pEntry, pBm, BitmapEnd(pBm), kHW2DEntryUploaded | kHW2DEntryLocked);
        pEntry->nBytes = (D3DFormatBitDepth(m_pModeOps->m_SecondaryDesc.Format) >> 3) * pBm->h * pBm->w;
        Link(pEntry);
        m_nFree--;
        m_nBytes -= pEntry->nBytes;
    }

    int iTex = pEntry->flags & kHW2DEntryFlip;
    if (!pEntry->pTexture[iTex])
    {
        m_pModeOps->m_pDevice->CreateTexture(pEntry->w, pEntry->h, 1, D3DUSAGE_RENDERTARGET,
                                             m_pModeOps->m_SecondaryDesc.Format, D3DPOOL_DEFAULT,
                                             &pEntry->pTexture[iTex], NULL);
        if (iTex)
        {
            if (!(pEntry->flags & kHW2DEntryLocked))
                m_nBytes += pEntry->nBytes;
            pEntry->nBytes <<= 1;
        }
    }
    if (pEntry->pTexture[iTex])
    {
        if (!(pEntry->flags & kHW2DEntryLocked))
        {
            pEntry->flags |= kHW2DEntryLocked;
            m_nFree--;
            m_nBytes -= pEntry->nBytes;
        }
        pEntry->flags &= ~kHW2DEntryStale;
        *(ushort *) &pBm->exflags |= 4;

        if (m_bActive)
            m_pModeOps->m_pDevice->EndScene();

        IDirect3DSurface9 * pSrc = m_pModeOps->m_pMSAASurface;
        if (pSrc)
            pSrc->AddRef();
        else
            m_pModeOps->m_pSecondaryTexture->GetSurfaceLevel(0, &pSrc);
        if (pSrc)
        {
            if (m_bActive && pEntry == m_pCurEntry)
                SetTextureCoords(NULL, NULL);
            IDirect3DSurface9 * pDest;
            if (SUCCEEDED(pEntry->pTexture[iTex]->GetSurfaceLevel(0, &pDest)))
            {
                int ox, oy;
                GetCanvasOrigin(&ox, &oy);
                RECT src, dst;
                dst.left = 0;
                dst.top = 0;
                dst.right = pBm->w;
                dst.bottom = pBm->h;
                src.left = x + ox;
                src.top = y + oy;
                src.right = src.left + pBm->w;
                src.bottom = src.top + pBm->h;
                int maxW = m_pModeOps->m_SecondaryDesc.Width;
                int maxH = m_pModeOps->m_SecondaryDesc.Height;
                if (src.left < 0)
                {
                    dst.left = -src.left;
                    src.left = 0;
                }
                if (src.top < 0)
                {
                    dst.top = -src.top;
                    src.top = 0;
                }
                if (src.right > maxW)
                {
                    dst.right += maxW - src.right;
                    src.right = maxW;
                }
                if (src.bottom > maxH)
                {
                    dst.bottom += maxH - src.bottom;
                    src.bottom = maxH;
                }
                if (src.top < src.bottom && src.left < src.right)
                    m_pModeOps->m_pDevice->StretchRect(pSrc, &src, pDest, &dst, D3DTEXF_POINT);
                SafeRelease(pDest);
            }
            SafeRelease(pSrc);
        }
    }
    if (m_bActive)
        m_pModeOps->m_pDevice->BeginScene();
}

STDMETHODIMP_(void) cD3DHW2DCache::MakeTarget(grs_bitmap * pBm)
{
    FlushQuads();

    sHW2DEntry * pEntry = NULL;
    if (pBm)
    {
        for (pEntry = m_pEntries; pEntry; pEntry = pEntry->pNext)
        {
            if (pEntry->pBitmap != pBm)
                continue;
            Touch(pEntry);
            if ((pEntry->flags & kHW2DEntryTarget) && pEntry->w == pBm->w && pEntry->h == pBm->h)
            {
                pEntry->flags ^= kHW2DEntryFlip;
                if ((pEntry->flags & kHW2DEntryFlip) && !pEntry->pTexture[1])
                {
                    if (!(pEntry->flags & kHW2DEntryLocked))
                        m_nBytes += pEntry->nBytes;
                    pEntry->nBytes <<= 1;
                }
                goto have_entry;
            }
            FreeEntry(pEntry);
            break;
        }
    }
    pEntry = new sHW2DEntry;
    NewEntry(pEntry, pBm, BitmapEnd(pBm), kHW2DEntryTarget);
    Link(pEntry);

have_entry:
    *(ushort *) &pBm->exflags |= 4;
    pEntry->flags &= ~(kHW2DEntryDirty | kHW2DEntryStale);
    D8_CreateBitmapTexture(m_pModeOps->m_pDevice, &pEntry->pTexture[pEntry->flags & kHW2DEntryFlip], 2, pBm);
}

STDMETHODIMP_(BOOL) cD3DHW2DCache::ReadBack(grs_bitmap * pSrc, grs_bitmap * pDest)
{
    if (!pSrc || !pDest || pDest->type != BMT_FLAT32)
        return FALSE;
    sHW2DEntry * pEntry = CacheExact(pSrc);
    if (!pEntry || !Begin(kHW2DTextured | kHW2DFiltered))
        return FALSE;
    FlushQuads();

    IDirect3DSurface9 * pTarget = m_pReadSurface;
    if (pTarget && (m_ReadW != pDest->w || m_ReadH != pDest->h))
    {
        SafeRelease(m_pReadSurface);
        pTarget = NULL;
    }
    if (!pTarget)
    {
        m_ReadW = pDest->w;
        m_ReadH = pDest->h;
        if (FAILED(m_pModeOps->m_pDevice->CreateRenderTarget(m_ReadW, m_ReadH, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, TRUE,
                                            &m_pReadSurface, NULL)))
            return FALSE;
    }

    BOOL bResult = FALSE;
    IDirect3DSurface9 * pOldTarget = NULL;
    IDirect3DSurface9 * pOldDepth = NULL;
    m_pModeOps->m_pDevice->GetRenderTarget(0, &pOldTarget);
    m_pModeOps->m_pDevice->GetDepthStencilSurface(&pOldDepth);
    if (SUCCEEDED(m_pModeOps->m_pDevice->SetRenderTarget(0, m_pReadSurface)))
    {
        m_pModeOps->m_pDevice->SetDepthStencilSurface(NULL);
        D3DVIEWPORT9 vp = { 0, 0, (DWORD) pDest->w, (DWORD) pDest->h, 0.0f, 1.0f };
        m_pModeOps->m_pDevice->SetViewport(&vp);
        SetTextureCoords(pEntry, pSrc);
        SetQuad(0, 0, pDest->w, pDest->h, 0xFFFFFFFF);
        m_pModeOps->m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, m_Quad, sizeof(sHW2DVertex));
        m_pModeOps->m_pDevice->SetRenderTarget(0, pOldTarget);
        m_pModeOps->m_pDevice->SetDepthStencilSurface(pOldDepth);
        m_pModeOps->m_pDevice->SetViewport(&m_Viewport);

        D3DLOCKED_RECT lr;
        if (SUCCEEDED(m_pReadSurface->LockRect(&lr, NULL, D3DLOCK_READONLY)))
        {
            uchar * pDst = pDest->bits;
            uchar * pRow = (uchar *) lr.pBits;
            for (int y = 0; y < pDest->h; y++)
            {
                memcpy(pDst, pRow, pDest->w * 4);
                pDst += pDest->row;
                pRow += lr.Pitch;
            }
            m_pReadSurface->UnlockRect();
            bResult = TRUE;
        }
    }
    SafeRelease(pOldDepth);
    SafeRelease(pOldTarget);
    return bResult;
}

///////////////////////////////////////

cD3DLost2DCache::cD3DLost2DCache()
{
    if (!g_pHW2D)
        g_pHW2D = this;
}

cD3DLost2DCache::~cD3DLost2DCache()
{
    if (g_pHW2D == this)
        g_pHW2D = NULL;
}

STDMETHODIMP cD3DLost2DCache::QueryInterface(REFIID id, void ** ppI)
{
    if (id == IID_IHW2DRenderer || id == IID_IUnknown)
    {
        *ppI = this;
        return S_OK;
    }
    return E_FAIL;
}

STDMETHODIMP_(ULONG) cD3DLost2DCache::AddRef()
{
    return 1;
}

STDMETHODIMP_(ULONG) cD3DLost2DCache::Release()
{
    return 1;
}
