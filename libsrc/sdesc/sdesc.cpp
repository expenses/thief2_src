#include <windows.h>
#include <algorithm>
#include <vector>
#include <cstdio>
#include <cmath>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <limits.h>

#include <sdesc.h>
#include <dbg.h>
#include <mprintf.h>
#include <mxang.h>

#ifndef NO_DB_MEM
// Must be last header
#include <memall.h>
#include <dbmem.h>
#endif

#define clamp(x, lower, upper)	max(lower, min(x, upper))


static const char* type_names[] =
{
  "Integer",
  "Boolean",
  "Short Integer",
  "Bitfield",
  "Enumeration",
  "String",
  "String Pointer",
  "Void Pointer",
  "2D Point",
  "3D Vector",
  "Floating-point Number",
  "Fixed-point Number",
  "Fixed-point Vector",
  "Double-precision Float",
  "24 bit RGB Color",
  "Double Vector",
  "16 bit Angle",
  "16 bit Angle Vector"
};


static void unparse_fixvec(const sFieldDesc* desc, const void* rawVal, char* out);
static int gUnparseBufSize;
static void parse_double(const sFieldDesc* desc, void* val, const char* in);
static void unparse_double(const sFieldDesc* desc, const void* val, char* out);


const sFieldDesc* StructDescFindField(const sStructDesc* desc, const char* name)
{
	int which;
	for (which = 0; which < desc->nfields && _strnicmp(name, desc->fields[which].name, 0x20u); ++which)
		;

	if (which < desc->nfields)
		return &desc->fields[which];

	Warning(("StructDescFindField: Field %s not found in struct %s\n", name, desc->name));
	return NULL;
}

long sd_cast_to_long(void* val, ulong size, BOOL is_signed)
{
	ulong sz = size;
	if (is_signed)
		sz = size + 4;

	switch (sz)
	{
	case 1:
		return *reinterpret_cast<const uint8*>(val);
	case 2:
		return *reinterpret_cast<const uint16*>(val);
	case 4:
		return *reinterpret_cast<const uint32*>(val);
	case 5:
		return *reinterpret_cast<const int8*>(val);
	case 6:
		return *reinterpret_cast<const int16*>(val);
	case 8:
		return *reinterpret_cast<const int32*>(val);
	default:
		Warning(("Invalid size for integer %d\n", size % 4));
		return 0;
	}
}

void sd_stuff_from_long(int* val, long in, ulong size)
{
	memcpy(val, &in, size);
}

static void parse_int(const sFieldDesc* desc, void* val, const char* in)
{
	long ival;
	if ((desc->flags & kFieldFlagHex) != 0)
		ival = strtoul(in, 0, 16);
	else
		ival = strtol(in, 0, 10);
	sd_stuff_from_long((int*)val, ival, desc->size);
}

static void unparse_int(const sFieldDesc* desc, const void* val, char* out)
{
	long ival = sd_cast_to_long((void*)val, desc->size, (desc->flags & kFieldFlagUnsigned) == 0);
	ltoa(ival, out, (desc->flags & kFieldFlagHex) ? 16 : 10);
}

static void parse_bool(const sFieldDesc* desc, void* val, const char* in)
{
	static const char* true_names[] = { "t", "y", "true", "yes", "on", NULL };
	static const char* false_names[] = { "f", "n", "false", "no", "off", NULL };
    const char** name;

	if (*in < '0' || *in > '9')
	{
		for (name = true_names; *name; ++name)
		{
			if (!strnicmp(in, *name, strlen(*name)))
			{
				sd_stuff_from_long((int*)val, 1, desc->size);
				return;
			}
		}

		for (name = false_names; *name; ++name)
		{
			if (!strnicmp(in, *name, strlen(*name)))
			{
				sd_stuff_from_long((int*)val, 0, desc->size);
				return;
			}
		}
	}

	parse_int(desc, val, in);
}

static void unparse_bool(const sFieldDesc* desc, const void* val, char* out)
{
	sprintf(out, "%s", sd_cast_to_long((void*)val, desc->size, 0) ? "TRUE" : "FALSE");
}

static void parse_bits(const sFieldDesc* desc, void* val, const char* in)
{
	int ival = 0;
	if (desc->datasize != 0)
	{
		const char* s;
		for (s = in; isspace((uchar)*s); ++s)
			;
		while (*s)
		{
			const char* p = strchr(s, ',');
			if (!p)
				p = s + strlen(s);
			char tmp = *p;
			*const_cast<char*>(p) = '\0';

			uint i;
			for (i = 0; i < desc->datasize; ++i)
			{
				if (!strcmp(s, ((char**)desc->data)[i]))
				{
					ival |= 1 << (uchar)(desc->min + i);
					break;
				}
			}
			*const_cast<char*>(p) = tmp;
			if (!*p)
				break;
			for (s = p + 1; isspace((uchar)*s); ++s)
				;
		}
	}
	else
	{
		ival = strtol(in, 0, 2);
	}

	sd_stuff_from_long((int*)val, ival, desc->size);
}

static void unparse_bits(const sFieldDesc* desc, const void* val, char* out)
{
	if ((desc->flags & kFieldFlagHex) != 0)
	{
		unparse_int(desc, val, out);
		return;
	}

	uint ival = sd_cast_to_long((void*)val, desc->size, 0);
	if (!desc->datasize)
	{
		if (desc->max)
			ival &= (1 << desc->max) - 1;
		ltoa(ival, out, 2);
		return;
	}

	const char* comma_str = ", ";
	const char* elipsis_str = "...";
	int commalen = strlen(comma_str);
	int elipsislen = strlen(elipsis_str);
	BOOL comma = FALSE;
	char* s = out;
	char** strings = (char**)desc->data;
	int bufsize = gUnparseBufSize;
	*out = 0;
	for (uint i = 0; i < (uint)desc->datasize; ++i)
	{
		if (ival & (1 << (desc->min + i)))
		{
			if (comma)
			{
				if (s > &out[bufsize - commalen - 1])
				{
					if (bufsize > elipsislen)
						strcpy(&out[bufsize - elipsislen - 1], elipsis_str);
					return;
				}
				strcpy(s, comma_str);
				s += strlen(s);
			}
			const char* name = strings[i];
			char* end = s + strlen(name);
			if (end >= &out[bufsize])
			{
				strncpy(s, name, &out[bufsize] - s - 1);
				out[gUnparseBufSize - 1] = '\0';
				if (gUnparseBufSize > elipsislen)
					strcpy(&out[gUnparseBufSize - elipsislen - 1], elipsis_str);
				return;
			}
			strcpy(s, name);
			s = end;
			comma = TRUE;
		}
	}
	if (!comma)
		strcpy(out, "[None]");
}

static void parse_enum(const sFieldDesc* desc, void* val, const char* in)
{
	int found = 0;
	int i;
	for (i = 0; i < desc->datasize; ++i)
	{
		if (!stricmp(in, ((char**)desc->data)[i]))
		{
			found = 1;
			i += desc->min;
			break;
		}
	}

	if (!found)
	{
		parse_int(desc, val, in);
		i = sd_cast_to_long((void*)val, desc->size, 1);
		if (i >= desc->max)
			i = desc->max - 1;
		if (i < desc->min)
			i = desc->min;
	}

	sd_stuff_from_long((int*)val, i, desc->size);
}

static void unparse_enum(const sFieldDesc* desc, const void* val, char* out)
{
	int i = sd_cast_to_long((void*)val, desc->size, (desc->flags & kFieldFlagUnsigned) == 0);

	if (i >= desc->max)
		i = desc->max - 1;
	if (i < desc->min)
		i = desc->min;
	if ((uint)(i - desc->min) < (uint)desc->datasize)
		strcpy(out, ((const char**)desc->data)[i - desc->min]);
	else
		unparse_int(desc, val, out);
}

// Inside StructToFullString/StructFromFullString the "{ a; b }" syntax characters in string fields are escaped
BOOL g_bSdescEscapeStrings;
static int gEscapeDepth;

static void EscapeString(char* out, const char* in, int len)
{
	if (!out)
		return;
	if (in)
	{
		char c = *in;
		--len;
		for (; c; c = *in)
		{
			if (len <= 0)
				break;
			switch (c)
			{
				case ';':
					if (len < 2) { len = 0; break; }
					*out++ = '$'; *out++ = ':'; ++in; len -= 2;
					break;
				case '{':
					if (len < 2) { len = 0; break; }
					*out++ = '$'; *out++ = '('; ++in; len -= 2;
					break;
				case '}':
					if (len < 2) { len = 0; break; }
					*out++ = '$'; *out++ = ')'; ++in; len -= 2;
					break;
				case '$':
					if (len < 2) { len = 0; break; }
					*out++ = '$'; *out++ = '$'; ++in; len -= 2;
					break;
				default:
					*out++ = c; ++in; --len;
					break;
			}
		}
	}
	*out = '\0';
}

static void UnescapeString(char* out, const char* in, int len)
{
	if (!out)
		return;
	if (in)
	{
		char c = *in;
		--len;
		for (; c; c = *in, --len)
		{
			if (len <= 0)
				break;
			if (c == '$')
			{
				++in;
				switch (*in)
				{
					case ':': *out = ';'; break;
					case '(': *out = '{'; break;
					case ')': *out = '}'; break;
					case '$': *out = '$'; break;
					default:
						*out++ = '$';
						--len;
						if (len <= 0 || !*in)
							goto next;
						*out = *in;
						break;
				}
			}
			else
				*out = c;
			++out;
			++in;
next:
			;
		}
	}
	*out = '\0';
}

static void parse_string(const sFieldDesc* desc, void* val, const char* in)
{
	if (gEscapeDepth)
	{
		UnescapeString(static_cast<char*>(val), in, desc->size);
		return;
	}
	strncpy(static_cast<char*>(val), in, desc->size);
	static_cast<char*>(val)[desc->size - 1] = '\0';
}

static void unparse_string(const sFieldDesc* desc, const void* val, char* out)
{
	if (gEscapeDepth)
	{
		EscapeString(out, static_cast<const char*>(val), desc->size);
		return;
	}
	strncpy(out, static_cast<const char*>(val), desc->size);
	if (desc->size > 0)
		out[desc->size - 1] = '\0';
}

static void parse_stringptr(const sFieldDesc* desc, void* val, const char* in)
{
	if (gEscapeDepth)
	{
		UnescapeString(*static_cast<char**>(val), in, INT_MAX);
		return;
	}
	strcpy(*static_cast<char**>(val), in);
}

static void unparse_stringptr(const sFieldDesc* desc, const void* val, char* out)
{
	if (gEscapeDepth)
	{
		EscapeString(out, *static_cast<char* const*>(val), INT_MAX);
		return;
	}
	strcpy(out, *static_cast<char* const*>(val));
}

static void parse_voidptr(const sFieldDesc* desc, void* val, const char* in)
{
	sscanf(in, "%p", val);
}

static void unparse_voidptr(const sFieldDesc* desc, const void* val, char* out)
{
	sprintf(out, "%p", val);
}

static void parse_point(const sFieldDesc* desc, void* val, const char* in)
{
	sFieldDesc idesc = *desc;
	idesc.size >>= 1;

	parse_int(&idesc, val, in);

	const char* comma = strchr(in, ',');
	if (comma)
		parse_int(&idesc, (int*)((char*)val + idesc.size), comma + 1);
}

static void unparse_point(const sFieldDesc* desc, const void* val, char* out)
{
	sFieldDesc idesc = *desc;
	idesc.size >>= 1;

	unparse_int(&idesc, val, out);
	strcat(out, ", ");
	unparse_int(&idesc, (int*)((char*)val + idesc.size), &out[strlen(out)]);
}

static void parse_vector(const sFieldDesc* desc, void* rawVal, const char* in)
{
	float* val = reinterpret_cast<float*>(rawVal);
	sscanf(in, "%f, %f, %f", &val[0], &val[1], &val[2]);
}

static void unparse_vector(const sFieldDesc* desc, const void* rawVal, char* out)
{
	const float* val = reinterpret_cast<const float*>(rawVal);
	sprintf(out, "%0.2f, %0.2f, %0.2f", val[0], val[1], val[2]);
}

static void parse_rgba(const sFieldDesc* desc, void* rawVal, const char* in)
{
	uchar* val = reinterpret_cast<uchar*>(rawVal);
	int r = 0, g = 0, b = 0;
	sscanf(in, "%d, %d, %d", &r, &g, &b);
	if (desc->flags & kFieldFlagRGB)
	{
		val[0] = r;
		val[1] = g;
		val[2] = b;
	}
	else
	{
		val[1] = r;
		val[2] = g;
		val[3] = b;
	}
}

static void unparse_rgba(const sFieldDesc* desc, const void* rawVal, char* out)
{
	const uchar* val = reinterpret_cast<const uchar*>(rawVal);
	if (desc->flags & kFieldFlagRGB)
		sprintf(out, "%d, %d, %d", val[0], val[1], val[2]);
	else
		sprintf(out, "%d, %d, %d", val[1], val[2], val[3]);
}

static void parse_double_vec(const sFieldDesc* desc, void* rawVal, const char* in)
{
	double* val = reinterpret_cast<double*>(rawVal);
	sscanf(in, "%lf, %lf, %lf", &val[0], &val[1], &val[2]);
}

static void unparse_double_vec(const sFieldDesc* desc, const void* rawVal, char* out)
{
	const double* val = reinterpret_cast<const double*>(rawVal);
	sprintf(out, "%0.4lf, %0.4lf, %0.4lf", val[0], val[1], val[2]);
}

static void parse_ang(const sFieldDesc* desc, void* val, const char* in)
{
	*reinterpret_cast<ushort*>(val) = (ushort)floor(atof(in) * 32768.0 / 180.0 + 0.5);
}

static void unparse_ang(const sFieldDesc* desc, const void* val, char* out)
{
	sprintf(out, "%0.2f \260", *reinterpret_cast<const ushort*>(val) * 180.0 / 32768.0);
}

static void parse_ang_vec(const sFieldDesc* desc, void* rawVal, const char* in)
{
	mxs_angvec* val = reinterpret_cast<mxs_angvec*>(rawVal);

	double z = 0, y = 0, x = 0;
	sscanf(in, "%lf, %lf, %lf", &x, &y, &z);
	val->tz = floor(x * 32768.0 / 180.0 + 0.5);
	val->ty = floor(y * 32768.0 / 180.0 + 0.5);
	val->tx = floor(z * 32768.0 / 180.0 + 0.5);
}

static void unparse_ang_vec(const sFieldDesc* desc, const void* rawVal, char* out)
{
	const mxs_angvec* val = reinterpret_cast<const mxs_angvec*>(rawVal);
	sprintf(out, "%0.2f, %0.2f, %0.2f",
		val->tz * 180.0 / 32768.0,
		val->ty * 180.0 / 32768.0,
		val->tx * 180.0 / 32768.0);
}

static void parse_float(const sFieldDesc* desc, void* val, const char* in)
{
	sscanf(in, "%f", reinterpret_cast<float*>(val));
}

static void unparse_float(const sFieldDesc* desc, const void* val, char* out)
{
	sprintf(out, "%0.2f", *reinterpret_cast<const float*>(val));
}

static void parse_fix(const sFieldDesc* desc, void* val, const char* in)
{
	float num = 0;
	sscanf(in, "%f", &num);
	*reinterpret_cast<long*>(val) = (long)(num * 65536.0);
}

static void unparse_fix(const sFieldDesc* desc, const void* val, char* out)
{
	sprintf(out, "%0.2f", *reinterpret_cast<const long*>(val) * (1.0f / 65536.0f));
}

static void parse_fixvec(const sFieldDesc* desc, void* rawVal, const char* in)
{
	float vec[3] = { 0 };
	long* val = reinterpret_cast<long*>(rawVal);

	sscanf(in, "%f %f %f", &vec[0], &vec[1], &vec[2]);
	val[0] = (long)(vec[0] * 65536.0);
	val[1] = (long)(vec[1] * 65536.0);
	val[2] = (long)(vec[2] * 65536.0);
}

static void(*parse_funcs[])(const sFieldDesc*, void*, const char*) =
{
  &parse_int,			// kFieldTypeInt
  &parse_bool,			// kFieldTypeBool
  &parse_int,			// kFieldTypeShort
  &parse_bits,			// kFieldTypeBits
  &parse_enum,			// kFieldTypeEnum
  &parse_string,		// kFieldTypeString
  &parse_stringptr,		// kFieldTypeStringPtr
  &parse_voidptr,		// kFieldTypeVoidPtr
  &parse_point,			// kFieldTypePoint
  &parse_vector,		// kFieldTypeVector
  &parse_float,			// kFieldTypeFloat
  &parse_fix,			// kFieldTypeFix
  &parse_fixvec,		// kFieldTypeFixVec
  &parse_double,		// kFieldTypeDouble
  &parse_rgba,			// kFieldTypeRGBA
  &parse_double_vec,	// kFieldTypeDoubleVec
  &parse_ang,			// kFieldTypeAng
  &parse_ang_vec		// kFieldTypeAngVec
};

static void(*unparse_funcs[])(const sFieldDesc*, const void*, char*) =
{
  &unparse_int,
  &unparse_bool,
  &unparse_int,
  &unparse_bits,
  &unparse_enum,
  &unparse_string,
  &unparse_stringptr,
  &unparse_voidptr,
  &unparse_point,
  &unparse_vector,
  &unparse_float,
  &unparse_fix,
  &unparse_fixvec,
  &unparse_double,
  &unparse_rgba,
  &unparse_double_vec,
  &unparse_ang,
  &unparse_ang_vec
};

static void unparse_fixvec(const sFieldDesc* desc, const void* rawVal, char* out)
{
	const long* val = reinterpret_cast<const long*>(rawVal);
	sprintf(out, "%0.2f, %0.2f, %0.2f", val[0] * (1.0f / 65536.0f), val[1] * (1.0f / 65536.0f), val[2] * (1.0f / 65536.0f));
}

static void parse_double(const sFieldDesc* desc, void* val, const char* in)
{
	sscanf(in, "%lf", reinterpret_cast<double*>(val));
}

static void unparse_double(const sFieldDesc* desc, const void* val, char* out)
{
	sprintf(out, "%0.8lf", *reinterpret_cast<const double*>(val));
}

int StructSetField(char* struc, const sStructDesc* desc, const sFieldDesc* field, void* val)
{
	if (!desc || !struc || !val || !field)
	{
		Warning(("StructSetField: Failed because of NULL pointer parameter\n"));
		return FALSE;
	}

	set_field(struc, val, field);
	return TRUE;
}

int StructGetField(char* struc, const sStructDesc* desc, const sFieldDesc* field, void* val)
{
	if (!desc || !struc || !val || !field)
	{
		Warning(("StructGetField: Failed because of NULL pointer parameter\n"));
		return FALSE;
	}

	get_field(struc, val, field);
	return TRUE;
}

BOOL StructFieldToString(const void* struc, const sStructDesc* desc, const sFieldDesc* field, char* dest, int len)
{
	if (!field || !desc || !struc || !dest)
		return FALSE;

	gUnparseBufSize = len;
	unparse_funcs[field->type](field, (const char*)struc + field->offset, dest);

	return TRUE;
}

BOOL StructStringToField(void* struc, const sStructDesc* desc, const sFieldDesc* field, char* src)
{
	if (!field || !desc || !struc || !src)
		return FALSE;

	parse_funcs[field->type](field, (char*)struc + field->offset, src);

	return TRUE;
}

void StructDumpStruct(const void* struc, const sStructDesc* desc)
{
	const char* type_strings[] =
	{
	  "int", // kFieldTypeInt
	  "BOOL", // kFieldTypeBool
	  "short", // kFieldTypeShort
	  "bitfield", // kFieldTypeBits
	  "enum", // kFieldTypeEnum
	  "char[]", // kFieldTypeString
	  "char*", // kFieldTypeStringPtr
	  "void*", // kFieldTypeVoidPtr
	  "Point", // kFieldTypePoint
	  "mxs_vector", // kFieldTypeVector
	  "float", // kFieldTypeFloat
	  "fix", // kFieldTypeFix
	  "fixvec", // kFieldTypeFixVec
	  "double", // kFieldTypeDouble
	  "rgba", // kFieldTypeRGBA
	  "doublevec", // kFieldTypeDoubleVec
	  "ang", // kFieldTypeAng
	  "angvec" // kFieldTypeAngVec
	};

	if (!desc || !struc)
		return;

	mprintf("Struct %s, size %d, flags %x, nfields %d\n", desc->name, desc->size, desc->flags, desc->nfields);

	for (int i = 0; i < desc->nfields; ++i)
	{
		char str[256];

		StructFieldToString(struc, desc, &desc->fields[i], str, sizeof(str));
		mprintf(
			"  ->%s (type %s, size %d) = %s\n",
			desc->fields[i].name,
			type_strings[desc->fields[i].type],
			desc->fields[i].size,
			str);
	}
}

BOOL StructDescIsSimple(const sStructDesc* desc)
{
	if (!desc)
		return TRUE;
	return desc->nfields == 1;
}

BOOL StructToSimpleString(const void* struc, const sStructDesc* desc, char* out, int len)
{
	if (desc->nfields != 0)
	{
		if (desc->nfields == 1)
		{
			gUnparseBufSize = len;
			unparse_funcs[desc->fields->type](desc->fields, (char*)struc + desc->fields->offset, out);
			return TRUE;
		}
		strcpy(out, "...");
		return FALSE;
	}
	strcpy(out, "-");
	return TRUE;
}

BOOL StructFromSimpleString(const void* struc, const sStructDesc* desc, char* in)
{
	if (desc->nfields == 0)
		return TRUE;
	if (desc->nfields == 1)
	{
		parse_funcs[desc->fields->type](desc->fields, (char*)struc + desc->fields->offset, in);
		return TRUE;
	}
	return FALSE;
}


void get_field(char* struc, void* newdata, const sFieldDesc* desc)
{
	memcpy(newdata, &((char*)struc)[desc->offset], desc->size);
}

void set_field(char* struc, void* newdata, const sFieldDesc* desc)
{
	memcpy(&((char*)struc)[desc->offset], newdata, desc->size);
}

BOOL StructToFullString(const void* struc, const sStructDesc* desc, char* out, int len)
{
	bool too_long = false;

	if (!desc->nfields)
	{
		strncpy(out, "-", len);
		return TRUE;
	}

	const char* sep_str = "; ";
	const char* elipsis_str = "...";
	std::vector<char> buf(256);
	char* pBuf = &*buf.begin();
	char* p = out;
	if (desc->nfields > 1)
	{
		strcpy(out, "{ ");
		p = &out[strlen(out)];
	}
	if (g_bSdescEscapeStrings)
		++gEscapeDepth;
	for (int i = 0; i < desc->nfields; ++i)
	{
		uint size = buf.size();
		if (size < desc->fields[i].size)
		{
			do
				size *= 2;
			while (size < desc->fields[i].size);
			buf.resize(size);
			pBuf = &*buf.begin();
		}
		else if (desc->fields[i].type == kFieldTypeBits && size < 0x800)
		{
			buf.resize(0x800);
			pBuf = &*buf.begin();
		}
		if (i > 0)
		{
			if (&p[strlen(sep_str) + 1] > &out[len])
			{
				too_long = true;
				break;
			}
			strcpy(p, sep_str);
			p += strlen(sep_str);
		}
		gUnparseBufSize = buf.size();
		unparse_funcs[desc->fields[i].type](&desc->fields[i], &((char*)struc)[desc->fields[i].offset], pBuf);
		strncpy(p, pBuf, &out[len] - p);
		if (&p[strlen(pBuf) + 1] > &out[len])
		{
			too_long = true;
			break;
		}
		p += strlen(pBuf);
	}
	if (g_bSdescEscapeStrings)
		--gEscapeDepth;

	if (desc->nfields > 1 && !too_long)
	{
		if (p + 2 <= &out[len])
		{
			strcat(out, "}");
			return TRUE;
		}
		too_long = true;
	}

	if (too_long)
		strncpy(&out[len - 1 - strlen(elipsis_str)], elipsis_str, strlen(elipsis_str) + 1);
	return TRUE;
}

BOOL StructFromFullString(const void* struc, const sStructDesc* desc, const char* in)
{
	std::vector<char> buf;

	if (desc->nfields == 1)
	{
		parse_funcs[desc->fields->type](desc->fields, &((char*)struc)[desc->fields->offset], in);
	}
	else if (desc->nfields > 1)
	{
		int i = 0;
		const char* p = strchr(in, '{');
		++gEscapeDepth;
		for (; p && i < desc->nfields; ++i)
		{
			while (isspace((uchar)*++p))
				;
			const char* pa = p;
			p = &pa[strcspn(pa, ";}")];
			buf.resize(p + 1 - pa);
			std::copy(pa, p + 1, buf.begin());
			buf.back() = '\0';
			const sFieldDesc* field = &desc->fields[i];
			if (!(field->flags & kFieldFlagNotEdit))
				parse_funcs[field->type](field, &((char*)struc)[field->offset], &buf[0]);
		}
		--gEscapeDepth;
	}

	return TRUE;
}
