/*
@Copyright Looking Glass Studios, Inc.
1996,1997,1998,1999,2000 Unpublished Work.
*/

///////////////////////////////////////////////////////////////////////////////
// $Header: r:/t2repos/thief2/src/ai/aicbrvan.h,v 1.1 1999/03/25 17:31:19 JON Exp $
//
//
//

#ifndef __AICBRVAN_H
#define __AICBRVAN_H

#include <aicbrnew.h>
#include <aicbrmod.h>
#include <aicbrngd.h>

#pragma once
#pragma pack(4)

///////////////////////////////////////////////////////////////////////////////

class cAIRangedVantage: public cAIRangedMode
{
public:
   cAIRangedVantage(cAINewRangedSubcombat* pOwner);

   virtual eAIRangedModeID GetModeID(void) const;
   virtual const char* GetName(void) const;

   virtual int SuggestApplicability(void);
   virtual int SuggestInterrupt(void);
   virtual BOOL CheckPreconditions(void);
   virtual cAIAction* SuggestAction(void); 

private:
   BOOL SelectVantageLoc(void);
   float EvaluateLoc(ObjID markerObj, const mxs_vector& pt_loc);

   mxs_vector* m_pLoc;
   sPointBias m_PointBiasList[MAX_POINT_BIASES];
};
 
///////////////////////////////////////////////////////////////////////////////

inline cAIRangedVantage::cAIRangedVantage(cAINewRangedSubcombat* pOwner): cAIRangedMode(pOwner) {}

inline eAIRangedModeID cAIRangedVantage::GetModeID(void) const {return kAIRC_VantageMode;}
inline const char* cAIRangedVantage::GetName(void) const {return "Vantage";}

///////////////////////////////////////////////////////////////////////////////

#pragma pack()

#endif /* !__AICBRVAN_H */


