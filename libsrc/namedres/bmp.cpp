#include <string.h>

#include <windows.h>
#include <dbg.h>
#include <bmp.h>
#include <resapi.h>
#include <storeapi.h>
#include <grs.h>
#include <bitmap.h>
#include <resmtl.h>
#include <imgdds.h>
#include <tga.h>

extern int gResImageConvert8888to4444;

void __cdecl _DbgReportWarning(const char* pszFmt, ...);


uchar ResBmpReadHeader(IStoreStream* pStream, BmpHead* pBmpHead, BmpInfo* pBmpInfo)
{
	pStream->SetPos(0);
	pStream->Read(sizeof(BmpHead), (char*)pBmpHead);
	if (pBmpHead->bfType != 0x4d42)
	{
		Warning(("BmpRead: not a Windows 3.x bitmap\n"));
		return FALSE;
	}
	pStream->Read(sizeof(BmpInfo), (char*)pBmpInfo);
	if (pBmpInfo->biSize != sizeof(BITMAPINFOHEADER) || pBmpInfo->biPlanes != 1)
	{
		Warning(("BmpRead: bad bitmap info struct\n"));
		return FALSE;
	}
	if (pBmpInfo->biBitCount != 4 && pBmpInfo->biBitCount != 8 &&
		pBmpInfo->biBitCount != 24 && pBmpInfo->biBitCount != 32)
	{
		Warning(("BmpRead: can't read file with %d bits per pixel\n", pBmpInfo->biBitCount));
		return FALSE;
	}
	if (!(pBmpInfo->biCompression == BI_RGB ||
		(pBmpInfo->biCompression == BI_RLE8 && pBmpInfo->biBitCount == 8) ||
		(pBmpInfo->biCompression == BI_RLE4 && pBmpInfo->biBitCount == 4)))
	{
		Warning(("BmpRead: can't do this kind of compressed bmp\n"));
		return FALSE;
	}

	return TRUE;
}

///////////////////////////////////////
//
// ResBmpReadImage
//
grs_bitmap* ResBmpReadImage(IStoreStream* pStream, IResMemOverride* pResMem)
{
	BmpHead bmpHead;
	BmpInfo bmpInfo;
	uint pal[256];
	uchar buff[0x4000];
	grs_bitmap* pbm;
	uchar* bits;
	uchar count, val;
	uchar delta[2];
	uint x, y, c, row;
	int n, k;
	uint flags;
	int type, bytes, dir;

	if (!ResBmpReadHeader(pStream, &bmpHead, &bmpInfo))
		return NULL;

	type = BMT_FLAT8;
	flags = 0;
	bytes = 1;
	if (!g_bForce32BitTextures && gResImageConvert8888to4444)
	{
		if (bmpInfo.biBitCount == 32)
		{
			type = BMT_FLAT16;
			flags = BMF_RGB_4444;
			bytes = 2;
		}
		else if (bmpInfo.biBitCount == 24)
		{
			type = BMT_FLAT16;
			flags = BMF_RGB_565;
			bytes = 2;
		}
	}
	else
	{
		if (bmpInfo.biBitCount == 32)
			flags = BMF_RGB_8888 | BMF_TRANS;
		else if (bmpInfo.biBitCount == 24)
			flags = BMF_RGB_888;
		else if (bmpInfo.biBitCount == 8)
			flags = BMF_TRANS;
		else
			goto type_done;
		type = BMT_FLAT32;
		bytes = 4;
	}
type_done:

	dir = -1;
	if ((int)bmpInfo.biHeight < 0)
	{
		bmpInfo.biHeight = -(int)bmpInfo.biHeight;
		dir = 1;
	}

	pbm = (grs_bitmap*)pResMem->ResMalloc(bmpInfo.biWidth * bmpInfo.biHeight * bytes + sizeof(grs_bitmap));
	bits = (uchar*)&pbm[1];

	if (bmpInfo.biBitCount < 16 && type != BMT_FLAT8)
	{
		if (g_pResImagePal && !(g_pResImageMaterial && (g_pResImageMaterial->flags & kMtlForceLocalPal)))
		{
			memcpy(pal, g_pResImagePal, 256 * 3);
			ResImagePal24To32((uchar*)pal, 256);
		}
		else
		{
			int palCount = bmpInfo.biClrUsed;
			if (!palCount)
				palCount = (bmpInfo.biBitCount == 4) ? 16 : 256;
			pStream->Read(palCount * 4, (char*)pal);
			uchar* pAlpha = (uchar*)pal + 3;
			if (palCount > 0)
			{
				k = palCount;
				do
				{
					*pAlpha = 0xff;
					pAlpha += 4;
				} while (--k);
			}
			((uchar*)pal)[3] = 0;
		}
	}

	pStream->SetPos(bmpHead.bmOffBits);

	if (bmpInfo.biWidth > 0x1000)
		goto done;

	if (bmpInfo.biBitCount == 32)
	{
		int rowBytes = bmpInfo.biWidth * 4;
		ushort* d = (ushort*)bits;
		if (dir < 0)
			d = (ushort*)((uchar*)d + (bmpInfo.biHeight - 1) * rowBytes);
		if (type == BMT_FLAT32)
		{
			int step = rowBytes * dir;
			for (y = 0; y < bmpInfo.biHeight; y++)
			{
				pStream->Read(rowBytes, (char*)d);
				d = (ushort*)((uchar*)d + step);
			}
		}
		else
		{
			for (y = 0; y < bmpInfo.biHeight; y++)
			{
				pStream->Read(rowBytes, (char*)buff);
				for (x = 0; x < bmpInfo.biWidth; x++)
				{
					uint pix = ((uint*)buff)[x];
					*d = ((pix >> 16) & 0xf000) | ((pix >> 12) & 0xf00) | ((pix >> 8) & 0xf0) | ((pix >> 4) & 0xf);
					d += dir;
				}
			}
		}
	}
	else if (bmpInfo.biBitCount == 24)
	{
		int rowBytes = bmpInfo.biWidth * 3;
		uchar* dst = bits;
		int step, pad;
		if (dir < 0)
			dst += (bmpInfo.biHeight - 1) * bmpInfo.biWidth * bytes;
		step = bmpInfo.biWidth * bytes * dir;
		pad = ((rowBytes + 3) & 0xfffc) - bmpInfo.biWidth * 3;
		for (y = 0; y < bmpInfo.biHeight; y++)
		{
			pStream->Read(rowBytes, (char*)buff);
			if (type == BMT_FLAT32)
			{
				uchar* src = buff;
				uchar* d = dst;
				for (x = 0; x < bmpInfo.biWidth; x++)
				{
					*d++ = src[0];
					*d++ = src[1];
					*d++ = src[2];
					*d++ = 0xff;
					src += 3;
				}
			}
			else
			{
				ushort* d = (ushort*)(dst + y * bmpInfo.biWidth * 2);
				uchar* src = buff;
				for (x = 0; x < bmpInfo.biWidth; x++)
				{
					uint pix = *(uint*)src;
					*d++ = ((pix >> 5) & 0x7e0) | ((pix >> 3) & 0x1f) | ((pix >> 8) & 0xf800);
					src += 3;
				}
			}
			if (pad)
				pStream->Read(pad, (char*)buff);
			dst += step;
		}
	}
	else if (bmpInfo.biBitCount == 4)
	{
		if (bmpInfo.biCompression == BI_RLE4)
		{
			memset(bits, 0, bmpInfo.biWidth * bmpInfo.biHeight * bytes);
			x = 0;
			y = 0;
			if (type == BMT_FLAT32)
			{
				n = pStream->Read(1, (char*)&count);
				while (n == 1)
				{
					if (count == 0)
					{
						if (pStream->Read(1, (char*)&count) != 1)
							break;
						c = count;
						if (c == 0)
						{
							x = 0;
							y++;
						}
						else
						{
							if (c == 1)
								break;
							if (c == 2)
							{
								if (pStream->Read(2, (char*)delta) != 2)
									break;
								x += delta[0];
								y += delta[1];
							}
							else
							{
								if (y >= bmpInfo.biHeight)
									break;
								if (x > bmpInfo.biWidth)
									x = bmpInfo.biWidth;
								if ((int)(bmpInfo.biWidth - x) <= (int)c)
									c = bmpInfo.biWidth - x;
								if (c)
								{
									int nBytes = (int)(c + 1) >> 1;
									if (((count >> 1) + count) & 1)
										nBytes++;
									if (pStream->Read(nBytes, (char*)buff) != nBytes)
										break;
									row = (dir < 1) ? bmpInfo.biHeight - 1 - y : y;
									uint* d = (uint*)bits + (x + row * bmpInfo.biWidth);
									uchar* src = buff;
									for (k = (int)c >> 1; k; k--)
									{
										d[0] = pal[*src >> 4];
										d[1] = pal[*src & 0xf];
										d += 2;
										src++;
									}
									if (c & 1)
										*d = pal[*src >> 4];
								}
								x += count;
							}
						}
					}
					else
					{
						if (y >= bmpInfo.biHeight)
							break;
						if (x > bmpInfo.biWidth)
							x = bmpInfo.biWidth;
						c = count;
						if ((int)(bmpInfo.biWidth - x) <= (int)c)
							c = bmpInfo.biWidth - x;
						if (pStream->Read(1, (char*)&val) != 1)
							break;
						if (c)
						{
							row = (dir < 1) ? bmpInfo.biHeight - 1 - y : y;
							uint* d = (uint*)bits + (x + row * bmpInfo.biWidth);
							uint c0 = pal[val >> 4];
							uint c1 = pal[val & 0xf];
							for (k = (int)c >> 1; k; k--)
							{
								d[0] = c0;
								d[1] = c1;
								d += 2;
							}
							if (c & 1)
								*d = c0;
							x += c;
						}
					}
					n = pStream->Read(1, (char*)&count);
				}
			}
			else
			{
				n = pStream->Read(1, (char*)&count);
				while (n == 1)
				{
					if (count == 0)
					{
						if (pStream->Read(1, (char*)&count) != 1)
							break;
						c = count;
						if (c == 0)
						{
							x = 0;
							y++;
						}
						else
						{
							if (c == 1)
								break;
							if (c == 2)
							{
								if (pStream->Read(2, (char*)delta) != 2)
									break;
								x += delta[0];
								y += delta[1];
							}
							else
							{
								if (y >= bmpInfo.biHeight)
									break;
								if (x > bmpInfo.biWidth)
									x = bmpInfo.biWidth;
								if ((int)(bmpInfo.biWidth - x) <= (int)c)
									c = bmpInfo.biWidth - x;
								if (c)
								{
									int nBytes = (int)(c + 1) >> 1;
									if (((count >> 1) + count) & 1)
										nBytes++;
									if (pStream->Read(nBytes, (char*)buff) != nBytes)
										break;
									row = (dir < 1) ? bmpInfo.biHeight - 1 - y : y;
									uchar* d = bits + x + row * bmpInfo.biWidth;
									uchar* src = buff;
									for (k = (int)c >> 1; k; k--)
									{
										d[0] = *src >> 4;
										d[1] = *src & 0xf;
										d += 2;
										src++;
									}
									if (c & 1)
										*d = *src >> 4;
								}
								x += count;
							}
						}
					}
					else
					{
						if (y >= bmpInfo.biHeight)
							break;
						if (x > bmpInfo.biWidth)
							x = bmpInfo.biWidth;
						c = count;
						if ((int)(bmpInfo.biWidth - x) <= (int)c)
							c = bmpInfo.biWidth - x;
						if (pStream->Read(1, (char*)&val) != 1)
							break;
						if (c)
						{
							row = (dir < 1) ? bmpInfo.biHeight - 1 - y : y;
							uchar* d = bits + x + row * bmpInfo.biWidth;
							for (k = (int)c >> 1; k; k--)
							{
								d[0] = val >> 4;
								d[1] = val & 0xf;
								d += 2;
							}
							if (c & 1)
								*d = val >> 4;
							x += c;
						}
					}
					n = pStream->Read(1, (char*)&count);
				}
			}
		}
		else
		{
			int widthBytes = (((bmpInfo.biWidth + 1) >> 1) + 3) & 0xfffc;
			if (type == BMT_FLAT32)
			{
				uchar* d = bits;
				for (y = 0; y < bmpInfo.biHeight; y++)
				{
					pStream->Read(widthBytes, (char*)buff);
					for (x = 0; x < bmpInfo.biWidth; x++)
					{
						if (x & 1)
							*d = (uchar)pal[buff[(int)x >> 1] & 0xf];
						else
							*d = (uchar)pal[buff[(int)x >> 1] >> 4];
						d++;
					}
				}
			}
			else
			{
				uchar* dst = bits;
				int step;
				if (dir < 0)
					dst += (bmpInfo.biHeight - 1) * bmpInfo.biWidth;
				step = bmpInfo.biWidth * dir;
				for (y = 0; y < bmpInfo.biHeight; y++)
				{
					uchar* d = dst;
					pStream->Read(widthBytes, (char*)buff);
					for (x = 0; x < bmpInfo.biWidth; x++)
					{
						uchar b = buff[(int)x >> 1];
						if (x & 1)
							b &= 0xf;
						else
							b >>= 4;
						*d++ = b;
					}
					dst += step;
				}
			}
		}
	}
	else if (bmpInfo.biCompression == BI_RLE8)
	{
		x = 0;
		memset(bits, 0, bmpInfo.biWidth * bmpInfo.biHeight * bytes);
		y = 0;
		if (type == BMT_FLAT32)
		{
			n = pStream->Read(1, (char*)&count);
			while (n == 1)
			{
				if (count == 0)
				{
					if (pStream->Read(1, (char*)&count) != 1)
						break;
					c = count;
					if (c == 0)
					{
						x = 0;
						y++;
					}
					else
					{
						if (c == 1)
							break;
						if (c == 2)
						{
							if (pStream->Read(2, (char*)delta) != 2)
								break;
							x += delta[0];
							y += delta[1];
						}
						else
						{
							if (y >= bmpInfo.biHeight)
								break;
							if (x > bmpInfo.biWidth)
								x = bmpInfo.biWidth;
							if ((int)(bmpInfo.biWidth - x) <= (int)c)
								c = bmpInfo.biWidth - x;
							if ((int)c > 0)
							{
								if (pStream->Read(c, (char*)buff) != (long)c)
									break;
								row = (dir < 1) ? bmpInfo.biHeight - 1 - y : y;
								uint* d = (uint*)bits + (x + row * bmpInfo.biWidth);
								uchar* src = buff;
								do
								{
									*d++ = pal[*src++];
								} while (--c);
							}
							if (count & 1)
								pStream->Read(1, (char*)&val);
							x += count;
						}
					}
				}
				else
				{
					if (y >= bmpInfo.biHeight)
						break;
					if (x > bmpInfo.biWidth)
						x = bmpInfo.biWidth;
					c = count;
					if ((int)(bmpInfo.biWidth - x) <= (int)c)
						c = bmpInfo.biWidth - x;
					if (pStream->Read(1, (char*)&val) != 1)
						break;
					if (c)
					{
						row = (dir < 1) ? bmpInfo.biHeight - 1 - y : y;
						uint* d = (uint*)bits + (x + row * bmpInfo.biWidth);
						uint color = pal[val];
						x += c;
						for (; c; c--)
							*d++ = color;
					}
				}
				n = pStream->Read(1, (char*)&count);
			}
		}
		else
		{
			n = pStream->Read(1, (char*)&count);
			while (n == 1)
			{
				if (count == 0)
				{
					if (pStream->Read(1, (char*)&count) != 1)
						break;
					c = count;
					if (c == 0)
					{
						x = 0;
						y++;
					}
					else
					{
						if (c == 1)
							break;
						if (c == 2)
						{
							if (pStream->Read(2, (char*)delta) != 2)
								break;
							x += delta[0];
							y += delta[1];
						}
						else
						{
							if (y >= bmpInfo.biHeight)
								break;
							if (x > bmpInfo.biWidth)
								x = bmpInfo.biWidth;
							if ((int)(bmpInfo.biWidth - x) <= (int)c)
								c = bmpInfo.biWidth - x;
							if (c)
							{
								row = (dir < 1) ? bmpInfo.biHeight - 1 - y : y;
								if (pStream->Read(c, (char*)(bits + x + row * bmpInfo.biWidth)) != (long)c)
									break;
							}
							if (count & 1)
								pStream->Read(1, (char*)&val);
							x += count;
						}
					}
				}
				else
				{
					if (y >= bmpInfo.biHeight)
						break;
					if (x > bmpInfo.biWidth)
						x = bmpInfo.biWidth;
					c = count;
					if ((int)(bmpInfo.biWidth - x) <= (int)c)
						c = bmpInfo.biWidth - x;
					if (pStream->Read(1, (char*)&val) != 1)
						break;
					if (c)
					{
						row = (dir < 1) ? bmpInfo.biHeight - 1 - y : y;
						memset(bits + x + row * bmpInfo.biWidth, val, c);
						x += c;
					}
				}
				n = pStream->Read(1, (char*)&count);
			}
		}
	}
	else
	{
		uint widthBytes = (bmpInfo.biWidth + 3) & 0xfffc;
		int step;
		if (type == BMT_FLAT32)
		{
			uint* dst = (uint*)bits;
			if (dir < 0)
				dst += (bmpInfo.biHeight - 1) * bmpInfo.biWidth;
			step = bmpInfo.biWidth * dir;
			for (y = 0; y < bmpInfo.biHeight; y++)
			{
				pStream->Read(bmpInfo.biWidth, (char*)buff);
				for (x = 0; x < bmpInfo.biWidth; x++)
					dst[x] = pal[buff[x]];
				if (widthBytes != bmpInfo.biWidth)
					pStream->Read(widthBytes - bmpInfo.biWidth, (char*)buff);
				dst += step;
			}
		}
		else
		{
			uchar* dst = bits;
			if (dir < 0)
				dst += (bmpInfo.biHeight - 1) * bmpInfo.biWidth;
			step = bmpInfo.biWidth * dir;
			for (y = 0; y < bmpInfo.biHeight; y++)
			{
				pStream->Read(bmpInfo.biWidth, (char*)dst);
				if (widthBytes != bmpInfo.biWidth)
					pStream->Read(widthBytes - bmpInfo.biWidth, (char*)buff);
				dst += step;
			}
		}
	}

	gr_init_bitmap(pbm, bits, type, flags, bmpInfo.biWidth, bmpInfo.biHeight);
done:
	return pbm;
}

///////////////////////////////////////
//
// ResBmpReadPalette
//
void* ResBmpReadPalette(IStoreStream *pStream, IResMemOverride *pResMem)
{
   BmpHead fh;
   BmpInfo ih;
   uint8 *pal;
   uchar bgr[1024];
   uchar *src;
   uint8 *dst;
   int palCount;

   if (!ResBmpReadHeader(pStream, &fh, &ih)) return NULL;
   if (ih.biBitCount > 8) return NULL;

   pal = (uint8 *)pResMem->ResMalloc(0x300);
   if (!pal) return NULL;
   memset(pal, 0, 0x300);

   palCount = ih.biClrUsed;
   if (!palCount) palCount = (ih.biBitCount == 4) ? 16 : 256;

   pStream->Read(palCount * 4, (char *)bgr);


   dst = pal;
   if (palCount > 0)
   {
      src = bgr;
      do
      {
         *dst++ = src[0];
         *dst++ = src[1];
         *dst++ = src[2];
         src += 4;
      } while (--palCount);
   }

   return pal;
}
