/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

// $Header: r:/t2repos/thief2/src/framewrk/appname.h,v 1.7 2000/01/29 13:20:19 adurant Exp $
#pragma once

#ifndef __APPNAME_H
#define __APPNAME_H
#include <lg.h>

#ifdef EDITOR
#define APP_TITLE "DromEd"
#else

#ifdef SHOCK
#define APP_TITLE "System Shock 2"
#endif

#ifdef THIEF
#define APP_TITLE "Thief 2"
#endif

#ifdef DEEPC
#define APP_TITLE "Deep Cover"
#endif

#endif

EXTERN char g_szAppName[];
EXTERN const char* AppName(void);

#define APPNAME AppName()



#endif // __APPNAME_H
