#include <binrstyp.h>
#include <resapi.h>
#include <resbase.h>
#include <storeapi.h>
#include <aggmemb.h>

class cBinaryResourceType :
	public IResType
{
public:
	DECLARE_UNAGGREGATABLE();

	// Get the name of this type. This is an arbitrary static string,
	// which should ideally be unique.
	const char* STDMETHODCALLTYPE GetName();

	// Get the extensions that this type supports. This will call the callback
	// once for each supported extension.
	void STDMETHODCALLTYPE EnumerateExts(tResEnumExtsCallback callback, void* pClientData);

	// Return TRUE iff the given extension is legal for this type. Arguably
	// redundant with EnumerateExts, but it is useful for efficiency reasons
	// to have both.
	BOOL STDMETHODCALLTYPE IsLegalExt(const char* pExt);

	// Create a new resource of this type from the specified IStore, with
	// the given name. If ppResMem is non-null, it gives the memory
	// manager for this data. Returns NULL iff it can't create the IRes
	// for some reason. It should make sure that the resource knows its
	// name and storage, from the params.
	//
	// Note that this does not actually read any data in, or even open
	// up the stream in the IStore; it just sets things up so that later
	// operations can do so.
	IRes* STDMETHODCALLTYPE CreateRes(
		IStore* pStore,
		const char* pName,
		const char* pExt,
		IResMemOverride** ppResMem);
};

IMPLEMENT_UNAGGREGATABLE_SELF_DELETE(cBinaryResourceType, IResType);

const char* STDMETHODCALLTYPE cBinaryResourceType::GetName()
{
	return RESTYPE_BINARY;
}

void STDMETHODCALLTYPE cBinaryResourceType::EnumerateExts(tResEnumExtsCallback callback, void* pClientData)
{
	callback(".bin", this, pClientData);
	callback(".cal", this, pClientData);
	callback(".mi", this, pClientData);
	callback(".mc", this, pClientData);
}

BOOL STDMETHODCALLTYPE cBinaryResourceType::IsLegalExt(const char* pExt)
{
	return TRUE;
}

IRes* STDMETHODCALLTYPE cBinaryResourceType::CreateRes(IStore* pStore, const char* pName, const char* pExt, IResMemOverride** ppResMem)
{
#ifdef DEBUG
	if (!IsLegalExt(pExt))
	{
		Warning(("cBinaryResourceType called for illegal extension %s\n", pExt));
		return NULL;
	}
#endif
	return new cResourceBase<IRes, &IID_IRes>(pStore, pName, this);
}

IResType* MakeBinaryResourceType()
{
	return new cBinaryResourceType();
}

class cRawTextResourceType :
	public IResType
{
public:
	DECLARE_UNAGGREGATABLE();

	const char* STDMETHODCALLTYPE GetName();
	void STDMETHODCALLTYPE EnumerateExts(tResEnumExtsCallback callback, void* pClientData);
	BOOL STDMETHODCALLTYPE IsLegalExt(const char* pExt);
	IRes* STDMETHODCALLTYPE CreateRes(
		IStore* pStore,
		const char* pName,
		const char* pExt,
		IResMemOverride** ppResMem);
};

IMPLEMENT_UNAGGREGATABLE_SELF_DELETE(cRawTextResourceType, IResType);

const char* STDMETHODCALLTYPE cRawTextResourceType::GetName()
{
	return RESTYPE_RAWTEXT;
}

void STDMETHODCALLTYPE cRawTextResourceType::EnumerateExts(tResEnumExtsCallback callback, void* pClientData)
{
	callback(".txt", this, pClientData);
}

BOOL STDMETHODCALLTYPE cRawTextResourceType::IsLegalExt(const char* pExt)
{
	return TRUE;
}

class cRawTextResource : public cResourceBase<IRes, &IID_IRes>
{
public:
	cRawTextResource(IStore* pStore, const char* pName, IResType* pType)
		: cResourceBase<IRes, &IID_IRes>(pStore, pName, pType) {}

	void* STDMETHODCALLTYPE LoadData(ulong* pSize, ulong* pTimestamp, IResMemOverride* pResMem);
};

void* cRawTextResource::LoadData(ulong* pSize, ulong* pTimestamp, IResMemOverride* pResMem)
{
	if (!pResMem)
		return NULL;

	cAutoResThreadLock lock;

	IStoreStream* pStream = OpenStream();
	if (!pStream)
		return NULL;

	long nSize = pStream->GetSize();
	if (pSize)
		*pSize = nSize;
	if (pTimestamp)
		*pTimestamp = pStream->LastModified();

	if (nSize == 0)
	{
		pStream->Close();
		pStream->Release();
		return NULL;
	}

	char* pData = (char*)pResMem->ResMalloc(nSize + 1);
	pStream->Read(nSize, pData);
	pStream->Close();
	pStream->Release();
	pData[nSize] = 0;
	return pData;
}

IRes* STDMETHODCALLTYPE cRawTextResourceType::CreateRes(IStore* pStore, const char* pName, const char* pExt, IResMemOverride** ppResMem)
{
	return new cRawTextResource(pStore, pName, this);
}

IResType* MakeRawTextResourceType()
{
	return new cRawTextResourceType();
}

class cSubtitleResourceType : public IResType
{
public:
	DECLARE_UNAGGREGATABLE();

	const char* STDMETHODCALLTYPE GetName();
	void STDMETHODCALLTYPE EnumerateExts(tResEnumExtsCallback callback, void* pClientData);
	BOOL STDMETHODCALLTYPE IsLegalExt(const char* pExt);
	IRes* STDMETHODCALLTYPE CreateRes(IStore* pStore, const char* pName, const char* pExt, IResMemOverride** ppResMem);
};

IMPLEMENT_UNAGGREGATABLE_SELF_DELETE(cSubtitleResourceType, IResType);

const char* STDMETHODCALLTYPE cSubtitleResourceType::GetName()
{
	return RESTYPE_SUBTITLES;
}

void STDMETHODCALLTYPE cSubtitleResourceType::EnumerateExts(tResEnumExtsCallback callback, void* pClientData)
{
	callback(".sub", this, pClientData);
}

BOOL STDMETHODCALLTYPE cSubtitleResourceType::IsLegalExt(const char* pExt)
{
	return _stricmp(".sub", pExt) == 0;
}

IRes* STDMETHODCALLTYPE cSubtitleResourceType::CreateRes(IStore* pStore, const char* pName, const char* pExt, IResMemOverride** ppResMem)
{
	return new cResourceBase<IRes, &IID_IRes>(pStore, pName, this);
}

IResType* MakeSubtitleResourceType()
{
	return new cSubtitleResourceType();
}
