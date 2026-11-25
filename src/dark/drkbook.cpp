/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

// $Header: r:/t2repos/thief2/src/dark/drkbook.cpp,v 1.9 2000/02/18 13:58:53 patmac Exp $

#include <drkbook.h>
#include <drkpanl.h>
#include <appagg.h>

#include <config.h>
#include <cfgtool.h>
#include <command.h>
#include <ctype.h>

#include <dev2d.h>
#include <resapi.h>
#include <resistr.h>
#include <respaths.h>
#include <drkuires.h>
#include <gcompose.h>
#include <uigame.h>
#include <keydefs.h>
#include <metasnd.h>
#include <guistyle.h>
#include <questapi.h>
#include <imgsrc.h>
#include <hw2dapi.h>
#include <resapi.h>

//
// INCLUDE THESE LAST
// 
#include <dbmem.h>


//------------------------------------------------------------
// Book button panel
//

#define kBookMaxDecals      32
#define kBookScreenWidth    640
#define kBookScreenHeight   480

enum eBookDecalFlags
{
   kBookDecalForeground = 1,
   kBookDecalText       = 2,
};

struct sBookDecal
{
   sBookDecal() : flags(0), source(NULL), data(NULL) {}

   uint flags;
   int hide_bit;
   IDataSource *source;
   void *data;
   int x, y;
   int width;
   int color;
};

struct sBookPageDecals
{
   sBookPageDecals() : num(0) { memset(decals, 0, sizeof(decals)); }
   ~sBookPageDecals()
   {
      for (int i = 0; i < kBookMaxDecals; i++)
      {
         sBookDecal *decal = decals[i];
         if (decal)
         {
            if (!(decal->flags & kBookDecalText) && decal->data)
               decal->source->Unlock();
            SafeRelease(decal->source);
            delete decal;
         }
      }
   }

   int num;
   sBookDecal *decals[kBookMaxDecals];
};

class cBook: public cDarkPanel
{
   static sDarkPanelDesc gDesc; 

public:
   cBook(): cDarkPanel(&gDesc), mpTextStrings(NULL), mpDecals(NULL), mNoTrim(0), unknown2(0) {}; 
   ~cBook() {  }; 

   enum eRects
   {
      kStringButts, 

      kPrev = kStringButts, 
      kNext, 
      kNumButts, 
      kNumRects = kNumButts, 
   }; 

   void SetText(const char* resname) { mpDecals = NULL; mTextRes = resname; }; 
   BOOL FindText();
   BOOL FindArt();


protected:
   void RedrawDisplay(); 
   void OnButtonList(ushort action, int button); 
   void OnLoopMsg(eLoopMessage, tLoopMessageData ); 
   void InitUI(); 
   void TermUI(); 

   static bool region_cb(uiEvent *ev, Region *reg, void *data);


   // Lookup the text string
   const char* PageName(int i)
   {
      static char buf[64]; 
      sprintf(buf,"PAGE_%d",i); 
      return buf;
   }

   void RedrawButtons(); 
   void LoadDecals();
   void DrawDecals(BOOL foreground);

   int mPageNum; 
   int mMinPage;
   int mMaxPage; 
   cRectArray mTextRects; 
   cStr mTextRes; 
   IStringRes* mpTextStrings; 
   int mTextColor; 

   enum 
   { 
      kNumPageButts = kNumButts,
      kNumPageImages = 2*kNumPageButts
   }; 
   IImageSource* mPageImages[kNumPageImages]; // next/prev page images 
   sBookPageDecals *mpDecals;
   int mNoTrim;
public:
   int unknown2;
   

};

////////////////////////////////////////

void cBook::InitUI()
{
   char buf[64]; 
   BOOL foundbook = FALSE;

   cDarkPanel::InitUI();   
   int i; 
   for (i = 0; i < kNumPageImages; i++)
   {
      sprintf(buf,"bookr%03d",i); 
      mPageImages[i] = FetchUIImage(buf,mResPath); 
   }

   int n = 0; 
   for (i = 0; i < kNumPageButts; i++,n++)
   {
      DrawElement& elem = mElems[i]; 
      memset(&elem,0,sizeof(elem));
      if (mPageImages[n])
      {
         elem.draw_type = DRAWTYPE_BITMAP; 
         elem.draw_data  = mPageImages[n]->Lock(); 
         elem.draw_data2 = mPageImages[n+kNumPageButts]->Lock(); 
         elem.draw_flags = INTERNAL(DRAWFLAG_INT_TRANSP); 
      }
   }

   // Setup text strings and rectangles 
   FetchUIRects("textr",mTextRects,mResPath); 

   AutoAppIPtr(ResMan);
   IRes* pRes = pResMan->Bind(mTextRes,"String",gContextPath,"Books"); 
   if (pRes)
   {
      if (unknown2)
         pRes->Drop();
      Verify(SUCCEEDED(pRes->QueryInterface(IID_IStringRes,(void**)&mpTextStrings))); 
      SafeRelease(pRes); 
      foundbook = TRUE;
   }
   else
   {
#ifndef SHIP
      SetText("errorbk");
#endif
#ifdef SHIP
      SetText("blankbk");
#endif
      pRes = pResMan->Bind(mTextRes,"String",gContextPath,"Books",0); 
      if (pRes)
      {
         Verify(SUCCEEDED(pRes->QueryInterface(IID_IStringRes,(void**)&mpTextStrings))); 
         SafeRelease(pRes); 
         foundbook = TRUE;
      }
   }

   AssertMsg(foundbook,"Failed to load book resource!");

   if (foundbook)
   {
      for (i = 0; i < 8; i++)
         if (mpTextStrings->StringExtract(PageName(i),buf,sizeof(buf)))
            break; 
      mMinPage = i; 

      BOOL done = FALSE; 
      for (i = mMinPage; !done; i++)
         if (!mpTextStrings->StringExtract(PageName(i),buf,sizeof(buf)))
            break; 
      mMaxPage = i-1; 

      mNoTrim = 0;
      if (mpTextStrings->StringExtract("no_trim",buf,sizeof(buf)))
         mNoTrim = atoi(buf);

      if (mpTextStrings->StringExtract("font",buf,sizeof(buf)))
      {
         char path[64];
         char font[64];
         path[0] = '\0';
         font[0] = '\0';
         sscanf(buf,"%s %s",path,font);
         if (font[0] != '\0' && path[0] != '\0')
         {
            IDataSource* pFont = pResMan->Bind(font,"Font",NULL,path);
            if (pFont)
            {
               SafeRelease(mpFontRes);
               mpFontRes = pFont;
            }
         }
      }

      int rgb[3] = { 1, 1, 1, }; 
      if (mpTextStrings->StringExtract("text_color",buf,sizeof(buf)))
         sscanf(buf,"%d %d %d",&rgb[0],&rgb[1],&rgb[2]);
      else
      {
         int cnt = 3;
         sprintf(buf,"color_%s",(const char*)mResPath);
         for (char* c = buf; *c != '\0'; c++)
            if (*c == '\\' || *c == '/')
               *c = '_';
         config_get_value(buf,CONFIG_INT_TYPE,rgb,&cnt); 
      }
      mTextColor = gr_make_screen_fcolor(uiRGB(rgb[0],rgb[1],rgb[2])); 
      LoadDecals();
   }

   Region* root = LGadBoxRegion(LGadCurrentRoot());
   int handler; 
   uiInstallRegionHandler(root, UI_EVENT_MOUSE|UI_EVENT_KBD_COOKED, region_cb, this, &handler);

}

void cBook::TermUI()
{
   delete [] mpDecals;
   mpDecals = NULL;

   for (int i = 0; i < kNumPageImages; i++)
   {
      if (mPageImages[i])
         mPageImages[i]->Unlock();
      SafeRelease(mPageImages[i]); 
   }
   mTextRects.SetSize(0); 
   SafeRelease(mpTextStrings); 
   cDarkPanel::TermUI(); 
}

////////////////////////////////////////

bool cBook::region_cb(uiEvent *ev, Region *reg, void *data)
{
   cBook* us = (cBook*)data; 

   bool ateIt = FALSE;
   bool prevPage = FALSE;
   bool nextPage = FALSE;

   if (ev->type == UI_EVENT_KBD_COOKED && (ev->subtype & KB_FLAG_DOWN)) {
      us->mpPanelMode->Exit(); 
      return TRUE;
   }

   if (ev->type == UI_EVENT_MOUSE && (ev->subtype & (MOUSE_LUP|MOUSE_RUP))) {

      for (int i = 0; i < us->mRects.Size(); i++) {
         if (RECT_TEST_PT(&us->mRects[i],ev->pos)) {
            return FALSE;
         }
      }
      switch ( us->mTextRects.Size() ) {
         case 1:
            // on  a book which shows only 1 page at a time, clicking
            // anywhere to the left of the left edge of the text rect
            // goes to the previous page, clicking anywhere else goes
            // to the next page
            ateIt = TRUE; 
            if ( ev->pos.x < us->mTextRects[0].ul.x ) {
               prevPage = TRUE;
            } else {
               nextPage = TRUE;
            }
            break;
         case 2:
            // on a book which shows 2 pages at a time, clicking to the left
            // of the right edge of the left text rect goes to the previous
            // page, clicking to the right of the left edge of the right page
            // will go to the next page.  clicking in between these two pages
            // will have no effect
            if ( ev->pos.x <= us->mTextRects[0].lr.x ) {
               prevPage = TRUE;
            } else if ( ev->pos.x >= us->mTextRects[1].ul.x ) {
               nextPage = TRUE;
            }
            break;
      }
   }
   if ( nextPage && (us->mPageNum < us->mMaxPage) ) {
      us->OnButtonList( BUTTONGADG_LCLICK, kNext );
      metaSndPlayGUICallback( StyleSoundSelect );
      ateIt = TRUE;
   }
   if ( prevPage && (us->mPageNum > us->mMinPage) ) {
      us->OnButtonList( BUTTONGADG_LCLICK, kPrev );
      metaSndPlayGUICallback( StyleSoundSelect );
      ateIt = TRUE;
   }

   return ateIt;
}


////////////////////////////////////////


// I sure wish this were exposed by the 2d 
#define CHAR_SOFTCR 1 // Soft carriage return.  

//
// Behold the way in which we assume our font is of uniform vertical
// spacing.  A pretty safe assumption

void cBook::LoadDecals()
{
   delete [] mpDecals;
   mpDecals = NULL;

   if (mMaxPage < mMinPage)
      return;

   int num_pages = mMaxPage - mMinPage + 1;
   int total = 0;

   mpDecals = new sBookPageDecals[num_pages];

   for (int page = 0; page < num_pages; page++)
   {
      char *name = (char *)PageName(mMinPage + page);
      char *suffix = name + strlen(name);

      for (int i = 0; i < kBookMaxDecals; i++)
      {
         char line[128];

         sprintf(suffix, "_decal_%d", i);
         if (!mpTextStrings->StringExtract(name, line, sizeof(line)))
            break;

         int hide_bit = -1;
         int is_text = 0;
         uchar *s = (uchar *)line;

         while (*s != '\0' && isspace(*s))
            s++;

         if (*s == '#')
         {
            s++;
            if (isdigit(*s))
            {
               hide_bit = atoi((char *)s);
               while (isdigit(*s))
                  s++;
               while (*s != '\0' && isspace(*s))
                  s++;
               goto parsed;
            }
         }
         if (*s == '$')
         {
            is_text = 1;
            s++;
            while (*s != '\0' && isspace(*s))
               s++;
         }

parsed:
         IDataSource *source = NULL;
         int foreground = 0;
         int x = 0;
         int y = 0;
         int width = 0;

         if (is_text)
         {
            sscanf((char *)s, "%d %d %d %d", &foreground, &x, &y, &width);
            if (width <= 0 || x >= kBookScreenWidth || y >= kBookScreenHeight)
               continue;
         }
         else
         {
            char image[64];

            image[0] = '\0';
            sscanf((char *)s, "%d %d %d %s", &foreground, &x, &y, image);
            if (image[0] == '\0')
               continue;
            source = CreateResourceImageSource("Books", image);
            if (source == NULL)
               continue;
         }

         sBookDecal *decal = new sBookDecal;

         mpDecals[page].decals[mpDecals[page].num++] = decal;
         decal->hide_bit = hide_bit;
         decal->flags |= (foreground != 0);
         decal->x = x;
         decal->y = y;

         if (is_text)
         {
            decal->flags |= kBookDecalText;
            decal->width = width;
            decal->source = NULL;

            sprintf(suffix, "_decal_%d_font", i);
            if (mpTextStrings->StringExtract(name, line, sizeof(line)))
            {
               char path[64];
               char font[64];

               path[0] = '\0';
               font[0] = '\0';
               sscanf(line, "%s %s", path, font);
               if (font[0] != '\0' && path[0] != '\0')
               {
                  AutoAppIPtr(ResMan);
                  decal->source = pResMan->Bind(font, "Font", NULL, path);
               }
            }
            if (decal->source == NULL && mpFontRes != NULL)
            {
               decal->source = mpFontRes;
               mpFontRes->AddRef();
            }

            sprintf(suffix, "_decal_%d_text_color", i);
            if (mpTextStrings->StringExtract(name, line, sizeof(line)))
            {
               int rgb[3] = {1, 1, 1};

               sscanf(line, "%d %d %d", &rgb[0], &rgb[1], &rgb[2]);
               decal->color = gr_make_screen_fcolor(uiRGB(rgb[0], rgb[1], rgb[2]));
            }
            else
               decal->color = mTextColor;
         }
         else
            decal->source = source;

         total++;
      }
   }

   if (total == 0)
   {
      delete [] mpDecals;
      mpDecals = NULL;
   }
}

////////////////////////////////////////

static void DrawDecalText(char *text, int x, int y, int width, grs_font *font, int color)
{
   if (*text == '\0' || font == NULL || width <= 0 || y >= kBookScreenHeight)
      return;

   short ch = gr_font_string_height(font, "X");
   short right = (x + width > kBookScreenWidth) ? kBookScreenWidth : x + width;

   gr_font_string_wrap(font, text, right - x);

   int h = 0;
   for (char *v = text; *v != '\0' && ((h + ch) <= (kBookScreenHeight - y)); v++)
      if (*v == '\n')
         h += ch;

   char tmp = *v;
   *v = '\0';

   gr_set_font(font);
   gr_set_fcolor(color);
   gr_string(text, x, y);

   gr_font_string_unwrap(text);

   *v = tmp;
}

////////////////////////////////////////

void cBook::DrawDecals(BOOL foreground)
{
   if (mpDecals == NULL)
      return;

   Rect area = {0, 0, kBookScreenWidth, kBookScreenHeight};
   BOOL first = TRUE;
   char *name = (char *)PageName(mPageNum - mMinPage);
   char *suffix = name + strlen(name);
   GUIcompose c;

   AutoAppIPtr(QuestData);

   sBookPageDecals *page = &mpDecals[mPageNum - mMinPage];

   for (int i = 0; i < page->num; i++)
   {
      sBookDecal *decal = page->decals[i];
      grs_font *font;
      char *text;

      if ((decal->flags & kBookDecalForeground) != foreground)
         continue;

      if (decal->hide_bit >= 0)
      {
         char qvar[64];

         sprintf(qvar, "BOOK_DECALS_HIDDEN%d", decal->hide_bit / 32);
         if (pQuestData->Exists(qvar) && (pQuestData->Get(qvar) & (1 << (decal->hide_bit % 32))))
            continue;
      }

      if (!(decal->flags & kBookDecalText))
      {
         if (decal->data == NULL)
         {
            decal->data = decal->source->Lock();
            if (decal->data == NULL)
               continue;
         }
      }
      else
      {
         if (decal->source == NULL || (font = (grs_font *)decal->source->Lock()) == NULL)
            continue;
         sprintf(suffix, "_decal_%d_text", i);
         text = mpTextStrings->StringLock(name);
         if (text == NULL)
         {
            decal->source->Unlock();
            continue;
         }
      }

      if (first)
      {
         first = FALSE;
         GUIsetup(&c, &area, ComposeFlagRead, GUI_CANV_ANY);
         if (g_pHW2D && (grd_canvas->bm.flags & BMF_RELOCATABLE))
            g_pHW2D->SetColorWrite(FALSE);
      }

      if (decal->flags & kBookDecalText)
      {
         if (text != NULL)
            DrawDecalText(text, decal->x, decal->y, decal->width, font, decal->color);
         mpTextStrings->StringUnlock(name);
         decal->source->Unlock();
      }
      else
      {
         gd_rgba_bitmap((grs_bitmap *)decal->data, decal->x, decal->y);
         if (foreground)
         {
            decal->source->Unlock();
            decal->data = NULL;
         }
      }
   }

   if (!first)
   {
      if (g_pHW2D && (grd_canvas->bm.flags & BMF_RELOCATABLE))
         g_pHW2D->SetColorWrite(TRUE);
      GUIdone(&c);
   }
}

////////////////////////////////////////

void cBook::RedrawDisplay()
{
   if (mpDecals)
   {
      GUIcompose c;
      Rect area = {0, 0, kBookScreenWidth, kBookScreenHeight};
      GUIsetup(&c, &area, ComposeFlagClear, GUI_CANV_ANY);
      GUIdone(&c);
   }

   RedrawButtons(); 

   DrawDecals(FALSE);

   cStr page = PageName(mPageNum); 
   char* text = NULL;
   if (mpTextStrings && mpFontRes)
      text = mpTextStrings->StringLock(page); 
   if (text)
   {
      if (*text != NULL)
      {
         IImageSource* src;
         grs_bitmap* bg;
         grs_font* font = (grs_font*)mpFontRes->Lock(); 
         short ch = gr_font_string_height(font,"X"); 

         uchar* s = (uchar*)text; 

         if (!mNoTrim)
            while (isspace(*s) && *s != '\0') 
               s++; 

         src = NULL;
         bg = NULL;
         if (!mpDecals && (src = mpPanelMode->GetImage(kPanelBG)) != NULL)
            bg = (grs_bitmap*)src->Lock(); 

         for (int i = 0; i < mTextRects.Size() && s; i++)
         {
            Rect r = mTextRects[i];  

            char *stemp;

            while (stemp = strchr((char*)s,CHAR_SOFTCR))
               *stemp = ' ';

            gr_font_string_wrap(font,(char*)s,RectWidth(&r)); 

            int rh = RectHeight(&r);
            int h = 0;
            for (uchar* v = s; *v != '\0' && ((h + ch)<= rh); v++)
               if (*v == '\n' || *v == CHAR_SOFTCR)
                  h += ch; 

            uchar tmp = *v; 
            *v = '\0'; 

            GUIcompose c;
            GUIsetup(&c,&r,ComposeFlagRead,GUI_CANV_ANY); 

            if (bg)
               gr_bitmap(bg,-r.ul.x,-r.ul.y); 

            gr_set_font(font); 
            gr_set_fcolor(mTextColor); 
            gr_string((char*)s,0,0); 

            GUIdone(&c); 

            gr_font_string_unwrap((char*)s); 

            *v = tmp; 
            s = v; 

            if (mNoTrim < 2)
               while (*s != '\0' && isspace(*s))
                  s++; 
         }
         if (src)
         {
            src->Unlock(); 
            SafeRelease(src); 
         }
         mpFontRes->Unlock(); 
      }
      mpTextStrings->StringUnlock(page);
   }

   DrawDecals(TRUE);
}

////////////////////////////////////////

void cBook::RedrawButtons()
{
   if (mPageNum == mMinPage)
   {
      mElems[(int)kPrev].draw_type = DRAWTYPE_NONE; 
      GUIErase(&mRects[(int)kPrev]); 
   }
   else
   {
      mElems[(int)kPrev].draw_type = DRAWTYPE_BITMAP; 
      region_expose(LGadBoxRegion(LGadCurrentRoot()),&mRects[(int)kPrev]);      
   }

   if (mPageNum == mMaxPage)
   {
      mElems[(int)kNext].draw_type = DRAWTYPE_NONE; 
      GUIErase(&mRects[(int)kNext]); 
   }
   else
   {
      mElems[(int)kNext].draw_type = DRAWTYPE_BITMAP; 
      region_expose(LGadBoxRegion(LGadCurrentRoot()),&mRects[(int)kNext]);      
   }

}

////////////////////////////////////////

void cBook::OnButtonList(ushort action , int button)
{
   if (action & (BUTTONGADG_LCLICK|BUTTONGADG_RCLICK))
   {
      switch (button)
      {

         case kNext:
         {
            if (mPageNum < mMaxPage)
            {
               mPageNum++; 
               RedrawDisplay(); 
            }
         }
         break; 

         case kPrev:
         {
            if (mPageNum > mMinPage)
            {
               mPageNum--; 
               RedrawDisplay(); 
            }
         }
         break; 
      }
   }
}

////////////////////////////////////////

void cBook::OnLoopMsg(eLoopMessage msg, tLoopMessageData data)
{
   switch (msg)
   {
      case kMsgEnterMode:
         mPageNum = mMinPage; 
         break; 
   }
   cDarkPanel::OnLoopMsg(msg,data);
}


////////////////////////////////////////


sDarkPanelDesc cBook::gDesc = 
{
   "book",
   cBook::kNumButts,
   cBook::kNumRects,
   cBook::kStringButts, 
   NULL,
   NULL,
   0,
   kMetaSndPanelBook
}; 

////////////////////////////////////////

BOOL cBook::FindText()
{
  AutoAppIPtr(ResMan);
  IRes* pRes = pResMan->Bind(mTextRes,"String",gContextPath,"Books");
  if (pRes)
    {
      SafeRelease(pRes);
      return TRUE;
    }
  return FALSE;
}

////////////////////////////////////////

BOOL cBook::FindArt()
{
  char buf[80];
  char filename[255];
  sprintf(buf,"%s\\book.pcx",(const char*)mResPath);
  if (!find_file_in_config_path(filename,buf,"resname_base"))
    return FALSE;
  return TRUE;
}

////////////////////////////////////////

static int gBookCommandDepth = 0;
static cBook* gpBook = NULL; 

void SwitchToDarkBookMode(BOOL push, const char* text, const char* art) 
{
   if (gpBook)
   {
      gpBook->unknown2 = (gBookCommandDepth != 0);
      gpBook->SetText(text); 
      char buf[64]; 
      sprintf(buf,"Books\\%s",art); 
      gpBook->SetResPath(buf); 
      
      IPanelMode* panel = gpBook->GetPanelMode(); 
      panel->Switch((push) ? kLoopModePush : kLoopModeSwitch);  
      SafeRelease(panel); 
   }
}

BOOL TestBookExists(const char* text, const char* art)
{
  if (!gpBook)
    return FALSE; //maybe it exists, but we can't display books anyway.

  cBook* testBook = new cBook;
  testBook->SetText(text);
  char buf[64];
  sprintf(buf,"Books\\%s",art);
  testBook->SetResPath(buf);
  
  if (!testBook->FindText())
    return FALSE;
  if (!testBook->FindArt())
    return FALSE;

  return TRUE;
}


static void create_panel_mode()
{
   gpBook = new cBook; 
}



void init_commands(void);

void DarkBookInit(void)
{
   create_panel_mode(); 
   init_commands(); 
}


void DarkBookTerm()
{
   delete gpBook; 
}

//
// Commands
//


static void do_book(char* arg)
{
   char* art = strchr(arg,','); 
   if (!art)
      return;
   *art = '\0'; 
   art++; 
   while (isspace((uchar)*art))
      art++; 
   
   SwitchToDarkBookMode(TRUE,arg,art); 
}

static void book_command(char* arg)
{
   gBookCommandDepth++;
   do_book(arg);
   gBookCommandDepth--;
}

static Command commands [] = 
{
   { "test_book", FUNC_STRING, book_command, "book <text>,<art>", HK_ALL },
};

static void init_commands()
{
   COMMANDS(commands,HK_ALL); 
}

