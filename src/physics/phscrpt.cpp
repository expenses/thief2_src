/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

////////////////////////////////////////////////////////////////////////////////
// $Header: r:/t2repos/thief2/src/physics/phscrpt.cpp,v 1.14 1999/12/10 14:45:17 PATMAC Exp $
//

#include <lg.h>

#include <scrptapi.h>
#include <scrptbas.h>
#include <scrptsrv.h>

#include <objpos.h>

#include <phcore.h>
#include <phmoapi.h>
#include <phmods.h>
#include <phmod.h>
#include <physapi.h>
#include <phcontct.h>

#include <prjctile.h>

#include <subscrip.h>
#include <phscrpt.h>

#include <netmsg.h>

// Must be last header
#include <dbmem.h>

////////////////////////////////////////
//
// NETWORKING CODE
//

//////////
// 
// ControlPosition
//
// @HACK: In principle, these probably ought to be networked at a lower
// level, probably in physapi/phnet. But in practice, we're pretty close
// to shipping Shock, and there is great peril in adding so dramatic an
// enhancement at this point. In particular, networking the controls
// naively could lead to a massive bandwidth blowup. So for now, we're
// going to network just the high level that we need, and do the low
// level later, when we can study its effects.
//
// Note that we assume that prior heartbeats have set the object at a
// resting position.
//
static cNetMsg *g_pControlPositionMsg = NULL;

static void handleControlPosition(ObjID obj)
{
   PhysControlLocation(obj, &(ObjPosGet(obj)->loc.vec));
   PhysControlRotation(obj, &(ObjPosGet(obj)->fac));
}

static sNetMsgDesc sControlPositionDesc =
{
   kNMF_Broadcast,
   "ContPos",
   "Phys Script Control Position",
   NULL,
   handleControlPosition,
   {{kNMPT_SenderObjID, kNMPF_IfHostedHere, "Obj"},
    {kNMPT_End}}
};

////////////////////////////////////////
//
// Physics service implementation
//

DECLARE_SCRIPT_SERVICE_IMPL(cPhysSrv, Physics)
{
#include <phscrpti.h>
};

#define PHYS_SRV_T1
DECLARE_SCRIPT_SERVICE_IMPL(cPhysSrvT1, PhysicsT1)
{
#include <phscrpti.h>
};
#undef PHYS_SRV_T1

EXTERN BOOL g_bDark1;

IMPLEMENT_SCRIPT_SERVICE_IMPL_DARK1(cPhysSrv, cPhysSrvT1, Physics, PhysScriptServiceSelect);

////////////////////////////////////////
//
// Physics message implementation
//

IMPLEMENT_SCRMSG_PERSISTENT(sPhysMsg)
{
   PersistenceHeader(sScrMsg, kPhysMsgVer);
   return TRUE;
}
