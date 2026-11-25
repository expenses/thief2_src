#include <defstfct.h>
#include <storedir.h>
#include <lgassert.h>

IMPLEMENT_UNAGGREGATABLE_SELF_DELETE(cDefaultStorageFactory, IStoreFactory);

///////////////////////////////////////////////////////////////////////////////
//
// CLASS: cDefaultStorageFactory
//

void cDefaultStorageFactory::EnumerateTypes(tStoreEnumTypeCallback callback, void* pClientData)
{
}

///////////////////////////////////////

IStore* cDefaultStorageFactory::CreateStore(IStore* pParent, const char* pName, const char* pExt)
{
	BOOL needsData;
	IStore* pStore = NULL;
	IStoreHierarchy* pHier;

	if (strcmp(pExt, "zip") != 0)
	{
		pStore = new cDirectoryStorage(pName);
		needsData = FALSE;
	}
	else
		needsData = TRUE;

	if (pParent)
	{
		if (FAILED(pParent->QueryInterface(IID_IStoreHierarchy, ((void**)(&pHier)))))
		{
#line 51
			CriticalMsg("Couldn't QI a StoreHierarchy!");
			pStore->Release();
			return NULL;
		}
		pHier->RegisterSubstorage(pStore, pStore->GetName());
		pHier->Release();
		if (needsData)
		{
			IStoreStream* pDataStream = pParent->OpenStream(pName, 0);
			if (!pDataStream)
			{
				pStore->Release();
				return NULL;
			}
			if (FAILED(pStore->QueryInterface(IID_IStoreHierarchy, ((void**)(&pHier)))))
			{

				CriticalMsg("Couldn't QI a StoreHierarchy!");
				pStore->Release();
				return NULL;
			}

			pHier->SetDataStream(pDataStream);
			pDataStream->Release();
			pHier->Release();
		}
	}

	return pStore;
}
