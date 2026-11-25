#include <windows.h>
#include <lg.h>
#include <mode.h>
#include <grspoint.h>
#include <bitmap.h>
struct grs_bitmap;
extern "C" int md_sizeof_mipmap_bits(grs_bitmap* mmap);
#include <mdutil.h>
#include <grd.h>
#include <resmtl.h>

int gResImageConvert8888to4444;
ushort gResImageChromaKey = 0;
ulong gResImageFlat16Format = 0;

static void FlagsXorMip(grs_bitmap* pBm, int16 flag);
static void FlagsSetFormatMip(grs_bitmap* pBm, ushort format, BOOL mip);

static void FlagsXorMip(grs_bitmap* pBm, int16 flag)
{
	for (; pBm->w >= 1 || pBm->h >= 1; ++pBm)
		pBm->flags ^= flag;
}

static void FlagsSetFormatMip(grs_bitmap* pBm, ushort format, BOOL mip)
{
	if (!mip)
	{
		pBm->flags = (pBm->flags & ~BMF_RGB_MASK) | format;
		return;
	}
	for (; pBm->w >= 1 || pBm->h >= 1; ++pBm)
		pBm->flags = (pBm->flags & ~BMF_RGB_MASK) | format;
}

void ImageHackAutoSetTransparency(grs_bitmap* pBm, char mip)
{
	sMaterial* pMtl = (sMaterial*)pBm->extra;
	int16 flag;

	if (pMtl && (pMtl->flags & (kMtlForceOpaque | kMtlForceFullAlpha)))
	{
		if ((pBm->flags & BMF_TRANS) && (pMtl->flags & kMtlForceOpaque))
		{
			if (!mip)
				pBm->flags ^= BMF_TRANS;
			else
				FlagsXorMip(pBm, BMF_TRANS);
			if ((pBm->flags & BMF_RGB_MASK) == BMF_RGB_8888)
				FlagsSetFormatMip(pBm, BMF_RGB_888, mip);
		}
		pMtl = (sMaterial*)pBm->extra;
		if (!(pMtl->flags & kMtlForceOpaque) && (pMtl->flags & kMtlForceFullAlpha)
			&& (pBm->type == BMT_FLAT32 || pBm->type == BMT_DXT))
		{
			if (pBm->flags & BMF_TRANS)
			{
				if (!mip)
					pBm->flags ^= BMF_TRANS;
				else
					FlagsXorMip(pBm, BMF_TRANS);
			}
			FlagsSetFormatMip(pBm, BMF_RGB_8888, mip);
		}
		return;
	}

	if (pBm->exflags & BMEF_CUBEMAP)
		return;

	flag = 0;
	if (pBm->type == BMT_FLAT8)
	{
		uchar* pStart = pBm->bits;
		uchar* pBits;
		for (pBits = &pStart[pBm->h * pBm->w - 1]; pBits >= pStart; --pBits)
		{
			if (!*pBits)
			{
				flag = 1;
				break;
			}
		}
	}
	else if (pBm->type == BMT_FLAT16)
	{
		if (!pMtl || !(pMtl->flags & kMtlLegacyChromaKey))
			return;
		uint16* pStart = (uint16*)pBm->bits;
		uint16* pLast;
		for (pLast = pStart + pBm->h * pBm->w - 1; pLast >= pStart; --pLast)
			if (*pLast == gResImageChromaKey)
				break;
		if (pLast < pStart)
			return;
		flag = 1;
		if (pMtl->flags & kMtlChromaKeyToAlpha)
		{
			uint16* p = pStart;
			ushort fmt = pBm->flags & BMF_RGB_MASK;
			if (fmt == BMF_RGB_1555)
			{
				for (; p <= pLast; ++p)
					if (*p == gResImageChromaKey)
						*p &= 0x7fff;
				if (mip)
				{
					for (grs_bitmap* pMip = pBm + 1; pMip->w > 0 && pMip->h > 0; ++pMip)
					{
						uint16* pEnd = (uint16*)pMip->bits + pMip->h * pMip->w;
						for (p = (uint16*)pMip->bits; p <= pEnd; ++p)
							if (*p == gResImageChromaKey)
								*p &= 0x7fff;
					}
				}
			}
			else if (fmt == BMF_RGB_4444)
			{
				for (; p <= pLast; ++p)
					if (*p == gResImageChromaKey)
						*p &= 0x0fff;
				if (mip)
				{
					for (grs_bitmap* pMip = pBm + 1; pMip->w > 0 && pMip->h > 0; ++pMip)
					{
						uint16* pEnd = (uint16*)pMip->bits + pMip->h * pMip->w;
						for (p = (uint16*)pMip->bits; p <= pEnd; ++p)
							if (*p == gResImageChromaKey)
								*p &= 0x0fff;
					}
				}
			}
		}
	}
	else if (pBm->type == BMT_FLAT32)
	{
		ulong* pStart = (ulong*)pBm->bits;
		ulong* pEnd = pStart + pBm->h * pBm->w;
		if (!(pBm->flags & BMF_TRANS))
		{
			if (!pMtl || !(pMtl->flags & kMtlLegacyChromaKey))
				return;
			ulong key32 = GR_565_TO_8888(gResImageChromaKey);
			ulong* pLast = pEnd - 1;
			if (pLast < pStart)
				return;
			while (*pLast != key32)
			{
				--pLast;
				if (pLast < (ulong*)pBm->bits)
					return;
			}
			flag = 1;
			if (pMtl->flags & kMtlChromaKeyToAlpha)
			{
				for (; pStart <= pLast; ++pStart)
					if (*pStart == key32)
						((uchar*)pStart)[3] = 0;
				FlagsSetFormatMip(pBm, BMF_RGB_8888, mip);
			}
		}
		else
		{
			if (!mip)
				pBm->flags ^= BMF_TRANS;
			else
				FlagsXorMip(pBm, BMF_TRANS);
			uchar* pAlpha = (uchar*)pEnd - 1;
			if (!(pBm->flags & BMF_RGB_MASK))
			{
				if (pAlpha < pBm->bits)
					return;
				while (*pAlpha == 0xff)
				{
					pAlpha -= 4;
					if (pAlpha < pBm->bits)
						return;
				}
			}
			else
			{
				if (pBm->extra && (((sMaterial*)pBm->extra)->flags & kMtlForceAlphaKey))
					FlagsSetFormatMip(pBm, BMF_RGB_INDEX, mip);
				else
				{
					uchar* pBits = pBm->bits;
					uchar* p = (uchar*)pEnd - 1;
					if (p < pBits)
						return;
					while (*p == 0xff)
					{
						p -= 4;
						if (p < pBits)
							return;
					}
					if (*p)
						return;
					p -= 4;
					if (p >= pBits)
					{
						do
						{
							if (*p && *p != 0xff)
								return;
							p -= 4;
						} while (p >= pBm->bits);
					}
					FlagsSetFormatMip(pBm, BMF_RGB_INDEX, mip);
				}
			}
			flag = 1;
		}
	}
	else
	{
		if (pBm->type != BMT_DXT)
			return;
		if (pMtl && (pMtl->flags & kMtlForceAlphaKey))
		{
			FlagsSetFormatMip(pBm, BMF_RGB_INDEX, mip);
			flag = 1;
		}
		else
		{
		if (!(pBm->flags & BMF_TRANS))
			return;
		if (!mip)
			pBm->flags ^= BMF_TRANS;
		else
			FlagsXorMip(pBm, BMF_TRANS);
		int nBlocks = (pBm->h / 4) * (pBm->w / 4);
		switch (*(ushort*)&pBm->exflags & BMF_RGB_MASK)
		{
		case BMF_DXT1:
			FlagsSetFormatMip(pBm, BMF_RGB_888, mip);
			return;
		case BMF_DXT2:
		case BMF_DXT3:
		{
			unsigned __int64* pBlock = (unsigned __int64*)pBm->bits;
			BOOL bClear = FALSE;
			while (nBlocks--)
			{
				unsigned __int64 alpha = *pBlock;
				pBlock += 2;
				if (alpha == ~(unsigned __int64)0 || (bClear && !alpha))
					continue;
				for (int i = 0; i < 16; i++, alpha >>= 4)
				{
					uint a = (uint)alpha & 0xf;
					if (a < 0xf)
					{
						if (a)
							return;
						bClear = TRUE;
					}
				}
			}
			if (!bClear)
				return;
			FlagsSetFormatMip(pBm, BMF_RGB_INDEX, mip);
			flag = 1;
			break;
		}
		case BMF_DXT4:
		case BMF_DXT5:
		{
			uchar* pBlock = pBm->bits;
			BOOL bOpaque = TRUE;
			while (nBlocks--)
			{
				uchar a0 = pBlock[0];
				uchar a1 = pBlock[1];
				unsigned __int64 raw = *(unsigned __int64*)pBlock;
				unsigned __int64 idx = raw >> 16;
				int i;
				pBlock += 16;
				if (a0 == a1)
				{
					if (a0 == 0xff)
					{
						for (i = 0; idx && i < 16; i++, idx >>= 3)
							if (((int)idx & 7) == 6)
							{
								bOpaque = FALSE;
								break;
							}
					}
					else if (!a0)
					{
						if (!idx)
							bOpaque = FALSE;
						else
							for (i = 0; i < 16; i++, idx >>= 3)
								if (((int)idx & 7) != 7)
								{
									bOpaque = FALSE;
									break;
								}
					}
					else
					{
						for (i = 0; i < 16; i++, idx >>= 3)
						{
							int c = (int)idx & 7;
							if (c == 7)
								continue;
							if (c != 6)
								return;
							bOpaque = FALSE;
						}
					}
				}
				else if (a0 > a1)
				{
					if (a0 < 0xff)
					{
						if (a1)
							return;
						for (i = 0; i < 16; i++, idx >>= 3)
							if (((int)idx & 7) != 1)
								return;
						bOpaque = FALSE;
					}
					else if (a1)
					{
						for (i = 0; i < 16; i++, idx >>= 3)
							if ((int)idx & 7)
								return;
					}
					else if (raw == 0x24924924924900ffi64)
						bOpaque = FALSE;
					else
					{
						for (i = 0; i < 16; i++, idx >>= 3)
						{
							int c = (int)idx & 7;
							if (!c)
								continue;
							if (c > 1)
								return;
							bOpaque = FALSE;
						}
					}
				}
				else
				{
					if (a1 < 0xff)
					{
						if (a0)
							return;
						for (i = 0; i < 16; i++, idx >>= 3)
							if ((int)idx & 7)
								return;
						bOpaque = FALSE;
					}
					else if (a0)
					{
						for (i = 0; i < 16; i++, idx >>= 3)
							if (((int)idx & 7) != 1)
								return;
					}
					else
					{
						for (i = 0; i < 16; i++, idx >>= 3)
						{
							int c = (int)idx & 7;
							if (c == 1)
								continue;
							if (c > 1)
								return;
							bOpaque = FALSE;
						}
					}
				}
			}
			if (bOpaque)
			{
				FlagsSetFormatMip(pBm, BMF_RGB_888, mip);
				return;
			}
			FlagsSetFormatMip(pBm, BMF_RGB_INDEX, mip);
			flag = 1;
			break;
		}
		default:
			return;
		}
		}
	}

	if (flag)
	{
		if (mip)
		{
			for (; pBm->w >= 1 || pBm->h >= 1; ++pBm)
				pBm->flags |= flag;
		}
		else
			pBm->flags |= flag;
	}
}

void ImageHackRemap16Bit(grs_bitmap* pBm, BOOL mip)
{
	if (pBm->type != BMT_FLAT16 || (pBm->exflags & BMEF_CUBEMAP))
		return;

	ulong format = gResImageFlat16Format;
	if (!format)
	{
		uchar depth = grd_mode_info[grd_mode].bitDepth;
		if (depth <= 8)
			return;
		format = (depth != 15) ? BMF_RGB_565 : BMF_RGB_555;
		if (!format)
			return;
	}
	if (pBm->flags & format & 0x700)
		return;

	uint16* pStart = (uint16*)pBm->bits;
	uint16* pBits = pStart + pBm->h * pBm->w;
	if (mip)
		pBits = (uint16*)((uchar*)pStart + md_sizeof_mipmap_bits(pBm));

	if (pBm->flags & BMF_RGB_565)
	{
		while (--pBits >= pStart)
		{
			uint c = *pBits;
			uint r = (((uchar)(c >> 8) & ~7) << 7);
			*pBits = ((((r | (c & 0x83FF)) >> 6) & 0x1F) << 5) | r | (c & 0x801F);
		}
	}
	else
	{
		while (--pBits >= pStart)
		{
			uint16 c = *pBits;
			c = ((c & 0xFC00) << 1) | (c & 0x07FF);
			int g = (c >> 5) & 0x1F;
			*pBits = ((((g * 63) / 31) & 0x3F) << 5) | (c & 0xF81F);
		}
	}

	FlagsSetFormatMip(pBm, 0x700, mip);
}
