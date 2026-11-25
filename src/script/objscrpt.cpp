/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

#include <types.h>
#include <refsys.h>

// $Header: r:/t2repos/thief2/src/script/objscrpt.cpp,v 1.18 2000/01/17 19:44:02 adurant Exp $

#include <comtools.h>
#include <appagg.h>

#include <creature.h>

#include <scrptsrv.h>

#include <objscrpt.h>

#include <iobjsys.h>
#include <osysbase.h>
#include <objlpars.h>

#include <gametool.h>
#include <objpos.h>
#include <wrtype.h>
#include <rendobj.h>

#include <netmsg.h>

// Used by FindClosestObjectNamed
#include <aiutils.h>
#include <bspsphr.h>
#include <objshape.h>
#include <traitman.h>
#include <objtype.h>
#include <wrfunc.h>
#include <wrdb.h>
#include <traitbas.h>
#include <objquery.h>
#include <objscale.h>
#include <pgrpprop.h>

// Must be last header
#include <dbmem.h>

////////////////////////////////////////////////////////////
// OBJECT SCRIPTING SERVICE IMPLEMENTATION
//

static IObjectSystem* gpObjSys = NULL; 

static IObjectSystem* ObjSys()
{
   if (gpObjSys == NULL)
   {
      gpObjSys = AppGetObj(IObjectSystem); 
   }
   return gpObjSys; 
}

static ITraitManager* gpTraitMan = NULL; 

static ITraitManager* TraitMan()
{
   if (gpTraitMan == NULL)
   {
      gpTraitMan = AppGetObj(ITraitManager); 
   }
   return gpTraitMan; 
}

static IGameTools* gpGameTools = NULL; 

static IGameTools* GameTools()
{
   if (gpGameTools == NULL)
   {
      gpGameTools = AppGetObj(IGameTools); 
   }
   return gpGameTools; 
}

////////////////////////////////////////////////////////////
//
// Networking code
//

static void handleChangeMetaProp(ObjID obj, ObjID metaprop, BOOL bAdd)
{
   if (bAdd) {
      // Avoid adding duplicate metaproperties, because they give networking
      // indigestion:
      if (!TraitMan()->ObjHasDonor(obj, metaprop)) {
         TraitMan()->AddObjMetaProperty(obj, metaprop);
      }
   } else {
      TraitMan()->RemoveObjMetaProperty(obj, metaprop);
   }
}

static sNetMsgDesc g_ChangeMetaPropDesc =
{
   kNMF_SendToObjOwner,
   "ChangeMeta",
   "Change MetaProperty",
   NULL,
   handleChangeMetaProp,
   {{kNMPT_ReceiverObjID, kNMPF_None, "Obj"},
    // We assume that metaprop is an abstract, and same on all machines:
    {kNMPT_ObjID, kNMPF_None, "Metaproperty"},
    // TRUE == add; FALSE == remove
    {kNMPT_BOOL, kNMPF_None, "Add/Remove"},
    {kNMPT_End}}
};


struct sRemovedMetaProp
{
   ObjID obj;
   ObjID metaprop;
};

#define MAX_REMOVED_METAPROPS 8

BOOL g_bRecordRemovedMetaProps;
int g_nRemovedMetaProps;
sRemovedMetaProp g_RemovedMetaProps[MAX_REMOVED_METAPROPS];

DECLARE_SCRIPT_SERVICE_IMPL(cObjectSrv, Object)
{
#include <objscrpi.h>
};

#define OBJECT_SRV_T1
DECLARE_SCRIPT_SERVICE_IMPL(cObjectSrvT1, ObjectT1)
{
#include <objscrpi.h>
};
#undef OBJECT_SRV_T1

// @NOTE:  Bodisafa 12/9/1999
// About DO_SPHERE_TEST:
// I'm not sure if we'll want/need the sphere test as part of this.
// For small matches it should be fine to use Trait Manager.
// However, I put the sphere stuff in since Mahk and I talked about it.

ObjID FindTheClosestObjectNamed(ObjID objId, const char* name)
{
   // Basis of this stuff is from Mahk's radiag8r.cpp code.
   
   ObjPos* pos = ObjPosGet(objId);
   if (!pos)
   {
      return OBJ_NULL;
   }
   
   mxs_vector objLocation = pos->loc.vec;
   
#ifdef DO_SPHERE_TEST
   int cells[BSPSPHR_OUTPUT_LIMIT]; 
   const int n = portal_cells_intersecting_sphere(&pos->loc, ObjGetRadius(objId), cells); 

   // Mahk says, "if you thought that array was decadent, check out this one" 
   Assert_(gMaxObjID < 16384); 
   bool bVisited[16384]; 
   memset(bVisited, 0, sizeof(bVisited));
#endif // DO_SPHERE_TEST
   
   ObjRef*  r          = NULL;
   ObjID    curObj     = OBJ_NULL;
   ObjID    returnObj  = OBJ_NULL;
   float    minDist    = 4294967295.0f;
   float    curMinDist = 0.0f;

#ifdef DO_SPHERE_TEST
   // Find closest object within this object's sphere.
   for (int c = 0; c < n; c++)
   {
      PortalCell* cell = WR_CELL(cells[c]); 
      ObjRefID    id = *(int*)&cell->refs; 
      while (id)
      {
         r = (ObjRefInfos[id].ref); //OBJREFID_TO_PTR(id); 
         curObj = r->obj;
         if (OBJ_IS_CONCRETE(curObj) && (!bVisited[curObj]) && !stricmp(GetName(curObj), name))
         {
            curMinDist = AIDistanceSq(objLocation, *(GetObjLocation(curObj)));
            if (curMinDist < minDist)
            {
               returnObj = curObj;
               minDist   = curMinDist;
            }
            bVisited[curObj] = TRUE; 
         }
         id = r->next_in_bin; 
      }
   }
#else

   // Query the trait manager for all objects in the database with the given name.
   // Then, find the closest object.
   IObjectQuery* query = TraitMan()->Query(ObjSys()->GetObjectNamed(name), kTraitQueryAllDescendents);
   for (; !query->Done(); query->Next())
   {
      curObj = query->Object();
      if (OBJ_IS_CONCRETE(curObj))
      {
         curMinDist = AIDistanceSq(objLocation, *(GetObjLocation(curObj)));
         if (curMinDist < minDist)
         {
            returnObj = curObj;
            minDist   = curMinDist;
         }

      }
   }

#endif // DO_SPHERE_TEST
   return returnObj;
}

EXTERN BOOL g_bDark1;

IMPLEMENT_SCRIPT_SERVICE_IMPL_DARK1(cObjectSrv, cObjectSrvT1, Object, ObjectScriptServiceSelect);
