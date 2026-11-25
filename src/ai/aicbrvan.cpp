/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

///////////////////////////////////////////////////////////////////////////////
// $Header: r:/t2repos/thief2/src/ai/aicbrvan.cpp,v 1.2 1999/03/29 08:47:34 JON Exp $
//
// AI Combat - ranged
//

#include <aicbrvan.h>

#include <appagg.h>
#include <comtools.h>

#include <contain.h>
#include <iobjsys.h>
#include <objdef.h>
#include <phprop.h>
#include <rendprop.h>

#include <autolink.h>
#include <lnkquery.h>
#include <linkbase.h>
#include <relation.h>
#include <objpos.h>
#include <physcast.h>
#include <propbase.h>
#include <matrix.h>
#include <iobjsys.h>

#include <aiactloc.h>
#include <aidebug.h>
#include <aiprrngd.h>
#include <aitrginf.h>
#include <aiutils.h>

// Must be last header
#include <dbmem.h>

////////////////////////////////////////

int cAIRangedVantage::SuggestApplicability(void)
{
   // @TODO: get this working...
   // Check if our curent location has dropped significantly
   /*
   if ((GetLocationScore() == 0) ||
      (GetCurrentLocationScore() < (GetLocationScore() * RE_EVAL_CUR_LOC)))
      return kAIRC_AppNormal;
   */
   return 0;
}

////////////////////////////////////////

int cAIRangedVantage::SuggestInterrupt(void)
{
   // @TODO: Check for our dest going bad
   return kAIRC_AppNone;
}

////////////////////////////////////////

BOOL cAIRangedVantage::CheckPreconditions(void)
{
   return SelectVantageLoc();
}

////////////////////////////////////////

BOOL cAIRangedVantage::SelectVantageLoc(void)
{
   sPropertyObjIter iter;
   ObjID best_marker = OBJ_NULL;
   float best_score;
   ObjID cur_marker;

   g_pVantagePtProp->IterStart(&iter);
   while (g_pVantagePtProp->IterNext(&iter, &cur_marker))
   {
      if (OBJ_IS_CONCRETE(cur_marker))
      {
         float cur_score = EvaluateLoc(cur_marker, ObjPosGet(cur_marker)->loc.vec);

         if ((best_marker == OBJ_NULL) || (cur_score > best_score))
         {
            best_marker = cur_marker;
            best_score = cur_score;
         }
      }
   }

   if (best_marker == OBJ_NULL || !(best_score >= 0.0))
      return FALSE;

   ILinkQuery *query = g_pAIPtDibsRelation->Query(GetID(), LINKOBJ_WILDCARD);
   for (; !query->Done(); query->Next())
      g_pAIPtDibsRelation->Remove(query->ID());
   SafeRelease(query);

   g_pAIPtDibsRelation->Add(GetID(), best_marker);

   m_pLoc = &ObjPosGet(best_marker)->loc.vec;
   return TRUE;
}

////////////////////////////////////////

cAIAction* cAIRangedVantage::SuggestAction(void)
{
   Assert_(m_pLoc != NULL);
   
   cAILocoAction * pLocoAction = m_pOwner->CreateLocoAction();
   pLocoAction->Set(*m_pLoc, kAIS_VeryFast);
   
   return (cAIAction*) pLocoAction;
}

////////////////////////////////////////

float cAIRangedVantage::EvaluateLoc(ObjID markerObj, const mxs_vector& pt_loc)
{
   sAIRangedCombatProp *pAICombatProp = GetRangedCombatProp();
   float score = 50;

   if (GetTargetInfo()->id == OBJ_NULL)
      return REALLY_BAD;

   {
      cAutoLinkQuery dibs(g_pAIPtDibsRelation, LINKOBJ_WILDCARD, markerObj);
      if (!dibs->Done())
      {
         sLink link;
         dibs->Link(&link);

         if (link.source != GetID())
            return REALLY_BAD;
      }
   }

   if (markerObj != OBJ_NULL)
   {
      sVantagePtProp *pVantagePt;
      if (!g_pVantagePtProp->Get(markerObj, &pVantagePt))
         return REALLY_BAD;

      score = pVantagePt->value;
   }

   mxs_real ideal_dist = pAICombatProp->ideal_distance;
   mxs_real min_dist = pAICombatProp->minimum_distance;

   const mxs_vector *ai_loc = &GetCurrentLocation()->GetLocation().vec;
   const mxs_vector *targ_loc = &GetTargetLoc();

   mxs_real pt_targ_dist_2 = mx_dist2_vec(&pt_loc, targ_loc);

   if (pt_targ_dist_2 < sq(min_dist))
      return REALLY_BAD;

   score -= sqrt(fabs(sq(ideal_dist) - pt_targ_dist_2));
   score -= mx_dist_vec(&pt_loc, ai_loc);

   Location start, end, hit;

   MakeHintedLocationFromVector(&start, targ_loc, &ObjPosGet(GetTarget())->loc);
   MakeLocationFromVector(&end, &pt_loc);

   ComputeCellForLocation(&start);
   ObjID hit_obj;
   if ((PhysRaycast(start, end, &hit, &hit_obj, 0.0) != kCollideNone) && (hit_obj != GetTarget()))
      score -= 50;

   BOOL hittable = FALSE;

   cAutoLinkQuery query(g_pAIProjectileRelation, GetID(), LINKOBJ_WILDCARD);
   for (; !query->Done() && !hittable; query->Next())
   {
      sLink link;
      sAIProjectileRel *pProjData = (sAIProjectileRel *)query->Data();
      mxs_vector targ_loc;

      query->Link(&link);

      if (markerObj != OBJ_NULL)
      {
         if (m_pOwner->ProjectileHittable(pProjData->targeting_method, link.dest, markerObj, GetTarget(), &targ_loc))
            hittable = TRUE;
      }
      else
      {
         if (m_pOwner->ProjectileHittable(pProjData->targeting_method, link.dest, GetID(), GetTarget(), &targ_loc))
            hittable = TRUE;
      }
   }

   if (hittable)
      score += 150;

   for (int i=0; i<MAX_POINT_BIASES; i++)
   {
      if (m_PointBiasList[i].objID == markerObj)
         score += m_PointBiasList[i].bias;
   }

   return score;
}
