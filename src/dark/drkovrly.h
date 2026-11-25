#pragma once
#ifndef __DRKOVRLY_H
#define __DRKOVRLY_H

#include <scrptapi.h>
#include <scrptsrv.h>
#include <objscrt.h>

DECLARE_INTERFACE(IDarkOverlayHandler)
{
   STDMETHOD_(void,DrawHUD)(THIS) PURE;
   STDMETHOD_(void,DrawTOverlay)(THIS) PURE;
   STDMETHOD_(void,OnUIEnterMode)(THIS) PURE;
};

DECLARE_SCRIPT_SERVICE(DarkOverlay, 0x22b)
{
   STDMETHOD_(void,SetHandler)(IDarkOverlayHandler *pHandler) PURE;
   STDMETHOD_(int,GetBitmap)(const char *name, const char *path) PURE;
   STDMETHOD_(void,FlushBitmap)(int handle) PURE;
   STDMETHOD_(void,GetBitmapSize)(int handle, int ref width, int ref height) PURE;
   STDMETHOD_(BOOL,WorldToScreen)(const vector ref pos, int ref x, int ref y) PURE;
   STDMETHOD_(BOOL,GetObjectScreenBounds)(const object ref obj, int ref x1, int ref y1, int ref x2, int ref y2) PURE;
   STDMETHOD_(int,CreateTOverlayItem)(int x, int y, int width, int height, int alpha, BOOL trans_bg) PURE;
   STDMETHOD_(int,CreateTOverlayItemFromBitmap)(int x, int y, int alpha, int bm_handle, BOOL trans_bg) PURE;
   STDMETHOD_(void,DestroyTOverlayItem)(int handle) PURE;
   STDMETHOD_(void,UpdateTOverlayAlpha)(int handle, int alpha) PURE;
   STDMETHOD_(void,UpdateTOverlayPosition)(int handle, int x, int y) PURE;
   STDMETHOD_(void,UpdateTOverlaySize)(int handle, int width, int height) PURE;
   STDMETHOD_(void,DrawBitmap)(int handle, int x, int y) PURE;
   STDMETHOD_(void,DrawSubBitmap)(int handle, int x, int y, int src_x, int src_y, int src_width, int src_height) PURE;
   STDMETHOD_(void,SetTextColorFromStyle)(int style_color) PURE;
   STDMETHOD_(void,SetTextColor)(int r, int g, int b) PURE;
   STDMETHOD_(void,GetStringSize)(const char *text, int ref width, int ref height) PURE;
   STDMETHOD_(void,DrawString)(const char *text, int x, int y) PURE;
   STDMETHOD_(void,DrawLine)(int x1, int y1, int x2, int y2) PURE;
   STDMETHOD_(void,FillTOverlay)(int color_idx, int alpha) PURE;
   STDMETHOD_(BOOL,BeginTOverlayUpdate)(int handle) PURE;
   STDMETHOD_(void,EndTOverlayUpdate)() PURE;
   STDMETHOD_(void,DrawTOverlayItem)(int handle) PURE;
};

void DarkOverlayDrawHUD(void);
void DarkOverlayDrawTOverlay(void);
void DarkOverlayOnUIEnterMode(void);
void DarkOverlayRemoveTOverlays(void);
void DarkOverlayReset(void);

#endif
