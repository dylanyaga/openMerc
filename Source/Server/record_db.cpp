/*
 * Records <-> database rows (record_db.h).
 */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "db.h"
#include "record_db.h"
#include "server.h"

static size_t elem_size(Elem e)
{
	switch (e)
	{
	case Elem::u8: case Elem::i8:   return(1);
	case Elem::u16: case Elem::i16: return(2);
	case Elem::u32: case Elem::i32: return(4);
	case Elem::u64: case Elem::i64: return(8);
	}
	return(1);
}

static int64_t get_elem(const unsigned char *p, Elem e)
{
	switch (e)
	{
	case Elem::u8:  { uint8_t v;  memcpy(&v, p, 1); return(v); }
	case Elem::i8:  { int8_t v;   memcpy(&v, p, 1); return(v); }
	case Elem::u16: { uint16_t v; memcpy(&v, p, 2); return(v); }
	case Elem::i16: { int16_t v;  memcpy(&v, p, 2); return(v); }
	case Elem::u32: { uint32_t v; memcpy(&v, p, 4); return(v); }
	case Elem::i32: { int32_t v;  memcpy(&v, p, 4); return(v); }
	case Elem::u64: { uint64_t v; memcpy(&v, p, 8); return((int64_t)v); }  /* the bit pattern */
	case Elem::i64: { int64_t v;  memcpy(&v, p, 8); return(v); }
	}
	return(0);
}

static void put_elem(unsigned char *p, Elem e, int64_t value)
{
	switch (e)
	{
	case Elem::u8:  { uint8_t v = (uint8_t)value;   memcpy(p, &v, 1); break; }
	case Elem::i8:  { int8_t v = (int8_t)value;     memcpy(p, &v, 1); break; }
	case Elem::u16: { uint16_t v = (uint16_t)value; memcpy(p, &v, 2); break; }
	case Elem::i16: { int16_t v = (int16_t)value;   memcpy(p, &v, 2); break; }
	case Elem::u32: { uint32_t v = (uint32_t)value; memcpy(p, &v, 4); break; }
	case Elem::i32: { int32_t v = (int32_t)value;   memcpy(p, &v, 4); break; }
	case Elem::u64: { uint64_t v = (uint64_t)value; memcpy(p, &v, 8); break; }
	case Elem::i64: { memcpy(p, &value, 8); break; }
	}
}

/* [1,2,3], or [[1,2],[3,4]] for a two-dimensional array */
static std::string encode_array(const unsigned char *rec, const Field &f)
{
	size_t es = elem_size(f.elem), n = f.size / es, per = f.row_bytes ? f.row_bytes / es : n;
	std::string out = "[";
	char buf[24];

	for (size_t i = 0; i<n; i++)
	{
		if (per<n && i % per==0)
		{
			out += i ? ",[" : "[";
		}
		else if (i)
		{
			out += ",";
		}
		snprintf(buf, sizeof(buf), "%lld", (long long)get_elem(rec + f.offset + i * es, f.elem));
		out += buf;
		if (per<n && (i + 1) % per==0)
		{
			out += "]";
		}
	}
	return(out + "]");
}

/* the numbers of a JSON array (nesting ignored), exactly as many as the
   field has elements */
static bool decode_array(const std::string &s, unsigned char *rec, const Field &f)
{
	size_t es = elem_size(f.elem), n = f.size / es, i = 0;
	const char *p = s.c_str();

	while (*p)
	{
		if (*p=='-' || (*p>='0' && *p<='9'))
		{
			char *end;
			long long v = strtoll(p, &end, 10);

			if (i>=n)
			{
				return(false);
			}
			put_elem(rec + f.offset + i * es, f.elem, v);
			i++;
			p = end;
		}
		else if (*p=='[' || *p==']' || *p==',' || *p==' ')
		{
			p++;
		}
		else
		{
			return(false);
		}
	}
	return(i==n);
}

std::string column_list(const Field *fs, size_t n)
{
	std::string out;

	for (size_t i = 0; i<n; i++)
	{
		out += (i ? ", \"" : "\"") + std::string(fs[i].column) + "\"";
	}
	return(out);
}

std::string placeholders(size_t n)
{
	std::string out;

	for (size_t i = 0; i<n; i++)
	{
		out += i ? ", ?" : "?";
	}
	return(out);
}

/* binds the fields of <rec> to parameters first, first+1, ... */
void bind_fields(Stmt &st, int first, const unsigned char *rec, const Field *fs, size_t n)
{
	for (size_t i = 0; i<n; i++)
	{
		const Field &f = fs[i];
		int k = first + (int)i;

		switch (f.kind)
		{
		case Kind::num: st.bind(k, get_elem(rec + f.offset, f.elem)); break;
		case Kind::arr: st.bind(k, encode_array(rec, f)); break;
		case Kind::str: st.bind(k, std::string((const char *)rec + f.offset, strnlen((const char *)rec + f.offset, f.size))); break;
		case Kind::raw: st.bind_blob(k, rec + f.offset, f.size); break;
		}
	}
}

/* reads columns first, first+1, ... into the fields of <rec> */
bool read_fields(Db &db, Stmt &st, int first, unsigned char *rec, const Field *fs, size_t n)
{
	for (size_t i = 0; i<n; i++)
	{
		const Field &f = fs[i];
		int k = first + (int)i;

		switch (f.kind)
		{
		case Kind::num:
			put_elem(rec + f.offset, f.elem, st.int64(k));
			break;
		case Kind::arr:
			if (!decode_array(st.text(k), rec, f))
			{
				xlog("ERROR: database %s: column %s: not an array of %zu numbers",
				     db.path().c_str(), f.column, f.size / elem_size(f.elem));
				return(false);
			}
			break;
		case Kind::str:
		{
			std::string s = st.text(k);

			memset(rec + f.offset, 0, f.size);
			memcpy(rec + f.offset, s.data(), s.size()<f.size ? s.size() : f.size);
			break;
		}
		case Kind::raw:
			if (st.bytes(k)!=f.size)
			{
				xlog("ERROR: database %s: column %s: %zu bytes, expected %zu",
				     db.path().c_str(), f.column, st.bytes(k), f.size);
				return(false);
			}
			memcpy(rec + f.offset, st.blob(k), f.size);
			break;
		}
	}
	return(true);
}
