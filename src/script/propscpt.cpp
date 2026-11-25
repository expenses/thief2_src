/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

// $Header: r:/t2repos/thief2/src/script/propscpt.cpp,v 1.20 1999/06/10 20:21:58 Justin Exp $

#include <string.h>

#include <lg.h>
#include <appagg.h>

#include <scrptapi.h>
#include <scrptbas.h>
#include <scrptsrv.h>

#include <propscpt.h>

#include <property.h>
#include <propman.h>
#include <propbase.h>
#include <propstor.h>
#include <dataops.h>

#include <sdesbase.h>
#include <sdestool.h>
#include <sdesparm.h>

#include <propface.h>

#include <netmsg.h>

#include <mprintf.h>
#include <trait.h>

// must be last header
#include <dbmem.h>

//////////
//
// Networking code
//

// This is actually implemented at the bottom of this file:
void doSetField(ObjID obj, 
                const char *propname,
                const char *field,
                const cMultiParm &val,
                void *pPropService);

// The "Set Field" message, which is the heart of Set():
static sNetMsgDesc g_SetFieldDesc =
{
   kNMF_SendToObjOwner,
   "SetField",
   "Set Property Field",
   NULL,
   doSetField,
   {{kNMPT_ReceiverObjID, kNMPF_None, "Obj"},
    {kNMPT_String, kNMPF_None, "PropName"},
    {kNMPT_String, kNMPF_None, "Field"},
    {kNMPT_MultiParm, kNMPF_None, "Val"},
    {kNMPT_End}}
};

////////////////////////////////////////////////////////////
// PROPERTY SCRIPT SERVICE
//

#define HEY_OBJ_NULL(obj,retval) \
do if (obj == OBJ_NULL) \
{ \
   Warning(("Property script service was passed OBJ_NULL, line %d\n",__LINE__)); \
   return retval; \
} while (0)

#define NOTHING /**/

#define PROPSRV_IMPL cPropertySrv
DECLARE_SCRIPT_SERVICE_IMPL(cPropertySrv, Property)
{
#include <propscpi.h>
};
#undef PROPSRV_IMPL

#define PROPSRV_IMPL cPropertySrvT1
DECLARE_SCRIPT_SERVICE_IMPL(cPropertySrvT1, PropertyT1)
{
#include <propscpi.h>
};
#undef PROPSRV_IMPL

EXTERN BOOL g_bDark1;

IMPLEMENT_SCRIPT_SERVICE_IMPL_DARK1(cPropertySrv, cPropertySrvT1, Property, PropScriptServiceSelect);

// A little more networking code:
static void doSetField(ObjID obj, 
                       const char *propname,
                       const char *field,
                       const cMultiParm &val,
                       void *pPropService)
{
   if (g_bDark1)
      ((cPropertySrvT1 *) pPropService)->SetField(obj, propname, field, val);
   else
      ((cPropertySrv *) pPropService)->SetField(obj, propname, field, val);
}
