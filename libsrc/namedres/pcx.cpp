//	PCX.C		Reads & process .PCX files
//	Rex E. Bradford (REX)
//
//	This file implements a .PCX file reader.  The Gfile access routines
//	call the function: PcxRead() in this file.

/*
* $Header: x:/prj/tech/libsrc/gfile/RCS/pcx.c 1.9 1997/08/15 10:31:19 JAEMZ Exp $
* $Log: pcx.c $
 * Revision 1.9  1997/08/15  10:31:19  JAEMZ
 * *** empty log message ***
 * 
 * Revision 1.8  1996/05/09  12:22:34  TONY
 * Ignore manufacturer field when reading, Windows 95 Paint can
 * put unspec'ed values there.
 * 
 * Revision 1.7  1994/09/01  18:05:56  rex
 * Fixed bug related to when rowbytes is set
 * 
 * Revision 1.6  1994/08/22  17:40:02  rex
 * Added 24/bit support
 * 
 * Revision 1.5  1994/02/01  12:17:57  rex
 * Added better warnings and hack to fix a single stupid pcx file with odd width
 * 
 * Revision 1.4  1993/10/27  20:15:39  jak
 * pcx code sets pcxheader's 'palette_type' to 2, which makes pstyler think
 * the file is greyscale when it's not.  So now it sets it to 0.
 * 
 * Revision 1.3  1993/10/19  15:12:08  xemu
 * got rid of warnigns
 * 
 * Revision 1.2  1993/10/19  15:09:27  xemu
 * added writiing stuff, changed the structure names some
 * 
 * Revision 1.1  1993/09/27  16:38:52  rex
 * Initial revision
 * 
*/

#include <string.h>

#include <windows.h>
#include <pcx.h>
#include <tga.h>
#include <resapi.h>
#include <storeapi.h>
#include <grs.h>
#include <bitmap.h>
#include <resimage.h>
#include <resmtl.h>
#include <imgdds.h>
#include <config.h>

typedef struct {
   char manufacturer;
   char version;
   char encoding;              
   char bits_per_pixel;       // better be 8 for us
   short int xmin,ymin;       // usually zero unless zany
   short int xmax,ymax;       // xmax-xmin+1 = w, ymax-ymin+1 = h
   short int hres;            // unreliable      
   short int vres;            // unreliable
   char palette[48];
   char reserved;
   char colour_planes;        // 3 for rgb, 1 for 8 bit
   short int bytes_per_line;  // use this for width when unpacking
   short int palette_type;    // everyone punts this, ignore, should mean monochrome or color
   char filler[58];
}  PCXHEAD;

typedef PCXHEAD PcxHeader;

struct sExtMap
{
	const char *ext;
	eImgKind kind;
};

extern sExtMap extMaps[];

#define READBUFF_SIZE 4096
static ulong pcxPal32[256];
static short readBuffIndex;
static uchar readBuff[READBUFF_SIZE];

#define DDF_OVERRIDE_CFG      "ddf_tex_override"
#define DDF_OVERRIDE_SIGSIZE  19
#define DDF_OVERRIDE_SIG0     0x04030201
#define DDF_OVERRIDE_SIG1     0x04030201
#define DDF_OVERRIDE_SIG2     0x03020101
#define DDF_OVERRIDE_SIG3     0x66646404
#define DDF_OVERRIDE_SIG4     0x00017869
#define DDF_OVERRIDE_SIG4MASK 0x00ffffff
#define DDF_OVERRIDE_DIRPOS   9
#define DDF_OVERRIDE_NAMEEND  1

static BOOL ddfTexOverride;
static char ddfTexOverrideDir[128];

//	--------------------------------------------------------
//		INTERNAL ROUTINES
//	--------------------------------------------------------
//
//	PcxReadHeader() reads the header from a PCX file.

#define IGNORE_MANUFACTURER      // Windows 95 Paint writes an 'illegal'
                                 // value here...

bool PcxReadHeader(IStoreStream *pStream, PcxHeader *phead)
{
	pStream->SetPos(0);
	pStream->Read(sizeof(PcxHeader), (char *) phead);

#ifndef IGNORE_MANUFACTURER
	if (phead->manufacturer != 10)
		{
		Warning(("Bad PCX header: Manufacturer id\n"));
		return FALSE;
		}
#endif
	if (phead->version != 5)
		{
		Warning(("Bad PCX header: not version 3.0\n"));
		return FALSE;
		}
	if (phead->encoding != 1)
		{
		Warning(("Bad PCX header: not compressed\n"));
		return FALSE;
		}

	if ((phead->xmin != 0) || (phead->ymin != 0))
		{
		Warning(("Bad PCX header: picture not at 0,0\n"));
		return FALSE;
		}
	if (phead->bits_per_pixel != 8)
		{
		Warning(("PCX file must have 8 bits per pixel\n"));
		return FALSE;
		}

	return TRUE;
}

//	-------------------------------------------------
//
//	PcxReadRow() reads a compressed row.

BOOL PcxReadRow(IStoreStream *pStream, uchar *p, short npixels)
{
	uchar count,value;
	uchar *pend;

	pend = (p + npixels);

	while (p < pend)
		{
		if (readBuffIndex >= READBUFF_SIZE)
			{
			pStream->Read(READBUFF_SIZE, (char *) readBuff);
			readBuffIndex = 0;
			}
		value = readBuff[readBuffIndex++];
		if ((value & 0xC0) != 0xC0)
			{
			*p++ = value;
			}
		else
			{
			count = value & 0x3F;
			if (readBuffIndex >= READBUFF_SIZE)
				{
				pStream->Read(READBUFF_SIZE, (char *) readBuff);
				readBuffIndex = 0;
				}
			value = readBuff[readBuffIndex++];
			if ((p + count) > pend)
				return FALSE;
			memset(p, value, count);
			p += count;
			}
		}

	return TRUE;
}

//	-------------------------------------------------------
//
//	PcxReadBody() reads in the body.

BOOL PcxReadBody(IStoreStream *pStream, uchar *bits, uchar type, short w, short h, ushort row, ushort npix)
{
	uchar *p,*buff,*pd,*ps;
	ulong *pd32;
	int y,i;

//	If converting 8-bit to 32-bit, get the palette

	if (g_bForce32BitTextures && (type == BMT_FLAT8))
		{
		uchar pallPresent;

		pStream->SetPos(pStream->GetSize() - 769);
		pStream->Read(1, (char *) &pallPresent);
		if (pallPresent != 12)
			return FALSE;
		if (!g_pResImagePal || (g_pResImageMaterial && (g_pResImageMaterial->flags & kMtlForceLocalPal)))
			{
			pStream->Read(256 * 3, (char *) pcxPal32);
			ResImagePal24To32((uchar *)pcxPal32, 256);
			}
		else
			{
			memcpy(pcxPal32, g_pResImagePal, 256 * 3);
			ResImagePal24To32((uchar *)pcxPal32, 256);
			}
		}

//	Seek to start of color data

	pStream->SetPos(128);

	p = bits;

//	If 8-bit, read rows directly into bitmap, expanding in place if needed

	if (type == BMT_FLAT8)
		{
		if (g_bForce32BitTextures)
			{
			for (y = 0; y < h; y++)
				{
				if (!PcxReadRow(pStream, p, npix))
					return FALSE;
				ps = p + w - 1;
				pd32 = (ulong *) (p + (w * 4) - 4);
				for (i = 0; i < w; i++)
					*pd32-- = pcxPal32[*ps--];
				p += w * 4;
				}
			}
		else
			{
			for (y = 0; y < h; y++)
				{
				if (!PcxReadRow(pStream, p, npix))
					return FALSE;
				p += row;
				}
			}
		return TRUE;
		}

//	If 24-bit, read 3 planes into row buffer, then interleave into bitmap

	if (type == BMT_FLAT24)
		{
		buff = (uchar *) malloc(npix * 3);
		if (buff == NULL)
			return FALSE;
		for (y = 0; y < h; y++)
			{
			if (!PcxReadRow(pStream, buff, npix * 3))
				{
				free(buff);
				return FALSE;
				}
			for (i = 0, pd = p; i < w; i++)
				{
				*pd++ = buff[(w * 2) + i];
				*pd++ = buff[w + i];
				*pd++ = buff[i];
				*pd++ = 0xff;
				}
			p += w * 4;
			}
		free(buff);
		return TRUE;
		}

//	If 32-bit, same with 4 planes

	if (type == BMT_FLAT32)
		{
		buff = (uchar *) malloc(npix * 4);
		if (buff == NULL)
			return FALSE;
		for (y = 0; y < h; y++)
			{
			if (!PcxReadRow(pStream, buff, npix * 4))
				{
				free(buff);
				return FALSE;
				}
			for (i = 0, pd = p; i < w; i++)
				{
				*pd++ = buff[(w * 2) + i];
				*pd++ = buff[w + i];
				*pd++ = buff[i];
				*pd++ = buff[(w * 3) + i];
				}
			p += row;
			}
		free(buff);
		return TRUE;
		}

	return FALSE;
}

//	-------------------------------------------------------
//
//	PcxReadOverride() loads the image named by an override stub.

static grs_bitmap *PcxReadOverride(IStoreStream *pStream, IResMemOverride *pResMem)
{
	char *path = (char *) readBuff;
	char *ext;
	char *s;
	sExtMap *pMap;
	IStoreStream *pOverride;
	grs_bitmap *bm;
	int len;

	if (ddfTexOverrideDir[0])
		strcpy(path, ddfTexOverrideDir);
	else
		{
		readBuff[DDF_OVERRIDE_SIGSIZE - 1] = '\\';
		readBuff[DDF_OVERRIDE_SIGSIZE] = 0;
		path = (char *) readBuff + DDF_OVERRIDE_DIRPOS;
		memcpy(path, "res\\", 4);
		}

	pStream->Read(MAX_PATH, path + strlen(path));
	path[MAX_PATH] = DDF_OVERRIDE_NAMEEND;
	for (s = path; *s != DDF_OVERRIDE_NAMEEND; s++)
		;
	*s = 0;

	len = strlen(path);
	ext = NULL;
	if ((len > 4) && (path[len - 4] == '.'))
		ext = path + len - 4;

	if (ext)
		{
		pMap = extMaps;
		while (pMap->ext && (_stricmp(ext, pMap->ext) != 0 || !(pOverride = ResOpenConfigFile(path, NULL, NULL))))
			pMap++;
		if (!pMap->ext)
			return NULL;

FOUND:
		bm = ResReadImage(pMap->kind, pOverride, pResMem);
		pOverride->Close();
		pOverride->Release();
		return bm;
		}

	ext = path + len;
	for (pMap = extMaps; pMap->ext; pMap++)
		{
		strcpy(ext, pMap->ext);
		pOverride = ResOpenConfigFile(path, NULL, NULL);
		if (pOverride)
			goto FOUND;
		}
	return NULL;
}

//	-------------------------------------------------------
//		READ ROUTINE
//	-------------------------------------------------------
//
//	ResPcxReadImage() reads in a PCX file.

grs_bitmap *ResPcxReadImage(IStoreStream *pStream, IResMemOverride *pResMem)
{
	PcxHeader pcxHeader;
	grs_bitmap bm;
	grs_bitmap *pbm;

//	Read header, if not valid PCX file return

	if (!PcxReadHeader(pStream, &pcxHeader))
		return NULL;

//	Check for an override stub

	if (ddfTexOverride)
		{
		ulong *sig = (ulong *) readBuff;

		pStream->Read(DDF_OVERRIDE_SIGSIZE, (char *) readBuff);
		if ((sig[0] == DDF_OVERRIDE_SIG0) && (sig[1] == DDF_OVERRIDE_SIG1) &&
			(sig[2] == DDF_OVERRIDE_SIG2) && (sig[3] == DDF_OVERRIDE_SIG3) &&
			((sig[4] & DDF_OVERRIDE_SIG4MASK) == DDF_OVERRIDE_SIG4))
			{
			ddfTexOverride = FALSE;
			pbm = PcxReadOverride(pStream, pResMem);
			ddfTexOverride = TRUE;
			if (pbm)
				{
				sMaterial *pMtl = (sMaterial *) pbm->extra;
				if (!pMtl || !(pMtl->flags & kMtlTerrainScale))
					{
					int ow = (pcxHeader.xmax - pcxHeader.xmin) + 1;
					int oh = (pcxHeader.ymax - pcxHeader.ymin) + 1;
					int v;

					pbm->w0 = ow;
					pbm->h0 = oh;
					pbm->hlog0 = 0;
					pbm->wlog0 = 0;
					for (v = 2; v <= ow; v += v)
						pbm->wlog0++;
					for (v = 2; v <= oh; v += v)
						pbm->hlog0++;
					}
				return pbm;
				}
			}
		}

//	Fill in bitmap

	int extra;

	bm.w = (pcxHeader.xmax - pcxHeader.xmin) + 1;
	bm.h = (pcxHeader.ymax - pcxHeader.ymin) + 1;
	if (pcxHeader.colour_planes == 1)
		{
		bm.type = BMT_FLAT8;
		bm.row = bm.w;
		extra = pcxHeader.bytes_per_line - bm.w;
		}
	else if (pcxHeader.colour_planes == 3)
		{
		bm.type = BMT_FLAT24;
		bm.row = bm.w * 3;
		extra = (pcxHeader.bytes_per_line - bm.w) * 3;
		}
	else if (pcxHeader.colour_planes == 4)
		{
		bm.type = BMT_FLAT32;
		bm.row = bm.w * 4;
		extra = (pcxHeader.bytes_per_line - bm.w) * 4;
		}
	else
		{
		Warning(("PCX file has %d planes!\n", pcxHeader.colour_planes));
		return NULL;
		}

//	Allocate bitmap bits

	if (!g_bForce32BitTextures && (pcxHeader.colour_planes < 3))
		pbm = (grs_bitmap *) pResMem->ResMalloc(bm.h * bm.row + sizeof(grs_bitmap) + extra);
	else
		pbm = (grs_bitmap *) pResMem->ResMalloc(bm.h * bm.w * 4 + sizeof(grs_bitmap) + extra);
	if (!pbm)
		{
		Warning(("Can't allocate bitmap bits in pcx reader\n"));
		return NULL;
		}
	uchar *bits = (uchar *) (pbm + 1);

	readBuffIndex = READBUFF_SIZE;

//	Read body and return

	if (!PcxReadBody(pStream, bits, bm.type, bm.w, bm.h, bm.row, pcxHeader.bytes_per_line))
		{
		Warning(("Unable to read PCX file!\n"));
		pResMem->ResFree(pbm);
		return NULL;
		}

	if (!g_bForce32BitTextures && (pcxHeader.colour_planes < 3))
		{
		gr_init_bitmap(pbm, bits, bm.type, 0, bm.w, bm.h);
		return pbm;
		}

	uint flags = BMF_RGB_888;
	if (bm.type == BMT_FLAT8)
		flags = BMF_TRANS;
	else if (bm.type == BMT_FLAT32)
		flags = BMF_RGB_8888 | BMF_TRANS;
	gr_init_bitmap(pbm, bits, BMT_FLAT32, flags, bm.w, bm.h);
	return pbm;
}

//	-------------------------------------------------------
//
//	ResPcxReadPalette() reads in the pallette.

void *ResPcxReadPalette(IStoreStream *pStream, IResMemOverride *pResMem)
{
	PcxHeader pcxHeader;

	if (PcxReadHeader(pStream, &pcxHeader))
		{
		uchar *pall = (uchar *) pResMem->ResMalloc(256 * 3);
		if (pall)
			{
			uchar pallPresent;

			pStream->SetPos(pStream->GetSize() - 769);
			pStream->Read(1, (char *) &pallPresent);
			if (pallPresent != 12)
				{
				Warning(("Bad PCX trailer: pallette not found\n"));
				pResMem->ResFree(pall);
				return NULL;
				}
			pStream->Read(256 * 3, (char *) pall);
			return pall;
			}
		}
	return NULL;
}

//	-------------------------------------------------------
//
//	ResPcxInit() reads the override settings from the config.

void ResPcxInit(void)
{
	ddfTexOverride = config_is_defined(DDF_OVERRIDE_CFG);
	if (ddfTexOverride)
		{
		ddfTexOverrideDir[0] = 0;
		config_get_raw(DDF_OVERRIDE_CFG, ddfTexOverrideDir, sizeof(ddfTexOverrideDir) - 1);
		if (ddfTexOverrideDir[0])
			{
			char *end = ddfTexOverrideDir + strlen(ddfTexOverrideDir) - 1;
			if (*end != '\\')
				{
				*end = '\\';
				end[1] = 0;
				}
			}
		}
}
