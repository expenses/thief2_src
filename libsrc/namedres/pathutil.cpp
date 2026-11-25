#include <lg.h>
#include "pathutil.h"

#include <cstring>

void GetPathTop(const char* pFullPath, char* pTopLevel, const char** ppPathRest)
{
	if (!pFullPath || !pTopLevel || !ppPathRest)
		return;

	int i = 0;
	char c;
	for (c = *pFullPath; c != '\0' && c != '\\' && c != '/'; c = pFullPath[i])
		++i;

	if (i + 2 > 32)
	{
		memmove(pTopLevel, pFullPath, 30);
		pTopLevel[30] = '\\';
		pTopLevel[31] = '\0';
	}
	else
	{
		memmove(pTopLevel, pFullPath, i);
		pTopLevel[i] = '\\';
		pTopLevel[i + 1] = '\0';
	}

	if (c != '\0')
		*ppPathRest = &pFullPath[i + 1];
	else
		*ppPathRest = &pFullPath[i];
}

BOOL PathAndName(const char* pPathName, char* pPath, char* pName)
{
	if (!pPathName || !pPath || !pName)
		return FALSE;

	int nSize = strlen(pPathName);
	*pPath = '\0';
	*pName = '\0';
	if (!nSize)
		return FALSE;

	int i;
	if (nSize > 544)
		goto fail;

	for (i = nSize - 1; i >= 0 && pPathName[i] != '\\' && pPathName[i] != '/'; --i)
		;
	if (nSize - i > 32)
		goto fail;

	memmove(pName, &pPathName[i + 1], nSize - i);
	if (i < 0)
		return FALSE;

	if (i + 1 < 512)
	{
		memmove(pPath, pPathName, i + 1);
		pPath[i + 1] = '\0';
		return TRUE;
	}

fail:
	*pPath = '\0';
	*pName = '\0';
	return FALSE;
}

void GetNormalizedPath(const char* pOldPath, char** ppNewPath)
{
	if (!pOldPath)
	{
		*ppNewPath = NULL;
		return;
	}

	int nameLen = strlen(pOldPath);
	char lastChar = (nameLen > 0) ? pOldPath[nameLen - 1] : '\0';
	BOOL needSlash = FALSE;

	if (lastChar != '\\' && lastChar != '/')
	{
		++nameLen;
		needSlash = TRUE;
	}

	*ppNewPath = (char*)operator new(nameLen + 1);
	const char* p = pOldPath;
	char* pNewPath = *ppNewPath;

	while (*p != '\0')
	{
		if (*p == '\\' || *p == '/')
		{
			*pNewPath++ = '\\';
			++p;
			while (*p != '\0' && (*p == '\\' || *p == '/'))
				++p;
		}
		else
			*pNewPath++ = *p++;
	}

	if (needSlash)
		*pNewPath++ = '\\';

	*pNewPath = '\0';
}
