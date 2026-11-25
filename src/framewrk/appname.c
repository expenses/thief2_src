/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

// $Header: r:/t2repos/thief2/src/framewrk/appname.c,v 1.7 2000/02/19 12:29:36 toml Exp $

#include <lgsprntf.h>
#include <appname.h>
#include <version.h>
#include <memall.h>
#include <dbmem.h>   // must be last header! 

char g_szAppName[128];

const char* AppName(void)
{
   lg_sprintf(g_szAppName,"%s %s",APP_TITLE,VersionString());
   return g_szAppName;
}
