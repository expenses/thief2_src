#undef bool
#include <string>
#include <map>
#include <list>
#include <vector>
#include <algorithm>
#define bool sbool

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#include <windows.h>
#include <lg.h>
#include <mprintf.h>
#include <lglog.h>
#include <config.h>
#include <storeapi.h>

#include <comtools.h>
#include <appagg.h>
#include <resapi.h>
#include <resthred.h>
#include <subtitle.h>
#include <lgsound.h>
#include <hw2dapi.h>
extern "C"
{
#include <2d.h>
#include <gcompose.h>
#include <font.h>
#include <guistyle.h>
}

#define SUB_MAX_NAME 256
#define SUB_SEARCH_FLAGS 0x6000

enum eSubBlock
{
   kSubBlockFile,
   kSubBlockType,
   kSubBlockSub,
   kSubBlockMulti,
   kSubBlockSkip
};

typedef std::map<std::string, int> tSubTypeMap;

struct sSubParse
{
   char *pName;
   char *pType;
   char *pDescr;
   char *pTime;
   char *pLength;
   char *pText;
   BOOL bMulti;
   BOOL bSkip;
   ulong flags;
   ulong color;
   int maxDist;
   cSubtitle *pMulti;
   uint lastTime;
   const char *pFile;
   const char *pPath;
   IStore *pStore;
   tSubTypeMap *pHidden;
};

cSubtitleStore *g_pSubtitles;

struct sSubTiming
{
   sSubTiming() : maxCount(0), extraTime(0) {}

   int maxCount;
   int extraTime;
};

extern "C" ISearchPath *gContextPath;

extern "C" BOOL g_bSubtitles = FALSE;
static IRes *g_pSubFont;

static std::string ConfigString(const std::string &var, const std::string &def)
{
   char *pVal = NULL;
   int cnt = 1;

   if (!config_get_value(var.c_str(), CONFIG_STRING_TYPE, &pVal, &cnt))
      return def;
   if (cnt <= 0)
      return def;

   std::string val(pVal);
   Free(pVal);
   return val;
}

static int ConfigInt(const std::string &var, int def)
{
   int val = def;
   int cnt = 1;
   config_get_value(var.c_str(), CONFIG_INT_TYPE, &val, &cnt);
   return val;
}

static IRes *LoadSubtitleFont()
{
   std::string dir = ConfigString("subtitles_font_dir", "intrface\\");
   std::string name = ConfigString("subtitles_font_name", "textfont");

   AutoAppIPtr(ResMan);
   IRes *pRes = pResMan->Bind(name.c_str(), "Font", NULL, dir.c_str(), 0);
   if (!pRes)
   {
      _LogWriteMsg(_LogFmt("Failed to locate subtitle font '%s' in '%s', no subtitles will be displayed", name.c_str(), dir.c_str()));
      return NULL;
   }
   return pRes;
}

static sSubTiming GetTiming()
{
   sSubTiming timing;
   timing.maxCount = ConfigInt("subtitles_max_count", 5);
   if (timing.maxCount < 0)
      timing.maxCount = 0;
   timing.extraTime = ConfigInt("subtitles_extra_time", 3000);
   return timing;
}

class cSubtitleEntry : public cSubtitleObj
{
public:
   cSubtitleEntry(cSubtitle *pSub, uint end, uint start, int vol)
      : m_pSub(pSub), m_end(end), m_start(start), m_id(g_nSubId), m_vol(vol)
   {
   }

   cSubtitle *m_pSub;
   uint m_end;
   uint m_start;
   int m_id;
   int m_vol;

   static int g_nSubId;
};

int cSubtitleEntry::g_nSubId;

class cSubtitleDrawer : public cSubtitleObj
{
public:
   virtual void Draw(cSubtitle *pSub, bool bExpiring, int vol) = 0;
};

class cSubtitleQueue
{
public:
   virtual ~cSubtitleQueue() {}
   virtual void Draw(cSubtitleDrawer *pDrawer) = 0;
   virtual void Update(uint time) = 0;
   virtual void Clear() = 0;
};

typedef std::list<cSubtitleEntry *> tSubEntryList;

class cSubtitleDisplay : public cSubtitleObj, public cSubtitleQueue
{
public:
   cSubtitleDisplay(const sSubTiming &timing)
      : m_time(0), m_timing(timing)
   {
   }

   virtual ~cSubtitleDisplay()
   {
      Clear();
   }

   virtual void Add(cSubtitleEntry *pEntry)
   {
      if (pEntry->m_start > 0)
      {
         pEntry->m_start += m_time;
         pEntry->m_end += pEntry->m_start;
         m_pending.push_back(pEntry);
      }
      else
      {
         pEntry->m_end += m_time;
         AddActive(pEntry);
      }
   }

   void AddActive(cSubtitleEntry *pEntry);

   virtual void Draw(cSubtitleDrawer *pDrawer);
   virtual void Update(uint time);
   virtual void Clear();

   tSubEntryList m_active;
   tSubEntryList m_pending;
   uint m_time;
   sSubTiming m_timing;
};

void cSubtitleDisplay::AddActive(cSubtitleEntry *pEntry)
{
   if (m_active.size() >= (uint)m_timing.maxCount)
   {
      delete m_active.front();
      m_active.pop_front();
   }
   m_active.push_back(pEntry);
}

void cSubtitleDisplay::Draw(cSubtitleDrawer *pDrawer)
{
   for (tSubEntryList::reverse_iterator it = m_active.rbegin(); it != m_active.rend(); ++it)
   {
      cSubtitleEntry *pEntry = *it;
      pDrawer->Draw(pEntry->m_pSub, m_time >= pEntry->m_end, pEntry->m_vol);
   }
}

void cSubtitleDisplay::Update(uint time)
{
   m_time = time;
   while (m_active.size())
   {
      if (m_time < m_active.front()->m_end)
         break;
      delete m_active.front();
      m_active.erase(m_active.begin());
   }
   for (tSubEntryList::iterator it = m_pending.begin(); it != m_pending.end(); )
   {
      cSubtitleEntry *pEntry = *it;
      if (m_time >= pEntry->m_start)
      {
         pEntry->m_start = 0;
         AddActive(pEntry);
         m_pending.erase(it++);
      }
      else
         ++it;
   }
}

void cSubtitleDisplay::Clear()
{
   while (m_active.size())
   {
      delete m_active.back();
      m_active.pop_back();
   }
   while (m_pending.size())
   {
      delete m_pending.back();
      m_pending.pop_back();
   }
}

cSubtitleDisplay *g_pSubDisplay;
static BOOL g_bMovieSubtitles;
static BOOL g_bShowDescr;
static BOOL g_bShowVolume;
static ulong g_bgColor;
static BOOL g_bBgTextWidth;
static int g_volDistLimits[2] = { 20, 40 };

extern "C" int SubVolumeLevel(int dist)
{
   if (dist < g_volDistLimits[0])
      return 2;
   return dist < g_volDistLimits[1];
}

static void ConfigVolDistLimits(const int *pDefault)
{
   int cnt = 2;
   if (config_get_value("subtitles_vol_dist_limits", CONFIG_INT_TYPE, g_volDistLimits, &cnt))
   {
      for (int i = cnt; i < 2; i++)
         g_volDistLimits[i] = pDefault[i];
   }
   else
   {
      g_volDistLimits[0] = pDefault[0];
      g_volDistLimits[1] = pDefault[1];
   }
}

extern "C" void __stdcall SubtitleStop(int id)
{
   tSubEntryList &pending = g_pSubDisplay->m_pending;
   for (tSubEntryList::iterator it = pending.begin(); it != pending.end(); )
   {
      cSubtitleEntry *pEntry = *it;
      if (pEntry->m_id == id)
      {
         tSubEntryList::iterator cur = it++;
         pending.erase(cur);
         delete pEntry;
      }
      else
         ++it;
   }
}

extern "C" void __stdcall SubtitleSetVolume(int id, int vol)
{
   cSubtitleDisplay *pDisplay = g_pSubDisplay;
   for (tSubEntryList::iterator it = pDisplay->m_active.begin(); it != pDisplay->m_active.end(); ++it)
   {
      cSubtitleEntry *pEntry = *it;
      if (pEntry->m_id == id)
         pEntry->m_vol = vol;
   }
   for (tSubEntryList::iterator it = pDisplay->m_pending.begin(); it != pDisplay->m_pending.end(); ++it)
   {
      cSubtitleEntry *pEntry = *it;
      if (pEntry->m_id == id)
         pEntry->m_vol = vol;
   }
}

static bool __stdcall SubtitleIsQueued(cSubtitle *pSub)
{
   cSubtitleDisplay *pDisplay = g_pSubDisplay;
   tSubEntryList::iterator it;
   for (it = pDisplay->m_active.begin(); it != pDisplay->m_active.end(); ++it)
      if ((*it)->m_pSub == pSub)
         return true;
   for (it = pDisplay->m_pending.begin(); it != pDisplay->m_pending.end(); ++it)
      if ((*it)->m_pSub == pSub)
         return true;
   return false;
}

static ulong ConfigColorAlpha(const char *pVar);

static void SubtitlesConfig()
{
   g_bShowDescr = config_is_nonzero("subtitles_show_descr");
   g_bShowVolume = config_is_nonzero("subtitles_show_volume");
   int def[2] = { 20, 40 };
   ConfigVolDistLimits(def);
   g_bgColor = ConfigColorAlpha(g_bMovieSubtitles ? "movsubtitles_bg_color" : "subtitles_bg_color") & ~SUB_COLOR_SET;
   if (g_bgColor)
      g_bgColor |= SUB_COLOR_SET;
   g_bBgTextWidth = config_is_nonzero(g_bMovieSubtitles ? "movsubtitles_bg_textwidth" : "subtitles_bg_textwidth");
}

extern "C" void SubtitlesSetMovieMode(BOOL bMovie)
{
   if (g_bSubtitles && g_bMovieSubtitles != (bMovie != 0))
   {
      g_bMovieSubtitles = (bMovie != 0);
      SubtitlesConfig();
      if (g_bMovieSubtitles)
      {
         g_pSubDisplay->m_timing.maxCount = 1;
         g_pSubDisplay->m_timing.extraTime = 0;
      }
      else
      {
         sSubTiming *pTiming = &g_pSubDisplay->m_timing;
         *pTiming = GetTiming();
      }
   }
}

EXTERN RECT g_rcUIScaleView;
EXTERN BOOL g_bUIScaleView;
EXTERN BOOL g_bUIScaleDrawn;
EXTERN IHW2DRenderer *g_pHW2D;

static void ConfigFloat3(const char *pVar, float *pOut, const float *pDefault)
{
   int cnt = 3;
   if (pVar && *pVar && config_get_value(pVar, CONFIG_FLOAT_TYPE, pOut, &cnt))
   {
      for (int i = cnt; i < 3; i++)
         pOut[i] = pDefault[i];
      return;
   }
   pOut[0] = pDefault[0];
   pOut[1] = pDefault[1];
   pOut[2] = pDefault[2];
}

static Rect GetSubtitleRect()
{
   float dim[3];
   float def[3] = { 20.0f, 80.0f, 93.0f };
   ConfigFloat3(g_bMovieSubtitles ? "movsubtitles_dim" : "subtitles_dim", dim, def);
   float left = dim[0] / 100.0;
   float right = dim[1] / 100.0;
   float bottom = dim[2] / 100.0;
   Rect r;
   float w, h;
   if (g_bMovieSubtitles && g_bUIScaleDrawn && g_bUIScaleView)
   {
      w = (float)g_rcUIScaleView.right;
      r.ul.x = (short)(w * left);
      h = (float)g_rcUIScaleView.bottom;
      r.ul.y = (short)(h * 0.0);
      r.lr.x = (short)(w * right);
      r.lr.y = (short)(h * bottom);
      r.ul.x += (short)g_rcUIScaleView.left;
      r.ul.y += (short)g_rcUIScaleView.top;
      r.lr.x += (short)g_rcUIScaleView.left;
      r.lr.y += (short)g_rcUIScaleView.top;
   }
   else
   {
      w = (float)grd_canvas->bm.w;
      r.ul.x = (short)(w * left);
      h = (float)grd_canvas->bm.h;
      r.ul.y = (short)(h * 0.0);
      r.lr.x = (short)(w * right);
      r.lr.y = (short)(h * bottom);
   }
   return r;
}

class cSubFont : public cSubtitleObj
{
public:
   cSubFont()
   {
      IRes *pRes = g_pSubFont;
      m_pFont = (grs_font *)pRes->Lock();
      m_pRes = pRes;
   }

   virtual ~cSubFont()
   {
      m_pRes->Unlock();
   }

   virtual void GetStringSize(const std::string &str, short *w, short *h)
   {
      gr_font_string_size(m_pFont, (char *)str.c_str(), w, h);
   }

   virtual void DrawString(const std::string &str, int x, int y, ulong color)
   {
      long fcolor = grd_canvas->gc.fcolor;
      grd_canvas->gc.fcolor = gr_make_screen_fcolor(color);
      gr_font_string(m_pFont, (char *)str.c_str(), x, y);
      grd_canvas->gc.fcolor = fcolor;
   }

   virtual int Wrap(char *pStr, short width)
   {
      return gr_font_string_wrap(m_pFont, pStr, width);
   }

   virtual void FillRect(int x, int y, int w, int h, ulong color)
   {
      if (g_pHW2D && (grd_canvas->bm.flags & BMF_RELOCATABLE))
      {
         int c = color;
         g_pHW2D->ColorFill(x, y, x + w, y + h,
                            (((c >> 8) & 0xff | (c & 0xff) << 8) << 8) | ((c >> 16) & 0xff) | (c & 0xff000000));
         return;
      }
      long fcolor = grd_canvas->gc.fcolor;
      grd_canvas->gc.fcolor = gr_make_screen_fcolor((color & 0xffffff) | GUI_RGB_MASK);
      gd_rect(x, y, x + w, y + h);
      grd_canvas->gc.fcolor = fcolor;
   }

   virtual int GetHeight()
   {
      return m_pFont ? m_pFont->h : 0;
   }

   grs_font *m_pFont;
   IRes *m_pRes;
};

class cSubGuiScope : public cSubtitleObj
{
public:
   cSubGuiScope(const Rect &r)
      : m_rect(r)
   {
      GUIsetup(&m_compose, &m_rect, ComposeFlagRead, GUI_CANV_ANY);
   }

   virtual ~cSubGuiScope()
   {
      GUIdone(&m_compose);
   }

   Rect m_rect;
   GUIcompose m_compose;
};

class cSubFontDrawer : public cSubtitleDrawer
{
public:
   cSubFontDrawer(cSubFont *pFont, int w, int h, int spacing, BOOL bShowDescr, BOOL bShowVolume, BOOL bBgTextWidth, ulong bgColor)
      : m_pFont(pFont), m_y(0), m_w(w), m_h(h), m_spacing(spacing),
        m_bShowDescr(bShowDescr), m_bgColor(bgColor), m_bBgTextWidth(bBgTextWidth), m_bShowVolume(bShowVolume)
   {
   }

   virtual void Draw(cSubtitle *pSub, bool bExpiring, int vol);

   cSubFont *m_pFont;
   int m_y;
   int m_w;
   int m_h;
   int m_spacing;
   bool m_bShowDescr;
   ulong m_bgColor;
   bool m_bBgTextWidth;
   bool m_bShowVolume;
};

void cSubFontDrawer::Draw(cSubtitle *pSub, bool bExpiring, int vol)
{
   const std::string &descr = pSub->GetDescr();
   std::string text = pSub->GetText().GetText();
   std::vector<char> buf(text.c_str(), text.c_str() + text.size() + 1);

   short descrW = 0, descrH = 0;
   if (m_bShowDescr && descr.size())
      m_pFont->GetStringSize(descr, &descrW, &descrH);
   short volW = 0;
   if (m_bShowVolume)
   {
      descrW += 8;
      volW = 8;
   }

   m_pFont->Wrap(&buf[0], (short)(m_w - descrW - 2));
   std::string wrapped(&buf[0]);
   short textW, textH;
   m_pFont->GetStringSize(wrapped, &textW, &textH);
   if (textH < descrH)
      textH = descrH;

   int lineH = m_spacing * 2 + textH;
   m_y += lineH;
   if (bExpiring)
      return;

   int top = m_h - m_y;
   if (m_bgColor)
   {
      int bgW = m_bBgTextWidth ? descrW + 2 + textW : m_w;
      m_pFont->FillRect(0, top, bgW, lineH, m_bgColor);
   }

   int y = top + m_spacing;
   ulong color = pSub->GetText().GetColor();
   ulong descrColor = color;
   if (m_bShowVolume && vol >= 0)
   {
      if (vol > 2)
         vol = 2;
      int barH = m_pFont->GetHeight() / 3;
      int x = y + barH * 2;
      for (int i = vol; i >= 0; i--)
      {
         m_pFont->FillRect(1, x, 4, barH - 2, color | 0xff000000);
         x -= barH;
      }
   }
   if (m_bShowDescr && descr.size())
      m_pFont->DrawString(descr, volW + 1, y, descrColor);
   m_pFont->DrawString(wrapped, descrW + 1, y, color);
}

static void SubtitlesDraw()
{
   cSubFont font;
   if (font.m_pFont)
   {
      int spacing = g_bMovieSubtitles ? 1 : ConfigInt("subtitles_spacing", 4);
      Rect r = GetSubtitleRect();
      cSubGuiScope scope(r);
      cSubFontDrawer drawer(&font, r.lr.x - r.ul.x, r.lr.y - r.ul.y, spacing,
                            g_bShowDescr, g_bShowVolume && !g_bMovieSubtitles, g_bBgTextWidth, g_bgColor);
      g_pSubDisplay->Draw(&drawer);
   }
}

extern "C" void SubtitlesFrame()
{
   if (g_bSubtitles && g_pSubDisplay->m_active.size())
      SubtitlesDraw();
}

extern "C" void SubtitlesUpdate(uint time)
{
   if (g_pSubDisplay)
      g_pSubDisplay->Update(time);
}

extern "C" void SubtitlesClear()
{
   if (g_pSubDisplay)
      g_pSubDisplay->Clear();
}

extern "C" int SubtitleStart(BOOL b3D, const char *pName, ISndSample *pSample, int dist, int *pId)
{
   if (!g_bSubtitles)
      return 0;
   cSubtitle *pSub = g_pSubtitles->Find(pName);
   if (!pSub || !(pSub->m_flags & kSubShown))
      return 0;
   if (b3D)
   {
      if (!(pSub->m_flags & kSub3D))
         return 0;
   }
   else if (!(pSub->m_flags & kSub2D))
      return 0;

   bool bHasText = (&pSub->m_text)->GetText().size() > 0;
   if (!bHasText && !(g_bShowDescr && pSub->m_descr.size() > 0))
      return 0;
   if (!pSample && !pSub->m_length)
      return 0;
   if ((pSub->m_flags & kSubSingleton) && SubtitleIsQueued(pSub))
      return 0;

   if (pSub->m_flags & kSubNoVolume)
   {
      b3D = FALSE;
      dist = -1;
   }
   else if (b3D && pSub->m_maxDist && dist > pSub->m_maxDist)
      return 0;

   if (++cSubtitleEntry::g_nSubId == 0)
      cSubtitleEntry::g_nSubId = 1;

   int result = 0;
   int len = pSub->m_length;
   if (!len)
      len = pSample->PlayTimeRemaining();
   uint extra = g_pSubDisplay->m_timing.extraTime;
   int vol = -1;
   if (!b3D || dist < 0)
   {
      if (pId)
         *pId = 0;
   }
   else
   {
      vol = SubVolumeLevel(dist);
      if (pId)
         *pId = cSubtitleEntry::g_nSubId;
   }

   uint total = extra + len;
   if (total > 0)
      g_pSubDisplay->Add(new cSubtitleEntry(pSub, total, pSub->m_time, vol));

   if (pSub->m_parts.size())
   {
      for (std::list<cSubtitle *>::iterator it = pSub->m_parts.begin(); it != pSub->m_parts.end(); ++it)
      {
         cSubtitle *pPart = *it;
         uint dur = g_pSubDisplay->m_timing.extraTime + pPart->m_length;
         if (dur > 0)
            g_pSubDisplay->Add(new cSubtitleEntry(pPart, dur, pPart->m_time, vol));
      }
      result = cSubtitleEntry::g_nSubId;
   }
   else if (g_bMovieSubtitles)
      result = cSubtitleEntry::g_nSubId;
   return result;
}

static sSubParse g_parse;
static char g_savedChar;
static int g_line;
static int g_defMaxDist;

#define SubLog0(p, sev, kind, msg) \
   do { \
      mprintf("LOG: subtitles> file '%s' in path '%s'> " kind " (line %d): " msg "\n", (p)->pFile, (p)->pPath, g_line + 1); \
      _LogWriteMsg(_LogFmt(sev ": subtitle file '%s' in path '%s'> " kind " (line %d): " msg, (p)->pFile, (p)->pPath, g_line + 1)); \
   } while (0)

#define SubLog1(p, sev, kind, msg, a) \
   do { \
      mprintf("LOG: subtitles> file '%s' in path '%s'> " kind " (line %d): " msg "\n", (p)->pFile, (p)->pPath, g_line + 1, a); \
      _LogWriteMsg(_LogFmt(sev ": subtitle file '%s' in path '%s'> " kind " (line %d): " msg, (p)->pFile, (p)->pPath, g_line + 1, a)); \
   } while (0)

#define SubLog2(p, sev, kind, msg, a, b) \
   do { \
      mprintf("LOG: subtitles> file '%s' in path '%s'> " kind " (line %d): " msg "\n", (p)->pFile, (p)->pPath, g_line + 1, a, b); \
      _LogWriteMsg(_LogFmt(sev ": subtitle file '%s' in path '%s'> " kind " (line %d): " msg, (p)->pFile, (p)->pPath, g_line + 1, a, b)); \
   } while (0)

#define SubSyntaxError0(p, msg)         SubLog0(p, "ERROR", "SYNTAX ERROR", msg)
#define SubSyntaxError1(p, msg, a)      SubLog1(p, "ERROR", "SYNTAX ERROR", msg, a)
#define SubSyntaxWarning0(p, msg)       SubLog0(p, "WARNING", "SYNTAX WARNING", msg)
#define SubSyntaxWarning1(p, msg, a)    SubLog1(p, "WARNING", "SYNTAX WARNING", msg, a)
#define SubSyntaxWarning2(p, msg, a, b) SubLog2(p, "WARNING", "SYNTAX WARNING", msg, a, b)
#define SubWarning1(p, msg, a)          SubLog1(p, "WARNING", "WARNING", msg, a)
#define SubWarning2(p, msg, a, b)       SubLog2(p, "WARNING", "WARNING", msg, a, b)

cSubtitle::cSubtitle(const char *pDescr, const char *pText, ulong color, int length, ulong flags, uint time, int maxDist)
   : m_text(pText, color), m_maxDist(maxDist), m_length(length), m_flags(flags), m_time(time)
{

   if (pDescr && *pDescr)
   {
      m_descr = pDescr;
      if (pText && *pText)
         m_descr += ": ";
   }
}

cSubtitle::~cSubtitle()
{
   while (!m_parts.empty())
   {
      if (m_parts.front())
         delete m_parts.front();
      m_parts.pop_front();
   }
}

cSubtitleStore::~cSubtitleStore()
{
   for (tSubMap::iterator it = m_subs.begin(); it != m_subs.end(); ++it)
      delete it->second;
}

void cSubtitleStore::Add(const std::string &name, cSubtitle *pSub)
{
   std::string key(name);
   std::transform(key.begin(), key.end(), key.begin(), tolower);
   m_subs[key] = pSub;
}

cSubtitle *cSubtitleStore::Find(const char *pName)
{
   char key[MAX_PATH];
   char *p = key;

   while (*pName)
      *p++ = tolower(*pName++);
   *p = '\0';

   tSubMap::iterator it = m_subs.find(key);
   if (it == m_subs.end())
      return NULL;
   return it->second;
}

static void LoadHiddenTypes(tSubTypeMap &hidden)
{
   char buf[2048];

   if (!config_get_raw("subtitles_hide_types", buf, sizeof(buf)))
      return;

   char *p = buf;
   while (*p && isspace((uchar)*p))
      p++;
   if (!*p)
      return;

   std::transform(p, &p[strlen(p) - 1], p, tolower);

   while (*p)
   {
      char *pSep = strchr(p, '+');
      if (!pSep)
      {
         if (*p)
            hidden[p] = TRUE;
         break;
      }
      *pSep = '\0';
      if (*p)
         hidden[p] = TRUE;
      p = pSep + 1;
   }
}

static ulong TypeFlags(tSubTypeMap *pHidden, const char *pType)
{
   if (!pType || !*pType)
      return 0;

   char key[SUB_MAX_NAME];
   int i;

   for (i = 0; *pType && i < SUB_MAX_NAME - 1; i++)
      key[i] = tolower((uchar)*pType++);
   key[i] = '\0';

   if (pHidden->find(key) != pHidden->end())
      return 0;
   return kSubShown;
}

static void SkipWhitespace(char **ppCur)
{
   while (**ppCur && isspace((uchar)**ppCur))
   {
      if (**ppCur == '\n')
         g_line++;
      (*ppCur)++;
   }
}

static BOOL __stdcall CheckInt(sSubParse *pParse, const char *pKey, const char *pVal)
{
   const char *p = pVal;
   while (*p)
   {
      if (!isdigit((uchar)*p++))
      {
         SubSyntaxWarning2(pParse, "'%s' expected a positive int val but found '%s', skipping", pKey, pVal);
         return FALSE;
      }
   }
   return TRUE;
}

static void Unescape(char *pText)
{
   if (!pText)
      return;

   char *pDst = strchr(pText, '\\');
   if (!pDst || !pDst[1])
      return;

   char *pSrc = pDst;
   while (*pSrc)
   {
      if (*pSrc == '\\')
      {
         switch (pSrc[1])
         {
            case 'n':
               *pDst++ = '\n';
               pSrc += 2;
               break;
            case 't':
               *pDst++ = '\t';
               pSrc += 2;
               break;
            default:
               *pDst++ = pSrc[1];
               pSrc += 2;
               break;
         }
      }
      else
         *pDst++ = *pSrc++;
   }
   *pDst = '\0';
}

static __declspec(noinline) int ConfigMaxDist(const char *pVar)
{
   int dist = g_defMaxDist;
   int cnt = 1;
   config_get_value(pVar, CONFIG_INT_TYPE, &dist, &cnt);
   return (dist < 0) ? 0 : dist;
}

static ulong ConfigColor(const char *pVar)
{
   int rgb[3];
   int cnt = 3;

   if (pVar && *pVar && config_get_value(pVar, CONFIG_INT_TYPE, rgb, &cnt) && cnt == 3)
   {
      for (int i = 0; i < 3; i++)
      {
         if (rgb[i] < 0)
            rgb[i] = 0;
         else if (rgb[i] > 255)
            rgb[i] = 255;
      }
      return SUB_COLOR_SET | (rgb[2] << 16) | (rgb[1] << 8) | rgb[0];
   }
   return SUB_COLOR_DEFAULT;
}

static ulong ConfigColorAlpha(const char *pVar)
{
   int rgba[4];
   int cnt = 4;

   if (pVar && *pVar && config_get_value(pVar, CONFIG_INT_TYPE, rgba, &cnt) && cnt == 4)
   {
      for (int i = 0; i < 4; i++)
      {
         if (rgba[i] < 0)
            rgba[i] = 0;
         else if (rgba[i] > 255)
            rgba[i] = 255;
      }
      return (rgba[3] << 24) | (((rgba[2] << 16) | (rgba[1] << 8) | rgba[0]) & 0xffffff);
   }
   return 0x7f000000;
}

static void ClearSub(sSubParse *pParse)
{
   if (!pParse->bMulti)
      pParse->pName = NULL;
   pParse->pTime = NULL;
   pParse->pLength = NULL;
   pParse->pText = NULL;
}

static void ClearMultiSub(sSubParse *pParse)
{
   pParse->pName = NULL;
   pParse->pTime = NULL;
   pParse->pLength = NULL;
   pParse->pText = NULL;
   pParse->bMulti = FALSE;
   pParse->bSkip = FALSE;
   pParse->pMulti = NULL;
}

static void ResetParser()
{
   g_savedChar = '\0';
   g_line = 0;
   g_defMaxDist = 0;
   int cnt = 1;
   config_get_value("subtitles_max_dist", CONFIG_INT_TYPE, &g_defMaxDist, &cnt);
   if (g_defMaxDist < 0)
      g_defMaxDist = 0;
}

static BOOL GetToken(sSubParse *pParse, char **ppCur, char **ppToken, BOOL *pQuoted)
{
   char *p;

   *ppToken = NULL;

   if (g_savedChar == '{' || g_savedChar == '}')
   {
      *ppToken = g_savedChar == '{' ? "{" : "}";
      g_savedChar = '\0';
      return TRUE;
   }
   if (g_savedChar == '"')
   {
      g_savedChar = '\0';
      goto quoted;
   }

   if (g_savedChar == '\n')
      g_line++;
   g_savedChar = '\0';

   SkipWhitespace(ppCur);
   while (**ppCur)
   {
      p = *ppCur;
      if (p[0] == '/' && p[1] == '/')
      {
         *ppCur = p + 2;
         while (**ppCur && **ppCur != '\r' && **ppCur != '\n')
            (*ppCur)++;
      }
      else if (p[0] == '/' && p[1] == '*')
      {
         do
         {
            *ppCur = p + 2;
            while (**ppCur && **ppCur != '*')
            {
               if (**ppCur == '\n')
                  g_line++;
               (*ppCur)++;
            }
            p = *ppCur;
         } while (*p && p[1] != '/');
         if (*p == '*')
            *ppCur = p + 2;
      }
      else
      {
         if (*p == '"')
         {
            *ppCur = p + 1;
            goto quoted;
         }
         if (*p == '{')
         {
            *ppToken = "{";
            *ppCur = p + 1;
            return TRUE;
         }
         if (*p == '}')
         {
            *ppToken = "}";
            *ppCur = p + 1;
            return TRUE;
         }
         while (**ppCur && !isspace((uchar)**ppCur) && **ppCur != '{' && **ppCur != '}' && **ppCur != '"')
            (*ppCur)++;
         g_savedChar = **ppCur;
         **ppCur = '\0';
         (*ppCur)++;
         *ppToken = p;
         return TRUE;
      }
      SkipWhitespace(ppCur);
   }
   return FALSE;

quoted:
   if (pQuoted)
      *pQuoted = TRUE;

   p = *ppCur;
   while (**ppCur)
   {
      char c = **ppCur;
      if (c == '"')
         break;
      if (c == '\n' || c == '\r')
      {
         SubSyntaxError0(pParse, "newline in quoted string");
         throw "newline in quoted string";
      }
      if (c == '\\' && (*ppCur)[1] == '"')
         (*ppCur)++;
      (*ppCur)++;
   }
   if (**ppCur)
   {
      **ppCur = '\0';
      (*ppCur)++;
      *ppToken = p;
      return TRUE;
   }
   return FALSE;
}

static BOOL TerminateLine(char **ppCur)
{
   if (!**ppCur)
      return FALSE;

   char *pEnd = strchr(*ppCur, '\n');
   if (!pEnd)
   {
      pEnd = strchr(*ppCur, '\r');
      if (!pEnd)
         return TRUE;
   }
   if (pEnd > *ppCur && pEnd[-1] == '\r')
      pEnd[-1] = '\0';
   else
      *pEnd = '\0';
   *ppCur = pEnd + 1;
   return TRUE;
}

static void CommitSub(sSubParse *pParse)
{
   if (!pParse->flags || (!pParse->pDescr && !pParse->pText))
      return;

   cSubtitleStore *pSubs = g_pSubtitles;
   uint time = 0;
   int length = 0;

   if (pParse->pTime && CheckInt(pParse, "Time", pParse->pTime))
      time = atoi(pParse->pTime);
   if (pParse->pLength && CheckInt(pParse, "Length", pParse->pLength))
      length = atoi(pParse->pLength);

   if (!pParse->bMulti)
   {
      if (!pSubs->Find(pParse->pName))
      {
         Unescape(pParse->pText);
         cSubtitle *pSub = new cSubtitle(pParse->pDescr, pParse->pText, pParse->color, length, pParse->flags, time, pParse->maxDist);
         pSubs->Add(pParse->pName, pSub);
      }
   }
   else if (!pParse->pLength)
   {
      SubWarning1(pParse, "'skipping MultiSub \"%s\"' entry because 'Length' is missing/invalid", pParse->pName);
   }
   else if (!pParse->bSkip)
   {
      Unescape(pParse->pText);
      if (!pParse->pMulti)
      {
         pParse->lastTime = time;
         if (pSubs->Find(pParse->pName))
         {
            pParse->bSkip = TRUE;
            return;
         }
         pParse->pMulti = new cSubtitle(pParse->pDescr, pParse->pText, pParse->color, length, pParse->flags, time, pParse->maxDist);
         pSubs->Add(pParse->pName, pParse->pMulti);
      }
      else
      {
         if (time < pParse->lastTime)
            SubWarning1(pParse, "'MultiSub \"%s\"' entry with out-of-order 'Time' value", pParse->pName);
         else
            pParse->lastTime = time;
         pParse->pMulti->m_parts.push_back(new cSubtitle(pParse->pDescr, pParse->pText, pParse->color, length, pParse->flags, time, pParse->maxDist));
      }
   }
}

static void CommitAndClearSub(sSubParse *pParse)
{
   CommitSub(pParse);
   ClearSub(pParse);
}


static BOOL __stdcall LoadSrt(sSubParse *pParse, const char *pFile)
{
   IStore *pStore = pParse->pStore;
   IStoreStream *pStream = NULL;

   if (pStore && pStore->Exists())
   {
      ResThreadLock();
      pStream = pStore->OpenStream(pFile, 0);
      ResThreadUnlock();
   }
   if (!pStream)
   {
      SubWarning1(pParse, "Failed to open SRT subtitle file \"%s\"", pFile);
      return TRUE;
   }

   long size = pStream->GetSize();
   if (size <= 0)
   {
      pStream->Close();
      pStream->Release();
      return TRUE;
   }

   std::vector<char> buf(size + 2);

   if (pStream->Read(size, &*buf.begin()) != size)
   {
      SubWarning1(pParse, "Failed to read SRT subtitle file \"%s\"", pFile);
      pStream->Close();
      pStream->Release();
      return TRUE;
   }
   pStream->Close();
   pStream->Release();
   buf[size] = '\0';
   buf[size + 1] = '\0';

   cSubtitleStore *pSubs = g_pSubtitles;
   char *pCur = &buf[0];
   std::string text;
   BOOL bFirst = TRUE;
   BOOL bComma;

   while (pCur && TerminateLine(&pCur))
   {
      char *pTimes = pCur;
      if (!pCur || !TerminateLine(&pCur))
         return TRUE;

      if (bFirst)
      {
         bComma = strchr(pTimes, ',') != NULL;
         bFirst = FALSE;
      }

      uint startHour = 0, startMin = 0, startSec = 0, startMs = 0;
      uint endHour = 0, endMin = 0, endSec = 0, endMs = 0;

      sscanf(pTimes, bComma ? "%u:%u:%u,%u --> %u:%u:%u,%u" : "%u:%u:%u.%u --> %u:%u:%u.%u",
             &startHour, &startMin, &startSec, &startMs, &endHour, &endMin, &endSec, &endMs);

      uint time = ((startHour * 60 + startMin) * 60 + startSec) * 1000 + startMs;
      int length = ((endHour * 60 + endMin) * 60 + endSec) * 1000 - time + endMs;

      text = "";
      while (pCur && *pCur)
      {
         char *pLine = pCur;
         char *pEnd = strchr(pLine, '\n');
         if (!pEnd)
            pEnd = strchr(pLine, '\r');
         if (pEnd)
         {
            if (pEnd > pLine && pEnd[-1] == '\r')
               pEnd[-1] = '\0';
            else
               *pEnd = '\0';
            pCur = pEnd + 1;
         }
         if (!*pLine)
            break;
         if (!text.empty())
            text += "\n";
         text += pLine;
      }

      if (!text.empty())
      {
         if (!pParse->pMulti)
         {
            pParse->lastTime = time;
            pParse->pMulti = new cSubtitle(pParse->pDescr, text.c_str(), pParse->color, length, pParse->flags, time, pParse->maxDist);
            pSubs->Add(pParse->pName, pParse->pMulti);
         }
         else
         {
            if (time < pParse->lastTime)
               SubWarning2(pParse, "'SrtSub \"%s\"' SRT file \"%s\" contains entry with out-of-order time values", pParse->pName, pFile);
            else
               pParse->lastTime = time;
            pParse->pMulti->m_parts.push_back(new cSubtitle(pParse->pDescr, text.c_str(), pParse->color, length, pParse->flags, time, pParse->maxDist));
         }
      }
   }
   return TRUE;
}

static __forceinline BOOL CheckSubName(sSubParse *pParse, const char *pKey, char *pName)
{
   if (!pName)
   {
      SubSyntaxWarning1(pParse, "'%s' has empty name parameter, skipping", pKey);
      return FALSE;
   }
   if (strlen(pName) >= SUB_MAX_NAME)
   {
      SubSyntaxWarning1(pParse, "'%s' has too long name parameter, possible syntax error", pKey);
      pName[SUB_MAX_NAME - 1] = '\0';
   }
   if (!pParse->pType)
   {
      SubSyntaxWarning1(pParse, "'%s' has no 'Type' defined, skipping", pKey);
      return FALSE;
   }
   return TRUE;
}

static __forceinline void BeginSub(sSubParse *pParse, ulong flags)
{
   char var[256];

   pParse->flags = TypeFlags(pParse->pHidden, pParse->pType) | flags;
   sprintf(var, "subtitles_color_%s", pParse->pType);
   pParse->color = ConfigColor(var);
   sprintf(var, "subtitles_max_dist_%s", pParse->pType);
   pParse->maxDist = ConfigMaxDist(var);
}

static BOOL __stdcall ParseBlock(sSubParse *pParse, char **ppCur, int depth, int block, BOOL bOpened)
{
   char *pKey;
   char *pArg;
   char *pName;
   char *pSrtFile;

   if (!bOpened)
   {
      if (!GetToken(pParse, ppCur, &pKey, NULL))
         return TRUE;
      if (*pKey != '{')
      {
         SubSyntaxError0(pParse, "expected '{'");
         return FALSE;
      }
      if (block == kSubBlockFile)
         block = kSubBlockType;
   }

   BOOL bBlockOk = TRUE;
   BOOL bHaveSubs = FALSE;
   ulong flags = kSub2D | kSub3D;

   while (**ppCur && GetToken(pParse, ppCur, &pKey, NULL) && *pKey != '}')
   {
      if (*pKey == '{')
      {
         if (block == kSubBlockMulti)
         {
            if (!ParseBlock(pParse, ppCur, depth + 1, kSubBlockSub, TRUE))
               return FALSE;
            CommitAndClearSub(pParse);
            continue;
         }
         if (!bBlockOk)
            SubSyntaxWarning0(pParse, "unexpected '{', trying to skip block");
         if (!ParseBlock(pParse, ppCur, depth + 1, kSubBlockSkip, TRUE))
            return FALSE;
         continue;
      }

      BOOL bQuoted = FALSE;

      if (stricmp(pKey, "Singleton") != 0 && stricmp(pKey, "NoVolume") != 0)
      {
         if (!GetToken(pParse, ppCur, &pArg, &bQuoted))
         {
            SubSyntaxError1(pParse, "unexpected EOF after '%s'", pKey);
            return FALSE;
         }
         if (!bQuoted && *pArg == '{')
         {
            SubSyntaxWarning1(pParse, "unexpected '{' after '%s', trying to skip block", pKey);
            if (!ParseBlock(pParse, ppCur, depth + 1, kSubBlockSkip, TRUE))
               return FALSE;
            continue;
         }
         pName = (pArg && *pArg) ? pArg : NULL;
      }
      else
      {
         pArg = NULL;
         pName = NULL;
      }

      bBlockOk = FALSE;

      if (block == kSubBlockType)
      {
         BOOL bLate = FALSE;

         if (stricmp(pKey, "Type") == 0)
         {
            if (pParse->pType)
               SubSyntaxWarning1(pParse, "skipping duplicate '%s' declaration in block", pKey);
            else if (bHaveSubs)
               bLate = TRUE;
            else
               pParse->pType = pName;
         }
         else if (stricmp(pKey, "Descr") == 0)
         {
            if (pParse->pDescr)
               SubSyntaxWarning1(pParse, "skipping duplicate '%s' declaration in block", pKey);
            else if (bHaveSubs)
               bLate = TRUE;
            else
               pParse->pDescr = pArg;
         }
         else if (stricmp(pKey, "Singleton") == 0)
         {
            if (bHaveSubs)
               bLate = TRUE;
            else
               flags |= kSubSingleton;
         }
         else if (stricmp(pKey, "NoVolume") == 0)
         {
            if (bHaveSubs)
               bLate = TRUE;
            else
               flags |= kSubNoVolume;
         }
         else if (stricmp(pKey, "OnlySoundType") == 0)
         {
            if (bHaveSubs)
               bLate = TRUE;
            else if (!pName)
               SubSyntaxWarning1(pParse, "'%s' has empty name parameter, skipping", pKey);
            else
            {
               if ((flags & (kSub2D | kSub3D)) != (kSub2D | kSub3D))
                  SubSyntaxWarning1(pParse, "multiple '%s' parameters in block, only the last one will have any effect", pKey);
               if (stricmp(pArg, "2D") == 0)
                  flags = (flags & ~kSub3D) | kSub2D;
               else if (stricmp(pArg, "3D") == 0)
                  flags = (flags & ~kSub2D) | kSub3D;
               else
                  SubSyntaxWarning2(pParse, "'%s' has bad parameter '%s', skipping", pKey, pArg);
            }
         }
         else if (stricmp(pKey, "Sub") == 0)
         {
            bHaveSubs = TRUE;
            if (CheckSubName(pParse, pKey, pName))
            {
               pParse->pName = pArg;
               BeginSub(pParse, flags);
               if (!ParseBlock(pParse, ppCur, depth + 1, kSubBlockSub, FALSE))
               {
                  ClearSub(pParse);
                  return FALSE;
               }
               CommitAndClearSub(pParse);
               continue;
            }
            ClearSub(pParse);
            if (!ParseBlock(pParse, ppCur, depth + 1, kSubBlockSkip, FALSE))
               return FALSE;
         }
         else if (stricmp(pKey, "MultiSub") == 0)
         {
            bHaveSubs = TRUE;
            if (CheckSubName(pParse, pKey, pName))
            {
               pParse->pName = pArg;
               pParse->bMulti = TRUE;
               BeginSub(pParse, flags);
               BOOL bResult = ParseBlock(pParse, ppCur, depth + 1, kSubBlockMulti, FALSE);
               ClearMultiSub(pParse);
               if (!bResult)
                  return FALSE;
               continue;
            }
            ClearMultiSub(pParse);
            if (!ParseBlock(pParse, ppCur, depth + 1, kSubBlockSkip, FALSE))
               return FALSE;
         }
         else if (stricmp(pKey, "SrtSub") == 0)
         {
            bHaveSubs = TRUE;
            if (CheckSubName(pParse, pKey, pName))
            {
               if (!GetToken(pParse, ppCur, &pSrtFile, NULL) || !*pSrtFile)
               {
                  SubSyntaxError1(pParse, "'%s' is missing SRT filename parameter", pKey);
                  return FALSE;
               }
               if (!g_pSubtitles->Find(pArg))
               {
                  pParse->pName = pArg;
                  pParse->bMulti = TRUE;
                  BeginSub(pParse, flags);
                  if (!LoadSrt(pParse, pSrtFile))
                  {
                     ClearMultiSub(pParse);
                     return FALSE;
                  }
               }
               ClearMultiSub(pParse);
               continue;
            }
            ClearMultiSub(pParse);
            if (!ParseBlock(pParse, ppCur, depth + 1, kSubBlockSkip, FALSE))
               return FALSE;
         }
         else
         {
            bBlockOk = TRUE;
            SubSyntaxWarning1(pParse, "skipping unknown or misplaced '%s' declaration", pKey);
         }

         if (bLate)
         {
            if (!bQuoted)
               SubSyntaxWarning2(pParse, "skipping '%s %s' because it was not specified before any 'Sub'/'MultiSub'/'SrtSub' declarations", pKey, pArg);
            else
               SubSyntaxWarning2(pParse, "skipping '%s \"%s\"' because it was not specified before any 'Sub'/'MultiSub'/'SrtSub' declarations", pKey, pArg);
         }
      }
      else if (block == kSubBlockSub)
      {
         if (stricmp(pKey, "Text") == 0)
            pParse->pText = pName ? pName : "";
         else if (stricmp(pKey, "Time") == 0)
            pParse->pTime = pName;
         else if (stricmp(pKey, "Length") == 0)
            pParse->pLength = pName;
         else
         {
            bBlockOk = TRUE;
            SubSyntaxWarning1(pParse, "skipping unknown or misplaced '%s' declaration", pKey);
         }
      }
      else if (block == kSubBlockMulti)
      {
         bBlockOk = TRUE;
         SubSyntaxWarning1(pParse, "skipping unknown or misplaced '%s' declaration", pKey);
      }
      else if (block != kSubBlockSkip)
      {
         SubSyntaxError0(pParse, "unknown");
         return FALSE;
      }
   }
   return TRUE;
}

static BOOL __stdcall ParseFile(char *pData, const char *pFile, const char *pPath, tSubTypeMap *pHidden, IStore *pStore)
{
   if (!pData || !*pData)
      return TRUE;

   ResetParser();

   if (strncmp(pData, "SUB1", 4) != 0)
   {
      sSubParse parse;
      parse.pFile = pFile;
      parse.pPath = pPath;
      SubSyntaxError0(&parse, "invalid file header");
      return FALSE;
   }

   pData += 4;
   SkipWhitespace(&pData);

   while (pData && *pData)
   {
      memset(&g_parse, 0, sizeof(g_parse));
      g_parse.pFile = pFile;
      g_parse.pHidden = pHidden;
      g_parse.pStore = pStore;
      g_parse.pPath = pPath;
      if (!ParseBlock(&g_parse, &pData, 0, kSubBlockFile, FALSE))
         return FALSE;
   }
   return TRUE;
}

void SubtitlesLoad(ISearchPath *pPath)
{
   void *pCookie = pPath->BeginContents("*.sub", SUB_SEARCH_FLAGS, "subtitles\\");
   if (!pCookie)
      return;

   tSubTypeMap hidden;
   LoadHiddenTypes(hidden);

   IStore *pStore = NULL;
   IStore *pCanonStore = NULL;
   char name[MAX_PATH + 1] = "";

   while (pPath->Next(pCookie, &pStore, name, &pCanonStore))
   {
      if (!name[0])
         continue;

      int len = strlen(name);
      if (len < 4)
         continue;
      const char *ext = &name[len - 3];
      if (ext[-1] != '.')
         continue;
      BOOL isSub = _stricmp(ext, "sub") == 0;
      if (!isSub)
         continue;

      IStoreStream *pStream;
      IStore *pOpen = pStore;
      if (pOpen && pOpen->Exists())
      {
         ResThreadLock();
         pStream = pOpen->OpenStream(name, 0);
         ResThreadUnlock();
      }
      else
         pStream = NULL;

      std::string path(pStore->GetFullPathName());
      pCanonStore->Release();

      if (!pStream)
      {
         pStore->Release();
         _LogWriteMsg(_LogFmt("WARNING: Failed to open subtitle file '%s' in path '%s'", name, path.c_str()));
         continue;
      }

      long size = pStream->GetSize();
      if (size <= 0)
      {
         pStore->Release();
         pStream->Close();
         pStream->Release();
         continue;
      }

      std::vector<char> buf(size + 2);

      if (pStream->Read(size, &buf[0]) != size)
      {
         pStore->Release();
         _LogWriteMsg(_LogFmt("WARNING: Failed to read subtitle file '%s' in path '%s'", name, path.c_str()));
         pStream->Close();
         pStream->Release();
         continue;
      }
      pStream->Close();
      pStream->Release();
      buf[size] = '\0';
      buf[size + 1] = '\0';

      try
      {
         ParseFile(&buf[0], name, path.c_str(), &hidden, pStore);
      }
      catch (const char *)
      {
         _LogWriteMsg(_LogFmt("ERROR: Partially or completely failed to load subtitle file '%s' in path '%s'", name, path.c_str()));
      }
      pStore->Release();
   }

   pPath->EndContents(pCookie);
}

static void SubtitlesLoadPath(ISearchPath *pPath)
{
   if (pPath)
   {
      AutoAppIPtr(ResMan);
      SubtitlesLoad(pPath);
   }
}

extern "C" void SubtitlesTerm()
{
   if (g_pSubDisplay)
   {
      delete g_pSubDisplay;
      g_pSubDisplay = NULL;
   }
   if (g_pSubtitles)
   {
      delete g_pSubtitles;
      g_pSubtitles = NULL;
   }
   if (g_pSubFont)
      g_pSubFont->Release();
   g_bSubtitles = FALSE;
   g_pSubFont = NULL;
}

extern "C" void SubtitlesInit()
{
   ISearchPath *pPath = gContextPath;

   g_bSubtitles = config_is_nonzero("enable_subtitles");
   if (!g_bSubtitles)
      return;

   g_pSubtitles = new cSubtitleStore;
   try
   {
      SubtitlesLoadPath(pPath);
   }
   catch (...)
   {
   }

   if (!g_pSubtitles->IsEmpty() && (g_pSubFont = LoadSubtitleFont()) != NULL)
   {
      g_pSubDisplay = new cSubtitleDisplay(GetTiming());
      SubtitlesConfig();
      return;
   }
   SubtitlesTerm();
}
