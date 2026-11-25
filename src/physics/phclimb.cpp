/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

//////////////////////////////////////////////////////////////////////////////
// $Header: r:/t2repos/thief2/src/physics/phclimb.cpp,v 1.30 1999/12/02 17:15:45 BFarquha Exp $
//
// Physics climbing api functions
//

#include <lg.h>
#include <config.h>
#include <matrix.h>

#include <port.h>

#include <objpos.h>
#include <objedit.h>
#include <textarch.h>
#include <label.h>
#include <schema.h>
#include <plyrmov.h>
#include <plyrmode.h>
#include <playrobj.h>
#include <simtime.h>

#include <physapi.h>
#include <phcore.h>
#include <phmods.h>
#include <phmod.h>
#include <phmodobb.h>
#include <phmodsph.h>
#include <phprop.h>
#include <phcontct.h>
#include <phutils.h>
#include <phmoapi.h>
#include <physcast.h>
#include <aiman.h>

#include <phclimb.h>
#include <phmodata.h>


// Must be last header
#include <dbmem.h>

extern int g_NewMantle;
extern float g_fNewMantleFwd;

BOOL CheckMantleOrLedge(ObjID objID, cPhysModel *pModel, BOOL bLedge);

static BOOL MantleIgnoreObj(ObjID obj, const cPhysModel *pModel, void *pData)
{
   return obj != (ObjID)pData;
}


///////////////////////////////////////

BOOL PhysObjIsClimbing(ObjID objID)
{
   cPhysModel *pModel;

   if ((pModel = g_PhysModels.GetActive(objID)) == NULL)
   {
      Warning(("PhysObjIsClimbing: %s has no active models\n", ObjWarnName(objID)));
      return FALSE;
   }

   return pModel->IsClimbing();
}

///////////////////////////////////////

BOOL PhysObjIsRopeClimbing(ObjID objID)
{
   cPhysModel *pModel;

   if ((pModel = g_PhysModels.GetActive(objID)) == NULL)
   {
      Warning(("PhysObjIsRopeClimbing: %s has no active models\n", ObjWarnName(objID)));
      return FALSE;
   }

   return pModel->IsRopeClimbing();
}

///////////////////////////////////////

BOOL PhysObjIsMantling(ObjID objID)
{
   cPhysModel *pModel;

   if ((pModel = g_PhysModels.GetActive(objID)) == NULL)
   {
      Warning(("PhysObjIsMantling: %s has no active models\n", ObjWarnName(objID)));
      return FALSE;
   }

   return pModel->IsMantling();
}

///////////////////////////////////////

void BreakClimb(ObjID objID, BOOL jumping, BOOL jump_thru)
{
   cPhysModel *pModel;

   if ((pModel = g_PhysModels.GetActive(objID)) == NULL)
   {
      Warning(("BreakClimb: %s has no active physics models\n", ObjWarnName(objID)));
      return;
   }

   if (!pModel->IsPlayer() && !pModel->IsAvatar())
      return;

   ObjID climbing_obj = pModel->GetClimbingObj();

   if (climbing_obj != OBJ_NULL)
   {
      jump_thru = pModel->IsRopeClimbing();

      mxs_vector normal;

      mx_zero_vec(&normal);
      if (GetObjTextureIdx(climbing_obj) >= 0)
      {
         // Texture
         cFaceContactList *pFaceContactList;

         for (int i=0; i<pModel->NumSubModels(); i++)
         {
            if (pModel->GetFaceContacts(i, &pFaceContactList))
            {
               cFaceContact *pFaceContact;

               pFaceContact = pFaceContactList->GetFirst();
               while (pFaceContact)
               {
                  if (pFaceContact->GetObjID() == climbing_obj)
                  {
                     mx_copy_vec(&normal, &pFaceContact->GetNormal());
                     break;
                  }

                  pFaceContact = pFaceContact->GetNext();
               }
            }
         }
      }
      else
      {
         // Object
         cPhysModel *pModel2 = g_PhysModels.Get(climbing_obj);

         if (pModel2)
         {
            if (pModel2->GetType(0) == kPMT_OBB)
            {
               cPhysSubModelInst *pObjContact;

               // Are we close enough to the top to jump through?
               mxs_matrix orien;
               mxs_vector top_pt;
               mxs_vector offset;
               mxs_vector proj_pt;

               mx_ang2mat(&orien, &pModel2->GetRotation());
               mx_scale_add_vec(&top_pt, &pModel2->GetLocationVec(), &orien.vec[2], ((cPhysOBBModel *)pModel2)->GetEdgeLengths().z / 2);

               mx_sub_vec(&offset, &pModel->GetLocationVec(), &pModel2->GetLocationVec());
               mx_scale_add_vec(&proj_pt, &pModel2->GetLocationVec(), &orien.vec[2], mx_dot_vec(&offset, &orien.vec[2]));

               if (mx_dist2_vec(&top_pt, &proj_pt) < 1)
                  jump_thru = TRUE;
               else
               {
                  // Find which submodel we're attached to
                  for (int i=0; i<pModel->NumSubModels() && IsZeroVector(normal); i++)
                  {
                     if (GetObjectContacts(pModel->GetObjID(), i, pModel, &pObjContact))
                     {
                        while (pObjContact)
                        {
                           if (pModel2 == pObjContact->GetPhysicsModel())
                           {
                              cFaceContact faceContact((cPhysOBBModel *)pModel2, pObjContact->GetSubModId());
                              mx_copy_vec(&normal, &faceContact.GetNormal());
                              break;
                           }

                           pObjContact = pObjContact->GetNext();
                        }
                     }
                  }
               }
            }
            else
            if (pModel2->IsRope())
               jump_thru = TRUE;
            else
               Warning(("BreakClimb: unknown physics model type on obj %d\n", pModel2->GetObjID()));
         }
         else
            Warning(("BreakClimb: no physics model on climbing obj %d\n", climbing_obj));
      }

      if (jump_thru)
      {
         mxs_matrix orien;

         mx_ang2mat(&orien, &pModel->GetRotation());
         mx_copy_vec(&normal, &orien.vec[0]);
         mx_scaleeq_vec(&normal, 2.0);
         mx_scale_addeq_vec(&normal, &orien.vec[2], 0.1);

         cPhysModel *pClimbModel;

         if ((pClimbModel = g_PhysModels.Get(climbing_obj)) == NULL)
         {
            Warning(("BreakClimb: no physics on climbing obj %d?\n", climbing_obj));
            return;
         }

         if (pClimbModel->IsRope())
            pClimbModel->SetObjectPassThru(1.0);
      }

      if (IsZeroVector(normal))
         Warning(("BreakClimb: unable to find climbing object to break from\n"));
      else
      if (jumping)
      {
         mxs_matrix orien;
         mxs_vector jump_dir;

         mx_ang2mat(&orien, &pModel->GetRotation());

         if (mx_dot_vec(&orien.vec[0], &normal) > 0)
         {
            if (jump_thru)
               mx_copy_vec(&jump_dir, &normal);
            else
            {
               // facing away from climbing surface, just jump
               mx_copy_vec(&jump_dir, &orien.vec[0]);
            }
         }
         else
         {
            // reflect from climbing surface
            mx_copy_vec(&jump_dir, &orien.vec[0]);

            mxs_vector into_norm;
            mx_scale_vec(&into_norm, &normal, mx_dot_vec(&jump_dir, &normal)  * 2);

            mx_subeq_vec(&jump_dir, &into_norm);
            mx_scaleeq_vec(&jump_dir, 0.5);
         }

         mxs_vector velocity;

         mx_copy_vec(&velocity, &pModel->GetVelocity());
         mx_scale_addeq_vec(&velocity, &jump_dir, 5.0);
         pModel->GetDynamics()->SetVelocity(velocity);
      }

      for (int i=0; i<pModel->NumSubModels(); i++)
      {
         pModel->DestroyAllTerrainContacts(i);
         DestroyAllObjectContacts(objID, i, pModel);
      }

      if (pModel->IsPlayer())
         pModel->SetSpringTension(PLAYER_HEAD, DEFAULT_SPRING_TENSION);

      cPlayerMovement *pMove = g_pPlayerMovement;
      pModel->SetClimbingObj(OBJ_NULL);
      pModel->SetRopeSegment(-1);

      pMove->SetGroundObj(OBJ_NULL);

      if (PlayerObjectExists())
      {
         mxs_vector foot_loc;
         PhysGetSubModLocation(PlayerObject(), PLAYER_FOOT, &foot_loc);
         pMove->SetLeaveGroundZ(foot_loc.z);
      }

      if (jumping)
         g_pPlayerMode->SetMode(kPM_Jump);
      else
         g_pPlayerMode->SetMode(kPM_Stand);
   }
}

////////////////////////////////////////

BOOL CheckClimb(ObjID objID)
{
   cPhysModel *pModel;

   if ((pModel = g_PhysModels.GetActive(objID)) == NULL)
   {
      Warning(("CheckClimb: %s has no active physics models\n", ObjWarnName(objID)));
      return FALSE;
   }

   if ((!pModel->IsPlayer() && !pModel->IsAvatar()) || pModel->IsGhost())
      return FALSE;

   mxs_matrix orien;

   mx_ang2mat(&orien, &pModel->GetRotation());

   cFaceContactList *pFaceContactList;

   for (int i=0; i<pModel->NumSubModels(); i++)
   {
      if (pModel->GetFaceContacts(i, &pFaceContactList))
      {
         cFaceContact *pFaceContact;

         pFaceContact = pFaceContactList->GetFirst();
         while (pFaceContact)
         {
            if (FALSE) // don't climb on walls, spidey
            {
               if (mx_dot_vec(&orien.vec[0], &pFaceContact->GetNormal()) <= 0.0)
               {
                  // Set the internal info
                  pModel->SetClimbingObj(pFaceContact->GetObjID());

                  // Update constraints
                  ConstrainFromTerrain(pModel, i);

                  if (PlayerObjectExists() && (objID == PlayerObject()))
                  {
                     mxs_vector foot_loc;
                     PhysGetSubModLocation(PlayerObject(), PLAYER_FOOT, &foot_loc);

                     g_pPlayerMode->SetMode(kPM_Climb);
                     g_pPlayerMovement->SetGroundObj(pFaceContact->GetObjID());
                     g_pPlayerMovement->SetLastFoot(foot_loc, GetSimTime());
                  }

                  return TRUE;
               }
            }

            pFaceContact = pFaceContact->GetNext();
         }
      }

      cPhysSubModelInst *pObjContact;

      if (GetObjectContacts(pModel->GetObjID(), i, pModel, &pObjContact))
      {
         cPhysModel *pModel2;
         int j;

         while (pObjContact)
         {
            pModel2 = pObjContact->GetPhysicsModel();
            j = pObjContact->GetSubModId();

            if (pModel2->GetType(0) == kPMT_OBB)
            {
               if (((cPhysOBBModel *)pModel2)->GetClimbableSides() & (1 << j))
               {
                  mxs_vector face_normal;

                  ((cPhysOBBModel *)pModel2)->GetNormal(j, &face_normal);

                  if (mx_dot_vec(&orien.vec[0], &face_normal) <= 0.0)
                  {
                     // Set the internal info
                     pModel->SetClimbingObj(pModel2->GetObjID());

                     // Update constraints
                     ConstrainFromObjects(pModel, i);

                     if (PlayerObjectExists() && (objID == PlayerObject()))
                     {
                        mxs_vector foot_loc;
                        PhysGetSubModLocation(PlayerObject(), PLAYER_FOOT, &foot_loc);

                        g_pPlayerMode->SetMode(kPM_Climb);
                        g_pPlayerMovement->SetGroundObj(pModel2->GetObjID());
                        g_pPlayerMovement->SetLastFoot(foot_loc, GetSimTime());
                     }

                     return TRUE;
                  }
               }
            }
            else
            if (pModel2->IsRope())
            {
               mxs_vector to_rope;

               mx_sub_vec(&to_rope, &pModel2->GetLocationVec(j), &pModel->GetLocationVec(i));
               if (mx_dot_vec(&orien.vec[0], &to_rope) > 0)
               {
                  pModel->SetClimbingObj(pModel2->GetObjID());

                  if (j < 1)
                     pModel->SetRopeSegment(1);
                  else
                  if (j > pModel2->NumSubModels())
                     pModel->SetRopeSegment(pModel2->NumSubModels());
                  else
                     pModel->SetRopeSegment(j);

                  ConstrainFromObjects(pModel, i);

                  mxs_vector vel, add_vel;
                  mx_copy_vec(&vel, &pModel2->GetVelocity(j));

                  if (pModel->IsPlayer())
                     mx_scale_vec(&add_vel, &pModel->GetVelocity(PLAYER_HEAD), 5.0);
                  else
                     mx_scale_vec(&add_vel, &pModel->GetVelocity(), pModel->GetDynamics()->GetMass() * 0.1);
                  add_vel.z = 0;
                  mx_addeq_vec(&vel, &add_vel);
                  pModel2->GetDynamics(j)->SetVelocity(vel);

                  if (PlayerObjectExists() && (objID == PlayerObject()))
                  {
                     mxs_vector foot_loc;
                     PhysGetSubModLocation(PlayerObject(), PLAYER_FOOT, &foot_loc);

                     g_pPlayerMode->SetMode(kPM_Climb);
                     g_pPlayerMovement->SetGroundObj(pModel2->GetObjID());
                     g_pPlayerMovement->SetLastFoot(foot_loc, GetSimTime());
                  }

                  return TRUE;
               }
            }

            pObjContact = pObjContact->GetNext();
         }
      }
   }

   return FALSE;
}

////////////////////////////////////////

void BreakMantle(ObjID objID, BOOL jumping)
{
   cPhysModel *pModel;
   mxs_vector offset;

   if ((pModel = g_PhysModels.GetActive(objID)) == NULL)
   {
      Warning(("BreakMantle: %s has no active physics models\n", ObjWarnName(objID)));
      return;
   }

   if (!pModel->IsPlayer())
      return;

   BOOL newMantle = g_NewMantle;

   if (jumping)
   {
      int state = pModel->GetMantlingState();

      if ((state == 3) || (state == 4))
      {
         if (!newMantle && (state == 3))
            pModel->SetMantlingTime(0.4);
         pModel->SetMantlingState(state | 0x10);
         return;
      }

      if (state & 0x10)
         return;
   }

   if (pModel->GetMantlingState() >= 3)
      g_pPlayerMovement->m_LastMantleTime = GetSimTime();

   BOOL ledge = newMantle && (pModel->GetMantlingState() > 2);

   mx_mk_vec(&offset, 0, 0, PLAYER_HEAD_POS);
   if (ledge)
      offset.z = PlayerMotionTable[kMoCrouch].offset[0].vec.z - 0.07 + PLAYER_HEAD_POS;
   pModel->SetSubModOffset(PLAYER_HEAD, offset);
   mx_mk_vec(&offset, 0, 0, PLAYER_BODY_POS);
   pModel->SetSubModOffset(PLAYER_BODY, offset);
   mx_mk_vec(&offset, 0, 0, PLAYER_KNEE_POS);
   pModel->SetSubModOffset(PLAYER_KNEE, offset);
   mx_mk_vec(&offset, 0, 0, PLAYER_SHIN_POS);
   pModel->SetSubModOffset(PLAYER_SHIN, offset);
   mx_mk_vec(&offset, 0, 0, PLAYER_FOOT_POS);
   pModel->SetSubModOffset(PLAYER_FOOT, offset);

   pModel->SetSpringTension(PLAYER_HEAD, DEFAULT_SPRING_TENSION);

   PhysSetModLocation(objID, (mxs_vector *)&pModel->GetLocationVec());

   PlayerMotionActivate(kMoEnable);
   pModel->SetMantlingState(0);

   mxs_matrix orien;
   mx_ang2mat(&orien, &pModel->GetRotation());

   mxs_vector target_loc = pModel->GetLocationVec();
   mxs_vector delta;

   BOOL found_valid = PhysObjValidPos(objID, NULL);

   for (float dist = 0.1; (dist < 4.0) && !found_valid; dist += 0.1)
   {
      mx_scale_add_vec(&target_loc, &pModel->GetLocationVec(), &orien.vec[0], -dist);
      mx_sub_vec(&delta, &target_loc, &pModel->GetLocationVec());

      if (PhysObjValidPos(objID, &delta))
         found_valid = TRUE;

      if (!found_valid)
      {
         mx_scale_add_vec(&target_loc, &pModel->GetLocationVec(), &orien.vec[2], dist);
         mx_sub_vec(&delta, &target_loc, &pModel->GetLocationVec());

         if (PhysObjValidPos(objID, &delta))
            found_valid = TRUE;
      }
   }

   if (found_valid)
      PhysSetModLocation(objID, &target_loc);

   if (ledge)
   {
      pModel->SetSpringTension(PLAYER_HEAD, 0.35 * DEFAULT_SPRING_TENSION);
      pModel->SetMantlingState(6);
      pModel->SetMantlingTime(0);
      mx_mk_vec(&offset, 0, 0, PLAYER_HEAD_POS);
      pModel->SetSubModOffset(PLAYER_HEAD, offset);
   }
}

////////////////////////////////////////

static inline BOOL CanMantleOnto(ObjID objid)
{
   BOOL bCanMantle;

   if (!g_pPhysCanMantleProp || !g_pPhysCanMantleProp->Get(objid, &bCanMantle))
      return TRUE;

   return bCanMantle;
}


////////////////////////////////////////

BOOL MantleCastClear(cPhysModel *pModel, Location *pStart, Location *pEnd, mxs_vector *pMoveDir)
{
   mxs_matrix orien;
   mxs_vector ledge_offset;
   mxs_real   radius = ((cPhysSphereModel *)pModel)->GetRadius(PLAYER_HEAD);
   ObjID      hit_obj = 0;
   Location   hit_loc;
   Location   start_loc, end_loc;
   mx_mk_vec(&ledge_offset, 0, 0, 3.5);

   mx_ang2mat(&orien, &pModel->GetRotation());

   MakeHintedLocationFromVector(&start_loc, &pModel->GetLocationVec(PLAYER_HEAD), &pModel->GetLocation(PLAYER_HEAD));
   MakeHintedLocationFromVector(&end_loc, &start_loc.vec, &start_loc);

   mx_addeq_vec(&end_loc.vec, &ledge_offset);

   // Cast up
   #ifndef SHIP
   if (config_is_defined("MantleSpew"))
   {
      mprintf("Casting up from %g %g %g\n", start_loc.vec.x, start_loc.vec.y, start_loc.vec.z);
      mprintf("             to %g %g %g\n", end_loc.vec.x, end_loc.vec.y, end_loc.vec.z);
   }
   #endif

   if (PhysRaycast(start_loc, end_loc, &hit_loc, &hit_obj, 0, kCollideOBB | kCollideTerrain) != kCollideNone)
   {
      #ifndef SHIP
      if (config_is_defined("MantleSpew"))
         mprintf("Mantle up failed\n");
      #endif

      return FALSE;
   }

   MakeHintedLocationFromVector(&start_loc, &end_loc.vec, &start_loc);

   mx_copy_vec(&(*pMoveDir), &orien.vec[0]);
   (*pMoveDir).z = 0;
   if (!IsZeroVector((*pMoveDir)))
      mx_normeq_vec(&(*pMoveDir));
   mx_scaleeq_vec(&(*pMoveDir), radius * 2);

   mx_addeq_vec(&end_loc.vec, &(*pMoveDir));

   // Cast forward
   #ifndef SHIP
   if (config_is_defined("MantleSpew"))
   {
      mprintf("Casting forward from %g %g %g\n", start_loc.vec.x, start_loc.vec.y, start_loc.vec.z);
      mprintf("                  to %g %g %g\n", end_loc.vec.x, end_loc.vec.y, end_loc.vec.z);
   }
   #endif

   hit_obj = 0;
   if (PhysRaycast(start_loc, end_loc, &hit_loc, &hit_obj, 0, kCollideOBB | kCollideTerrain) != kCollideNone)
   {
      #ifndef SHIP
      if (config_is_defined("MantleSpew"))
         mprintf("Mantle forward failed\n");
      #endif

      return FALSE;
   }

   *pStart = start_loc;
   *pEnd = end_loc;
   return TRUE;
}

BOOL CanMantleOntoNonAI(ObjID objid)
{
   BOOL bCanMantle;

   if (g_pPhysCanMantleProp && g_pPhysCanMantleProp->Get(objid, &bCanMantle))
      return bCanMantle;

   if (g_pAIManager && (bool)g_pAIManager->AccessAI(objid))
      return FALSE;

   return TRUE;
}

BOOL MantleHeadingTowardsTarget(cPhysModel *pModel)
{
   mxs_matrix orien;
   mxs_vector heading, dir;

   mx_ang2mat(&orien, &pModel->GetRotation());
   heading = orien.vec[0];
   heading.z = 0;
   if (!(mx_mag2_vec(&heading) < 0.0001))
      mx_normeq_vec(&heading);

   pModel->GetMantlingDir(&dir);
   return mx_dot_vec(&heading, &dir) > -0.35;
}

////////////////////////////////////////

BOOL CheckMantle(ObjID objID, BOOL bLedge)
{
   cPhysModel *pModel;

   if ((pModel = g_PhysModels.GetActive(objID)) == NULL)
   {
      Warning(("CheckMantle: %s has no active physics models\n", ObjWarnName(objID)));
      return FALSE;
   }

   if (!pModel->IsPlayer() || !g_pPlayerMode->IsJumping())
      return FALSE;

   if (g_NewMantle)
      return CheckMantleOrLedge(objID, pModel, bLedge);

   mxs_matrix orien;
   mxs_vector ledge_offset;
   mxs_vector facing;
   mxs_vector movement_dir;
   mxs_real   radius = ((cPhysSphereModel *)pModel)->GetRadius(PLAYER_HEAD);
   ObjID      hit_obj;

   Location start_loc, end_loc, hit_loc, hit_loc2;

   mx_mk_vec(&ledge_offset, 0, 0, 3.5);

   mx_ang2mat(&orien, &pModel->GetRotation());

   PhysRaycastSetCallback(MantleIgnoreObj, (void *)objID);

   MakeHintedLocationFromVector(&start_loc, &pModel->GetLocationVec(PLAYER_HEAD), &pModel->GetLocation(PLAYER_HEAD));
   MakeHintedLocationFromVector(&end_loc, &start_loc.vec, &start_loc);

   mx_addeq_vec(&end_loc.vec, &ledge_offset);

   // Cast up
   if (PhysRaycast(start_loc, end_loc, &hit_loc, &hit_obj, 0, kCollideOBB | kCollideTerrain) & kCollideAll)
   {
      PhysRaycastClearCallback();
      return FALSE;
   }

   MakeHintedLocationFromVector(&start_loc, &end_loc.vec, &start_loc);

   mx_copy_vec(&facing, &orien.vec[0]);
   facing.z = 0;
   if (!IsZeroVector(facing))
      mx_normeq_vec(&facing);
   mx_scale_vec(&movement_dir, &facing, radius * 2);

   mx_addeq_vec(&end_loc.vec, &movement_dir);

   // Cast forward
   if (PhysRaycast(start_loc, end_loc, &hit_loc, &hit_obj, 0, kCollideOBB | kCollideTerrain) & kCollideAll)
   {
      PhysRaycastClearCallback();
      return FALSE;
   }

   MakeHintedLocationFromVector(&start_loc, &end_loc.vec, &start_loc);
   mx_scale_addeq_vec(&end_loc.vec, &ledge_offset, -2.0);

   // Cast downward
   hit_obj = 0;
   if ((PhysRaycast(start_loc, end_loc, &hit_loc, &hit_obj, 0, kCollideOBB | kCollideTerrain) & kCollideAll) && CanMantleOnto(hit_obj))
   {
      mxs_vector target_pos;

      // Find forward surface
      MakeHintedLocationFromVector(&start_loc, &pModel->GetLocationVec(PLAYER_HEAD), &pModel->GetLocation(PLAYER_HEAD));
      MakeLocationFromVector(&end_loc, &start_loc.vec);

      mx_addeq_vec(&end_loc.vec, &movement_dir);

      hit_obj = 0;
      if ((PhysRaycast(start_loc, end_loc, &hit_loc2, &hit_obj, 0, kCollideOBB | kCollideTerrain) & kCollideAll) && CanMantleOnto(hit_obj))
      {
         mx_copy_vec(&target_pos, &hit_loc2.vec);
         mx_scale_addeq_vec(&target_pos, &facing, radius * -1.1); // pull back a radius
         target_pos.z = hit_loc.vec.z + (radius * 1.02) - PLAYER_HEAD_POS + 1.0; // and just over the lip

         pModel->SetMantlingTargVec(target_pos);
         pModel->SetMantlingState(1);

         PlayerMotionActivate(kMoDisable);
      }
      else
      {
         MakeHintedLocationFromVector(&start_loc, &pModel->GetLocationVec(PLAYER_BODY), &pModel->GetLocation(PLAYER_BODY));
         mx_add_vec(&end_loc.vec, &start_loc.vec, &movement_dir);

         hit_obj = 0;
         if ((PhysRaycast(start_loc, end_loc, &hit_loc2, &hit_obj, 0, kCollideOBB | kCollideTerrain) & kCollideAll) && CanMantleOnto(hit_obj))
         {
            mx_copy_vec(&target_pos, &hit_loc2.vec);
            mx_scale_addeq_vec(&target_pos, &facing, radius * -1.1);
            target_pos.z = hit_loc.vec.z + (radius * 1.02) - PLAYER_HEAD_POS + 1.0;

            pModel->SetMantlingTargVec(target_pos);
            pModel->SetMantlingState(1);

            PlayerMotionActivate(kMoDisable);
         }
         else
         {
            MakeHintedLocationFromVector(&start_loc, &pModel->GetLocationVec(PLAYER_FOOT), &pModel->GetLocation(PLAYER_FOOT));
            mx_add_vec(&end_loc.vec, &start_loc.vec, &movement_dir);

            hit_obj = 0;
            if ((PhysRaycast(start_loc, end_loc, &hit_loc2, &hit_obj, 0, kCollideOBB | kCollideTerrain) & kCollideAll) && CanMantleOnto(hit_obj))
            {
               mx_copy_vec(&target_pos, &hit_loc2.vec);
               mx_scale_addeq_vec(&target_pos, &facing, radius * -1.1);
               target_pos.z = hit_loc.vec.z + (radius * 1.02) - PLAYER_HEAD_POS + 1.0;

               pModel->SetMantlingTargVec(target_pos);
               pModel->SetMantlingState(1);

               PlayerMotionActivate(kMoDisable);
            }
            else
            {
               mx_copy_vec(&target_pos, &pModel->GetLocationVec(PLAYER_BODY));
               target_pos.z = hit_loc.vec.z + (radius * 1.02) - PLAYER_HEAD_POS + 1.0;

               pModel->SetMantlingTargVec(target_pos);
               pModel->SetMantlingState(1);

               PlayerMotionActivate(kMoDisable);
            }
         }
      }

   }

   if (pModel->IsMantling())
   {
      mxs_vector target_pos;
      mxs_vector delta;

      pModel->GetMantlingTargVec(&target_pos);

      mx_sub_vec(&delta, &target_pos, &pModel->GetLocationVec());
      if (!PhysObjValidPos(objID, &delta))
      {
         BreakMantle(objID, FALSE);
         PhysRaycastClearCallback();
         return FALSE;
      }

      mx_addeq_vec(&delta, &movement_dir);
      delta.z += -PLAYER_FOOT_POS;
      if (!PhysObjValidPos(objID, &delta))
      {
         BreakMantle(objID, FALSE);
         PhysRaycastClearCallback();
         return FALSE;
      }

      long time = GetSimTime();
      if (time - pModel->GetLastMantleTime() > 300)
      {
         pModel->SetLastMantleTime(time);

         Label grunt = {"garclimb"};
         SchemaPlay(&grunt, NULL, NULL);
      }

      PhysRaycastClearCallback();

      pModel->SetMantlingTime(0);
      pModel->SetMantlingDir(facing.x, facing.y);

      return TRUE;
   }

   PhysRaycastClearCallback();
   return FALSE;
}

class cMantleRaycastCallback
{
public:
   cMantleRaycastCallback(ObjID objID) { PhysRaycastSetCallback(MantleIgnoreObj, (void *)objID); }
   ~cMantleRaycastCallback()           { PhysRaycastClearCallback(); }
};

#define kNewMantleCollide  (kCollideSphere | kCollideSphereHat | kCollideOBB | kCollideTerrain)
#define kNewMantleProbeRadius  0.48f

static BOOL CheckNewMantle(ObjID objID, cPhysModel *pModel)
{
   int state = pModel->GetMantlingState();

   if ((state != 0) && (state != 6) && (state != 7))
      return FALSE;

   mxs_matrix orien;
   mxs_vector ledge_offset;
   mxs_vector facing;
   mxs_vector movement_dir;
   mxs_vector probe_dir;
   mxs_vector hit_normal, hit_normal2;
   mxs_vector target_pos;
   mxs_vector delta;
   mxs_real   radius = ((cPhysSphereModel *)pModel)->GetRadius(PLAYER_HEAD);
   mxs_real   hit_time;
   mxs_real   dist, fwd, small_radius, z;
   ObjID      hit_obj;
   double     crouch_height, diameter, min_drop, up, min_fwd, drop, fwd_dist, fwd_dist2, clearance;

   Location start_loc, end_loc, hit_loc, hit_loc2, top_loc, probe_start, probe_end;

   mx_ang2mat(&orien, &pModel->GetRotation());

   cMantleRaycastCallback callback(objID);

   crouch_height = PlayerMotionTable[kMoCrouch].offset[0].vec.z + PLAYER_HEIGHT + 0.01;
   diameter = radius + radius;
   min_drop = crouch_height * 0.9 - diameter;
   mx_mk_vec(&ledge_offset, 0, 0, min_drop + radius + 3.5 + 0.01);
   up = ledge_offset.z;

   MakeHintedLocationFromVector(&start_loc, &pModel->GetLocationVec(PLAYER_HEAD), &pModel->GetLocation(PLAYER_HEAD));

   MakeHintedLocationFromVector(&end_loc, &start_loc.vec, &start_loc);
   mx_addeq_vec(&end_loc.vec, &ledge_offset);

   // Cast up
   if (PhysRaycastEx(start_loc, end_loc, &hit_loc, &hit_time, &hit_obj, NULL, radius, kNewMantleCollide) & kCollideAll)
   {
      dist = end_loc.vec.z - start_loc.vec.z;
      if (!(dist * hit_time > min_drop + 1.5 + 0.02))
         return FALSE;

      up = dist * hit_time - 0.02;
      end_loc = start_loc;
      end_loc.vec.z = up + start_loc.vec.z;
      end_loc.cell = CELL_INVALID;
   }

   dist = radius + 0.1;
   if (g_pPlayerMode->GetMode() == kPM_Swim)
      dist += 0.4;

   min_fwd = g_fNewMantleFwd * radius;

   MakeHintedLocationFromVector(&start_loc, &end_loc.vec, &start_loc);

   mx_copy_vec(&facing, &orien.vec[0]);
   facing.z = 0;
   if (!(mx_mag2_vec(&facing) < 0.0001))
      mx_normeq_vec(&facing);
   mx_scale_vec(&movement_dir, &facing, dist);

   mx_addeq_vec(&end_loc.vec, &movement_dir);

   // Cast forward
   if (PhysRaycastEx(start_loc, end_loc, &hit_loc, &hit_time, &hit_obj, NULL, radius, kNewMantleCollide) & kCollideAll)
   {
      mx_sub_vec(&delta, &hit_loc.vec, &start_loc.vec);
      dist = sqrt((double)mx_mag2_vec(&delta));
      if (dist >= min_fwd)
         goto shorten;

      if (!(up > 0.05))
         return FALSE;

      MakeHintedLocationFromVector(&probe_start, &pModel->GetLocationVec(PLAYER_HEAD), &pModel->GetLocation(PLAYER_HEAD));
      probe_start.vec.z += 0.7;
      MakeHintedLocationFromVector(&probe_end, &probe_start.vec, &probe_start);
      mx_scale_addeq_vec(&probe_end.vec, &facing, radius + 0.2);

      if (PhysRaycastEx(probe_start, probe_end, &hit_loc, &hit_time, &hit_obj, NULL, kNewMantleProbeRadius, kNewMantleCollide) & kCollideAll)
      {
         if (!(up > 3.05))
            return FALSE;

         probe_start.vec.z += 3.0;
         probe_start.cell = CELL_INVALID;
         probe_end.vec.z += 3.0;
         if (PhysRaycastEx(probe_start, probe_end, &hit_loc, &hit_time, &hit_obj, NULL, kNewMantleProbeRadius, kNewMantleCollide) & kCollideAll)
            return FALSE;
      }

      MakeHintedLocationFromVector(&probe_start, &probe_end.vec, &probe_end);
      probe_end.vec.z = (start_loc.vec.z + radius) - 0.5;
      if (!(PhysRaycastEx(probe_start, probe_end, &hit_loc, &hit_time, &hit_obj, NULL, kNewMantleProbeRadius, kNewMantleCollide) & kCollideAll))
         return FALSE;

      end_loc.vec.z = (((hit_loc.vec.z + 0.5) - 0.02) - radius) - 0.02;
      start_loc.vec.z = end_loc.vec.z;
      start_loc.cell = CELL_INVALID;
      if (!(pModel->GetLocationVec(PLAYER_HEAD).z <= end_loc.vec.z))
         return FALSE;

      if (PhysRaycastEx(start_loc, end_loc, &hit_loc, &hit_time, &hit_obj, NULL, radius, kNewMantleCollide) & kCollideAll)
      {
         mx_sub_vec(&delta, &hit_loc.vec, &start_loc.vec);
         dist = mx_mag_vec(&delta);
         if (!(dist >= min_fwd))
            return FALSE;
shorten:
         dist -= 0.02;
         mx_scale_vec(&movement_dir, &facing, dist);
         mx_add_vec(&end_loc.vec, &start_loc.vec, &movement_dir);
      }
   }

   ledge_offset.z = (radius - (end_loc.vec.z - pModel->GetLocationVec(PLAYER_FOOT).z)) + 1.5;
   if (!(ledge_offset.z < 0))
      return FALSE;

   MakeHintedLocationFromVector(&start_loc, &end_loc.vec, &start_loc);
   top_loc = start_loc;
   ledge_offset.x = 0;
   ledge_offset.y = 0;
   mx_addeq_vec(&end_loc.vec, &ledge_offset);

   // Cast downward
   hit_obj = 0;
   if ((PhysRaycastEx(start_loc, end_loc, &hit_loc, &hit_time, &hit_obj, &hit_normal, radius, kNewMantleCollide) & kCollideAll) &&
       (hit_normal.z > 0.5) && CanMantleOntoNonAI(hit_obj))
   {
      drop = start_loc.vec.z - hit_loc.vec.z;
      if (drop < min_drop)
         return FALSE;

      // Find forward surface
      MakeHintedLocationFromVector(&start_loc, &pModel->GetLocationVec(PLAYER_BODY), &pModel->GetLocation(PLAYER_BODY));
      fwd = radius * 0.475;
      fwd_dist = fwd;
      mx_scale_vec(&movement_dir, &facing, fwd);
      MakeLocationFromVector(&end_loc, &start_loc.vec);
      mx_addeq_vec(&end_loc.vec, &movement_dir);

      hit_obj = 0;
      if (!(PhysRaycastEx(start_loc, end_loc, &hit_loc2, &hit_time, &hit_obj, &hit_normal2, radius, kNewMantleCollide) & kCollideAll) ||
          !CanMantleOntoNonAI(hit_obj))
      {
         MakeHintedLocationFromVector(&start_loc, &pModel->GetLocationVec(PLAYER_HEAD), &pModel->GetLocation(PLAYER_HEAD));
         MakeLocationFromVector(&end_loc, &start_loc.vec);
         mx_addeq_vec(&end_loc.vec, &movement_dir);

         hit_obj = 0;
         if ((PhysRaycastEx(start_loc, end_loc, &hit_loc2, &hit_time, &hit_obj, &hit_normal2, radius, kNewMantleCollide) & kCollideAll) &&
             CanMantleOntoNonAI(hit_obj) && (hit_time * fwd_dist < 1000.0))
            goto found;

         start_loc.cell = CELL_INVALID;
         start_loc.vec.z += (pModel->GetLocationVec(PLAYER_HEAD).z - start_loc.vec.z) * 0.5;
         small_radius = radius * 0.7;
         fwd_dist2 = (radius - small_radius) + fwd_dist;
         mx_scale_vec(&probe_dir, &facing, fwd_dist2);
         MakeLocationFromVector(&end_loc, &start_loc.vec);
         mx_addeq_vec(&end_loc.vec, &probe_dir);

         hit_obj = 0;
         if ((PhysRaycastEx(start_loc, end_loc, &hit_loc2, &hit_time, &hit_obj, &hit_normal2, small_radius, kNewMantleCollide) & kCollideAll) &&
             CanMantleOntoNonAI(hit_obj) && (hit_time * fwd_dist2 < 1000.0))
            goto found;

         start_loc.cell = CELL_INVALID;
         start_loc.vec.z = (hit_loc.vec.z - radius) - 0.1;
         if (!(pModel->GetLocationVec(PLAYER_HEAD).z < start_loc.vec.z))
            goto done;

         MakeLocationFromVector(&end_loc, &start_loc.vec);
         mx_addeq_vec(&end_loc.vec, &movement_dir);

         hit_obj = 0;
         if (!((PhysRaycastEx(start_loc, end_loc, &hit_loc2, &hit_time, &hit_obj, &hit_normal2, radius, kNewMantleCollide) & kCollideAll) &&
               CanMantleOntoNonAI(hit_obj) && (hit_time * fwd_dist < 1000.0)))
            goto done;
      }
found:
      if (mx_dot_vec(&hit_normal2, &facing) < -0.6)
      {
         MakeHintedLocationFromVector(&start_loc, &pModel->GetLocationVec(PLAYER_HEAD), &pModel->GetLocation(PLAYER_HEAD));
         mx_copy_vec(&target_pos, &start_loc.vec);
         target_pos.z = hit_loc.vec.z + (radius * 0.02) - PLAYER_HEAD_POS + 1.0; // just over the lip

         clearance = crouch_height - diameter + 1.0;
         if (drop < clearance - 0.02)
         {
            MakeHintedLocationFromVector(&start_loc, &top_loc.vec, &top_loc);
            MakeLocationFromVector(&end_loc, &top_loc.vec);
            end_loc.vec.z = (clearance - drop) + top_loc.vec.z;

            if (PhysRaycastEx(start_loc, end_loc, &hit_loc2, &hit_time, &hit_obj, NULL, radius, kNewMantleCollide) & kCollideAll)
            {
               z = 1.0 - (clearance - (hit_loc2.vec.z - hit_loc.vec.z));
               if (z < 0.02)
                  target_pos.z = hit_loc.vec.z - PLAYER_HEAD_POS + 0.02;
               else
                  target_pos.z = hit_loc.vec.z - PLAYER_HEAD_POS + z;
            }
         }

         if (target_pos.z < pModel->GetLocationVec().z)
            target_pos.z = pModel->GetLocationVec().z;

         if (pModel->GetMantlingState() == 6)
            pModel->SetSpringTension(PLAYER_HEAD, DEFAULT_SPRING_TENSION);

         pModel->SetMantlingTargVec(target_pos);
         pModel->SetMantlingState(1);

         PlayerMotionActivate(kMoDisable);
      }
   }

done:
   if (pModel->IsMantling())
   {
      long time = GetSimTime();
      if (time - pModel->GetLastMantleTime() > 300)
      {
         pModel->SetLastMantleTime(time);

         Label grunt = {"garclimb"};
         SchemaPlay(&grunt, NULL, NULL);
      }

      pModel->SetMantlingTime(0);
      pModel->SetMantlingDir(facing.x, facing.y);

      mxs_vector zero;
      mx_zero_vec(&zero);
      pModel->GetDynamics()->SetVelocity(zero);

      return TRUE;
   }

   return FALSE;
}

BOOL CheckMantleOrLedge(ObjID objID, cPhysModel *pModel, BOOL bLedge)
{
   if (CheckNewMantle(objID, pModel))
      return TRUE;

   if (bLedge && pModel->GetMantlingState() == 0)
   {
      mxs_vector targ = pModel->GetLocationVec();
      pModel->SetMantlingTime(0);
      pModel->SetMantlingTargVec(targ);
      pModel->SetMantlingState(7);
   }
   return FALSE;
}

void UnstickPlayer()
{
   if (!PlayerObjectExists())
      return;

   ePlayerMode mode = g_pPlayerMode->GetMode();
   if ((mode == kPM_Dead) || (mode == kPM_Climb))
      return;

   cPhysModel *pModel = g_PhysModels.GetActive(PlayerObject());
   if ((pModel == NULL) || pModel->IsMantling() || pModel->IsClimbing())
      return;

   mxs_matrix orien;
   mxs_vector facing;
   mxs_vector targ_loc;

   mx_ang2mat(&orien, &pModel->GetRotation());

   mx_copy_vec(&facing, &orien.vec[0]);
   facing.z = 0;
   if (!IsZeroVector(facing))
      mx_normeq_vec(&facing);

   pModel->SetMantlingTime(0);
   pModel->SetMantlingDir(facing.x, facing.y);

   mx_add_vec(&targ_loc, &pModel->GetLocationVec(PLAYER_HEAD), &facing);
   pModel->SetMantlingTargVec(targ_loc);
   pModel->SetMantlingState(3);

   PlayerMotionActivate(kMoDisable);

   mxs_vector zero;
   mx_zero_vec(&zero);

   pModel->GetDynamics()->SetVelocity(zero);

   pModel->SetLocationVec(pModel->GetLocationVec(PLAYER_HEAD));
   pModel->SetSubModOffset(PLAYER_HEAD, zero);
   pModel->SetSubModOffset(PLAYER_BODY, zero);
   pModel->SetSubModOffset(PLAYER_KNEE, zero);
   pModel->SetSubModOffset(PLAYER_SHIN, zero);
   pModel->SetSubModOffset(PLAYER_FOOT, zero);

   for (int i = PLAYER_FOOT; i <= PLAYER_SHIN; i++)
      pModel->DestroyAllTerrainContacts(i);

   pModel->SetSpringTension(PLAYER_HEAD, 0.02 * DEFAULT_SPRING_TENSION);
}


////////////////////////////////////////

void UpdateMantling(cPhysModel *pModel, mxs_real dt)
{
   ObjID  hit_obj;

   switch (pModel->GetMantlingState() & 0xF)
   {
      case 1:
      {
         pModel->SetMantlingTime(pModel->GetMantlingTime() + dt);

         if (!MantleHeadingTowardsTarget(pModel))
         {
            BreakMantle(pModel->GetObjID(), FALSE);
            return;
         }

         if (pModel->GetMantlingTime() > 0.3)
         {
            pModel->SetMantlingTime(0);
            pModel->SetMantlingState(2);

            if (g_NewMantle)
            {
               pModel->SetSpringTension(PLAYER_HEAD, 0.02 * DEFAULT_SPRING_TENSION);

               mxs_vector offset = pModel->GetSubModOffset(PLAYER_HEAD);

               for (int i = PLAYER_FOOT; i <= PLAYER_SHIN; i++)
               {
                  pModel->SetSubModOffset(i, offset);
                  pModel->DestroyAllTerrainContacts(i);
                  pModel->SetLocationVec(i, pModel->GetLocationVec(PLAYER_HEAD));
               }
            }
         }
         else
         {
            mxs_vector targ_vec;

            targ_vec.x = pModel->GetLocationVec(PLAYER_HEAD).x;
            targ_vec.y = pModel->GetLocationVec(PLAYER_HEAD).y;
            targ_vec.z = pModel->GetLocationVec().z;

            pModel->SetTargetLocation(targ_vec);
         }
         break;
      }

      // Rising vertically, in order to get our head in the proper position
      case 2:
      {
         mxs_vector delta_pos;
         mxs_vector targ_vec;

         pModel->SetMantlingTime(pModel->GetMantlingTime() + dt);

         // Set up our target location
         pModel->GetMantlingTargVec(&targ_vec);
         pModel->SetTargetLocation(targ_vec);

         mx_sub_vec(&delta_pos, &pModel->GetTargetLocation(PLAYER_HEAD), &pModel->GetLocationVec(PLAYER_HEAD));

         mxs_real dist2 = mx_mag2_vec(&delta_pos);

         // Are we ready to move on?
         if ((0.0001 > dist2) || (pModel->GetMantlingTime() > 4.0))
         {
            mxs_vector zero;
            mx_zero_vec(&zero);

            if (!MantleHeadingTowardsTarget(pModel))
            {
               BreakMantle(pModel->GetObjID(), FALSE);
               return;
            }

            // Shrink inside a single sphere
            pModel->SetLocationVec(pModel->GetLocationVec(PLAYER_HEAD));
            pModel->SetSubModOffset(PLAYER_HEAD, zero);
            pModel->SetSubModOffset(PLAYER_BODY, zero);
            pModel->SetSubModOffset(PLAYER_KNEE, zero);
            pModel->SetSubModOffset(PLAYER_SHIN, zero);
            pModel->SetSubModOffset(PLAYER_FOOT, zero);

            mxs_vector facing;
            mxs_vector targ_loc;

            // Find our forward-moving target
            pModel->GetMantlingDir(&facing);
            mx_copy_vec(&targ_loc, &pModel->GetLocationVec());

            if (g_NewMantle)
            {
               mxs_real dist = PLAYER_RADIUS * 2;
               mxs_real hit_time;
               ObjID    hit_obj;
               Location start_loc, end_loc, hit_loc;

               PhysRaycastSetCallback(MantleIgnoreObj, (void *)pModel->GetObjID());

               MakeLocationFromVector(&start_loc, &pModel->GetLocationVec());
               MakeLocationFromVector(&end_loc, &pModel->GetLocationVec());
               mx_scale_add_vec(&end_loc.vec, &start_loc.vec, &facing, dist);

               if (PhysRaycastEx(start_loc, end_loc, &hit_loc, &hit_time, &hit_obj, NULL, PLAYER_RADIUS, kNewMantleCollide) & kCollideAll)
               {
                  hit_time *= dist;
                  if (hit_time > 0.03)
                     dist = hit_time - 0.03;
                  else
                     dist = hit_time;
                  mx_scale_addeq_vec(&targ_loc, &facing, dist);
                  PhysRaycastClearCallback();
               }
               else
                  mx_scale_addeq_vec(&targ_loc, &facing, PLAYER_RADIUS * 2);
            }
            else
               mx_scale_addeq_vec(&targ_loc, &facing, PLAYER_RADIUS * 2);

            pModel->SetMantlingTargVec(targ_loc);
            pModel->SetTargetLocation(pModel->GetLocationVec(PLAYER_HEAD));

            pModel->SetSpringTension(PLAYER_HEAD, 0.02 * DEFAULT_SPRING_TENSION);

            pModel->SetMantlingState(3);
            pModel->SetMantlingTime(0);
         }
         else
         {
            // Adjust spring tension for smooth transition
            mxs_real spring_amt = dist2;

            if (spring_amt < 1)
               spring_amt = 1.0;
            else
               spring_amt = 1.0 / spring_amt;

            pModel->SetSpringTension(PLAYER_HEAD, spring_amt * DEFAULT_SPRING_TENSION);

            pModel->SetTargetLocation(targ_vec);
         }

         break;
      }

      // Mashed into a ball, moving forward
      case 3:
      {
         mxs_vector targ_vec;

         // Set up our target location
         pModel->GetMantlingTargVec(&targ_vec);
         pModel->SetTargetLocation(targ_vec);

         pModel->SetMantlingTime(pModel->GetMantlingTime() + dt);

         if (g_NewMantle && (g_NewMantle != 2) && (pModel->GetMantlingState() & 0x10) && (pModel->GetMantlingTime() > 0.15))
            pModel->SetMantlingTime(0.4);

         if (pModel->GetMantlingTime() > 0.4)
         {
            mxs_vector targ_loc;
            mxs_vector offset;

            g_pPlayerMovement->m_LastMantleTime = GetSimTime();

            mx_mk_vec(&offset, 0, 0, -PLAYER_FOOT_POS - PLAYER_RADIUS - 1.0);
            mx_add_vec(&targ_loc, &pModel->GetLocationVec(), &offset);

            mx_mk_vec(&offset, 0, 0, PLAYER_HEAD_POS);
            if (g_NewMantle)
               offset.z = PlayerMotionTable[kMoCrouch].offset[0].vec.z - 0.05 + (mxs_real)PLAYER_HEAD_POS;
            pModel->SetSubModOffset(PLAYER_HEAD, offset);

            pModel->SetMantlingTargVec(targ_loc);
            pModel->SetTargetLocation(targ_loc);

            if (g_NewMantle || !(pModel->GetMantlingState() & 0x10))
            {
               Label grunt = {"garclimbend"};
               SchemaPlay(&grunt, NULL, NULL);
            }

            pModel->SetMantlingState((pModel->GetMantlingState() & ~0xF) | 4);
            pModel->SetMantlingTime(0);
         }
         else
         {
            mxs_vector vel;

            mx_copy_vec(&vel, &pModel->GetVelocity(PLAYER_HEAD));
            mx_scaleeq_vec(&vel, 10.0);
            pModel->GetDynamics(PLAYER_HEAD)->SetVelocity(vel);
            pModel->UpdateEndLocation(PLAYER_HEAD, dt);
         }

         break;
      }

      // Mashed into a ball, moving upward
      case 4:
      {
         mxs_vector delta_pos;
         mxs_vector targ_vec;

         // Set up our target location
         pModel->GetMantlingTargVec(&targ_vec);
         pModel->SetTargetLocation(targ_vec);

         mx_sub_vec(&delta_pos, &pModel->GetTargetLocation(PLAYER_HEAD), &pModel->GetLocationVec(PLAYER_HEAD));

         g_pPlayerMovement->m_LastMantleTime = GetSimTime();

         mxs_real dist2 = mx_mag2_vec(&delta_pos);

         // Are we ready to move on?
         if (0.0001 > dist2)
         {
            if (g_NewMantle)
            {
               BreakMantle(pModel->GetObjID(), FALSE);
               return;
            }

            mxs_vector offset;

            mx_mk_vec(&offset, 0, 0, PLAYER_BODY_POS);
            pModel->SetSubModOffset(PLAYER_BODY, offset);
            mx_mk_vec(&offset, 0, 0, PLAYER_KNEE_POS);
            pModel->SetSubModOffset(PLAYER_KNEE, offset);
            mx_mk_vec(&offset, 0, 0, PLAYER_SHIN_POS);
            pModel->SetSubModOffset(PLAYER_SHIN, offset);
            mx_mk_vec(&offset, 0, 0, PLAYER_FOOT_POS);
            pModel->SetSubModOffset(PLAYER_FOOT, offset);

            // Raycast to make sure there's room
            Location start, end, hit;

            MakeLocationFromVector(&start, &targ_vec);
            MakeLocationFromVector(&end, &targ_vec);

            ComputeCellForLocation(&start);
            end.vec.z += PLAYER_FOOT_POS - 1.0;

            if (PhysRaycast(start, end, &hit, &hit_obj, 0) & kCollideAll)
            {
               mx_copy_vec(&targ_vec, &hit.vec);
               targ_vec.z += -PLAYER_FOOT_POS + 0.1;
            }

            pModel->SetTargetLocation(targ_vec);

            pModel->SetMantlingState(5);
         }
         else
         {
            if ((pModel->GetMantlingState() & 0x10) && (dist2 < 0.25))
            {
               BreakMantle(pModel->GetObjID(), FALSE);
               return;
            }

            mxs_vector vel;

            mx_copy_vec(&vel, &pModel->GetVelocity(PLAYER_HEAD));
            if (!g_NewMantle && (pModel->GetMantlingState() & 0x10))
               mx_scaleeq_vec(&vel, min(100.0, max(60.0, 60 / dist2)));
            else
               mx_scaleeq_vec(&vel, min(50.0, max(30.0, 30 / dist2)));
            pModel->GetDynamics(PLAYER_HEAD)->SetVelocity(vel);
            pModel->UpdateEndLocation(PLAYER_HEAD, dt);
         }

         break;
      }

      // Floating, ready to be expanded
      case 5:
         BreakMantle(pModel->GetObjID(), FALSE);

      case 6:
      {
         pModel->SetMantlingTime(pModel->GetMantlingTime() + dt);

         if (pModel->GetMantlingTime() > 0.45)
         {
            pModel->SetSpringTension(PLAYER_HEAD, DEFAULT_SPRING_TENSION);
            pModel->SetMantlingState(0);
            pModel->SetMantlingTime(0);
         }
         break;
      }

      case 7:
      {
         pModel->SetMantlingTime(pModel->GetMantlingTime() + dt);

         if ((pModel->IsPlayer() && !g_pPlayerMode->IsJumping()) || (pModel->GetMantlingTime() > 1.0))
         {
            pModel->SetMantlingState(0);
            pModel->SetMantlingTime(0);
            break;
         }

         mxs_vector targ_vec;

         pModel->GetMantlingTargVec(&targ_vec);
         mxs_real dz = pModel->GetLocationVec().z - targ_vec.z;
         if (!(dz < -4.2))
         {
            CheckNewMantle(pModel->GetObjID(), pModel);
            return;
         }

         pModel->SetMantlingState(0);
         pModel->SetMantlingTime(0);
         break;
      }
   }
}

////////////////////////////////////////

void GetClimbingDir(ObjID objID, mxs_vector *dir)
{
   if (GetObjTextureIdx(objID) >= 0)
   {
      // texture

      // @TODO: look at the poly's v axis
      mx_unit_vec(dir, 2);

   }
   else
   {
      // object

      mxs_matrix orien;
      mx_ang2mat(&orien, &ObjPosGet(objID)->fac);

      mx_copy_vec(dir, &orien.vec[2]);
   }
}
