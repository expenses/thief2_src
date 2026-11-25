#pragma once

#include <loopapi.h>
#include <looptype.h>

#include <dlist.h>

struct sModeData
{
	sModeData() : dispatch(NULL), flags(128) { }
	sModeData(struct ILoopDispatch* dispatch, sLoopFrameInfo frame, uint flags)
		: dispatch(dispatch), frame(frame), flags(flags) { }

	ILoopDispatch* dispatch;
	sLoopFrameInfo frame;
	uint flags;
};

class cLoopModeElem : public cDListNode <cLoopModeElem, 1>
{
public:
	cLoopModeElem(const sModeData& data)
		: modedata(data) { }

	sModeData modedata;
};

class cLoopModeStack : public cDList<cLoopModeElem, 1>
{
public:
	cLoopModeStack() { }

	void Push(const sModeData& data);

	sModeData Pop()
	{
		cLoopModeElem* first = GetFirst();
		if (!first)
			return sModeData();

		sModeData outval = first->modedata;
		Remove(first);
		delete first;
		return outval;
	}

	sModeData* Top()
	{
		return &GetFirst()->modedata;
	}
};