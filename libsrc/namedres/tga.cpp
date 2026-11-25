#include <string.h>

#include <windows.h>
#include <tga.h>
#include <bitmap.h>
#include <resmtl.h>
#include <imgdds.h>

extern int gResImageConvert8888to4444;

#define TGA_TYPE_COLORMAPPED      1
#define TGA_TYPE_TRUECOLOR        2
#define TGA_TYPE_RLE_COLORMAPPED  9
#define TGA_TYPE_RLE_TRUECOLOR    10
#define TGA_DESC_RIGHT_TO_LEFT    0x10
#define TGA_DESC_TOP_TO_BOTTOM    0x20

#define TGA_READBUFF_SIZE  0x1000
#define TGA_MAX_COLORS     1024

struct sTgaHeader
{
	uchar ID_field_length;
	uchar color_map_type;
	uchar image_type;
	ushort first_color_map;
	ushort color_map_length;
	uchar color_map_size;
	ushort x_origin;
	ushort y_origin;
	ushort width;
	ushort height;
	uchar bits_per_pixel;
	uchar image_descriptor_bits;
};

struct sTgaReader
{
	IStoreStream* pStream;
	uchar* pCur;
	int nLeft;
	uchar buff[TGA_READBUFF_SIZE];
	int bRun;
	int nCount;
	uchar pixel[4];

	BOOL BuffRead(int n, uchar* p);
};

typedef BOOL (*tTgaReadFn)(sTgaReader* pReader, int n, void* pBuf);

BOOL sTgaReader::BuffRead(int n, uchar* p)
{
	if (n > nLeft)
	{
		if (nLeft)
		{
			memcpy(p, pCur, nLeft);
			p += nLeft;
			n -= nLeft;
			nLeft = pStream->Read(TGA_READBUFF_SIZE, (char*)buff);
			pCur = buff;
			if (nLeft <= 0 || nLeft < n)
				return FALSE;
			memcpy(p, pCur, n);
			pCur += n;
			nLeft -= n;
			return TRUE;
		}
		nLeft = pStream->Read(TGA_READBUFF_SIZE, (char*)buff);
		pCur = buff;
		if (nLeft <= 0 || nLeft < n)
			return FALSE;
	}

	if (n == 1)
	{
		*p = *pCur;
		pCur += 1;
		nLeft -= 1;
		return TRUE;
	}
	if (n == 2)
	{
		*(ushort*)p = *(ushort*)pCur;
		pCur += 2;
		nLeft -= 2;
		return TRUE;
	}
	if (n == 4)
	{
		*(uint*)p = *(uint*)pCur;
		pCur += 4;
		nLeft -= 4;
		return TRUE;
	}
	memcpy(p, pCur, n);
	pCur += n;
	nLeft -= n;
	return TRUE;
}

uint* ResImagePal24To32(uchar* pPal, int nColors)
{
	uchar* pSrc = pPal + nColors * 3 - 3;
	uint* pDst = (uint*)pPal + nColors - 1;

	for (int i = 0; i < nColors; ++i)
	{
		*pDst = (((((0xffffff00 | pSrc[0]) << 8) | pSrc[1]) << 8) | pSrc[2]);
		--pDst;
		pSrc -= 3;
	}
	pPal[3] = 0;
	return (uint*)pPal;
}

static BOOL TgaReadRaw(sTgaReader* pReader, int n, void* pBuf)
{
	return pReader->pStream->Read(n, (char*)pBuf) == n;
}

static BOOL TgaReadRLE32(sTgaReader* pReader, int n, void* pBuf);
static BOOL TgaReadRLE24(sTgaReader* pReader, int n, void* pBuf);
static BOOL TgaReadRLE16(sTgaReader* pReader, int n, void* pBuf);
static BOOL TgaReadRLE8(sTgaReader* pReader, int n, void* pBuf);

static tTgaReadFn TgaInitRLE(sTgaReader* pReader, int nBytes)
{
	pReader->pCur = pReader->buff;
	pReader->nLeft = 0;
	pReader->bRun = FALSE;
	pReader->nCount = 0;

	if (nBytes == 4)
		return TgaReadRLE32;
	if (nBytes == 3)
		return TgaReadRLE24;
	if (nBytes == 2)
		return TgaReadRLE16;
	return TgaReadRLE8;
}

grs_bitmap* ResTgaReadImage(IStoreStream* pStream, IResMemOverride* pResMem)
{
	sTgaHeader tga;
	sTgaReader reader;
	tTgaReadFn pfnRead;
	grs_bitmap* pbm;
	uchar* pBits;
	int idel, jstart, jend, jdel, j, i;
	int nRLE;

	pStream->SetPos(0);
	pStream->Read(sizeof(tga), (char*)&tga);
	if (tga.ID_field_length)
		pStream->SetPos(pStream->GetPos() + tga.ID_field_length);

	int w = tga.width;
	int h = tga.height;

	if (tga.image_descriptor_bits & TGA_DESC_RIGHT_TO_LEFT)
		idel = -1;
	else
		idel = 1;

	if (tga.image_descriptor_bits & TGA_DESC_TOP_TO_BOTTOM)
	{
		jstart = 0;
		jend = h;
		jdel = 1;
	}
	else
	{
		jstart = h - 1;
		jend = -1;
		jdel = -1;
	}

	if (tga.image_type != TGA_TYPE_COLORMAPPED && tga.image_type != TGA_TYPE_RLE_COLORMAPPED)
	{
		if (tga.image_type != TGA_TYPE_TRUECOLOR && tga.image_type != TGA_TYPE_RLE_TRUECOLOR)
			return NULL;

		if (tga.bits_per_pixel == 32)
		{
			int bmrow = ((gResImageConvert8888to4444 && !g_bForce32BitTextures) ? 2 : 4) * w;
			pbm = (grs_bitmap*)pResMem->ResMalloc(h * bmrow + sizeof(grs_bitmap));
			uchar* p = (uchar*)&pbm[1];
			nRLE = (tga.image_type == TGA_TYPE_RLE_TRUECOLOR) ? 4 : 0;
			reader.pStream = pStream;
			pfnRead = nRLE ? TgaInitRLE(&reader, nRLE) : TgaReadRaw;
			if (gResImageConvert8888to4444 && !g_bForce32BitTextures)
			{
				uint* read_buff = (uint*)operator new(w * 4);
				for (j = jstart; j != jend; j += jdel)
				{
					ushort* pDst = (ushort*)&p[2 * w * j];
					uint* pSrc = read_buff;
					if (idel < 0)
						pSrc = &read_buff[w - 1];
					pfnRead(&reader, w * 4, read_buff);
					for (i = 0; i < w; ++i)
					{
						*pDst++ = (ushort)(((*pSrc >> 16) & 0xf000) | ((*pSrc >> 12) & 0xf00) | ((*pSrc >> 8) & 0xf0) | ((*pSrc >> 4) & 0xf));
						++pSrc;
					}
				}
				delete read_buff;
			}
			else if (idel > 0)
			{
				for (j = jstart; j != jend; j += jdel)
					pfnRead(&reader, bmrow, &p[bmrow * j]);
			}
			else
			{
				uint* read_buff = (uint*)operator new(bmrow);
				for (j = jstart; j != jend; j += jdel)
				{
					uint* pDst = (uint*)&p[bmrow * (j + 1)];
					uint* pSrc = read_buff;
					pfnRead(&reader, bmrow, read_buff);
					for (i = 0; i < w; ++i)
						*--pDst = *pSrc++;
				}
				delete read_buff;
			}
			if (g_bForce32BitTextures)
				gr_init_bitmap(pbm, p, BMT_FLAT32, BMF_RGB_8888 | BMF_TRANS, w, h);
			else if (gResImageConvert8888to4444)
				gr_init_bitmap(pbm, p, BMT_FLAT16, BMF_RGB_4444, w, h);
			else
				gr_init_bitmap(pbm, p, BMT_FLAT32, BMF_RGB_8888 | BMF_TRANS, w, h);
		}
		else
		{
			if (tga.bits_per_pixel != 24 && tga.bits_per_pixel != 16)
				return NULL;

			int nBytes = tga.bits_per_pixel / 8;
			nRLE = (tga.image_type == TGA_TYPE_RLE_TRUECOLOR) ? nBytes : 0;
			reader.pStream = pStream;
			pfnRead = nRLE ? TgaInitRLE(&reader, nRLE) : TgaReadRaw;
			if (!g_bForce32BitTextures && tga.bits_per_pixel != 24)
			{
				int row = nBytes * w;
				pbm = (grs_bitmap*)pResMem->ResMalloc(h * row + sizeof(grs_bitmap));
				pBits = (uchar*)&pbm[1];
				for (j = jstart; j != jend; j += jdel)
				{
					uchar* pLo = &pBits[j * row];
					pfnRead(&reader, row, pLo);
					if (idel < 0)
					{
						uchar* pHi = pLo + (w - 1) * nBytes;
						while (pHi > pLo)
						{
							uchar tmp[4];
							memcpy(tmp, pLo, nBytes);
							memcpy(pLo, pHi, nBytes);
							memcpy(pHi, tmp, nBytes);
							pHi -= nBytes;
							pLo += nBytes;
						}
					}
				}
				gr_init_bitmap(pbm, pBits, (nBytes != 2) ? BMT_FLAT24 : BMT_FLAT16, (nBytes != 2) ? BMF_RGB_888 : BMF_RGB_555, w, h);
			}
			else
			{
				int row = nBytes * w;
				pbm = (grs_bitmap*)pResMem->ResMalloc(w * 4 * h + sizeof(grs_bitmap));
				pBits = (uchar*)&pbm[1];
				uchar* read_buff = (uchar*)operator new(row);
				int sdel = nBytes * idel;
				if (tga.bits_per_pixel == 24)
				{
					for (j = jstart; j != jend; j += jdel)
					{
						uchar* pDst = &pBits[w * 4 * j];
						pfnRead(&reader, row, read_buff);
						uchar* pSrc = read_buff;
						if (sdel < 0)
							pSrc = read_buff + row - nBytes;
						for (i = 0; i < w; ++i)
						{
							*pDst++ = pSrc[0];
							*pDst++ = pSrc[1];
							*pDst++ = pSrc[2];
							*pDst++ = 0xff;
							pSrc += sdel;
						}
					}
				}
				else
				{
					for (j = jstart; j != jend; j += jdel)
					{
						uint* pDst = (uint*)&pBits[w * 4 * j];
						pfnRead(&reader, row, read_buff);
						uchar* pSrc = read_buff;
						if (sdel < 0)
							pSrc = read_buff + row - nBytes;
						for (i = 0; i < w; ++i)
						{
							ushort c = *(ushort*)pSrc;
							*pDst++ = 0xff000000 | ((c >> 10) << 19) | ((c & 0x3e0) << 6) | ((c & 0x7000) << 4) | ((c & 0x1f) << 3) | ((c & 0x380) << 1) | ((c >> 2) & 7);
							pSrc += sdel;
						}
					}
				}
				delete read_buff;
				gr_init_bitmap(pbm, pBits, BMT_FLAT32, BMF_RGB_888, w, h);
			}
		}
		return pbm;
	}

	if (tga.bits_per_pixel != 8)
		return NULL;

	if (g_bForce32BitTextures && tga.color_map_length)
	{
		uchar* pPalBuff = (uchar*)operator new(w + ((tga.color_map_length < TGA_MAX_COLORS) ? tga.color_map_length : TGA_MAX_COLORS) * 4);
		uchar* pRow = pPalBuff + ((tga.color_map_length < TGA_MAX_COLORS) ? tga.color_map_length : TGA_MAX_COLORS) * 4;
		uint* pPal;

		memset(pPalBuff, 0, tga.color_map_length * 3);
		pStream->Read(tga.color_map_length * 3, (char*)(pPalBuff + tga.first_color_map));
		if (g_pResImagePal && !(g_pResImageMaterial && (g_pResImageMaterial->flags & kMtlForceLocalPal)))
		{
			memcpy(pPalBuff, g_pResImagePal, 256 * 3);
			pPal = ResImagePal24To32(pPalBuff, 256);
		}
		else
			pPal = ResImagePal24To32(pPalBuff, tga.color_map_length);

		pbm = (grs_bitmap*)pResMem->ResMalloc(w * h * 4 + sizeof(grs_bitmap));
		pBits = (uchar*)&pbm[1];
		nRLE = (tga.image_type == TGA_TYPE_RLE_COLORMAPPED) ? 1 : 0;
		reader.pStream = pStream;
		pfnRead = nRLE ? TgaInitRLE(&reader, nRLE) : TgaReadRaw;
		for (j = jstart; j != jend; j += jdel)
		{
			uint* pDst = (uint*)&pBits[4 * w * j];
			uchar* buff = pRow;
			pfnRead(&reader, w, pRow);
			if (idel < 0)
			{
				uchar* other = &buff[w - 1];
				while (other > buff)
				{
					uchar tmp = *buff;
					*buff = *other;
					*other-- = tmp;
					++buff;
				}
			}
			uchar* pSrc = pRow;
			for (i = 0; i < w; ++i)
				*pDst++ = pPal[*pSrc++];
		}
		delete pPalBuff;
		gr_init_bitmap(pbm, pBits, BMT_FLAT32, BMF_TRANS, w, h);
		return pbm;
	}

	pStream->SetPos(pStream->GetPos() + (tga.color_map_size / 8) * tga.color_map_length);
	pbm = (grs_bitmap*)pResMem->ResMalloc(w * h + sizeof(grs_bitmap));
	pBits = (uchar*)&pbm[1];
	nRLE = (tga.image_type == TGA_TYPE_RLE_COLORMAPPED) ? 1 : 0;
	reader.pStream = pStream;
	pfnRead = nRLE ? TgaInitRLE(&reader, nRLE) : TgaReadRaw;
	for (j = jstart; j != jend; j += jdel)
	{
		uchar* buff = &pBits[w * j];
		pfnRead(&reader, w, buff);
		if (idel < 0)
		{
			uchar* other = &buff[w - 1];
			while (other > buff)
			{
				uchar tmp = *buff;
				*buff = *other;
				*other-- = tmp;
				++buff;
			}
		}
	}
	gr_init_bitmap(pbm, pBits, BMT_FLAT8, 0, w, h);
	return pbm;
}

void* ResTgaReadPalette(IStoreStream* pStream, IResMemOverride* pResMem)
{
	sTgaHeader tga;

	pStream->SetPos(0);
	pStream->Read(sizeof(tga), (char*)&tga);
	if (tga.ID_field_length)
		pStream->SetPos(pStream->GetPos() + tga.ID_field_length);

	if (tga.image_type != TGA_TYPE_COLORMAPPED)
		return NULL;
	if (tga.bits_per_pixel != 8)
		return NULL;

	uint8* pPall = (uint8*)pResMem->ResMalloc(256 * 3);
	memset(pPall, 0, 256 * 3);
	if (tga.color_map_length > 256)
		tga.color_map_length = 256;
	if (tga.first_color_map + tga.color_map_length >= 256)
		tga.first_color_map = 256 - tga.color_map_length;
	pStream->Read(tga.color_map_length * 3, (char*)(pPall + tga.first_color_map));
	return NULL;
}

static BOOL TgaReadRLE32(sTgaReader* pReader, int n, void* pBuf)
{
	uchar* p = (uchar*)pBuf;

	while (n > 0)
	{
		if (!pReader->nCount)
		{
			uchar c;
			if (!pReader->BuffRead(1, &c))
				return FALSE;
			if (c & 0x80)
			{
				pReader->bRun = TRUE;
				pReader->nCount = (c - 127) * 4;
				if (!pReader->BuffRead(4, pReader->pixel))
					return FALSE;
			}
			else
			{
				pReader->bRun = FALSE;
				pReader->nCount = (c + 1) * 4;
			}
		}
		if (pReader->bRun)
		{
			int len = (pReader->nCount < n) ? pReader->nCount : n;
			n -= len;
			pReader->nCount -= len;
			int i = len / 4;
			while (i--)
			{
				*(uint*)p = *(uint*)pReader->pixel;
				p += 4;
			}
		}
		else
		{
			int len = pReader->nCount;
			if (n < len)
				len = n;
			if (!pReader->BuffRead(len, p))
				return FALSE;
			pReader->nCount -= len;
			n -= len;
			p += len;
		}
	}
	return TRUE;
}

static BOOL TgaReadRLE24(sTgaReader* pReader, int n, void* pBuf)
{
	uchar* p = (uchar*)pBuf;

	while (n > 0)
	{
		if (!pReader->nCount)
		{
			uchar c;
			if (!pReader->BuffRead(1, &c))
				return FALSE;
			if (c & 0x80)
			{
				pReader->bRun = TRUE;
				pReader->nCount = (c - 127) * 3;
				if (!pReader->BuffRead(3, pReader->pixel))
					return FALSE;
			}
			else
			{
				pReader->bRun = FALSE;
				pReader->nCount = (c + 1) * 3;
			}
		}
		if (pReader->bRun)
		{
			int len = (pReader->nCount < n) ? pReader->nCount : n;
			pReader->nCount -= len;
			n -= len;
			int i = len / 3;
			while (i--)
			{
				memcpy(p, pReader->pixel, 3);
				p += 3;
			}
		}
		else
		{
			int len = pReader->nCount;
			if (n < len)
				len = n;
			if (!pReader->BuffRead(len, p))
				return FALSE;
			pReader->nCount -= len;
			n -= len;
			p += len;
		}
	}
	return TRUE;
}

static BOOL TgaReadRLE16(sTgaReader* pReader, int n, void* pBuf)
{
	uchar* p = (uchar*)pBuf;

	while (n > 0)
	{
		if (!pReader->nCount)
		{
			uchar c;
			if (!pReader->BuffRead(1, &c))
				return FALSE;
			if (c & 0x80)
			{
				pReader->bRun = TRUE;
				pReader->nCount = (c - 127) * 2;
				if (!pReader->BuffRead(2, pReader->pixel))
					return FALSE;
			}
			else
			{
				pReader->bRun = FALSE;
				pReader->nCount = (c + 1) * 2;
			}
		}
		if (pReader->bRun)
		{
			int len = (pReader->nCount < n) ? pReader->nCount : n;
			pReader->nCount -= len;
			n -= len;
			int i = len / 2;
			while (i--)
			{
				*(ushort*)p = *(ushort*)pReader->pixel;
				p += 2;
			}
		}
		else
		{
			int len = pReader->nCount;
			if (n < len)
				len = n;
			if (!pReader->BuffRead(len, p))
				return FALSE;
			pReader->nCount -= len;
			n -= len;
			p += len;
		}
	}
	return TRUE;
}

static BOOL TgaReadRLE8(sTgaReader* pReader, int n, void* pBuf)
{
	uchar* p = (uchar*)pBuf;

	while (n > 0)
	{
		int len;

		if (!pReader->nCount)
		{
			uchar c;
			if (!pReader->BuffRead(1, &c))
				return FALSE;
			if (c & 0x80)
			{
				pReader->bRun = TRUE;
				pReader->nCount = c - 127;
				if (!pReader->BuffRead(1, pReader->pixel))
					return FALSE;
			}
			else
			{
				pReader->bRun = FALSE;
				pReader->nCount = c + 1;
			}
		}
		if (pReader->bRun)
		{
			len = (pReader->nCount < n) ? pReader->nCount : n;
			n -= len;
			pReader->nCount -= len;
			memset(p, pReader->pixel[0], len);
		}
		else
		{
			len = pReader->nCount;
			if (n < len)
				len = n;
			if (!pReader->BuffRead(len, p))
				return FALSE;
			pReader->nCount -= len;
			n -= len;
		}
		p += len;
	}
	return TRUE;
}
