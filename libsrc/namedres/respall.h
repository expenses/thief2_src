#pragma once

#include <resbase.h>

enum ePalKind
{
	kPalBMP = 0x0,
	kPalCEL = 0x1,
	kPalGIF = 0x2,
	kPalPCX = 0x3,
	kPalTGA = 0x4,
	kPalPNG = 0x5,
	kPalUnused6 = 0x6,
};

class cPaletteResource : public cResourceBase<IRes, &IID_IRes>
{
public:
	cPaletteResource(IStore* pStore,
		const char* pName,
		IResType* pType,
		ePalKind kind);

	void* STDMETHODCALLTYPE LoadData(ulong* pSize,
		ulong* pTimestamp,
		IResMemOverride* pResMem);

	int STDMETHODCALLTYPE ExtractPartial(const long nStart,
		const long nEnd,
		void* pBuf);

	void STDMETHODCALLTYPE ExtractBlocks(void* pBuf,
		const long nSize,
		tResBlockCallback,
		void* pCallbackData);

protected:
	ePalKind m_Kind;
};
