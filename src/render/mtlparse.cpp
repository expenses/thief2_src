#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <lg.h>
#include <mprintf.h>
#include <math.h>
#include <comtools.h>
#include <appagg.h>
#include <resapi.h>
#include <imgrstyp.h>
#include <storeapi.h>
#include <tmpalloc.h>
#include <config.h>
#include <dev2d.h>
#include <tmgr.h>
#include <lgd3d.h>
#include <resmtl.h>
#include <imgdds.h>
#include <resimage.h>
#include <storbase.h>
#include <texmem.h>

void MtlSkipSpace(char **pp)
{
   while (**pp && iswspace(**pp))
      (*pp)++;
}

void MtlEndToken(char **pp)
{
   while (**pp && !iswspace(**pp))
      (*pp)++;
   if (**pp)
   {
      **pp = '\0';
      (*pp)++;
   }
}

void MtlTrim(char **pp)
{
   MtlSkipSpace(pp);
   if (!**pp)
      return;
   char *pEnd = *pp + strlen(*pp) - 1;
   while (iswspace(*pEnd))
      pEnd--;
   if (**pp == '"' && *pEnd == '"')
   {
      (*pp)++;
      *pEnd = '\0';
   }
}

char *MtlNextToken(char **pp)
{
   MtlSkipSpace(pp);
   if (!**pp)
      return NULL;
   if (**pp == '"')
   {
      (*pp)++;
      char *pStart = *pp;
      while (**pp && **pp != '"')
         (*pp)++;
      **pp = '\0';
      (*pp)++;
      return pStart;
   }
   MtlSkipSpace(pp);
   char *pStart = *pp;
   MtlEndToken(pp);
   return pStart;
}

void MtlParseFlag(char **pp, ulong *pFlags, ulong flag)
{
   MtlTrim(pp);
   if (**pp && !atoi(*pp))
      *pFlags &= ~flag;
   else
      *pFlags |= flag;
}

BOOL MtlParseBlendFunc(const char *pszName, int *pFunc, const char *pszMaterial)
{
   const char *apszNames[] =
   {
      "ZERO", "ONE", "SRC_ALPHA", "INV_SRC_ALPHA", "SRC_COLOR", "INV_SRC_COLOR",
      "DST_ALPHA", "INV_DST_ALPHA", "DST_COLOR", "INV_DST_COLOR", NULL
   };
   int i = 0;
   for (const char **ppsz = apszNames; *ppsz; ppsz++, i++)
   {
      if (!_stricmp(*ppsz, pszName))
      {
         *pFunc = i;
         return TRUE;
      }
   }
   mprintf("WARNING: skipping unknown blend function '%s' in material '%s'\n", pszName, pszMaterial);
   return FALSE;
}

BOOL MtlParseUVSource(const char *pszName, int *pSource, const char *pszMaterial)
{
   const char *apszNames[] = { "TEXTURE", "LIGHTMAP", "ENVIRONMENT", "PROJECTION", NULL };
   int i = 0;
   for (const char **ppsz = apszNames; *ppsz; ppsz++, i++)
   {
      if (!_stricmp(*ppsz, pszName))
      {
         *pSource = i;
         return TRUE;
      }
   }
   mprintf("WARNING: skipping unknown uv source '%s' in material '%s'\n", pszName, pszMaterial);
   return FALSE;
}

void MtlParseFloat(char **pp, float *pf)
{
   char *pTok = *pp;
   MtlEndToken(pp);
   MtlTrim(&pTok);
   *pf = (float)atof(pTok);
}

void MtlParseFloat2(char **pp, float *pf1, float *pf2)
{
   char *pTok1 = *pp;
   MtlEndToken(pp);
   MtlTrim(&pTok1);
   char *pTok2 = *pp;
   MtlEndToken(pp);
   MtlTrim(&pTok2);
   *pf1 = (float)atof(pTok1);
   *pf2 = (float)atof(pTok2);
}

void MtlParseInt2(char **pp, int *pn1, int *pn2)
{
   char *pTok1 = *pp;
   MtlEndToken(pp);
   MtlTrim(&pTok1);
   char *pTok2 = *pp;
   MtlEndToken(pp);
   MtlTrim(&pTok2);
   *pn1 = atoi(pTok1);
   *pn2 = atoi(pTok2);
}

EXTERN BOOL UseD3DDisplay();

#define MTL_MAX_IF_DEPTH 32

enum eMtlIfState
{
   kMtlIfSkip,
   kMtlIfActive,
   kMtlIfDead,
};

static int g_nMtlIfDepth;
static int g_aMtlIfState[MTL_MAX_IF_DEPTH + 1];

static void MtlPreprocIf(BOOL bIfDef, const char *pszMaterial, const char *pszArg)
{
   const char *pszCmd = bIfDef ? "ifdef" : "ifndef";
   if (g_nMtlIfDepth >= MTL_MAX_IF_DEPTH)
   {
      mprintf("WARNING: too deep nesting of '.%s' in material '%s'\n", pszCmd, pszMaterial);
      return;
   }
   if (!pszArg || !*pszArg)
   {
      mprintf("WARNING: '.%s' argument is missing in material '%s'\n", pszCmd, pszMaterial);
      return;
   }

   BOOL bDefined = FALSE;
   if (!strcmp(pszArg, "DX6"))
      bDefined = !UseD3DDisplay();
   else if (!strcmp(pszArg, "DX9"))
      bDefined = UseD3DDisplay() != 0;
   else if (*pszArg == '$' && pszArg[1])
      bDefined = config_is_nonzero(pszArg + 1) != 0;
   else if (!strcmp(pszArg, "0"))
      bDefined = FALSE;
   else if (!strcmp(pszArg, "1"))
      bDefined = TRUE;
   else
      mprintf("WARNING: invalid argument \"%s\" for '.%s' in material '%s'\n", pszArg, pszCmd, pszMaterial);

   if (g_nMtlIfDepth && g_aMtlIfState[g_nMtlIfDepth] != kMtlIfActive)
   {
      g_aMtlIfState[g_nMtlIfDepth + 1] = kMtlIfDead;
      g_nMtlIfDepth++;
      return;
   }
   g_aMtlIfState[++g_nMtlIfDepth] = (bDefined == bIfDef);
}

static void MtlPreprocElse(const char *pszMaterial)
{
   if (!g_nMtlIfDepth)
   {
      mprintf("WARNING: non-matching '.else' in material '%s'\n", pszMaterial);
      return;
   }
   if (g_aMtlIfState[g_nMtlIfDepth] != kMtlIfDead)
      g_aMtlIfState[g_nMtlIfDepth] = (g_aMtlIfState[g_nMtlIfDepth] == kMtlIfSkip);
}

BOOL MtlPreprocess(char **pp, const char *pszMaterial)
{
   if (**pp != '.')
      return FALSE;
   char *pszCmd = ++(*pp);
   while (**pp && !isspace((uchar)**pp))
      (*pp)++;
   char *pszArg = *pp;
   while (**pp && **pp != '\r' && **pp != '\n')
      (*pp)++;
   if (**pp)
   {
      **pp = '\0';
      do
         (*pp)++;
      while (**pp == '\r' || **pp == '\n');
   }
   *pszArg = '\0';
   if (pszArg < *pp)
   {
      pszArg++;
      while (*pszArg && isspace((uchar)*pszArg))
         pszArg++;
   }

   if (!strcmp(pszCmd, "ifdef"))
   {
      MtlTrim(&pszArg);
      MtlPreprocIf(TRUE, pszMaterial, pszArg);
      return TRUE;
   }
   if (!strcmp(pszCmd, "ifndef"))
   {
      MtlTrim(&pszArg);
      MtlPreprocIf(FALSE, pszMaterial, pszArg);
      return TRUE;
   }
   if (!strcmp(pszCmd, "else"))
   {
      MtlPreprocElse(pszMaterial);
      return TRUE;
   }
   if (!strcmp(pszCmd, "endif"))
   {
      if (!g_nMtlIfDepth)
      {
         mprintf("WARNING: non-matching '.endif' in material '%s'\n", pszMaterial);
         return TRUE;
      }
      g_nMtlIfDepth--;
      return TRUE;
   }
   mprintf("WARNING: unknown preprocessor command '.%s' in material '%s'\n", pszCmd, pszMaterial);
   return TRUE;
}

BOOL MtlIsActive(void)
{
   if (g_nMtlIfDepth && g_aMtlIfState[g_nMtlIfDepth] != kMtlIfActive)
      return FALSE;
   return TRUE;
}

void MtlConcatUVXform(const sMtlUVXform *pA, const sMtlUVXform *pB, sMtlUVXform *pOut)
{
   pOut->m[0][0] = pA->m[0][1] * pB->m[1][0] + pA->m[0][0] * pB->m[0][0];
   pOut->m[0][1] = pA->m[0][0] * pB->m[0][1] + pB->m[1][1] * pA->m[0][1];
   pOut->m[0][2] = pB->m[0][2] * pA->m[0][0] + pB->m[1][2] * pA->m[0][1] + pA->m[0][2];
   pOut->m[1][0] = pA->m[1][1] * pB->m[1][0] + pA->m[1][0] * pB->m[0][0];
   pOut->m[1][1] = pA->m[1][0] * pB->m[0][1] + pB->m[1][1] * pA->m[1][1];
   pOut->m[1][2] = pB->m[0][2] * pA->m[1][0] + pB->m[1][2] * pA->m[1][1] + pA->m[1][2];
}

int MtlMakeFramePattern(char *pszPattern, const char *pszName, BOOL bAppendIndex, const char **ppszExt)
{
   strncpy(pszPattern, pszName, 0x104);
   pszPattern[0x103] = '\0';
   if (ppszExt)
      *ppszExt = "";

   char *p = strrchr(pszPattern, '.');
   if (p)
   {
      *p = '\0';
      if (ppszExt)
         *ppszExt = pszName + (p - pszPattern);
   }
   else
      p = pszPattern + strlen(pszPattern);
   p--;
   if (!bAppendIndex)
   {
      int nDigits = 0;
      while (p >= pszPattern && isdigit((uchar)*p))
      {
         p--;
         nDigits++;
      }
      if (nDigits)
      {
         if (p < pszPattern || !isdigit((uchar)*p))
            p++;
         int nFirst = atoi(p);
         if (nDigits > 1)
            sprintf(p, "%%0%dd", nDigits);
         else
            strcpy(p, "%d");
         if (ppszExt)
            strcat(p, "%s");
         return nFirst;
      }
      strcat(pszPattern, "%d");
   }
   else if (*p != '_')
      strcat(pszPattern, "_%d");
   else
      strcat(pszPattern, "%d");
   if (ppszExt)
      strcat(pszPattern, "%s");
   return 0;
}

int MtlLookupName(const char **ppszNames, const char *pszName)
{
   int i = 0;
   for (; *ppszNames; ppszNames++, i++)
      if (!_stricmp(pszName, *ppszNames))
         return i;
   return -1;
}

void MtlLayerUpdateXform(sMtlTexLayer *pLayer)
{
   sMtlUVXform scale, rot;
   double s;
   double c;

   scale.m[0][0] = pLayer->scale[0];
   scale.m[0][1] = 0.0;
   scale.m[0][2] = -pLayer->pivot[0] * pLayer->scale[0];
   scale.m[1][0] = 0.0;
   scale.m[1][1] = pLayer->scale[1];
   scale.m[1][2] = -pLayer->pivot[1] * pLayer->scale[1];
   if (pLayer->rotation != 0.0)
   {
      s = sin(pLayer->rotation);
      c = cos(pLayer->rotation);
   }
   else
   {
      c = 1.0;
      s = 0.0;
   }
   rot.m[0][0] = c;
   rot.m[0][1] = -s;
   rot.m[0][2] = pLayer->offset[0] + pLayer->pivot[0];
   rot.m[1][0] = s;
   rot.m[1][1] = c;
   rot.m[1][2] = pLayer->offset[1] + pLayer->pivot[1];
   MtlConcatUVXform(&rot, &scale, &pLayer->xform);
}

void MtlLayerInit(sMtlTexLayer *pLayer)
{
   memset(pLayer, 0, sizeof(*pLayer));
   pLayer->rgb[0] = 1.0;
   pLayer->rgb[1] = 1.0;
   pLayer->srcBlend = 2;
   pLayer->rgb[2] = 1.0;
   pLayer->dstBlend = 3;
   pLayer->alpha = 1.0;
   pLayer->packedColor = 0xFFFFFFFF;
   pLayer->pivot[0] = 0.5;
   pLayer->pivot[1] = 0.5;
   pLayer->scale[0] = 1.0;
   pLayer->scale[1] = 1.0;
   pLayer->xform.m[0][0] = 1.0;
   pLayer->xform.m[1][1] = 1.0;
}

static ulong MtlColorByte(float f)
{
   return (ulong)(f * 255.0);
}

static void MtlClamp01(float *pf)
{
   if (*pf < 0.0)
      *pf = 0.0;
   else if (*pf > 1.0)
      *pf = 1.0;
}

void MtlLayerFinish(sMtlTexLayer *pLayer)
{
   if (pLayer->nFrames <= 1)
   {
      pLayer->aniRate = 0;
      pLayer->aniMode = 0;
   }
   if (pLayer->rgbFunc == kMtlFuncWave || pLayer->alphaFunc == kMtlFuncWave
       || pLayer->uvFunc[0] >= 2 || pLayer->uvFunc[1] >= 2
       || pLayer->uvFunc[2] >= 1 || pLayer->uvFunc[3] >= 1 || pLayer->uvFunc[4] >= 1)
      pLayer->flags |= kMtlLayerAnimated;
   if (pLayer->srcBlend != 1 || pLayer->dstBlend != 0)
   {
      pLayer->flags |= kMtlLayerTranslucent;
      if (pLayer->srcBlend == 2 || pLayer->srcBlend == 3 || pLayer->dstBlend == 2 || pLayer->dstBlend == 3)
         pLayer->flags |= kMtlLayerAdditive;
   }
   MtlClamp01(&pLayer->rgb[0]);
   MtlClamp01(&pLayer->rgb[1]);
   MtlClamp01(&pLayer->rgb[2]);
   MtlClamp01(&pLayer->alpha);
   pLayer->packedColor = (((MtlColorByte(pLayer->alpha) << 8 | MtlColorByte(pLayer->rgb[0])) << 8
                          | MtlColorByte(pLayer->rgb[1])) << 8) | MtlColorByte(pLayer->rgb[2]);
   MtlLayerUpdateXform(pLayer);
}

#define MtlReleaseRes(pRes) \
   do \
   { \
      (pRes)->Unlock(); \
      (pRes)->Drop(); \
      (pRes)->Release(); \
   } while (0)

void MtlLayerFreeTextures(sMtlTexLayer *pLayer)
{
   pLayer->flags &= ~(kMtlLayerTexture | kMtlLayerLightmap);
   if (pLayer->pFrames)
   {
      if (pLayer->nFrames > 1)
      {
         sMtlFrame *pFrame = (sMtlFrame *)pLayer->pFrames;
         for (int i = 0; i < pLayer->nFrames; i++, pFrame++)
         {
            if (pFrame->pRes && pFrame->pRes != (IRes *)1)
            {
               MtlReleaseRes(pFrame->pRes);
            }
         }
         delete (sMtlFrame *)pLayer->pFrames;
         pLayer->pFrames = NULL;
         pLayer->pBitmap = NULL;
         return;
      }
      MtlReleaseRes((IRes *)pLayer->pFrames);
      pLayer->pFrames = NULL;
   }
   pLayer->pBitmap = NULL;
}

int g_nTexEdgePadding;
BOOL g_bMaterialsEnabled = TRUE;

BOOL MtlLayerLoadTexture(sMtlTexLayer *pLayer, const char *pszName)
{
   if (!_stricmp(pszName, "$TEXTURE"))
   {
      MtlLayerFreeTextures(pLayer);
      pLayer->flags |= kMtlLayerTexture;
      return TRUE;
   }
   if (!_stricmp(pszName, "$LIGHTMAP"))
   {
      MtlLayerFreeTextures(pLayer);
      pLayer->flags |= kMtlLayerLightmap;
      return TRUE;
   }
   IResMan *pResMan = AppGetObj(IResMan);
   IRes *pRes = pResMan->Bind(pszName, RESTYPE_IMAGE, NULL, NULL, 0);
   if (pRes)
   {
      MtlLayerFreeTextures(pLayer);
      uchar *pSavePal = g_pResImagePal;
      g_pResImagePal = NULL;
      grs_bitmap *pBm = (grs_bitmap *)pRes->Lock();
      g_pResImagePal = pSavePal;
      pLayer->pBitmap = pBm;
      if (!pBm)
      {
         pRes->Release();
         pResMan->Release();
         return FALSE;
      }
      pLayer->pFrames = pRes;
      if (!(pBm->flags & BMF_NO_MIPMAP))
         pBm->flags |= BMF_MIPMAP;
      pResMan->Release();
      return TRUE;
   }
   pResMan->Release();
   return FALSE;
}

BOOL MtlLoadFrame(IResMan *pResMan, const char *pszName, sMtlFrame *pFrame)
{
   if (!_stricmp(pszName, "$TEXTURE"))
   {
      pFrame->pBitmap = NULL;
      pFrame->pRes = NULL;
      return TRUE;
   }
   if (!_stricmp(pszName, "$LIGHTMAP"))
   {
      pFrame->pBitmap = NULL;
      pFrame->pRes = (IRes *)1;
      return TRUE;
   }
   IRes *pRes = pResMan->Bind(pszName, RESTYPE_IMAGE, NULL, NULL, 0);
   if (!pRes)
      return FALSE;
   g_pResImagePal = NULL;
   grs_bitmap *pBm = (grs_bitmap *)pRes->Lock();
   pFrame->pBitmap = pBm;
   g_pResImagePal = NULL;
   if (!pBm)
   {
      pRes->Release();
      return FALSE;
   }
   pFrame->pRes = pRes;
   if (!(pBm->flags & BMF_NO_MIPMAP))
      pBm->flags |= BMF_MIPMAP;
   return TRUE;
}

BOOL MtlLayerLoadLUT(const char *pszName, sMtlTexLayer *pLayer, int n)
{
   IResMan *pResMan = AppGetObj(IResMan);
   int bSaveForce32 = g_bForce32BitTextures;
   int nSaveDXTMode = g_ResDXTMode;
   g_bForce32BitTextures = TRUE;
   g_ResDXTMode = kResDXTDecompress;
   int nSavePad = g_nTexEdgePadding;
   uchar *pSavePal = g_pResImagePal;
   g_nTexEdgePadding = 0;
   g_bMaterialsEnabled = FALSE;
   g_pResImagePal = NULL;
   IRes *pRes = pResMan->Bind(pszName, RESTYPE_IMAGE, NULL, NULL, 0);
   grs_bitmap *pBm = NULL;
   if (pRes)
      pBm = (grs_bitmap *)pRes->Lock();
   g_bForce32BitTextures = bSaveForce32;
   g_ResDXTMode = nSaveDXTMode;
   g_bMaterialsEnabled = TRUE;
   g_nTexEdgePadding = nSavePad;
   g_pResImagePal = pSavePal;
   if (!pRes)
   {
      pResMan->Release();
      return FALSE;
   }
   if (pLayer->apLUT[n])
   {
      MtlReleaseRes(pLayer->apLUTRes[n]);
      pLayer->apLUTRes[n] = NULL;
      pLayer->apLUT[n] = NULL;
   }
   pLayer->apLUT[n] = pBm;
   if (!pBm)
   {
      pResMan->Release();
      return FALSE;
   }
   if (!(pBm->flags & BMF_NO_MIPMAP) && pBm->type == BMT_FLAT32 && pBm->w > 1)
   {
      pLayer->apLUTRes[n] = pRes;
      pResMan->Release();
      return TRUE;
   }
   pLayer->apLUT[n] = NULL;
   pRes->Unlock();
   pRes->Drop();
   pResMan->Release();
   return FALSE;
}

BOOL g_bLoadLowPrioMaterials;
int g_nTexMaxEdgePadding = 1;
ushort g_aMtlNoise[512];

void MtlInitNoise(void)
{
   ulong seed = 0;
   for (int i = 0; i < 512; i++)
   {
      seed = seed * 1664525 + 12345;
      g_aMtlNoise[i] = (ushort)(seed >> 1);
   }
}

void MtlConfigInit(void)
{
   int n;
   g_bMaterialsEnabled = !config_is_defined("disable_material_loading");
   g_bLoadLowPrioMaterials = config_is_nonzero("load_lowprio_materials");
   n = 1;
   if (config_get_value("tex_edge_padding", CONFIG_INT_TYPE, (config_valptr)&g_nTexEdgePadding, &n) && n > 0)
   {
      if (g_nTexEdgePadding < 0)
         g_nTexEdgePadding = 0;
      else if (g_nTexEdgePadding > 2)
         g_nTexEdgePadding = 2;
   }
   n = 1;
   if (config_get_value("tex_max_edge_padding", CONFIG_INT_TYPE, (config_valptr)&g_nTexMaxEdgePadding, &n) && n > 0
       && g_nTexMaxEdgePadding < 1)
      g_nTexMaxEdgePadding = 1;
   MtlInitNoise();
}

#define kMtlTurbMaxPhase 511.0

static char *MtlNextArg(char **pp)
{
   MtlSkipSpace(pp);
   char *p = *pp;
   MtlEndToken(pp);
   return p;
}

BOOL MtlParseWave(char **pp, sMtlWave *pWave, const char *pszParam, const char *pszMaterial)
{
   MtlSkipSpace(pp);
   char *pszType = *pp;
   MtlEndToken(pp);
   MtlTrim(&pszType);
   char *pszAmp = *pp;
   MtlEndToken(pp);
   MtlTrim(&pszAmp);
   char *pszBase = *pp;
   MtlEndToken(pp);
   MtlTrim(&pszBase);
   char *pszPhase = *pp;
   MtlEndToken(pp);
   MtlTrim(&pszPhase);
   char *pszFreq = *pp;
   MtlEndToken(pp);
   MtlTrim(&pszFreq);
   MtlTrim(pp);

   const char *apszNames[] =
   {
      "SINE", "ABS_SINE", "TRIANGLE", "SQUARE", "SAWTOOTH", "INV_SAWTOOTH", "TURB", NULL
   };
   int type = MtlLookupName(apszNames, pszType);
   if (type < 0)
   {
      mprintf("WARNING: skipping unknown wave function type '%s' for 'render_pass' param '%s' in material '%s'\n",
              pszType, pszParam, pszMaterial);
      return FALSE;
   }
   int period = atoi(pszFreq);
   if (period == 0)
   {
      mprintf("WARNING: frequency is 0, skipping '%s' wave function for 'render_pass' param '%s' in material '%s'\n",
              pszType, pszParam, pszMaterial);
      return FALSE;
   }
   double phase = atof(pszPhase);
   if (type == kMtlWaveTurb)
   {
      if (phase <= 0.0)
         phase = 0.0;
      else if (phase > kMtlTurbMaxPhase)
         phase = kMtlTurbMaxPhase;
   }
   else
   {
      if (phase <= 0.0)
         phase = 0.0;
      else if (phase > 1.0)
         phase = 1.0;
   }

   pWave->type = type;
   pWave->period = period;
   pWave->phase = (ulong)((unsigned)period * phase + 0.5);
   pWave->base = (float)atof(pszBase);
   pWave->amplitude = (float)atof(pszAmp);
   pWave->stepScale = 0;
   pWave->steps = 0;
   if (type != kMtlWaveSquare)
   {
      int nSteps = **pp ? atoi(*pp) : 0;
      BOOL bPositive = nSteps > 0;
      int nAbs = abs(nSteps);
      float fSteps = (float)nAbs;
      pWave->steps = fSteps;
      if (nAbs < 2)
      {
         pWave->steps = 0;
         pWave->stepScale = 0;
         return TRUE;
      }
      pWave->stepScale = fSteps;
      switch (type)
      {
         case kMtlWaveSine:
         case kMtlWaveAbsSine:
         case kMtlWaveTriangle:
            pWave->phase += ((nAbs * 2 - 1) * pWave->phase) / (unsigned)(nAbs * 2);
         case kMtlWaveTurb:
            if (!bPositive)
               pWave->stepScale = (float)(nAbs - 1);
            break;
         case kMtlWaveSawtooth:
         case kMtlWaveInvSawtooth:
            if (bPositive)
               pWave->stepScale = (float)(nAbs + 1);
            break;
      }
   }
   return TRUE;
}

static __forceinline void MtlSkipLine(char **pp)
{
   while (**pp && **pp != '\r' && **pp != '\n')
      (*pp)++;
   while (**pp == '\r' || **pp == '\n')
      (*pp)++;
}

static __forceinline char *MtlCutLine(char *p)
{
   while (*p && *p != '\r' && *p != '\n')
      p++;
   if (*p)
      *p++ = '\0';
   return p;
}

#define kMtlDegToRad (3.14159265358979323846 / 180.0)

#define kMtlTwoPi (2.0 * 3.14159265358979323846)

static float MtlWaveStep(const sMtlWave *pWave, double f)
{
   if (pWave->steps)
      return floor(f * pWave->stepScale + 0.5) / pWave->steps;
   return f;
}

static float MtlWaveStepDown(const sMtlWave *pWave, double f)
{
   if (pWave->steps)
      return floor(f * pWave->stepScale) / pWave->steps;
   return f;
}

float MtlEvalWave(const sMtlWave *pWave, ulong time)
{
   ulong period = pWave->period;
   ulong t = pWave->phase + time;
   double f = (double)(t % period) / (double)period;

   switch (pWave->type)
   {
      case kMtlWaveSine:
         return MtlWaveStep(pWave, sin(f * kMtlTwoPi) * 0.5 + 0.5) * pWave->base + pWave->amplitude;
      case kMtlWaveAbsSine:
         return MtlWaveStep(pWave, fabs(sin(f * kMtlTwoPi))) * pWave->base + pWave->amplitude;
      case kMtlWaveTriangle:
         if (f > 0.5)
            f = 1.0 - f;
         return MtlWaveStep(pWave, f + f) * pWave->base + pWave->amplitude;
      case kMtlWaveSquare:
         f = (f < 0.5) ? 0.0 : 1.0;
         return f * pWave->base + pWave->amplitude;
      case kMtlWaveSawtooth:
         return MtlWaveStepDown(pWave, f) * pWave->base + pWave->amplitude;
      case kMtlWaveInvSawtooth:
         return MtlWaveStepDown(pWave, 1.0 - f) * pWave->base + pWave->amplitude;
      case kMtlWaveTurb:
      {
         float x = (float)(time % period) / (float)period;
         int i = (t / period) % 512;
         float n0 = g_aMtlNoise[i] / 65535.0;
         float n1 = g_aMtlNoise[(i + 1) % 512] / 65535.0;
         float n2 = g_aMtlNoise[(i + 2) % 512] / 65535.0;
         float n3 = g_aMtlNoise[(i + 3) % 512] / 65535.0;
         float p = (n3 - n2) - (n0 - n1);
         float q = (n0 - n1) - p;
         float r = n2 - n0;
         float x2 = x * x;
         float x3 = x2 * x;
         return MtlWaveStep(pWave, p * x3 + q * x2 + r * x + n1) * pWave->base + pWave->amplitude;
      }
      default:
         return 0.0;
   }
}

static int MtlClampByte(float f)
{
   int c = (int)(f * 255.0);
   if (c <= 0)
      return 0;
   if (c > 255)
      return 255;
   return c;
}

void MtlLayerAnimate(sMtlTexLayer *pLayer, ulong time)
{
   if (pLayer->aniRate)
   {
      ulong frame;
      sMtlFrame *pFrame;

      switch (pLayer->aniMode)
      {
         case kMtlAniReverse:
            frame = (ulong)pLayer->nFrames - (time / (ulong)pLayer->aniRate) % (ulong)pLayer->nFrames - 1;
            break;
         case kMtlAniRand:
            frame = g_aMtlNoise[(time / (ulong)pLayer->aniRate) % 512] % (ulong)pLayer->nFrames;
            break;
         case kMtlAniPingPong:
         {
            ulong last = pLayer->nFrames - 1;
            frame = (time / (ulong)pLayer->aniRate) % (last * 2);
            if (frame >= last)
               frame = last * 2 - frame;
            break;
         }
         default:
            frame = (time / (ulong)pLayer->aniRate) % (ulong)pLayer->nFrames;
            break;
      }
      pFrame = &((sMtlFrame *)pLayer->pFrames)[frame];
      pLayer->flags &= ~(kMtlLayerTexture | kMtlLayerLightmap);
      if (pFrame->pRes == NULL)
      {
         pLayer->pBitmap = NULL;
         pLayer->flags |= kMtlLayerTexture;
      }
      else if (pFrame->pRes == (IRes *)1)
      {
         pLayer->pBitmap = NULL;
         pLayer->flags |= kMtlLayerLightmap;
      }
      else
         pLayer->pBitmap = pFrame->pBitmap;
   }

   if (pLayer->rgbFunc == kMtlFuncWave)
   {
      float f = MtlEvalWave(&pLayer->waves[kMtlWaveRGB], time);
      int c;
      pLayer->rgb[0] = f;
      pLayer->rgb[1] = f;
      pLayer->rgb[2] = f;
      c = MtlClampByte(f);
      pLayer->packedColor = (pLayer->packedColor & 0xff000000) | (c << 16) | (c << 8) | c;
   }
   if (pLayer->alphaFunc == kMtlFuncWave)
   {
      float f = MtlEvalWave(&pLayer->waves[kMtlWaveAlpha], time);
      pLayer->alpha = f;
      pLayer->packedColor = (pLayer->packedColor & 0xffffff) | (MtlClampByte(f) << 24);
   }

   BOOL bXform = FALSE;
   if (pLayer->uvFunc[0] == kMtlFuncWave)
   {
      pLayer->scale[0] = MtlEvalWave(&pLayer->waves[kMtlWaveUScale], time);
      bXform = TRUE;
   }
   if (pLayer->uvFunc[1] == kMtlFuncWave)
   {
      if (pLayer->waves[kMtlWaveVScale].type == -1)
         pLayer->scale[1] = pLayer->scale[0];
      else
      {
         pLayer->scale[1] = MtlEvalWave(&pLayer->waves[kMtlWaveVScale], time);
         bXform = TRUE;
      }
   }
   if (pLayer->uvFunc[2] >= 1)
   {
      if (pLayer->uvFunc[2] == 1)
      {
         sMtlScroll *pScroll = (sMtlScroll *)&pLayer->waves[kMtlWaveUOffset];
         float f = (float)(int)(time % abs(pScroll->uPeriod)) / pScroll->uPeriod;
         pLayer->offset[0] = f;
         if (pScroll->uSteps)
         {
            f = floor(f * pScroll->uSteps);
            pLayer->offset[0] = f / pScroll->uSteps;
         }
      }
      else
         pLayer->offset[0] = MtlEvalWave(&pLayer->waves[kMtlWaveUOffset], time);
      bXform = TRUE;
   }
   if (pLayer->uvFunc[3] >= 1)
   {
      if (pLayer->uvFunc[3] == 1)
      {
         sMtlScroll *pScroll = (sMtlScroll *)&pLayer->waves[kMtlWaveUOffset];
         float f = (float)(int)(time % abs(pScroll->vPeriod)) / pScroll->vPeriod;
         pLayer->offset[1] = f;
         if (pScroll->vSteps)
         {
            f = floor(f * pScroll->vSteps);
            pLayer->offset[1] = f / pScroll->vSteps;
         }
      }
      else
         pLayer->offset[1] = MtlEvalWave(&pLayer->waves[kMtlWaveVOffset], time);
      bXform = TRUE;
   }
   if (pLayer->uvFunc[4] >= 1)
   {
      if (pLayer->uvFunc[4] == 1)
      {
         sMtlSpin *pSpin = (sMtlSpin *)&pLayer->waves[kMtlWaveRotate];
         float f = (float)(int)(time % abs(pSpin->period)) / pSpin->period;
         pLayer->rotation = f;
         if (pSpin->steps)
         {
            f = floor(f * pSpin->steps);
            pLayer->rotation = f / pSpin->steps;
         }
         pLayer->rotation *= -kMtlTwoPi;
      }
      else
         pLayer->rotation = MtlEvalWave(&pLayer->waves[kMtlWaveRotate], time) * -kMtlDegToRad;
      bXform = TRUE;
   }
   if (bXform)
      MtlLayerUpdateXform(pLayer);
}

void MtlMaterialAnimate(sMaterial *pMtl)
{
   ulong time = lgd3d_mtl_time;
   if (pMtl->aniTime != time)
   {
      pMtl->aniTime = time;
      for (int i = 0; i < pMtl->nLayers; i++)
         if (pMtl->layers[i].flags & kMtlLayerAnimated)
            MtlLayerAnimate(&pMtl->layers[i], time);
   }
}
#define kMtlSpinPeriodScale 360000.0

static int MtlRateToPeriod(float rate)
{
   return (int)(1000.0 / rate);
}

static __forceinline void MtlParseScroll(sMtlTexLayer *pLayer, char **pp)
{
   float uRate, vRate;
   int uSteps, vSteps;
   MtlParseFloat2(pp, &uRate, &vRate);
   MtlParseInt2(pp, &uSteps, &vSteps);
   uSteps = abs(uSteps);
   vSteps = abs(vSteps);
   sMtlScroll *pScroll = (sMtlScroll *)&pLayer->waves[kMtlWaveUOffset];
   pScroll->uPeriod = (uRate != 0.0) ? MtlRateToPeriod(uRate) : 0;
   pScroll->vPeriod = (vRate != 0.0) ? MtlRateToPeriod(vRate) : 0;
   pScroll->uSteps = (pScroll->uPeriod && uSteps > 1) ? (float)uSteps : 0.0f;
   pScroll->vSteps = (pScroll->vPeriod && vSteps > 1) ? (float)vSteps : 0.0f;
   pLayer->uvFunc[2] = (pScroll->uPeriod != 0);
   pLayer->uvFunc[3] = (pScroll->vPeriod != 0);
}

static int MtlParseLevel(char **pp)
{
   MtlTrim(pp);
   return **pp ? atoi(*pp) : 1;
}

BOOL __stdcall MtlParseRenderPass(cImageResource *pRes, char **pp, const char *pszMaterial)
{
   MtlSkipSpace(pp);
   char *pszTok = *pp;
   MtlEndToken(pp);
   if (pszTok[0] != '{' || pszTok[1] != '\0')
   {
      mprintf("ERROR: invalid 'render_pass' syntax, expected '{' found '%s', in material '%s'\n", pszTok, pszMaterial);
      return FALSE;
   }
   if (pRes->m_pMaterial->nLayers >= kMtlMaxLayers)
   {
      mprintf("WARNING: too many texture layers, skipping 'render_pass' in material '%s'\n", pszMaterial);
      int depth = 1;
      while (**pp && depth)
      {
         if (**pp == '{')
            depth++;
         else if (**pp == '}')
            depth--;
         (*pp)++;
      }
      return TRUE;
   }

   sMtlTexLayer *pLayer = &pRes->m_pMaterial->layers[pRes->m_pMaterial->nLayers++];
   BOOL bPivotSet = FALSE;
   MtlLayerInit(pLayer);
   while (**pp)
   {
      MtlSkipSpace(pp);
      if (MtlPreprocess(pp, pszMaterial))
         continue;
      if (!MtlIsActive() || **pp == '#' || (**pp == '/' && (*pp)[1] == '/'))
      {
         MtlSkipLine(pp);
         continue;
      }
      if (!**pp)
      {
         mprintf("ERROR: unexptected EOF in 'render_pass' block in material '%s'\n", pszMaterial);
         return FALSE;
      }
      char *pszName = *pp;
      MtlEndToken(pp);
      char *pszNext = MtlCutLine(*pp);
      if (*pszName == '}')
      {
         *pp = pszNext;
         MtlLayerFinish(pLayer);
         return TRUE;
      }
      if (!_stricmp(pszName, "texture"))
      {
         sMtlFrame frames[kMtlMaxAniFrames];
         int nFrames = 0;
         MtlSkipSpace(pp);
         if (**pp == '{')
         {
            BOOL bWarned = FALSE;
            (*pp)++;
            MtlSkipSpace(pp);
            IResMan *pResMan = AppGetObj(IResMan);
            sMtlFrame *pFrame = frames;
            char *pszTok;
            while ((pszTok = MtlNextToken(pp)) != NULL && *pszTok && *pszTok != '}')
            {
               if (nFrames < kMtlMaxAniFrames)
               {
                  pFrame->pBitmap = NULL;
                  pFrame->pRes = NULL;
                  if (MtlLoadFrame(pResMan, pszTok, pFrame))
                  {
                     nFrames++;
                     pFrame++;
                  }
                  else
                     mprintf("WARNING: 'texture' param in 'render_pass' block in material '%s' failed to load animation frame \"%s\"\n",
                             pszMaterial, pszTok);
               }
               else if (!bWarned)
               {
                  bWarned = TRUE;
                  mprintf("WARNING: 'texture' param in 'render_pass' block in material '%s' exceeds maximum number of ani frames (%d)\n",
                          pszMaterial, kMtlMaxAniFrames);
               }
            }
            SafeRelease(pResMan);
         }
         else
         {
            BOOL bSingle = TRUE;
            if (**pp == '*')
            {
               (*pp)++;
               BOOL bUnderscore = (**pp == '_');
               if (bUnderscore)
                  (*pp)++;
               MtlSkipSpace(pp);
               char *pszCount = *pp;
               MtlEndToken(pp);
               MtlTrim(&pszCount);
               MtlTrim(pp);
               if (pLayer->pBitmap || (pLayer->flags & (kMtlLayerTexture | kMtlLayerLightmap)))
               {
                  mprintf("WARNING: skipping multiple 'texture' params in 'render_pass' block in material '%s'\n", pszMaterial);
                  bSingle = FALSE;
               }
               else
               {
                  int nCount = atoi(pszCount);
                  if (nCount != 1 && nCount >= 0)
                  {
                     bSingle = FALSE;
                     if (nCount == 0 || nCount > kMtlMaxAniFrames)
                        nCount = kMtlMaxAniFrames;
                     char szPattern[MAX_PATH];
                     char szName[MAX_PATH + 20];
                     const char *pszExt;
                     int nIndex = MtlMakeFramePattern(szPattern, *pp, bUnderscore, &pszExt);
                     IResMan *pResMan = AppGetObj(IResMan);
                     for (; nFrames < nCount; nIndex++, nFrames++)
                     {
                        const char *pszFrame;
                        frames[nFrames].pBitmap = NULL;
                        frames[nFrames].pRes = NULL;
                        if (nFrames)
                        {
                           sprintf(szName, szPattern, nIndex, pszExt);
                           pszFrame = szName;
                        }
                        else
                           pszFrame = *pp;
                        if (!MtlLoadFrame(pResMan, pszFrame, &frames[nFrames]))
                        {
                           if (nFrames == 0)
                              mprintf("WARNING: 'texture' param in 'render_pass' block in material '%s' failed to load ani texture \"%s\"\n",
                                      pszMaterial, pszFrame);
                           break;
                        }
                     }
                     SafeRelease(pResMan);
                  }
               }
            }
            else
               MtlTrim(pp);
            if (bSingle)
            {
               if (pLayer->pBitmap || (pLayer->flags & (kMtlLayerTexture | kMtlLayerLightmap)))
                  mprintf("WARNING: skipping multiple 'texture' params in 'render_pass' block in material '%s'\n", pszMaterial);
               else if (!MtlLayerLoadTexture(pLayer, *pp))
                  mprintf("WARNING: 'texture' param in 'render_pass' block in material '%s' failed to load texture \"%s\"\n",
                          pszMaterial, *pp);
            }
         }
         if (nFrames == 1)
         {
            if (frames[0].pRes == NULL)
            {
               pLayer->flags |= kMtlLayerTexture;
               pLayer->pBitmap = NULL;
               pLayer->pFrames = NULL;
            }
            else if (frames[0].pRes == (IRes *)1)
            {
               pLayer->pBitmap = NULL;
               pLayer->pFrames = NULL;
               pLayer->flags |= kMtlLayerLightmap;
            }
            else
            {
               pLayer->pBitmap = frames[0].pBitmap;
               pLayer->pFrames = frames[0].pRes;
            }
         }
         else if (nFrames > 1)
         {
            pLayer->flags |= kMtlLayerAnimated;
            if (pLayer->aniRate == 0)
               pLayer->aniRate = kMtlDefAniRate;
            pLayer->nFrames = nFrames;
            pLayer->pFrames = new sMtlFrame[nFrames];
            memcpy(pLayer->pFrames, frames, nFrames * sizeof(sMtlFrame));
            pLayer->pBitmap = frames[0].pBitmap;
            if (frames[0].pRes == NULL)
               pLayer->flags |= kMtlLayerTexture;
            else if (frames[0].pRes == (IRes *)1)
               pLayer->flags |= kMtlLayerLightmap;
         }
         if (pLayer->pBitmap && (pLayer->pBitmap->exflags & BMEF_CUBEMAP) && !bPivotSet)
         {
            pLayer->pivot[0] = 0.0;
            pLayer->pivot[1] = 0.0;
         }
      }
      else if (!_stricmp(pszName, "mipmap_bias"))
      {
         pLayer->mipmapBias = atoi(*pp);
         if (pLayer->mipmapBias < -16)
            pLayer->mipmapBias = -16;
         else if (pLayer->mipmapBias > 16)
            pLayer->mipmapBias = 16;
      }
      else if (!_stricmp(pszName, "ani_rate"))
      {
         pLayer->aniRate = atoi(*pp);
         if (pLayer->aniRate <= 0)
            pLayer->aniRate = kMtlDefAniRate;
      }
      else if (!_stricmp(pszName, "ani_mode"))
      {
         const char *apszModes[] = { "NORMAL", "REVERSE", "RAND", "PINGPONG", NULL };
         char *pszMode = MtlNextArg(pp);
         int mode = MtlLookupName(apszModes, pszMode);
         if (mode >= 0)
            pLayer->aniMode = mode;
         else
            mprintf("WARNING: skipping unknown ani_mode '%s' for 'render_pass' in material '%s'\n", pszMode, pszMaterial);
      }
      else if (!_stricmp(pszName, "shaded"))
         MtlParseFlag(pp, &pLayer->flags, kMtlLayerShaded);
      else if (!_stricmp(pszName, "use_location_envtex"))
      {
         int n = MtlParseLevel(pp);
         if (n)
         {
            pLayer->flags |= kMtlLayerLocEnvTex;
            if (n > 1)
               pLayer->flags |= kMtlLayerLocEnvTex2;
         }
         else
            pLayer->flags &= ~kMtlLayerLocEnvTex;
      }
      else if (!_stricmp(pszName, "blend"))
      {
         char *pszSrc = *pp;
         MtlEndToken(pp);
         MtlTrim(&pszSrc);
         char *pszDst = *pp;
         MtlEndToken(pp);
         MtlTrim(&pszDst);
         MtlParseBlendFunc(pszSrc, &pLayer->srcBlend, pszMaterial);
         MtlParseBlendFunc(pszDst, &pLayer->dstBlend, pszMaterial);
      }
      else if (!_stricmp(pszName, "alpha"))
      {
         char *pszVal = *pp;
         MtlEndToken(pp);
         MtlTrim(&pszVal);
         if (!_stricmp(pszVal, "func"))
         {
            char *pszFunc = MtlNextArg(pp);
            if (!_stricmp(pszFunc, "INCIDENCE"))
            {
               char *pszA = *pp;
               MtlEndToken(pp);
               char *pszB = *pp;
               MtlEndToken(pp);
               MtlTrim(pp);
               if (MtlLayerLoadLUT(*pp, pLayer, 0))
               {
                  sMtlIncidence *pInc = (sMtlIncidence *)&pLayer->waves[kMtlWaveAlpha];
                  pLayer->alphaFunc = kMtlFuncIncidence;
                  pLayer->alpha = (float)atof(pszA);
                  float f = (float)atof(pszB);
                  pInc->scale = f;
                  if (f <= 0.0)
                     pInc->scale = 1.0f;
               }
               else
                  mprintf("WARNING: could not load/use LUT texture '%s' for 'render_pass' param 'alpha func INCIDENCE' in material '%s'\n",
                          *pp, pszMaterial);
            }
            else if (!_stricmp(pszFunc, "WAVE"))
            {
               if (MtlParseWave(pp, &pLayer->waves[kMtlWaveAlpha], pszName, pszMaterial))
                  pLayer->alphaFunc = kMtlFuncWave;
            }
            else
               mprintf("WARNING: skipping unknown 'func' type '%s' for 'render_pass' param '%s' in material '%s'\n",
                       pszFunc, pszName, pszMaterial);
         }
         else
         {
            pLayer->alphaFunc = kMtlFuncConst;
            pLayer->alpha = (float)atof(pszVal);
         }
      }
      else if (!_stricmp(pszName, "replace_alpha"))
         MtlParseFlag(pp, &pLayer->flags, kMtlLayerReplaceAlpha);
      else if (!_stricmp(pszName, "rgb"))
      {
         char *pszVal = *pp;
         MtlEndToken(pp);
         MtlTrim(&pszVal);
         if (!_stricmp(pszVal, "func"))
         {
            char *pszFunc = MtlNextArg(pp);
            if (!_stricmp(pszFunc, "INCIDENCE"))
            {
               char *pszR = *pp;
               MtlEndToken(pp);
               MtlTrim(&pszR);
               char *pszG = *pp;
               MtlEndToken(pp);
               MtlTrim(&pszG);
               char *pszB = *pp;
               MtlEndToken(pp);
               MtlTrim(&pszB);
               char *pszScale = *pp;
               MtlEndToken(pp);
               MtlTrim(pp);
               if (MtlLayerLoadLUT(*pp, pLayer, 1))
               {
                  sMtlIncidence *pInc = (sMtlIncidence *)&pLayer->waves[kMtlWaveRGB];
                  pLayer->rgbFunc = kMtlFuncIncidence;
                  pLayer->rgb[0] = (float)atof(pszR);
                  pLayer->rgb[1] = (float)atof(pszG);
                  pLayer->rgb[2] = (float)atof(pszB);
                  float f = (float)atof(pszScale);
                  pInc->scale = f;
                  if (f <= 0.0)
                     pInc->scale = 1.0f;
               }
               else
                  mprintf("WARNING: could not load/use LUT texture '%s' for 'render_pass' param 'rgb func INCIDENCE' in material '%s'\n",
                          *pp, pszMaterial);
            }
            else if (!_stricmp(pszFunc, "WAVE"))
            {
               if (MtlParseWave(pp, &pLayer->waves[kMtlWaveRGB], pszName, pszMaterial))
                  pLayer->rgbFunc = kMtlFuncWave;
            }
            else
               mprintf("WARNING: skipping unknown 'func' type '%s' for 'render_pass' param '%s' in material '%s'\n",
                       pszFunc, pszName, pszMaterial);
         }
         else
         {
            char *pszG = *pp;
            MtlEndToken(pp);
            MtlTrim(&pszG);
            char *pszB = *pp;
            MtlEndToken(pp);
            MtlTrim(&pszB);
            pLayer->rgbFunc = kMtlFuncConst;
            pLayer->rgb[0] = (float)atof(pszVal);
            pLayer->rgb[1] = (float)atof(pszG);
            pLayer->rgb[2] = (float)atof(pszB);
         }
      }
      else if (!_stricmp(pszName, "uv_source"))
      {
         char *pszSrc = *pp;
         MtlEndToken(pp);
         MtlTrim(&pszSrc);
         MtlParseUVSource(pszSrc, &pLayer->uvSource, pszMaterial);
      }
      else if (!_stricmp(pszName, "uv_clamp"))
      {
         ulong f = 0;
         MtlParseFlag(pp, &f, 1);
         pLayer->bUVClamp = (f != 0);
      }
      else if (!_stricmp(pszName, "uv_mod"))
      {
         char *pszFunc = *pp;
         MtlEndToken(pp);
         MtlTrim(&pszFunc);
         if (!_stricmp(pszFunc, "SCALE"))
            MtlParseFloat2(pp, &pLayer->scale[0], &pLayer->scale[1]);
         else if (!_stricmp(pszFunc, "PIVOT"))
         {
            MtlParseFloat2(pp, &pLayer->pivot[0], &pLayer->pivot[1]);
            bPivotSet = TRUE;
         }
         else if (!_stricmp(pszFunc, "OFFSET"))
            MtlParseFloat2(pp, &pLayer->offset[0], &pLayer->offset[1]);
         else if (!_stricmp(pszFunc, "ROTATE"))
         {
            MtlParseFloat(pp, &pLayer->rotation);
            if (pLayer->rotation < 0.0)
               pLayer->rotation = (float)(fmod((double)-pLayer->rotation, 360.0) * kMtlDegToRad);
            else
               pLayer->rotation = (float)(fmod((double)pLayer->rotation, 360.0) * -kMtlDegToRad);
         }
         else if (!_stricmp(pszFunc, "SCROLL"))
            MtlParseScroll(pLayer, pp);
         else if (!_stricmp(pszFunc, "SPIN"))
         {
            float rate;
            MtlParseFloat(pp, &rate);
            char *pszSteps = *pp;
            MtlEndToken(pp);
            MtlTrim(&pszSteps);
            int nSteps = abs(atoi(pszSteps));
            sMtlSpin *pSpin = (sMtlSpin *)&pLayer->waves[kMtlWaveRotate];
            pSpin->period = (rate != 0.0) ? (int)(kMtlSpinPeriodScale / rate) : 0;
            pSpin->steps = (pSpin->period && nSteps > 1) ? (float)nSteps : 0.0f;
            if (pSpin->period)
               pLayer->uvFunc[4] = 1;
         }
         else if (!_stricmp(pszFunc, "SCALE_WAVE"))
         {
            if (MtlParseWave(pp, &pLayer->waves[kMtlWaveUScale], pszName, pszMaterial))
            {
               pLayer->uvFunc[0] = kMtlFuncWave;
               pLayer->uvFunc[1] = kMtlFuncWave;
               pLayer->waves[kMtlWaveVScale] = pLayer->waves[kMtlWaveUScale];
               pLayer->waves[kMtlWaveVScale].type = -1;
            }
         }
         else if (!_stricmp(pszFunc, "USCALE_WAVE"))
         {
            if (MtlParseWave(pp, &pLayer->waves[kMtlWaveUScale], pszName, pszMaterial))
               pLayer->uvFunc[0] = kMtlFuncWave;
         }
         else if (!_stricmp(pszFunc, "VSCALE_WAVE"))
         {
            if (MtlParseWave(pp, &pLayer->waves[kMtlWaveVScale], pszName, pszMaterial))
               pLayer->uvFunc[1] = kMtlFuncWave;
         }
         else if (!_stricmp(pszFunc, "UOFFSET_WAVE"))
         {
            if (MtlParseWave(pp, &pLayer->waves[kMtlWaveUOffset], pszName, pszMaterial))
               pLayer->uvFunc[2] = kMtlFuncWave;
         }
         else if (!_stricmp(pszFunc, "VOFFSET_WAVE"))
         {
            if (MtlParseWave(pp, &pLayer->waves[kMtlWaveVOffset], pszName, pszMaterial))
               pLayer->uvFunc[3] = kMtlFuncWave;
         }
         else if (!_stricmp(pszFunc, "ROTATE_WAVE"))
         {
            if (MtlParseWave(pp, &pLayer->waves[kMtlWaveRotate], pszName, pszMaterial))
               pLayer->uvFunc[4] = kMtlFuncWave;
         }
         else
            mprintf("WARNING: skipping unknown function type '%s' for 'render_pass' param '%s' in material '%s'\n",
                    pszFunc, pszName, pszMaterial);
      }
      else
         mprintf("WARNING: skipping unknown 'render_pass' sub-param '%s' in material '%s'\n", pszName, pszMaterial);
      *pp = pszNext;
   }
   MtlLayerFinish(pLayer);
   return TRUE;
}

#define kMtlMaxIncludeDepth 8

static __declspec(noinline) void MtlCloseStream(IStoreStream *pStream)
{
   if (pStream)
   {
      pStream->Close();
      pStream->Release();
   }
}

BOOL __stdcall MtlReadFile(const char *pszPath, cImageResource *pRes, const char *pszRelPath, char **ppText)
{
   *ppText = NULL;
   IStore *pStore = NULL;
   IStoreStream *pStream = ResOpenConfigFile(pszPath, pszRelPath, &pStore);
   if (!pStream)
      return FALSE;
   if (!g_bLoadLowPrioMaterials)
   {
      IStore *pResStore = pRes->GetStore();
      if (pResStore)
      {
         cStorageBase *pResBase = (cStorageBase *)pResStore;
         cStorageBase *pOpenBase = (cStorageBase *)pStore;
         if (pOpenBase && pResBase->GetNDBase() && pOpenBase->GetNDBase() && pOpenBase->GetNDBase() > pResBase->GetNDBase())
         {
            pResStore->Release();
            MtlCloseStream(pStream);
            return TRUE;
         }
         pResStore->Release();
      }
   }
   long nSize = pStream->GetSize();
   if (!nSize)
   {
      pStream->Close();
      pStream->Release();
      return TRUE;
   }
   char *pText = new char[nSize + 2];
   pStream->Read(nSize, pText);
   pStream->Close();
   pStream->Release();
   pText[nSize] = '\0';
   pText[nSize + 1] = '\0';
   *ppText = pText;
   return TRUE;
}

static __forceinline void MtlParseSize(char **pp, int *pX, int *pY)
{
   char *pszX = *pp;
   MtlEndToken(pp);
   if (**pp)
   {
      *pX = atoi(pszX);
      *pY = atoi(*pp);
   }
   else
      *pX = *pY = atoi(pszX);
}

BOOL cImageResource::MtlParseText(char *pText, const char *pszMaterial, const char *pszRelPath, int depth)
{
   char *p = pText;
   while (*p)
   {
      MtlSkipSpace(&p);
      if (MtlPreprocess(&p, pszMaterial))
         continue;
      if (!MtlIsActive() || *p == '#' || (*p == '/' && p[1] == '/'))
      {
         MtlSkipLine(&p);
         continue;
      }
      if (!*p)
         return TRUE;
      char *pszName = p;
      MtlEndToken(&p);
      if (!_stricmp(pszName, "render_pass"))
      {
         if (!MtlParseRenderPass(this, &p, pszMaterial))
            return FALSE;
         continue;
      }
      char *pszNext = MtlCutLine(p);
      if (!_stricmp(pszName, "include"))
      {
         if (depth < kMtlMaxIncludeDepth)
         {
            char *pText2;
            MtlTrim(&p);
            if (!MtlReadFile(p, this, pszRelPath, &pText2))
               return FALSE;
            if (pText2)
            {
               BOOL bOk = MtlParseText(pText2, p, pszRelPath, depth + 1);
               delete [] pText2;
               if (!bOk)
                  return FALSE;
            }
         }
      }
      else if (!_stricmp(pszName, "legacy_chroma_key"))
         MtlParseFlag(&p, &m_pMaterial->flags, kMtlLegacyChromaKey);
      else if (!_stricmp(pszName, "chroma_key_to_alpha"))
         MtlParseFlag(&p, &m_pMaterial->flags, kMtlChromaKeyToAlpha);
      else if (!_stricmp(pszName, "force_opaque"))
         MtlParseFlag(&p, &m_pMaterial->flags, kMtlForceOpaque);
      else if (!_stricmp(pszName, "force_full_alpha"))
         MtlParseFlag(&p, &m_pMaterial->flags, kMtlForceFullAlpha);
      else if (!_stricmp(pszName, "force_alpha_key"))
         MtlParseFlag(&p, &m_pMaterial->flags, kMtlForceAlphaKey);
      else if (!_stricmp(pszName, "force_local_pal"))
         MtlParseFlag(&p, &m_pMaterial->flags, kMtlForceLocalPal);
      else if (!_stricmp(pszName, "no_mipmap"))
         MtlParseFlag(&p, &m_pMaterial->flags, kMtlNoMipmap);
      else if (!_stricmp(pszName, "uv_clamp"))
         MtlParseFlag(&p, &m_pMaterial->flags, kMtlUVClamp);
      else if (!_stricmp(pszName, "edge_padding"))
      {
         MtlParseFlag(&p, &m_pMaterial->flags, kMtlEdgePadding);
         if (!(m_pMaterial->flags & kMtlEdgePadding))
            m_pMaterial->flags |= kMtlNoEdgePadding;
      }
      else if (!_stricmp(pszName, "ani_rate"))
      {
         m_pMaterial->aniRate = atoi(p);
         m_pMaterial->flags |= kMtlAniRate;
      }
      else if (!_stricmp(pszName, "ani_mode"))
      {
         const char *apszModes[] = { "WRAP", "RAND", "REVERSE", "PINGPONG", NULL };
         ulong mode = 0;
         while (*p)
         {
            MtlSkipSpace(&p);
            char *pszMode = p;
            MtlEndToken(&p);
            int n = MtlLookupName(apszModes, pszMode);
            if (n >= 0)
               mode |= 1 << n;
            else
               mprintf("WARNING: skipping unknown ani_mode '%s' in material '%s'\n", pszMode, pszMaterial);
         }
         if (mode)
            m_pMaterial->aniMode = mode & ~8;
         m_pMaterial->flags |= kMtlAniRate;
      }
      else if (!_stricmp(pszName, "ani_frames"))
      {
         m_pMaterial->aniFrames = atoi(p);
         if (m_pMaterial->aniFrames > 0)
            m_pMaterial->flags |= kMtlAniRate;
         else
            m_pMaterial->aniFrames = -1;
      }
      else if (!_stricmp(pszName, "force_ani_settings"))
         MtlParseFlag(&p, &m_pMaterial->flags, kMtlForceAniSettings);
      else if (!_stricmp(pszName, "tile_factor"))
      {
         int x, y;
         MtlParseSize(&p, &x, &y);
         if (abs(x) > 0 && abs(x) <= 4096 && abs(y) > 0 && abs(y) <= 4096)
         {
            m_pMaterial->tileFactor[0] = x;
            m_pMaterial->tileFactor[1] = y;
         }
         else
            mprintf("WARNING: invalid tile_factor '%dx%d' in material '%s'\n", x, y, pszMaterial);
      }
      else if (!_stricmp(pszName, "terrain_scale"))
      {
         int x, y;
         MtlParseSize(&p, &x, &y);
         if (x >= 1 && x <= 4096 && y >= 1 && y <= 4096)
         {
            m_pMaterial->flags |= kMtlTerrainScale;
            m_pMaterial->terrainScale[0] = x;
            m_pMaterial->terrainScale[1] = y;
         }
         else
            mprintf("WARNING: invalid terrain_scale '%dx%d' in material '%s'\n", x, y, pszMaterial);
      }
      else if (!_stricmp(pszName, "render_material_only"))
         MtlParseFlag(&p, &m_pMaterial->flags, kMtlRenderMtlOnly);
      else if (!_stricmp(pszName, "env_map"))
      {
         if (m_pMaterial->nLayers < kMtlMaxLayers)
         {
            int mode = 0;
            char *pszAlpha = p;
            MtlEndToken(&p);
            char *pszScale = p;
            MtlEndToken(&p);
            if (*p == '*')
            {
               mode = 1;
               p++;
               MtlTrim(&p);
               if (!*p)
                  mode = 2;
            }
            else
               MtlTrim(&p);
            sMtlTexLayer *pLayer = &m_pMaterial->layers[m_pMaterial->nLayers];
            float alpha = (float)atof(pszAlpha);
            float scale = (float)atof(pszScale);
            MtlLayerInit(pLayer);
            if (MtlLayerLoadTexture(pLayer, p))
            {
               m_pMaterial->nLayers++;
               pLayer->flags = 0;
               if (mode)
               {
                  pLayer->flags = kMtlLayerLocEnvTex;
                  if (mode == 2)
                     pLayer->flags = kMtlLayerLocEnvTex | kMtlLayerLocEnvTex2;
               }
               pLayer->alpha = alpha;
               pLayer->dstBlend = 1;
               pLayer->scale[0] = scale;
               pLayer->uvSource = 2;
               pLayer->scale[1] = scale;
               pLayer->srcBlend = 2;
               MtlLayerFinish(pLayer);
            }
            else
            {
               memset(pLayer, 0, sizeof(*pLayer));
               mprintf("WARNING: 'env_map' param in material '%s' failed to load texture \"%s\"\n", pszMaterial, p);
            }
         }
         else
            mprintf("WARNING: too many texture layers, skipping '%s' in material '%s'\n", pszName, pszMaterial);
      }
      else if (!_stricmp(pszName, "illum_map"))
      {
         if (m_pMaterial->nLayers < kMtlMaxLayers)
         {
            char *pszAlpha = p;
            MtlEndToken(&p);
            MtlTrim(&p);
            sMtlTexLayer *pLayer = &m_pMaterial->layers[m_pMaterial->nLayers];
            float alpha = (float)atof(pszAlpha);
            MtlLayerInit(pLayer);
            if (MtlLayerLoadTexture(pLayer, p))
            {
               m_pMaterial->nLayers++;
               pLayer->alpha = alpha;
               pLayer->dstBlend = 1;
               pLayer->flags = 0;
               pLayer->uvSource = 0;
               pLayer->srcBlend = 2;
               MtlLayerFinish(pLayer);
            }
            else
            {
               memset(pLayer, 0, sizeof(*pLayer));
               mprintf("WARNING: 'illum_map' param in material '%s' failed to load texture \"%s\"\n", pszMaterial, p);
            }
         }
         else
            mprintf("WARNING: too many texture layers, skipping '%s' in material '%s'\n", pszName, pszMaterial);
      }
      else
         mprintf("WARNING: skipping unknown param '%s' in material '%s'\n", pszName, pszMaterial);
      p = pszNext;
   }
   return TRUE;
}

sMaterial::sMaterial()
{
   flags = 0;
   aniRate = kMtlDefAniRate;
   aniMode = 1;
   aniFrames = -1;
   aniTime = 0;
   nLayers = 0;
   memset(layers, 0, sizeof(layers));
   terrainScale[0] = 0;
   terrainScale[1] = 0;
   tileFactor[0] = 0;
   tileFactor[1] = 0;
   tileScale[0] = 0;
   tileScale[1] = 0;
   pBitmap = NULL;
}

BOOL cImageResource::LoadMaterial()
{
   if (m_pMaterial)
      return TRUE;

   char szName[260];
   strcpy(szName, GetName());
   char *pExt = strrchr(szName, '.');
   if (pExt)
      strcpy(pExt + 1, "mtl");
   else
      strcat(szName, ".mtl");

   char *pszRelPath = NULL;
   GetCanonPath(&pszRelPath);
   char szRelPath[260];
   strcpy(szRelPath, pszRelPath ? pszRelPath : "");
   if (pszRelPath)
      free(pszRelPath);

   char *pText;
   if (!MtlReadFile(szName, this, szRelPath[0] ? szRelPath : NULL, &pText))
      return FALSE;
   if (!pText)
      return TRUE;

   m_pMaterial = new sMaterial;
   BOOL bOk = MtlParseText(pText, szName, szRelPath[0] ? szRelPath : NULL, 0);
   delete [] pText;

   if ((m_pMaterial->flags & kMtlForceAniSettings) && !(m_pMaterial->flags & kMtlAniRate))
      m_pMaterial->flags &= ~kMtlForceAniSettings;
   if (m_pMaterial->nLayers)
   {
      m_pMaterial->flags |= kMtlHasLayers;
      for (int i = 0; i < m_pMaterial->nLayers; i++)
         if (m_pMaterial->layers[i].flags & kMtlLayerAnimated)
            m_pMaterial->flags |= kMtlAnimated;
   }
   if ((m_pMaterial->flags & kMtlRenderMtlOnly) && !(m_pMaterial->flags & kMtlHasLayers))
      m_pMaterial->flags &= ~kMtlRenderMtlOnly;
   return bOk;
}

template <class T, ulong alphaMask>
void MtlEdgePad(grs_bitmap *pBm, int nPasses)
{
   int w = pBm->w;
   int h = pBm->h;
   T *pBits = (T *)pBm->bits;
   uchar *pMark = (uchar *)temp_malloc(w * h);
   int nEmpty = 0;
   int x, y, pass;

   for (y = 0; y < h; y++)
   {
      T *pRow = &pBits[y * w];
      uchar *pRowMark = &pMark[y * w];
      for (x = 0; x < w; x++)
      {
         BOOL bOpaque = (pRow[x] & alphaMask) != 0;
         pRowMark[x] = bOpaque;
         if (!bOpaque)
            nEmpty++;
      }
      for (x = 1; x < w; x++)
      {
         if (pRowMark[x - 1] && !pRowMark[x])
         {
            pRow[x] = pRow[x - 1] & (T)~alphaMask;
            pRowMark[x] = 1;
            nEmpty--;
            x++;
         }
         else if (!pRowMark[x - 1] && pRowMark[x])
         {
            pRow[x - 1] = pRow[x] & (T)~alphaMask;
            pRowMark[x - 1] = 1;
            nEmpty--;
         }
      }
   }

   if (nEmpty)
   {
      pass = 1;
      for (;;)
      {
         for (x = 0; x < w; x++)
         {
            T *pCol = &pBits[x];
            uchar *pColMark = &pMark[x];
            for (y = 1; y < h; y++)
            {
               if (pColMark[(y - 1) * w] && !pColMark[y * w])
               {
                  pCol[y * w] = pCol[(y - 1) * w] & (T)~alphaMask;
                  pColMark[y * w] = 1;
                  if (--nEmpty == 0)
                     goto done;
                  y++;
               }
               else if (!pColMark[(y - 1) * w] && pColMark[y * w])
               {
                  pCol[(y - 1) * w] = pCol[y * w] & (T)~alphaMask;
                  pColMark[(y - 1) * w] = 1;
                  if (--nEmpty == 0)
                     goto done;
               }
            }
         }
         if (++pass >= nPasses)
            break;
         for (y = 0; y < h; y++)
         {
            T *pRow = &pBits[y * w];
            uchar *pRowMark = &pMark[y * w];
            for (x = 1; x < w; x++)
            {
               if (pRowMark[x - 1] && !pRowMark[x])
               {
                  pRow[x] = pRow[x - 1] & (T)~alphaMask;
                  pRowMark[x] = 1;
                  if (--nEmpty == 0)
                     goto done;
                  x++;
               }
               else if (!pRowMark[x - 1] && pRowMark[x])
               {
                  pRow[x - 1] = pRow[x] & (T)~alphaMask;
                  pRowMark[x - 1] = 1;
                  if (--nEmpty == 0)
                     goto done;
               }
            }
         }
      }
   }
done:
   temp_free(pMark);
}

void MtlTexEdgePad(sTexBitmap *pTex)
{
   grs_bitmap *pBm = (grs_bitmap *)pTex;
   if (pTex->texFlags & (kTexBmPadded | kTexBmNoPad))
      return;
   sMaterial *pMtl = pTex->pMtl;
   if (pMtl && (pMtl->flags & kMtlNoEdgePadding))
   {
      pTex->texFlags |= kTexBmPadded;
      return;
   }
   if (pBm->w <= 4 && pBm->h <= 4)
      return;
   if (pMtl && (pMtl->flags & kMtlEdgePadding))
   {
      if (!(pBm->flags & BMF_TRANS))
         return;
   }
   else
   {
      if (g_nTexEdgePadding == 2)
      {
         if (!(pBm->flags & BMF_TRANS))
            return;
      }
      else if (g_nTexEdgePadding != 1 || !(pBm->flags & BMF_TRANS) || (pBm->flags & 0xF00))
         return;
   }
   if (!(pMtl && (pMtl->flags & kMtlEdgePadding)) && (pBm->w > 256 || pBm->h > 256))
      return;

   int nLog = 0;
   for (int w = pBm->w, h = pBm->h; w | h; w >>= 1, h >>= 1)
      nLog++;
   nLog -= 4;
   if (nLog < 0)
      nLog = 0;
   int nPasses = 1 << nLog;
   if (nPasses >= g_nTexMaxEdgePadding)
      nPasses = g_nTexMaxEdgePadding;

   if (pBm->type == BMT_FLAT8)
   {
      if ((pBm->flags & 0xF00) == BMF_RGB_1232)
      {
         MtlEdgePad<uchar, 0x80>(pBm, nPasses);
         pTex->texFlags |= kTexBmPadded;
      }
   }
   else if (pBm->type == BMT_FLAT16)
   {
      if ((pBm->flags & 0xF00) == BMF_RGB_1555)
      {
         MtlEdgePad<ushort, 0x8000>(pBm, nPasses);
         pTex->texFlags |= kTexBmPadded;
      }
      else if ((pBm->flags & 0xF00) == BMF_RGB_4444)
      {
         MtlEdgePad<ushort, 0xF000>(pBm, nPasses);
         pTex->texFlags |= kTexBmPadded;
      }
   }
   else if (pBm->type == BMT_FLAT32)
   {
      MtlEdgePad<ulong, 0xFF000000>(pBm, nPasses);
      pTex->texFlags |= kTexBmPadded;
   }
}

void MtlMaterialUnloadTextures(sMaterial *pMtl)
{
   if (!pMtl || !(pMtl->flags & kMtlHasLayers))
      return;
   for (int i = 0; i < pMtl->nLayers; i++)
   {
      sMtlTexLayer *pLayer = &pMtl->layers[i];
      if (!pLayer->pFrames)
         continue;
      if (pLayer->nFrames < 2)
      {
         grs_bitmap *pBm = pLayer->pBitmap;
         if (pBm && !(pBm->flags & BMF_NO_MIPMAP) && g_tmgr)
            g_tmgr->unload_texture(pBm);
      }
      else
      {
         sMtlFrame *pFrames = (sMtlFrame *)pLayer->pFrames;
         for (int j = 0; j < pLayer->nFrames; j++)
         {
            if (pFrames[j].pRes && pFrames[j].pRes != (IRes *)1)
            {
               grs_bitmap *pBm = pFrames[j].pBitmap;
               if (pBm && !(pBm->flags & BMF_NO_MIPMAP) && g_tmgr)
                  g_tmgr->unload_texture(pBm);
            }
         }
      }
   }
}

void MtlMaterialLoadTextures(sMaterial *pMtl)
{
   if (!pMtl || !(pMtl->flags & kMtlHasLayers))
      return;
   for (int i = 0; i < pMtl->nLayers; i++)
   {
      sMtlTexLayer *pLayer = &pMtl->layers[i];
      if (!pLayer->pFrames)
         continue;
      if (pLayer->nFrames < 2)
      {
         grs_bitmap *pBm = pLayer->pBitmap;
         if (pBm && !(pBm->flags & BMF_NO_MIPMAP) && g_tmgr)
            g_tmgr->load_texture(pBm);
      }
      else
      {
         sMtlFrame *pFrames = (sMtlFrame *)pLayer->pFrames;
         for (int j = 0; j < pLayer->nFrames; j++)
         {
            if (pFrames[j].pRes && pFrames[j].pRes != (IRes *)1)
            {
               grs_bitmap *pBm = pFrames[j].pBitmap;
               if (pBm && !(pBm->flags & BMF_NO_MIPMAP) && g_tmgr)
                  g_tmgr->load_texture(pBm);
            }
         }
      }
   }
}

extern "C" BOOL g_lgd3d;

BOOL MtlMaterialHasTexture(sMaterial *pMtl)
{
   if (!pMtl)
      return FALSE;
   if (!(pMtl->flags & kMtlRenderMtlOnly))
      return TRUE;
   for (int i = 0; i < pMtl->nLayers; i++)
      if (pMtl->layers[i].flags & kMtlLayerTexture)
         return TRUE;
   return FALSE;
}

void PrecacheD3DTextures(void)
{
   int nLevel = 0;
   if (g_lgd3d) {
      int nCount = 1;
      config_get_value("precache_d3d_textures", CONFIG_INT_TYPE, (config_valptr)&nLevel, &nCount);
      BOOL bReload = nLevel > 1;
      for (int i = 0; i < TEXMEM_MAX; i++) {
         grs_bitmap *pBm;
         if (texmem_hnd[i] && (pBm = texmem_tm[i]) != NULL && !(pBm->flags & BMF_NO_MIPMAP)) {
            if (pBm->extra) {
               if (bReload) {
                  MtlMaterialLoadTextures((sMaterial *)pBm->extra);
                  if (pBm->flags & BMF_NO_MIPMAP)
                     continue;
               }
               if (!MtlMaterialHasTexture((sMaterial *)pBm->extra))
                  continue;
            }
            if (g_tmgr)
               g_tmgr->load_texture(pBm);
         }
      }
   }
}

void __stdcall MtlMaterialFree(sMaterial *pMtl)
{
   if (pMtl->pBitmap)
      pMtl->pBitmap->extra = NULL;
   for (int i = 0; i < pMtl->nLayers; i++)
   {
      sMtlTexLayer *pLayer = &pMtl->layers[i];
      MtlLayerFreeTextures(pLayer);
      for (int j = 0; j < 2; j++)
      {
         IRes *pRes = pLayer->apLUTRes[j];
         if (pRes)
            MtlReleaseRes(pRes);
      }
   }
}
