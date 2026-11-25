//		Datapath.C		Searches for files in data path
//		Rex E. Bradford (REX)
//
/*
* $Header: x:/prj/tech/libsrc/lg/RCS/datapath.cpp 1.22 1998/05/07 10:05:36 DAVET Exp $
* $Log: datapath.cpp $
 * Revision 1.22  1998/05/07  10:05:36  DAVET
 * putting back version prior to Justin changes
 * 
 * Revision 1.20  1997/11/25  10:57:44  TOML
 * const-ed arguments
 * 
 * Revision 1.19  1997/11/25  10:35:11  TOML
 * C++ compile
 * 
 * Revision 1.18  1997/09/27  12:20:52  JAEMZ
 * Added length arg to datapathfind
 * 
 * Revision 1.17  1997/09/25  14:44:34  JAEMZ
 * added Datapath Copy
 * 
 * Revision 1.16  1997/08/24  17:53:45  NJT
 * balance _findfirst with _closefirst in DatapathFind to avoid windows
 * reboot after program terminates
 * 
 * Revision 1.15  1996/12/12  18:12:25  JAEMZ
 * Added datapathFindFlags to allow searching for files, directories, or whatever
 * 
 * Revision 1.14  1996/12/10  13:24:47  JAEMZ
 * Changed "" includes to <> includes, cause watcom's weird
 * 
 * Revision 1.13  1996/10/21  09:33:23  TOML
 * msvc
 * 
 * Revision 1.12  1996/10/10  11:20:41  TOML
 * msvc
 *
 * Revision 1.11  1995/09/27  16:36:39  mahk
 * Added '+' as a path separator.
 *
 * Revision 1.10  1993/10/21  15:03:30  rex
 * Added DatapathLastPath() routine and update of 'last' var.
 *
 * Revision 1.9  1993/06/17  09:54:44  rex
 * Added DatapathFree() function
 *
 * Revision 1.8  1993/05/27  11:45:05  rex
 * Fixed bug in DatapathFDOpen()
 *
 * Revision 1.7  1993/05/27  11:32:51  rex
 * Added Greg's DatapathFDOpen() func
 *
 * Revision 1.6  1993/05/12  11:54:39  rex
 * Added DatapathFind() function
 *
 * Revision 1.5  1993/03/11  14:39:53  rex
 * Fixed bug in semicolon-delimited paths in DatapathAdd().
 *
 * Revision 1.4  1993/03/10  16:17:32  rex
 * Took out printf() that I put in for debugging--whoops
 *
 * Revision 1.3  1993/03/10  15:49:31  rex
 * Renamed DatapathAdd() to DatapathAddDir()
 * Added DatapathAdd() to add a semicolon-delimited path
 *
 * Revision 1.2  1993/01/29  10:03:20  rex
 * Changed to Malloc() from malloc()
 *
 * Revision 1.1  1993/01/29  09:47:55  rex
 * Initial revision
 *
*/

#include <windows.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <dos.h>
#include <io.h>
#include <lg.h>

#include <datapath.h>
#include <memall.h>
#include <lglog.h>
#include <config.h>
#include <direct.h>
#include <ctype.h>
#include <lg_file.h>
#include <dynfunc.h>

#define min(a, b) ((a < b) ? a : b)

// Use this for watcom
#if defined(__WATCOMC__) || defined(__SC__)
EXTERN int _dp_find_flags_tab[4] = {_A_NORMAL,0,_A_SUBDIR|_A_NORMAL,_A_SUBDIR};
#endif


//	-------------------------------------------------------------
//
//	DatapathFree() frees all paths and clears a datapath.
//
//		pdp = ptr to datapath

void DatapathFree(Datapath *pdp)
{
	int i;

//	Free all allocated paths

	for (i = 0; i < pdp->numDatapaths; i++)
		{
		if (pdp->datapath[i])
			Free(pdp->datapath[i]);
		}

//	Clear structure to 0

	DatapathClear(pdp);
}

//	-------------------------------------------------------------
//
//	DatapathOpen() tries to open a data file for reading.
//	It tries the current directory if the datapath specifies,
//	then all dirs in data path.
//	Should only be used for read modes.
//
//		pdp   = ptr to data path struct
//		fname = filename
//		mode  = file open mode ("r" or "rb", usually)
//
//	Returns: ptr to opened file, or NULL

static Datapath s_ValidModDatapath;

LGFILE *DatapathOpen(Datapath *pdp, const char *fname, const char *mode)
{
	LGFILE *fp;
	int i;
	char buff[128];

//	0 means either current directory or file not found

	pdp->last = 0;

//	Try current directory unless turned off

	if (!pdp->noCurrent)
		{
		fp = lg_fopen(fname, mode);
		if (fp)
			return(fp);
		}

//	Try all dirs

	for (i = 0; i < pdp->numDatapaths; i++)
		{
		strcpy(buff, pdp->datapath[i]);
		strcat(buff, fname);
		fp = lg_fopen(buff, mode);
		if (fp)
			{
			pdp->last = i + 1;
			return(fp);
			}
		}

//	Can't open, return NULL

	return(NULL);
}

//	-------------------------------------------------------------
//
//	DatapathFDOpen() tries to open a data file for reading.
//	It returns a file descriptor, rather than a LGFILE* structure.
//
//	If access&O_CREAT, a fourth argument must be passed that
//	specifies the permissions of the created file (see lg_open()
//	docs for details)
//
//	It tries the current directory if the datapath specifies,
//	then all dirs in data path.
//	Should only be used for read modes.
//
//		pdp    = ptr to data path struct
//		fname  = filename
//		access = lg_open() access flags
//	(opt)	permis = lg_open() create permission flags.
//
//	Returns: descriptor of opened file, or -1

int DatapathFDOpen(Datapath *pdp, const char *fname, int access, ... )
{
	int fd;
	int i;
	int permis = 0;
	char buff[128];
	va_list curr_arg;

//	If creating, set permissions

	if (access & O_CREAT)
		{
		// Get permis.
		va_start( curr_arg, access );
		permis = va_arg( curr_arg, int );
		}

	pdp->find_flags &= ~DP_FOUND_MOD;

//	0 means either current directory or file not found

	pdp->last = 0;

	if (g_pModDatapath && !(pdp->find_flags & DP_FIND_MOD))
		{
		Datapath mod = s_ValidModDatapath;
		mod.find_flags = pdp->find_flags | DP_FIND_MOD;
		fd = DatapathFDOpen(&mod, fname, access, permis);
		if (fd != -1)
			{
			pdp->last = mod.last;
			pdp->find_flags |= DP_FOUND_MOD;
			return(fd);
			}
		}

//	Try current directory unless turned off

	if (!pdp->noCurrent)
		{
		if (access & O_CREAT)
		   fd = lg_open(fname, access, permis);
		else
		   fd = lg_open(fname, access);

		if (fd != -1)
			return(fd);
		}

//	Try all dirs

	for (i = 0; i < pdp->numDatapaths; i++)
		{
		strcpy(buff, pdp->datapath[i]);
		strcat(buff, fname);

		if (access & O_CREAT)
			fd = lg_open(buff, access, permis);
		else
		   fd = lg_open(buff, access);

		if (fd != -1)
			{
			pdp->last = i + 1;
			return(fd);
			}
		}

//	Can't open, return -1

	return(-1);
}

//	--------------------------------------------------------------
//
//	DatapathFind() fills in a buffer with the full pathname of
//		a file, datapath plus filename.  If the file is not found
//		anywhere along the datapath, the buffer will be a null string.
//
//		pdp   = ptr to datapath
//		fname = filename
//		buff  = buffer to fill in
//    len   = length of buffer
//
//	Returns: TRUE if file found (and buffer filled in), FALSE if not found
//				(in which case buffer[0] will be 0.


int DatapathFind(Datapath *pdp, const char *fname, char *buff, int len)
{
	int i;

	if (g_pModDatapath && !(pdp->find_flags & DP_FIND_MOD))
		{
		Datapath mod = s_ValidModDatapath;
		mod.find_flags = pdp->find_flags | DP_FIND_MOD;
		int found = DatapathFind(&mod, fname, buff, len);
		if (found)
			return found;
		}

	for (i = -1; i < pdp->numDatapaths; i++)
		{
		if (i == -1)	// first, possibly try the current directory
			{
			if (pdp->noCurrent)
				continue;	// ... but not if noCurrent
			else
				{
               if (strlen(fname) >= len) {
                  Error(1,"buff len of %d exceeded by %d:\n%s",len,strlen(fname),fname);
               } else {
      				strcpy(buff, fname);
               }
				}
			}
		else
			{
            if (strlen(fname)+strlen(pdp->datapath[i]) >= len) {
               Error(1,"buff len of %d exceeded by %d:\n%s\n%s",len,strlen(fname)+strlen(pdp->datapath[i]),fname,pdp->datapath[i]);
            } else {
      			strcpy(buff, pdp->datapath[i]);
	      		strcat(buff, fname);
            }
			}
		if (lg_fileattr(buff) != -1)
			return TRUE;
		}

//	Can't find!

	buff[0] = 0;
	return FALSE;
}

int DatapathFindInSubDirs(Datapath *pdp, const char *fname, char *buff, int len, char **ppszSubDirs, int nSubDirs)
{
	int i;

	if (g_pModDatapath && !(pdp->find_flags & DP_FIND_MOD))
		{
		Datapath mod = s_ValidModDatapath;
		mod.find_flags = pdp->find_flags | DP_FIND_MOD;
		int found = DatapathFind(&mod, fname, buff, len);
		if (found)
			return found;
		}

	for (i = -1; i < pdp->numDatapaths; i++)
		{
		if (i == -1)
			{
			if (pdp->noCurrent)
				continue;
			else
				{
               if (strlen(fname) >= len) {
                  Error(1,"buff len of %d exceeded by %d:\n%s",len,strlen(fname),fname);
               } else {
      				strcpy(buff, fname);
               }
				}
			}
		else
			{
			for (int j = 0; j < nSubDirs; j++)
				{
				if (strlen(fname)+strlen(pdp->datapath[i])+strlen(ppszSubDirs[j]) < len)
					{
					strcpy(buff, pdp->datapath[i]);
					strcat(buff, ppszSubDirs[j]);
					strcat(buff, fname);
					if (lg_fileattr(buff) != -1)
						return TRUE;
					}
				}
            if (strlen(fname)+strlen(pdp->datapath[i]) >= len) {
               Error(1,"buff len of %d exceeded by %d:\n%s\n%s",len,strlen(fname)+strlen(pdp->datapath[i]),fname,pdp->datapath[i]);
            } else {
      			strcpy(buff, pdp->datapath[i]);
	      		strcat(buff, fname);
            }
			}
		if (lg_fileattr(buff) != -1)
			return TRUE;
		}

	buff[0] = 0;
	return FALSE;
}

//	--------------------------------------------------------------
//
//	DatapathAdd() adds a path to the list of data paths.
//
//		pdp  = ptr to data path
//		path = ptr to path string
//
//	Returns: TRUE if added, FALSE otherwise

bool DatapathAdd(Datapath *pdp, const char *path)
{
	bool any;
	const char *p;
	const char *psemi;
	char buff[128];

//	If path NULL, can't add

	if (path == NULL)
		return FALSE;

//	Assume no dirs added yet, start at top of path

	any = FALSE;
	p = path;

//	While any left in string, do DatapathAddDir() with string up to ';'

	while (*p)
		{
         char* pplus = strchr(p,'+');
		psemi = strchr(p, ';');
      if (pplus != NULL) psemi = (psemi == NULL) ? pplus : min(psemi,pplus);
		if (psemi == NULL)
			{
			any |= DatapathAddDir(pdp, p);
			break;
			}
		strncpy(buff, p, psemi - p);
		buff[psemi - p] = 0;
		any |= DatapathAddDir(pdp, buff);
		p = psemi + 1;
		}

	return any;
}

//	--------------------------------------------------------------
//
//	DatapathAddDir() adds a directory to the list of data paths.
//
//		pdp  = ptr to data path
//		pdir = ptr to directory string
//
//	Returns: TRUE if added, FALSE otherwise

bool DatapathAddDir(Datapath *pdp, const char *pdir)
{
	int len,addSlash,c;
	char *p;

//	If path ptr list full, can't add

	if (pdp->numDatapaths == NUM_DATAPATHS)
		return FALSE;

//	If dir NULL, can't add

	if (pdir == NULL)
		return FALSE;

//	Check char at end, see if need to add trailing slash

	len = strlen(pdir);
	addSlash = 0;
	c = pdir[len - 1];
	if ((c != '/') && (c != '\\') && (c != ':'))
		++addSlash;

//	Allocate space for string, copy into it

	p = pdp->datapath[pdp->numDatapaths] = (char *)Malloc(len + addSlash + 1);
	strcpy(p, pdir);
	if (addSlash)
		strcat(p, "\\");

//	Bump current path counter and return

	++pdp->numDatapaths;
	return TRUE;
}

//	----------------------------------------------------------
//
//	DatapathLastPath() returns ptr to string for path used in file
//	last opened.  This is just path without filename portion.
//
//		pdp = ptr to datapath
//
//	Returns: ptr to path string, or ptr to "" if last file was opened
//				in current directory or couldn't be opened at all.

__declspec(noinline) char *DatapathLastPath(Datapath *pdp)
{
static char *emptyString = "";

	if (pdp->last)
	{
		if (pdp->find_flags & DP_FOUND_MOD)
		{
			if (g_pModDatapath)
				return(s_ValidModDatapath.datapath[pdp->last - 1]);
		}
		else
			return(pdp->datapath[pdp->last - 1]);
	}
	return(emptyString);
}

// Copies to dst from src, does not clear or free dst, so beware...
void DatapathCopy(Datapath *dst,const Datapath *src)
{
   int i;
   int len;
    
   // Copy all flags and stuff
   *dst = *src;

   for (i=0;i<src->numDatapaths;++i) {
      len = strlen(src->datapath[i]);
      dst->datapath[i]=(char *)Malloc(len+1); // extra one for null term
      strcpy(dst->datapath[i],src->datapath[i]);
   }
}




EXTERN Datapath *DatapathSetMod(Datapath *pdp)
{
   Datapath *pOld = g_pModDatapath;
   g_pModDatapath = pdp;
   if (pdp)
   {
      pdp->find_flags |= DP_FIND_MOD;
      pdp->noCurrent = TRUE;
      s_ValidModDatapath = *pdp;
      s_ValidModDatapath.numDatapaths = 0;

      for (int i = 0; i < g_pModDatapath->numDatapaths; i++)
      {
         char buf[_MAX_PATH];
         strcpy(buf, g_pModDatapath->datapath[i]);
         char *p = buf;
         if (p[0] == '.' && (p[1] == '\\' || p[1] == '/'))
            p += 2;
         if (!*p)
            continue;
         char *e = p + strlen(p) - 1;
         while (e >= p && (*e == '\\' || *e == '/'))
            *e-- = '\0';
         if (!*p)
            continue;
         struct _stat64i32 st;
         if (lg_stat(p, &st) == 0 && (st.st_mode & _S_IFDIR))
            s_ValidModDatapath.datapath[s_ValidModDatapath.numDatapaths++] = g_pModDatapath->datapath[i];
      }
   }
   else
      memset(&s_ValidModDatapath, 0, sizeof(s_ValidModDatapath));
   return pOld;
}

// ------------------------------------------------------------
// 
// DatapathFindDir() sets whether or not all subsequent calls will
// find directories or not.  
// We can eventually make this use Tom's new stuff directly
// 

void DatapathFindFlags(Datapath *pdp,bool files,bool dirs)
{
   // okay, zero means files, no dir
   pdp->find_flags = (files?0:1) | (dirs?2:0);
}

EXTERN char g_szFMPath[_MAX_PATH] = "";
EXTERN Datapath *g_pModDatapath = NULL;
EXTERN int g_iModDatapathFM = -1;

EXTERN const char *FMPathPrepend(const char *name, char *buf)
{
   if (!name)
      return NULL;
   const char *pszFM = *g_szFMPath ? g_szFMPath : NULL;
   if (!pszFM)
      return name;
   if (name[0] == '.' && (name[1] == '\\' || name[1] == '/'))
      name += 2;
   sprintf(buf, "%s\\%s", pszFM, name);
   return buf;
}

EXTERN const char *FMPathPrependTemp(const char *name)
{
   static char bufs[4][_MAX_PATH * 2 + 64];
   static int iBuf;

   iBuf = (iBuf + 1) & 3;
   return FMPathPrepend(name, bufs[iBuf]);
}

#define FM_DEFAULT_ROOT "FMs"

EXTERN char g_szFMRoot[_MAX_PATH] = FM_DEFAULT_ROOT;
EXTERN char g_szFMName[64] = "";

EXTERN char *g_pszOrigPathEnv = NULL;
EXTERN BOOL g_bRunFMSelAfterGame = FALSE;

EXTERN void FMSetDllPath(const char *pszDir)
{
   char szOldDir[_MAX_PATH];
   char szDir[_MAX_PATH];

   if (!g_pszOrigPathEnv)
   {
      const char *pszPath = getenv("PATH");
      g_pszOrigPathEnv = (char *)operator new((pszPath ? strlen(pszPath) : 0) + 6);
      strcpy(g_pszOrigPathEnv, "PATH=");
      if (pszPath)
         strcat(g_pszOrigPathEnv, pszPath);
   }

   if (!pszDir)
   {
      _putenv(g_pszOrigPathEnv);
      return;
   }

   _getcwd(szOldDir, sizeof(szOldDir));
   if (!_chdir(pszDir))
   {
      _getcwd(szDir, sizeof(szDir));
      char *pszEnv = (char *)operator new(strlen(g_pszOrigPathEnv) + strlen(szDir) + 2);
      strcpy(pszEnv, g_pszOrigPathEnv);
      strcat(pszEnv, ";");
      strcat(pszEnv, szDir);
      _putenv(pszEnv);
      delete pszEnv;
   }
   _chdir(szOldDir);
}

static BOOL DatapathPathEndsWith(const char *pszPath, const char *pszTail)
{
   char szTail[_MAX_PATH];
   char szPath[_MAX_PATH];
   const char *pTailEnd = pszTail + strlen(pszTail) - 1;
   const char *pPathEnd = pszPath + strlen(pszPath) - 1;

   for (;;)
   {
      while (pTailEnd >= pszTail && (*pTailEnd == '\\' || *pTailEnd == '/' || isspace((uchar)*pTailEnd)))
         pTailEnd--;
      if (pTailEnd < pszTail)
         return FALSE;
      while (pPathEnd >= pszPath && (*pPathEnd == '\\' || *pPathEnd == '/' || isspace((uchar)*pPathEnd)))
         pPathEnd--;
      if (pPathEnd < pszPath)
         return FALSE;

      const char *pTail = pTailEnd;
      while (pTail >= pszTail && *pTail != '\\' && *pTail != '/')
         pTail--;
      pTail++;
      const char *pPath = pPathEnd;
      while (pPath >= pszPath && *pPath != '\\' && *pPath != '/')
         pPath--;
      pPath++;

      int nPath = pPathEnd - pPath + 1;
      memcpy(szPath, pPath, nPath);
      szPath[nPath] = '\0';
      int nTail = pTailEnd - pTail + 1;
      memcpy(szTail, pTail, nTail);
      szTail[nTail] = '\0';
      if (stricmp(szPath, szTail))
         return FALSE;

      pTailEnd = pTail - 1;
      while (pTailEnd >= pszTail && (*pTailEnd == '\\' || *pTailEnd == '/'))
         pTailEnd--;
      if (pTailEnd < pszTail)
         return TRUE;
      pPathEnd = pPath - 1;
      while (pPathEnd >= pszPath && (*pPathEnd == '\\' || *pPathEnd == '/'))
         pPathEnd--;
      if (pPathEnd < pszPath)
         return FALSE;
   }
}

static void DatapathListRemove(char *pszList, const char *pszPath)
{
   char szElem[_MAX_PATH];
   char *pElem = pszList;
   char *pPrevSep = NULL;

   while (*pElem)
   {
      char *pPlus = strchr(pElem, '+');
      char *pSep = strchr(pElem, ';');
      if (pPlus && (!pSep || pSep >= pPlus))
         pSep = pPlus;
      if (!pSep)
      {
         if (DatapathPathEndsWith(pElem, pszPath))
         {
            if (pPrevSep)
               *pPrevSep = '\0';
            else
               *pszList = '\0';
         }
         return;
      }
      int n = pSep - pElem;
      strncpy(szElem, pElem, n);
      szElem[n] = '\0';
      if (DatapathPathEndsWith(szElem, pszPath))
      {
         if (pPrevSep)
         {
            memmove(pPrevSep, pSep, strlen(pSep) + 1);
            pSep = pPrevSep;
         }
         else
         {
            memmove(pElem, pSep + 1, strlen(pSep));
            continue;
         }
      }
      pPrevSep = pSep;
      pElem = pSep + 1;
   }
}

EXTERN void ModPathRemove(const char *pszPaths)
{
   char szElem[_MAX_PATH];
   char szModPath[2048];
   char szUberModPath[2048];

   if (!pszPaths || !*pszPaths)
      return;

   szModPath[0] = '\0';
   szUberModPath[0] = '\0';
   config_get_raw("mod_path", szModPath, sizeof(szModPath));
   config_get_raw("uber_mod_path", szUberModPath, sizeof(szUberModPath));
   if (!*szModPath && !*szUberModPath)
      return;

   if (!strcmp(pszPaths, "*"))
   {
      config_unset("mod_path");
      config_unset("uber_mod_path");
   }
   else
   {
      int nModPath = strlen(szModPath);
      int nUberModPath = strlen(szUberModPath);
      const char *p = pszPaths;
      while (*p)
      {
         const char *pPlus = strchr(p, '+');
         const char *pSep = strchr(p, ';');
         if (pPlus && (!pSep || pSep >= pPlus))
            pSep = pPlus;
         if (!pSep)
         {
            DatapathListRemove(szModPath, p);
            DatapathListRemove(szUberModPath, p);
            break;
         }
         int n = pSep - p;
         strncpy(szElem, p, n);
         szElem[n] = '\0';
         DatapathListRemove(szModPath, szElem);
         DatapathListRemove(szUberModPath, szElem);
         p = pSep + 1;
      }

      if (nModPath != (int)strlen(szModPath))
      {
         if (!*szModPath)
            config_unset("mod_path");
         else
            config_set_string("mod_path", szModPath);
      }
      if (nUberModPath != (int)strlen(szUberModPath))
      {
         if (!*szUberModPath)
            config_unset("uber_mod_path");
         else
            config_set_string("uber_mod_path", szUberModPath);
      }
   }
}

static BOOL FMIsWritableDir(const char *pszPath, BOOL bWrite)
{
   struct _stat64i32 st;
   if (lg_stat(pszPath, &st))
      return FALSE;
   if (!(st.st_mode & _S_IFDIR) || !(st.st_mode & _S_IREAD))
      return FALSE;
   if (bWrite && !(st.st_mode & _S_IWRITE))
      return FALSE;
   return TRUE;
}

EXTERN BOOL FMSelect(const char *pszName)
{
   if (!pszName || !*pszName)
   {
      g_szFMName[0] = '\0';
      g_szFMPath[0] = '\0';
      FMSetDllPath(NULL);
      return TRUE;
   }

   strncpy(g_szFMName, pszName, sizeof(g_szFMName));
   g_szFMName[sizeof(g_szFMName) - 1] = '\0';
   sprintf(g_szFMPath, "%s\\%s", g_szFMRoot, g_szFMName);
   if (!FMIsWritableDir(g_szFMPath, TRUE))
   {
      LogMsg(_LogFmt("ERROR: FM \"%s\" not found in FM path \"%s\" or no write permission", pszName, g_szFMRoot));
      g_szFMName[0] = '\0';
      g_szFMPath[0] = '\0';
      return FALSE;
   }
   FMSetDllPath(g_szFMPath);
   return TRUE;
}

EXTERN BOOL FMSetRoot(const char *pszRoot)
{
   for (;;)
   {
      if (!pszRoot || !*pszRoot)
         pszRoot = FM_DEFAULT_ROOT;
      else if (pszRoot[0] == '.' && (pszRoot[1] == '\\' || pszRoot[1] == '/') && pszRoot[2])
         pszRoot += 2;

      strncpy(g_szFMRoot, pszRoot, sizeof(g_szFMRoot));
      g_szFMRoot[sizeof(g_szFMRoot) - 1] = '\0';
      char *p = g_szFMRoot;
      for (; *p; p++)
         if (*p == '/')
            *p = '\\';
      for (; p >= g_szFMRoot && *p == '\\'; p--)
         *p = '\0';
      if (*g_szFMRoot)
      {
         if (FMIsWritableDir(g_szFMRoot, FALSE))
            return TRUE;
         LogMsg(_LogFmt("ERROR: Cannot set FM path, path \"%s\" does not exist or no write permission (using default \"%s\")", g_szFMRoot, FM_DEFAULT_ROOT));
         strcpy(g_szFMRoot, FM_DEFAULT_ROOT);
         return FALSE;
      }
      pszRoot = NULL;
   }
}

EXTERN BOOL FMMakeDir(const char *pszName, char *pszOut)
{
   char szPath[_MAX_PATH * 2 + 64];
   struct _stat64i32 st;

   const char *pszFM = *g_szFMPath ? g_szFMPath : NULL;
   if (pszFM)
      sprintf(szPath, "%s\\%s", pszFM, pszName);
   else
      strcpy(szPath, pszName);

   if (lg_stat(szPath, &st))
   {
      if (_mkdir(szPath))
         return FALSE;
   }
   else if (!(st.st_mode & _S_IFDIR) || !(st.st_mode & _S_IREAD) || !(st.st_mode & _S_IWRITE))
      return FALSE;

   if (pszOut)
      strcpy(pszOut, szPath);
   return TRUE;
}


typedef struct sFMSelectorData
{
   int nStructSize;
   const char *sGameVersion;
   char *sRootPath;
   int nMaxRootLen;
   char *sName;
   int nMaxNameLen;
   int bExitedGame;
   int bRunAfterGame;
   char *sModExcludePaths;
   int nModExcludeLen;
   char *sLanguage;
   int nLanguageLen;
   int bForceLanguage;
   int reserved[16];
} sFMSelectorData;

enum eSelectFMReturn
{
   kSelFMRet_Cancel = -1,
   kSelFMRet_OK = 0,
   kSelFMRet_ExitGame = 1,
};

typedef int (__cdecl *tSelectFM)(sFMSelectorData *data);

static void FMSelectorFail()
{
}

class cFMSelectorDll : public cDynFunc
{
public:
   cFMSelectorDll(const char *pszLib) : cDynFunc(pszLib, "SelectFM", (void *)FMSelectorFail) {}
   ~cFMSelectorDll();
   tSelectFM GetSelectFM() { return (tSelectFM)pfnFunc; }
};

EXTERN int FMRunSelector(const char *pszGameVersion, const char *pszLib, BOOL bExitedGame, BOOL *pbRunAfterGame)
{
   if (pbRunAfterGame)
      *pbRunAfterGame = FALSE;
   if (!pszLib)
      pszLib = "fmsel.dll";

   cFMSelectorDll dll(pszLib);
   if (!dll.Load())
      return 0;

   char szRoot[_MAX_PATH];
   char szName[64];
   char szModExclude[2048];
   char szLanguage[32];

   strcpy(szRoot, g_szFMRoot);
   strcpy(szName, g_szFMName);
   szModExclude[0] = '\0';
   szLanguage[0] = '\0';
   config_get_raw("fm_language", szLanguage, sizeof(szLanguage));
   BOOL bForceLanguage = config_is_nonzero("fm_language_forced");
   config_unset("fm_language");
   config_unset("fm_language_forced");

   sFMSelectorData data;
   memset(&data, 0, sizeof(data));
   data.nStructSize = offsetof(sFMSelectorData, reserved);
   data.sGameVersion = pszGameVersion;
   data.sRootPath = szRoot;
   data.nMaxRootLen = sizeof(szRoot);
   data.sName = szName;
   data.nMaxNameLen = sizeof(szName);
   data.bExitedGame = bExitedGame;
   data.sModExcludePaths = szModExclude;
   data.nModExcludeLen = sizeof(szModExclude);
   data.sLanguage = szLanguage;
   data.nLanguageLen = sizeof(szLanguage);
   data.bForceLanguage = bForceLanguage;

   int ret = dll.GetSelectFM()(&data);

   if (szModExclude[0])
   {
      szModExclude[sizeof(szModExclude) - 1] = '\0';
      ModPathRemove(szModExclude);
   }
   if (data.bRunAfterGame && pbRunAfterGame)
      *pbRunAfterGame = TRUE;

   if (ret != kSelFMRet_OK)
      return (ret == kSelFMRet_ExitGame) ? -1 : 0;

   if (data.sName && szName[0])
   {
      if (strcmp(szRoot, g_szFMRoot) && !FMSetRoot(szRoot))
         return 0;
      if (!FMSelect(szName))
         return 0;
      if (data.sLanguage && szLanguage[0])
      {
         config_set_string("fm_language", szLanguage);
         config_set_priority("fm_language", FM_CONFIG_PRI);
         if (data.bForceLanguage)
         {
            config_set_int("fm_language_forced", TRUE);
            config_set_priority("fm_language_forced", FM_CONFIG_PRI);
         }
      }
   }
   else
   {
      g_szFMName[0] = '\0';
      g_szFMPath[0] = '\0';
      FMSetDllPath(NULL);
   }
   return 1;
}

cFMSelectorDll::~cFMSelectorDll()
{
   if (!config_is_defined("no_unload_fmsel") && LoadedDLL(hInstLib))
      FreeLibrary(hInstLib);
   hInstLib = 0;
}
