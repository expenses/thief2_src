#include <windows.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <lg.h>
#include <lglog.h>
#include <lg_file.h>
#include <config.h>

#include <comtools.h>
#include <aggmemb.h>
#include <appagg.h>
#include <dispapi.h>
#include <recapi.h>
#include <wappapi.h>
#include <wdispapi.h>
#include <movieapi.h>
#include <lgsound.h>

extern "C"
{
#include <2d.h>
#include <grdev.h>
#include <mouse.h>
#include <kb.h>
#include <kbcook.h>
#include <keydefs.h>
}
#include <hw2dapi.h>

EXTERN RECT g_rcUIScaleView;
EXTERN BOOL g_bUIScaleMode;
EXTERN BOOL g_bUIScaleView;
EXTERN BOOL g_bUIScaleDrawn;
EXTERN BOOL SFXInit(void);
EXTERN void SFXClose(void);
EXTERN ISndMixer *SFX_GetMixer(void);
EXTERN void ScrnStartFrame(void);
EXTERN void ScrnEndFrame(void);
EXTERN int g_nVSyncMode;
EXTERN void SubtitlesFrame(void);
EXTERN void SubtitlesUpdate(uint time);
EXTERN void SubtitlesClear(void);
EXTERN void SubtitlesSetMovieMode(BOOL bMovie);
EXTERN int SubtitleStart(BOOL b3D, const char *pName, ISndSample *pSample, int dist, int *pId);
EXTERN IHW2DRenderer *g_pHW2D;
EXTERN IDisplayDevice *g_pDev2dDisplayDevice;
EXTERN BOOL gdd_active;
EXTERN grs_canvas *_draw_canv;
EXTERN BOOL _in_frame;

#define LGVID_MAX_FRAMES 8
#define BMF_RGB_MASK 0xf00
#define BMEF_LGVIDFRAME 0x08

struct sLGVidScreenInfo
{
   int  w;
   int  h;
   int  bpp;
   ulong red;
   ulong green;
   ulong blue;
   BOOL bUIScaleView;
   RECT rcUIScaleView;
};


class cLGVidHost
{
public:
   cLGVidHost(IMoviePlayer1 *pPlayer);

   STDMETHOD_(BOOL, ConfigGet)(const char *pszVar, char *pBuf, int nBufSize);
   STDMETHOD_(void, Log)(const char *pszMsg);
   STDMETHOD_(LGFILE *, FileOpen)(const char *pszName);
   STDMETHOD_(int, FileClose)(LGFILE *f);
   STDMETHOD_(long, FileLength)(LGFILE *f);
   STDMETHOD_(size_t, FileRead)(LGFILE *f, void *pBuf, size_t nBytes);
   STDMETHOD_(int, FileSeek)(LGFILE *f, long offset, int origin);
   STDMETHOD_(BOOL, SoundOpen)(int nRate, int nChannels, int nBufLen);
   STDMETHOD_(int, SoundFill)(uchar *pData, int nBytes);
   STDMETHOD_(void, GetScreenInfo)(sLGVidScreenInfo *pInfo);
   STDMETHOD_(grs_bitmap *, AllocFrame)();
   STDMETHOD_(BOOL, GetFrameBits)(grs_bitmap *bm, void **pBits);
   STDMETHOD_(void, SetSoundVolume)(int vol);
   STDMETHOD_(void, DrawFrame)(grs_bitmap *bm);
   STDMETHOD_(void, Present)();
   STDMETHOD_(void, DiscardFrames)();
   STDMETHOD_(void, Close)();

   BOOL AllocSubtitleFrame();

   sLGVidScreenInfo m_info;
   ISndSample      *m_pSample;
   int              m_nFrames;
   grs_bitmap      *m_pFrames[LGVID_MAX_FRAMES];
   grs_bitmap      *m_pSubFrame;
   BOOL             m_bSubFrameDirty;
   BOOL             m_bPresent;
   BOOL             m_bOwnSFX;
   int              m_nSavedVolume;
   uchar           *m_pSoundData;
   int              m_nSoundOffset;
   IDisplayDevice  *m_pDisplayDevice;
   IMoviePlayer1   *m_pPlayer;
};

cLGVidHost::cLGVidHost(IMoviePlayer1 *pPlayer)
{
   m_pPlayer = pPlayer;
   memset(&m_info, 0, sizeof(m_info));
   m_pSample = NULL;
   m_nFrames = 0;
   memset(m_pFrames, 0, sizeof(m_pFrames));
   m_pSubFrame = NULL;
   m_bSubFrameDirty = FALSE;
   m_bPresent = FALSE;
   m_bOwnSFX = FALSE;
   m_nSavedVolume = 0;
   m_pDisplayDevice = AppGetObj(IDisplayDevice);
}

BOOL cLGVidHost::AllocSubtitleFrame()
{
   grs_bitmap *pOld = m_pSubFrame;
   if (pOld)
   {
      gr_close_bitmap(pOld);
      gr_free(pOld);
      m_pSubFrame = NULL;
   }
   m_pSubFrame = gr_alloc_bitmap(grd_canvas->bm.type, grd_canvas->bm.flags & BMF_RGB_MASK, m_info.w, m_info.h);
   m_bSubFrameDirty = FALSE;
   return m_pSubFrame != NULL;
}

STDMETHODIMP_(BOOL) cLGVidHost::ConfigGet(const char *pszVar, char *pBuf, int nBufSize)
{
   if (!pszVar || !*pszVar)
      return FALSE;
   if (pBuf && nBufSize > 0)
      return config_get_raw(pszVar, pBuf, nBufSize);
   return config_is_defined(pszVar);
}

STDMETHODIMP_(void) cLGVidHost::Log(const char *pszMsg)
{
   if (pszMsg && (LogGetOptions() & kLogToAll))
      LogMsg1("lgvid.dll: %s", pszMsg);
}

STDMETHODIMP_(LGFILE *) cLGVidHost::FileOpen(const char *pszName)
{
   if (pszName && *pszName)
      return lg_fopen(pszName, "rb");
   return NULL;
}

STDMETHODIMP_(int) cLGVidHost::FileClose(LGFILE *f)
{
   return lg_fclose(f);
}

STDMETHODIMP_(long) cLGVidHost::FileLength(LGFILE *f)
{
   int fd;
   if (!f)
   {
      errno = EINVAL;
      fd = -1;
   }
   else
      fd = f->id;
   return lg_filelength(fd);
}

STDMETHODIMP_(size_t) cLGVidHost::FileRead(LGFILE *f, void *pBuf, size_t nBytes)
{
   return lg_fread(pBuf, 1, nBytes, f);
}

STDMETHODIMP_(int) cLGVidHost::FileSeek(LGFILE *f, long offset, int origin)
{
   return lg_fseek(f, offset, origin);
}

static void *SoundLoad(void *pCBData, void *pDst, uint32 nBytes)
{
   cLGVidHost *pHost = (cLGVidHost *)pCBData;
   memcpy(pDst, pHost->m_pSoundData + pHost->m_nSoundOffset, nBytes);
   pHost->m_nSoundOffset += nBytes;
   return pDst;
}

static void SoundFillCB(ISndSample *pSample, void *pCBData, uint32 nBytes);

STDMETHODIMP_(BOOL) cLGVidHost::SoundOpen(int nRate, int nChannels, int nBufLen)
{
   if (m_pSample)
   {
      m_pSample->Stop();
      SafeRelease(m_pSample);
      m_pSample = NULL;
   }

   sSndAttribs attribs;
   memset(&attribs, 0, sizeof(attribs));
   attribs.dataType = kSndDataPCM;
   attribs.sampleRate = nRate;
   attribs.bitsPerSample = 16;
   attribs.nChannels = nChannels;

   ISndMixer *pMixer = SFX_GetMixer();
   if (!pMixer && !m_bOwnSFX)
   {
      int vol;
      BOOL bVol = m_pPlayer->GetVolume(&vol);
      SFXInit();
      pMixer = SFX_GetMixer();
      m_bOwnSFX = TRUE;
      if (pMixer)
      {
         m_nSavedVolume = pMixer->GetMasterVolume();
         if (bVol)
            pMixer->SetMasterVolume(vol);
      }
   }
   if (!pMixer)
   {
      if (m_bOwnSFX)
      {
         m_bOwnSFX = FALSE;
         SFXClose();
      }
      return FALSE;
   }
   pMixer->SetTimeout((uint32)-1);
   m_pSample = pMixer->CreateRawSample(kSndSampleStream, NULL, nBufLen, attribs.numSamples, &attribs);
   pMixer->Release();
   m_pSample->RegisterFillCallback(SoundFillCB, this);
   return TRUE;
}

STDMETHODIMP_(int) cLGVidHost::SoundFill(uchar *pData, int nBytes)
{
   if (!m_pSample)
      return nBytes;
   m_pSoundData = pData;
   m_nSoundOffset = 0;
   m_pSample->LoadBufferIndirect(SoundLoad, this, nBytes);
   return m_nSoundOffset;
}

STDMETHODIMP_(void) cLGVidHost::GetScreenInfo(sLGVidScreenInfo *pInfo)
{
   *pInfo = m_info;
   if (g_bUIScaleDrawn && g_bUIScaleMode && g_bUIScaleView)
   {
      pInfo->bUIScaleView = TRUE;
      pInfo->rcUIScaleView = g_rcUIScaleView;
   }
}

STDMETHODIMP_(grs_bitmap *) cLGVidHost::AllocFrame()
{
   if (m_nFrames >= LGVID_MAX_FRAMES)
      return NULL;
   grs_bitmap *bm = gr_alloc_bitmap(grd_canvas->bm.type, grd_canvas->bm.flags & BMF_RGB_MASK, m_info.w, m_info.h);
   if (!bm)
      return NULL;
   *(ushort *)&bm->exflags |= BMEF_LGVIDFRAME;
   m_pFrames[m_nFrames++] = bm;
   return bm;
}

STDMETHODIMP_(BOOL) cLGVidHost::GetFrameBits(grs_bitmap *bm, void **pBits)
{
   if (!bm)
      return FALSE;
   pBits[0] = bm->bits;
   ((int *)pBits)[1] = bm->row;
   return TRUE;
}

STDMETHODIMP_(void) cLGVidHost::SetSoundVolume(int vol)
{
}

static __forceinline void CopyBitmapBits(grs_bitmap *pDst, grs_bitmap *pSrc)
{
   int nRowBytes = pDst->w * pDst->bpp;
   if (pDst->row == nRowBytes)
      memcpy(pDst->bits, pSrc->bits, pDst->row * pDst->h);
   else
   {
      int srcRow = pSrc->row;
      int dstRow = pDst->row;
      uchar *d = pDst->bits;
      uchar *s = pSrc->bits;
      for (int y = 0; y < pDst->h; y++)
      {
         memcpy(d, s, nRowBytes);
         s += srcRow;
         d += dstRow;
      }
   }
}

STDMETHODIMP_(void) cLGVidHost::DrawFrame(grs_bitmap *bm)
{
   if (!bm)
      return;
   ScrnStartFrame();
   grs_canvas *pCanvas = grd_canvas;
   if (g_pHW2D && (pCanvas->bm.flags & BMF_RELOCATABLE))
   {
      g_pHW2D->MakeTarget(bm);
      IHW2DRenderer_Blit(g_pHW2D, bm, 0, 0, 0);
   }
   else
      CopyBitmapBits(&pCanvas->bm, bm);
   if (m_pSubFrame && m_pSubFrame != bm)
   {
      CopyBitmapBits(m_pSubFrame, bm);
      m_bSubFrameDirty = TRUE;
   }
   m_bPresent = TRUE;
}

STDMETHODIMP_(void) cLGVidHost::Present()
{
   if (!m_bPresent)
      return;
   m_bPresent = FALSE;
   SubtitlesFrame();
   ScrnEndFrame();
   if (m_pDisplayDevice->GetKind() & kDispFullScreen)
      m_pDisplayDevice->PageFlip();
}

STDMETHODIMP_(void) cLGVidHost::DiscardFrames()
{
   if (g_pHW2D && (grd_canvas->bm.flags & BMF_RELOCATABLE))
   {
      for (int i = 0; i < m_nFrames; i++)
         if (m_pFrames[i])
            g_pHW2D->MakeTarget(m_pFrames[i]);
   }
   if (m_pSample)
      m_pSample->Play();
}

static void FreeFrameBitmap(grs_bitmap *bm)
{
   if (gdd_active)
   {
      if ((bm->flags & BMF_RELOCATABLE) && g_pDev2dDisplayDevice)
         g_pDev2dDisplayDevice->SetMonitor((tGrDispBits **)bm, NULL, (eDisplayDeviceMonitorFlag)1);
      if ((bm->exflags & BMEF_HW2DCACHED) && g_pHW2D)
         g_pHW2D->Invalidate(bm);
   }
   gr_free(bm);
}

STDMETHODIMP_(void) cLGVidHost::Close()
{
   Present();
   if (m_pSample)
   {
      m_pSample->Stop();
      SafeRelease(m_pSample);
      m_pSample = NULL;
   }
   for (int i = 0; i < m_nFrames; i++)
   {
      if (m_pFrames[i])
      {
         FreeFrameBitmap(m_pFrames[i]);
         m_pFrames[i] = NULL;
      }
   }
   m_nFrames = 0;
   if (m_pSubFrame)
   {
      FreeFrameBitmap(m_pSubFrame);
      m_pSubFrame = NULL;
   }

   if (m_bOwnSFX)
   {
      ISndMixer *pMixer = SFX_GetMixer();
      if (pMixer)
      {
         pMixer->SetMasterVolume(m_nSavedVolume);
         pMixer->Release();
      }
      SFXClose();
      m_bOwnSFX = FALSE;
   }
   else
   {
      ISndMixer *pMixer = SFX_GetMixer();
      if (pMixer)
      {
         int timeout = -1;
         config_get_int("sfx_mixer_timeout", &timeout);
         pMixer->SetTimeout(timeout);
         pMixer->Release();
      }
   }
}

///////////////////////////////////////////////////////////////////////////////

struct ILGVideoDecoder
{
   virtual void __stdcall Destroy() = 0;
   virtual BOOL __stdcall Start() = 0;
   virtual BOOL __stdcall IsDone() = 0;
   virtual BOOL __stdcall IsReady() = 0;
   virtual void __stdcall Update() = 0;
   virtual void __stdcall FillAudio(uint32 nBytes) = 0;
   virtual ulong __stdcall GetTime() = 0;
};

typedef ILGVideoDecoder *(*tCreateLGVideoDecoder)(cLGVidHost *pHost, const char *pszFile);

class cLGVidMoviePlayer : public IMoviePlayer1
{
public:
   cLGVidMoviePlayer(IUnknown *pOuterUnknown, unsigned flags);
   virtual ~cLGVidMoviePlayer() {}

   DECLARE_AGGREGATION(cLGVidMoviePlayer);

   STDMETHOD_(BOOL, Open)(const char *pszName, int xOrig, int yOrig, int width, int height);
   STDMETHOD_(void, Close)();
   STDMETHOD_(BOOL, CanPlay)();
   STDMETHOD_(BOOL, Play)(int flags);
   STDMETHOD_(BOOL, Pause)();
   STDMETHOD_(BOOL, Stop)();
   STDMETHOD_(BOOL, GetVolume)(int *pOutVol);
   STDMETHOD_(BOOL, SetVolume)(int inVol);
   STDMETHOD_(eMP1State, GetState)();
   STDMETHOD_(void, SetTermKeys)(char *keylist);

   void FillAudio(uint32 nBytes) { m_pDecoder->FillAudio(nBytes); }

private:
   HRESULT Init();
   HRESULT End();
   void FreeDecoder();

   ulong                 m_flags;
   BOOL                  m_bInited;
   eMP1State             m_state;
   BOOL                  m_bSubtitles;
   unsigned              m_fCreateFlags;
   char                  m_szTermKeys[256];
   int                   m_nVolume;
   RECT                  m_rect;
   int                   m_w;
   int                   m_h;
   ILGVideoDecoder      *m_pDecoder;
   ILGVideoDecoder      *m_pDecoder2;
   cLGVidHost           *m_pHost;
   HMODULE               m_hLib;
   tCreateLGVideoDecoder m_pfnCreate;
   tCreateLGVideoDecoder m_pfnCreate2;
};

IMPLEMENT_AGGREGATION_SELF_DELETE(cLGVidMoviePlayer);

EXTERN
tResult LGAPI _MoviePlayerCreate(REFIID, void ** ppMoviePlayer, IUnknown * pOuterUnknown, REFCLSID, unsigned flags)
{
   return (new cLGVidMoviePlayer(pOuterUnknown, flags) != 0) ? NOERROR : E_FAIL;
}

cLGVidMoviePlayer::cLGVidMoviePlayer(IUnknown *pOuterUnknown, unsigned flags)
  : m_flags(0),
    m_bInited(FALSE),
    m_state(kMP1NothingOpen),
    m_bSubtitles(FALSE),
    m_fCreateFlags(flags),
    m_nVolume(0x7fffffff),
    m_pDecoder(NULL),
    m_pDecoder2(NULL),
    m_pHost(NULL),
    m_hLib(NULL),
    m_pfnCreate(NULL),
    m_pfnCreate2(NULL)
{
   sRelativeConstraint constraints[] =
   {
      {   kConstrainAfter,    &IID_IDisplayDevice },
      {   kNullConstraint,    NULL }
   };

   INIT_AGGREGATION_1( pOuterUnknown,
                       IID_IMoviePlayer1, this,
                       kPriorityLibrary,
                       constraints );
}

HRESULT cLGVidMoviePlayer::Init()
{
   m_szTermKeys[0] = 0;
   m_hLib = LoadLibrary("lgvid.dll");
   if (!m_hLib)
   {
      LogMsg("Failed to find/load lgvid.dll, no movie playback possible");
      return E_FAIL;
   }
   m_pfnCreate2 = (tCreateLGVideoDecoder)GetProcAddress(m_hLib, "CreateLGVideoDecoder2");
   if (!m_pfnCreate2)
   {
      m_pfnCreate = (tCreateLGVideoDecoder)GetProcAddress(m_hLib, "CreateLGVideoDecoder");
      if (!m_pfnCreate)
      {
         FreeLibrary(m_hLib);
         m_hLib = NULL;
         LogMsg("Invalid lgvid.dll, no movie playback possible");
         return E_FAIL;
      }
   }
   if (!m_pHost)
      m_pHost = new cLGVidHost(this);
   m_bInited = TRUE;
   return S_OK;
}

HRESULT cLGVidMoviePlayer::End()
{
   FreeDecoder();
   if (m_hLib)
   {
      FreeLibrary(m_hLib);
      m_hLib = NULL;
   }
   if (m_pHost)
   {
      delete m_pHost;
      m_pHost = NULL;
   }
   m_bInited = FALSE;
   return S_OK;
}

void cLGVidMoviePlayer::FreeDecoder()
{
   if (m_pDecoder)
   {
      m_pDecoder->Destroy();
      m_pDecoder = NULL;
      m_pDecoder2 = NULL;
   }
   if (m_pHost)
      m_pHost->Close();
   SubtitlesClear();
   SubtitlesSetMovieMode(FALSE);
}

static const char *MovieSubtitleName(const char *pszFile)
{
   static char szName[MAX_PATH];
   const char *pBack = strrchr(pszFile, '\\');
   const char *pSlash = strrchr(pszFile, '/');
   const char *pBase = pszFile;
   if (!pBack)
   {
      if (pSlash)
         pBase = pSlash + 1;
   }
   else
   {
      pBase = pBack + 1;
      if (pBack <= pSlash)
         pBase = pSlash + 1;
   }
   sprintf(szName, "movie/%s", pBase);
   char *pDot = strrchr(szName, '.');
   if (pDot)
      *pDot = 0;
   return szName;
}

STDMETHODIMP_(BOOL) cLGVidMoviePlayer::Open(const char *pszName, int xOrig, int yOrig, int width, int height)
{
   if (m_pDecoder)
   {
      m_pDecoder->Destroy();
      m_pDecoder = NULL;
      m_pDecoder2 = NULL;
   }
   if (!m_pHost)
      return FALSE;

   grs_rgb_bitmask mask;
   g_bUIScaleDrawn = FALSE;
   gr_get_screen_rgb_bitmask(&mask);
   sLGVidScreenInfo *pInfo = &m_pHost->m_info;
   pInfo->w = width;
   pInfo->h = height;
   pInfo->bpp = grd_mode_info[grd_mode].bitDepth;
   pInfo->red = mask.red;
   pInfo->green = mask.green;
   pInfo->blue = mask.blue;

   AutoAppIPtr(WinDisplayDevice);
   if (!m_bInited)
      return FALSE;

   pWinDisplayDevice->WaitForMutex();
   m_rect.left = xOrig;
   m_rect.top = yOrig;
   m_rect.right = xOrig + width - 1;
   m_w = width;
   m_h = height;
   m_rect.bottom = yOrig + height - 1;
   if (m_pfnCreate2)
      m_pDecoder2 = m_pDecoder = m_pfnCreate2(m_pHost, pszName);
   else
   {
      m_pDecoder = m_pfnCreate(m_pHost, pszName);
      m_pDecoder2 = NULL;
   }
   if (!m_pDecoder)
   {
      m_bInited = FALSE;
      return FALSE;
   }
   SubtitlesClear();
   SubtitlesSetMovieMode(TRUE);
   SubtitlesUpdate(0);
   m_bSubtitles = SubtitleStart(FALSE, MovieSubtitleName(pszName), NULL, -1, NULL) != 0;
   if (m_bSubtitles)
      m_pHost->AllocSubtitleFrame();
   m_state = kMP1Ready;
   pWinDisplayDevice->ReleaseMutex();
   return TRUE;
}

STDMETHODIMP_(void) cLGVidMoviePlayer::Close()
{
   FreeDecoder();
   m_state = kMP1NothingOpen;
}

STDMETHODIMP_(BOOL) cLGVidMoviePlayer::CanPlay()
{
   return m_state == kMP1Ready;
}

STDMETHODIMP_(BOOL) cLGVidMoviePlayer::Play(int flags)
{
   AutoAppIPtr(WinApp);
   AutoAppIPtr(Recorder);

   if (!m_bInited || !pWinApp || !m_pDecoder)
      return FALSE;

   if (!!pRecorder)
   {
      if (!(m_fCreateFlags & kMoviesWhenRecorderActive) && pRecorder->GetMode() != kRecInactive)
         return FALSE;
      pRecorder->Pause();
   }

   m_state = kMP1Playing;
   m_flags = flags;
   pWinApp->PumpEvents(kPumpAll, kPumpUntilEmpty);
   mouse_flush();
   kb_flush();

   if (!m_pDecoder->Start())
   {
      if (!!pRecorder)
         pRecorder->Resume();
      FreeDecoder();
      m_state = kMP1NothingOpen;
      m_bInited = FALSE;
      return FALSE;
   }

   m_pHost->DiscardFrames();
   int nSavedVSync = g_nVSyncMode;
   g_nVSyncMode |= 2;
   ISndMixer *pMixer = SFX_GetMixer();
   DWORD tStart = timeGetTime();
   DWORD tLast = tStart;
   int nWait;
   BOOL bDone;

   for (;;)
   {
      DWORD tNow;
      do
      {
         nWait = WAIT_TIMEOUT;
         Sleep(5);
         tNow = timeGetTime();
         if (m_pDecoder->IsReady())
         {
            nWait = 0;
            break;
         }
      } while (tNow - tLast < 100);
      tLast = tNow;

      if (pMixer)
         pMixer->Update();
      SubtitlesUpdate(m_pDecoder2 ? m_pDecoder2->GetTime() : tNow - tStart);

      bDone = FALSE;
      if (!nWait)
         m_pDecoder->Update();
      if (m_pDecoder->IsDone())
         bDone = TRUE;
      else if (m_bSubtitles && nWait && m_pHost->m_pSubFrame && m_pHost->m_bSubFrameDirty)
      {
         m_pHost->DrawFrame(m_pHost->m_pSubFrame);
         m_pHost->Present();
      }

      pWinApp->PumpEvents(kPumpAll, kPumpOne);

      lgMouseEvent mevt;
      if (mouse_look_next(&mevt) == OK)
      {
         bDone = (mevt.type & (MOUSE_LUP | MOUSE_RUP | MOUSE_CUP)) != 0;
         mouse_flush();
      }
      if (bDone)
         break;

      kbs_event key = kb_next();
      if (m_szTermKeys[0])
      {
         bool results;
         ushort cooked;
         kb_cook(key, &cooked, &results);
         int code = *(ushort *)&key & ~KB_FLAG_DOWN;
         if (!code)
            continue;
         int n = strlen(m_szTermKeys);
         for (int i = 0; i < n; i++)
            if (code == m_szTermKeys[i])
               goto done;
         if (code == KEY_PGUP)
            g_bUIScaleView = FALSE;
         else if (code == KEY_PGDN)
            g_bUIScaleView = TRUE;
      }
      else if (*(uchar *)&key != 0xff)
         break;
   }

done:
   g_nVSyncMode = nSavedVSync;
   if (pMixer)
      pMixer->Release();
   FreeDecoder();
   InvalidateRect(pWinApp->GetMainWnd(), NULL, FALSE);
   UpdateWindow(pWinApp->GetMainWnd());
   pWinApp->PumpEvents(kPumpAll, kPumpUntilEmpty);
   mouse_flush();
   kb_flush();
   if (!!pRecorder)
      pRecorder->Resume();
   return TRUE;
}

STDMETHODIMP_(BOOL) cLGVidMoviePlayer::Pause()
{
   return FALSE;
}

STDMETHODIMP_(BOOL) cLGVidMoviePlayer::Stop()
{
   FreeDecoder();
   if (m_state == kMP1Playing)
      m_state = kMP1Ready;
   return FALSE;
}

STDMETHODIMP_(BOOL) cLGVidMoviePlayer::GetVolume(int *pOutVol)
{
   ISndMixer *pMixer = SFX_GetMixer();
   if (pMixer)
   {
      *pOutVol = m_nVolume = pMixer->GetMasterVolume();
      pMixer->Release();
      return TRUE;
   }
   if (m_nVolume != 0x7fffffff)
   {
      *pOutVol = m_nVolume;
      return TRUE;
   }
   return FALSE;
}

STDMETHODIMP_(BOOL) cLGVidMoviePlayer::SetVolume(int inVol)
{
   ISndMixer *pMixer = SFX_GetMixer();
   m_nVolume = inVol;
   if (pMixer)
   {
      pMixer->SetMasterVolume(inVol);
      pMixer->Release();
   }
   return TRUE;
}

STDMETHODIMP_(eMP1State) cLGVidMoviePlayer::GetState()
{
   return m_state;
}

STDMETHODIMP_(void) cLGVidMoviePlayer::SetTermKeys(char *keylist)
{
   strncpy(m_szTermKeys, keylist, sizeof(m_szTermKeys));
   m_szTermKeys[sizeof(m_szTermKeys) - 1] = 0;
}

static void SoundFillCB(ISndSample *pSample, void *pCBData, uint32 nBytes)
{
   cLGVidHost *pHost = (cLGVidHost *)pCBData;
   if (nBytes == 0)
   {
      pHost->m_pSoundData = NULL;
      pHost->m_nSoundOffset = 0;
      pSample->LoadBufferIndirect(NULL, pHost, 0);
   }
   ((cLGVidMoviePlayer *)pHost->m_pPlayer)->FillAudio(nBytes);
}
