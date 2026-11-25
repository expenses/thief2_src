/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

///////////////////////////////////////////////////////////////////////////////
// $Header: r:/t2repos/thief2/src/ai/aidoormr.cpp,v 1.15 2000/03/02 09:50:01 toml Exp $
//
//
//

// #define PROFILE_ON 1

#include <lg.h>

#include <linkbase.h>
#include <lnkquery.h>
#include <relation.h>

#include <aidoormr.h>
#include <aiutils.h>
#include <qt.h>

#include <lockprop.h> //for proper door locking/unlocking.

#include <dbmem.h>

///////////////////////////////////////////////////////////////////////////////

static IRelation * g_pAIDoorLinks; //this should be static. AMSD

///////////////////////////////////////////////////////////////////////////////

BOOL AIInitDoorMovReg(IAIManager *)
{
   sRelationDesc     doorDesc   = { "AIDoor",        kRelationNetworkLocalOnly, 1, 0 };
   sRelationDataDesc doorDataDesc = LINK_DATA_DESC(int);

   g_pAIDoorLinks = CreateStandardRelation(&doorDesc, &doorDataDesc, (kQCaseSetSourceKnown|kQCaseSetDestKnown));

   return TRUE;
}

///////////////////////////////////////

BOOL AITermDoorMovReg()
{
   SafeRelease(g_pAIDoorLinks);
   return TRUE;
}

///////////////////////////////////////////////////////////////////////////////

#define SLOW_LOOK 300
#define FAST_LOOK 200

cAIDoorMovReg::cAIDoorMovReg()
 : m_DoorLookPeriod(AICustomTime(SLOW_LOOK)),
   m_DoorWait(AICustomTime(600)),
   m_fWaiting(FALSE)
{

}

///////////////////////////////////////

STDMETHODIMP_(const char *) cAIDoorMovReg::GetName()
{
   return "Door regulator";
}

///////////////////////////////////////

#define kDoorDistSq        sq(6.0)
#define kDoorOpenAngle     DEGREES(35.0)
#define kDoorCloseAngle    DEGREES(60.0)
#define kDoorOpenDistSq    sq(4.5)
#define kDoorCloseDistSq   sq(4.0)
#define kDoorBoxShrink     0.89

DECLARE_TIMER(AI_DMR, Average);

// @TBD: kAIS_VeryFast uses faster LookPeriod Timer.

STDMETHODIMP_(BOOL) cAIDoorMovReg::AssistGoal(const sAIMoveGoal & goal, sAIMoveGoal * pResultGoal)
{
   if (goal.speed && m_DoorLookPeriod.Expired())
   {
      AUTO_TIMER(AI_DMR);

      if (goal.speed >= kAIS_VeryFast)
         m_DoorLookPeriod.Set(AICustomTime(FAST_LOOK));
      else
         m_DoorLookPeriod.Set(AICustomTime(SLOW_LOOK));

      m_DoorLookPeriod.Reset();

      mxs_vector delta, aim;
      cMxsVector doorLoc;
      floatang   doorAng;
      float      distSq;
      LinkID     linkId = g_pAIDoorLinks->GetSingleLink(GetID(), LINKOBJ_WILDCARD);

      if (linkId)
      {
         sLink link;
         g_pAIDoorLinks->Get(linkId, &link);

         //if (AIDoorIsOpen(link.dest))
         //   m_DoorWait.Force();

         if (!m_DoorWait.Expired())
         {
            pResultGoal->dir = m_pAIState->GetFacingAng();
            pResultGoal->dest = *m_pAIState->GetLocation();
            pResultGoal->speed = kAIS_Stopped;
            return TRUE;
         }

         if (GetObjLocation(link.dest, &doorLoc))
         {
            BOOL fClose = FALSE;
            BOOL fOpen = FALSE;
            int iDoor;

            distSq = m_pAIState->DistSq(doorLoc);
            int doorlinkflags = *((int *)g_pAIDoorLinks->GetData(linkId));
            const sAIDoorInfo * pDoor;
            if ((doorlinkflags & kWasAIExDoor) && (iDoor = AIDoorIndex(link.dest)) != BAD_INDEX &&
                (pDoor = &AIGetDoors()[iDoor]) != NULL)
            {
               const sAIDoorInfo & door = *pDoor;
               if (!(distSq < door.clearance2))
                  return FALSE;

               mx_sub_vec(&delta, m_pAIState->GetLocation(), &doorLoc);
               quat_rotate_vec(&delta, &door.orient, &delta);
               aim = delta;
               aim.el[door.thinAxis] = 0;
               delta.x = fabs(delta.x);
               delta.y = fabs(delta.y);
               delta.z = fabs(delta.z);
               quat_rotate_vec(&aim, &door.orient, &aim);
               mx_addeq_vec(&aim, &doorLoc);
               doorAng = Delta(m_pAIState->AngleTo(aim), goal.dir);
               if (delta.x > door.halfExtents.x * kDoorBoxShrink &&
                   delta.y > door.halfExtents.y * kDoorBoxShrink &&
                   delta.z > door.halfExtents.z * kDoorBoxShrink &&
                   doorAng > kDoorCloseAngle)
                  fClose = TRUE;
               else if (delta.x < door.halfExtents.x &&
                        delta.y < door.halfExtents.y &&
                        delta.z < door.halfExtents.z &&
                        doorAng < kDoorOpenAngle)
                  fOpen = TRUE;
            }
            if (!fClose && !fOpen)
            {
               doorAng = Delta(m_pAIState->AngleTo(doorLoc), goal.dir);
               if (distSq > kDoorCloseDistSq && doorAng > kDoorCloseAngle)
                  fClose = TRUE;
               else if (distSq < kDoorOpenDistSq && doorAng < kDoorOpenAngle)
                  fOpen = TRUE;
            }

            if (fClose)
            {
               BOOL fWasAIOpened = doorlinkflags & kWasAIOpened;
               BOOL fWasAIUnlocked = doorlinkflags & kWasAIUnlocked;
               g_pAIDoorLinks->Remove(linkId);

               AutoIPtr(LinkQuery);
               pLinkQuery = g_pAIDoorLinks->Query(LINKOBJ_WILDCARD, link.dest);
               if (pLinkQuery->Done() && fWasAIOpened)
               {
                  AICloseDoor(GetID(), link.dest, fWasAIUnlocked);
               }
            }
            else if (fOpen)
            {
               AIOpenDoor(GetID(), link.dest);
            }
         }
         else
         {
            // We seem to be linked to a door that has swung out of the world...
            g_pAIDoorLinks->Remove(linkId);
#ifndef SHIP
            mprintf("ERROR: Bad door: when AI %d opened door %d it exited the world!\n", GetID(), link.dest);
#endif
         }
      }
      else
      {
         const cDynArray<sAIDoorInfo> & doors = AIGetDoors();
         for (int i = 0; i < doors.Size(); i++)
         {
            const sAIDoorInfo * pDoor = &doors[i];
            if (!GetObjLocation(pDoor->obj, &doorLoc))
               continue;

            distSq = m_pAIState->DistSq(doorLoc);
            BOOL fOpen = FALSE;
            if (pDoor->flags & kAIDF_ExDoor)
            {
               if (!(distSq < pDoor->clearance2))
                  continue;

               mx_sub_vec(&delta, m_pAIState->GetLocation(), &doorLoc);
               quat_rotate_vec(&delta, &pDoor->orient, &delta);
               if (fabs(delta.x) < pDoor->halfExtents.x &&
                   fabs(delta.y) < pDoor->halfExtents.y &&
                   fabs(delta.z) < pDoor->halfExtents.z)
               {
                  delta.el[pDoor->thinAxis] = 0;
                  quat_rotate_vec(&delta, &pDoor->orient, &delta);
                  mx_addeq_vec(&delta, &doorLoc);
                  doorAng = Delta(m_pAIState->AngleTo(delta), goal.dir);
                  if (doorAng < kDoorOpenAngle)
                     fOpen = TRUE;
               }
            }
            if (!fOpen && distSq < kDoorDistSq)
            {
               doorAng = Delta(m_pAIState->AngleTo(doorLoc), goal.dir);
               fOpen = distSq < kDoorOpenDistSq && doorAng < kDoorOpenAngle;
            }
            if (fOpen)
            {
               {
                  BOOL fIsOpen      = AIDoorIsOpen(pDoor->obj);
                  BOOL fWasAIOpened = FALSE;
                  BOOL fWasAIUnlocked = FALSE;

                  AutoIPtr(LinkQuery);
                  pLinkQuery = g_pAIDoorLinks->Query(LINKOBJ_WILDCARD, pDoor->obj);
                  if (!pLinkQuery->Done())
                  {
                      int doorflags = *((int *)pLinkQuery->Data());
                      fWasAIOpened = doorflags & kWasAIOpened;
                      fWasAIUnlocked = doorflags & kWasAIUnlocked;
//                     fWasAIOpened = *((BOOL *)pLinkQuery->Data());
                  }
                  SafeRelease(pLinkQuery);

                  if (!fIsOpen && AICanOpenDoor(GetID(), pDoor->obj))
                  {
                     //BOOL trueVal = TRUE; //unused, was sent into AddFull below.
                     int doorflags = 0;
                     doorflags |= kWasAIOpened;
                     if (ObjComputeLockedState(pDoor->obj)) //is it locked?
                         doorflags |= kWasAIUnlocked;  //if it we had to unlock it, we unlocked it.
                     if (pDoor->flags & kAIDF_ExDoor)
                         doorflags |= kWasAIExDoor;
                     g_pAIDoorLinks->AddFull(GetID(), pDoor->obj, &doorflags);

                     m_fWaiting = TRUE;
                     AIOpenDoor(GetID(), pDoor->obj);
                     m_DoorWait.Reset();

                     pResultGoal->dir   = m_pAIState->GetFacingAng();
                     pResultGoal->dest  = *m_pAIState->GetLocation();
                     pResultGoal->speed = kAIS_Stopped;
                     return TRUE;
                  }
                  else if (fIsOpen)
                  {
                     int doorflags = 0;
                     if (fWasAIOpened) doorflags |= kWasAIOpened;
                     if (fWasAIUnlocked) doorflags |= kWasAIUnlocked;
                     if (pDoor->flags & kAIDF_ExDoor) doorflags |= kWasAIExDoor;
                     g_pAIDoorLinks->AddFull(GetID(), pDoor->obj, &doorflags);
                     return TRUE;
                  }
               }
            }
         }
      }
   }
   return FALSE; // didn't change the goal
}

///////////////////////////////////////

STDMETHODIMP_(BOOL) cAIDoorMovReg::WantsInterrupt()
{
   if (m_fWaiting && m_DoorWait.Expired())
   {
      m_fWaiting = FALSE;
      return TRUE;
   }
   return FALSE;
}

///////////////////////////////////////////////////////////////////////////////
