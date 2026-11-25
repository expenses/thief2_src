/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

////////////////////////////////////////////////////////////////////////////////
// $Header: r:/t2repos/thief2/src/dark/crjoint.cpp,v 1.9 1998/10/23 01:49:25 CCAROLLO Exp $
//
// Creature joint accessor 
//

#include <matrix.h>

#include <creatur_.h>
#include <creature.h>
#include <crjoint.h>
#include <wrtype.h>
#include <wrfunc.h>

#include <objedit.h> // for nice naming in Assert messages

// Must be last header
#include <dbmem.h>

////////////////////////////////////////

// For sdescs and stuff that want string names of joints
char *g_pJointNames[kCJ_NumCreatureJoints + 1] = 
{
   "N/A",
   "Head",
   "Neck",
   "Abdomen",
   "Butt",
   "Left Shoulder",
   "Right Shoulder",
   "Left Elbow",
   "Right Elbow",
   "Left Wrist",
   "Right Wrist",
   "Left Fingers",
   "Right Fingers",
   "Left Hip",
   "Right Hip",
   "Left Knee",
   "Right Knee",
   "Left Ankle",
   "Right Ankle",
   "Left Toe",
   "Right Toe",
   "Tail",
};

////////////////////////////////////////

int GetCreatureJointID(ObjID creature, int joint)
{
   cCreature *pCreature = CreatureFromObj(creature);
   AssertMsg2(pCreature,"GetCreatureJointId: pCreature NULL for %s joint %d\n",ObjEditName(creature),joint);
   if (!pCreature)
      return 0;

   const sCreatureDesc *pCDesc = pCreature->GetCreatureDesc();

   return pCDesc->pJointMap[joint];
}

////////////////////////////////////////

mxs_vector &GetCreatureJointPos(ObjID creature, int joint)
{
   cCreature *pCreature = CreatureFromObj(creature);
   AssertMsg2(pCreature,"GetCreatureJointPos: pCreature NULL for %s joint %d\n",ObjEditName(creature),joint);
   if (!pCreature)
   {
      static mxs_vector zero_pos;
      return zero_pos;
   }

   const sCreatureDesc *pCDesc = pCreature->GetCreatureDesc();

   if (pCDesc->pJointMap[joint] == -1)
   {
      Warning(("Invalid joint %d for creature %s\n", joint, ObjWarnName(creature)));
      return pCreature->GetJoint(0);
   }
       
   return pCreature->GetJoint(pCDesc->pJointMap[joint]);
}

////////////////////////////////////////

mxs_matrix &GetCreatureJointOrient(ObjID creature, int joint)
{
   cCreature *pCreature = CreatureFromObj(creature);
   AssertMsg2(pCreature,"GetCreatureJointOrient: pCreature NULL for %s joint %d\n",ObjEditName(creature),joint);
   if (!pCreature)
   {
      static mxs_matrix ident_orient = { 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0 };
      return ident_orient;
   }

   const sCreatureDesc *pCDesc = pCreature->GetCreatureDesc();

   if ((joint == kCJ_Neck || joint == kCJ_Head) && pCDesc->canHeadTrack)
      return pCreature->GetHeadOrient();
   else
   {
      if (pCDesc->pJointMap[joint] == -1)
      {
         Warning(("Invalid joint %d for creature %s\n", joint, ObjWarnName(creature)));
         return pCreature->GetJointOrient(0);
      }
               
      return pCreature->GetJointOrient(pCDesc->pJointMap[joint]);
   }
}

////////////////////////////////////////

void GetCreatureJointPosC(ObjID creature, int joint, mxs_vector *vec)
{
   cCreature *pCreature = CreatureFromObj(creature);

   if (!pCreature)
   {
      mx_zero_vec(vec);
      return;
   }

   const sCreatureDesc *pCDesc = pCreature->GetCreatureDesc();
   int id = pCDesc->pJointMap[joint];

   if (id == -1)
   {
      *vec = pCreature->GetJoint(0);
      return;
   }

   if (joint == kCJ_Head && pCDesc->canHeadTrack)
   {
      mxs_matrix rel;

      mx_mult_mat(&rel, &pCreature->GetHeadOrient(), &pCreature->GetJointOrient(pCDesc->pJointMap[kCJ_Neck]));
      const mxs_vector *pNeck = &pCreature->GetJoint(pCDesc->pJointMap[kCJ_Neck]);
      const mxs_vector *pHead = &pCreature->GetJoint(pCDesc->pJointMap[kCJ_Head]);
      mx_sub_vec(vec, pHead, pNeck);
      mx_mat_muleq_vec(&rel, vec);
      mx_addeq_vec(vec, pNeck);
      return;
   }

   *vec = pCreature->GetJoint(id);
}

////////////////////////////////////////

void  GetCreatureJointOrientC(ObjID creature, int joint, mxs_matrix *mat)
{
   *mat = GetCreatureJointOrient(creature, joint);
}

////////////////////////////////////////

void GetCreatureJointPosAndOrient(ObjID creature, int joint, mxs_vector *pos, mxs_matrix *orient)
{
   cCreature *pCreature = CreatureFromObj(creature);
   AssertMsg2(pCreature,"GetCreatureJointPosAndOrient: pCreature NULL for %s joint %d\n",ObjEditName(creature),joint);
   AssertMsg1(joint >= 0 && joint < kCJ_NumCreatureJoints, "GetCreatureJointPosAndOrient: invalid joint index %d\n", joint);

   if (!pCreature)
   {
      mx_identity_mat(orient);
      mx_zero_vec(pos);
      return;
   }

   const sCreatureDesc *pCDesc = pCreature->GetCreatureDesc();

   if (joint == kCJ_Neck && pCDesc->canHeadTrack)
   {
      *pos = pCreature->GetJoint(pCDesc->pJointMap[kCJ_Neck]);
      *orient = pCreature->GetHeadOrient();
      return;
   }

   if (joint == kCJ_Head && pCDesc->canHeadTrack)
   {
      mxs_matrix rel;

      mx_mult_mat(&rel, &pCreature->GetHeadOrient(), &pCreature->GetJointOrient(pCDesc->pJointMap[kCJ_Neck]));
      const mxs_vector *pNeck = &pCreature->GetJoint(pCDesc->pJointMap[kCJ_Neck]);
      const mxs_vector *pHead = &pCreature->GetJoint(pCDesc->pJointMap[kCJ_Head]);
      mx_sub_vec(pos, pHead, pNeck);
      mx_mat_muleq_vec(&rel, pos);
      mx_addeq_vec(pos, pNeck);
      mx_mul_mat(orient, &rel, &pCreature->GetJointOrient(pCDesc->pJointMap[kCJ_Head]));
      return;
   }

   int id = pCDesc->pJointMap[joint];
   if (id == -1)
   {
      *pos = pCreature->GetJoint(0);
      *orient = pCreature->GetJointOrient(0);
      return;
   }
   *pos = pCreature->GetJoint(id);
   *orient = pCreature->GetJointOrient(id);
}

const sCreatureDesc *GetCreatureJointPosAndOrientRef(ObjID creature, int joint, mxs_vector **ppos, mxs_matrix **porient, mxs_matrix *orientBuf, mxs_vector *posBuf)
{
   static mxs_vector zero_pos;
   static mxs_matrix ident_orient = { 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0 };

   cCreature *pCreature = creature ? CreatureFromObj(creature) : NULL;
   if (!pCreature)
   {
      *ppos = &zero_pos;
      *porient = &ident_orient;
      return NULL;
   }

   const sCreatureDesc *pCDesc = pCreature->GetCreatureDesc();

   if (joint == kCJ_Neck && pCDesc->canHeadTrack)
   {
      *ppos = &pCreature->GetJoint(pCDesc->pJointMap[kCJ_Neck]);
      *porient = &pCreature->GetHeadOrient();
      return pCDesc;
   }

   if (joint == kCJ_Head && pCDesc->canHeadTrack)
   {
      int neck = pCDesc->pJointMap[kCJ_Neck];
      int head = pCDesc->pJointMap[kCJ_Head];
      mxs_matrix rel;

      mx_mult_mat(&rel, &pCreature->GetHeadOrient(), &pCreature->GetJointOrient(neck));
      mx_sub_vec(posBuf, &pCreature->GetJoint(head), &pCreature->GetJoint(neck));
      mx_mat_muleq_vec(&rel, posBuf);
      mx_addeq_vec(posBuf, &pCreature->GetJoint(neck));
      mx_mul_mat(orientBuf, &rel, &pCreature->GetJointOrient(head));
      *ppos = posBuf;
      *porient = orientBuf;
      return pCDesc;
   }

   int id = pCDesc->pJointMap[joint];
   if (id == -1)
   {
      *ppos = &pCreature->GetJoint(0);
      *porient = &pCreature->GetJointOrient(0);
      return pCDesc;
   }
   *ppos = &pCreature->GetJoint(id);
   *porient = &pCreature->GetJointOrient(id);
   return pCDesc;
}

BOOL GetCreatureNeckLoc(ObjID creature, Location *loc)
{
   cCreature *pCreature;
   int neck;
   Location neckLoc;

   if (creature == OBJ_NULL)
      return FALSE;

   pCreature = CreatureFromObj(creature);
   if (pCreature == NULL)
      return FALSE;

   neck = pCreature->GetCreatureDesc()->pJointMap[kCJ_Neck];
   if (neck == -1)
      return FALSE;

   MakeLocationFromVector(&neckLoc, &pCreature->GetJoint(neck));
   if (ComputeCellForLocation(&neckLoc) != CELL_INVALID)
   {
      *loc = neckLoc;
      return TRUE;
   }
   return FALSE;
}

////////////////////////////////////////



