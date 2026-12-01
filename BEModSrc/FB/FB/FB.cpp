/**@ModuleTitle: 白菜通信封包
*  @version:     beta2.0
*  @platform:    win32(x86|x64)
*  @compiler:    source
*  @author:
*  @datetime:
*  @description: 基于白菜跨语言数据类型封包与解包标准V1.0所设计的FB/deFB
*/
#include "stdafx.h"

byte* gFB_p(byte* dat, int i)
{
	return dat+(*(int*)(dat+4*(i + 1)));
}
byte* gFB_p(byte* dat, int i, size_t& size)
{
	byte* p = dat+(*(int*)(dat+4*(i + 1)));
	byte* p2 = dat+(*(int*)(dat+4*(i + 2)));
	size = p2-p; return p;
}
int gFBi(byte* dat, int i)
{
	return *(int*)gFB_p(dat, i);
}
double gFBd(byte* dat, int i)
{
	return *(double*)gFB_p(dat, i);
}
float gFBf(byte* dat, int i)
{
	return *(float*)gFB_p(dat, i);
}
bool gFBb(byte* dat, int i)
{
	return *(bool*)gFB_p(dat, i);
}
StrA gFBs(byte* dat, int i)
{
	size_t sz = 0;
	byte* p = gFB_p(dat, i, sz);
	return ToStr(BR(p, sz));
}
template<class StrT = W>
StrW gFBs(byte* dat, int i)
{
	size_t sz = 0;
	byte* p = gFB_p(dat, i, sz);
	return ToStr<W>(BR(p, sz));
}
Bytes gFB(byte* dat, int i)
{
	Bytes b; b.buf = gFB_p(dat, i, b.size);
	return b;
}
template<class T>
T& gFBpo(byte* dat, int i)
{
	T** p = (T**)gFB_p(dat, i);
	if (*p) {
		return **p;
	}
	static T _o = T();
	return _o;
}

Bytes __FB__(const char* a) { return BR(a); }
Bytes __FB__(const charW* a) { return BR(a); }
Bytes __FB__(const StrA& a) { return Bytes(a.bytes.buf, BRef, a.bytes.size); }
Bytes __FB__(const StrW& a) { return Bytes(a.bytes.buf, BRef, a.bytes.size); }
Bytes __FB__(const Bytes& a) { return Bytes(a.buf, BRef, a.size); }

namespace be {

struct _NoFB {};
template<typename T> _NoFB __FB__(const T&);

//这里是提升重载决议优先于下面的...
template<typename T>
auto _test_fb(int) -> decltype(__FB__(*(const be::remove_cv<T>*)nullptr));

template<typename T> _NoFB _test_fb(...);

template<typename T>
constexpr bool has__FB__ = (!be::same<decltype(_test_fb<T>(0)), _NoFB>)
|| be::sames<be::remove_cv<T>, Bytes, StrA, StrW, StrU8, StrX>
|| be::is_Arraybe<be::remove_cv<T>>; //这里必须去cv

}

template<class T> Bytes _FB_Array(const Arraybe<T>& aa);

template<typename T>
Bytes build_FBPart(const T& a) {
	//这里本身就是const引用限定无需去cv（引用在用的时候已经不是引用类型）
	if constexpr (be::is_Arraybe<T>) {
		return _FB_Array(a);
	} else if constexpr (be::has__FB__<T>) {
		return __FB__(a);
	} else {
		return Bytes(&a, BRef, sizeof(T));
	}
}

template<typename T>
constexpr byte _FB_array_type() {
	using U = be::remove_cv<T>;
	if constexpr (be::sames<U, StrA, StrW, StrU8, StrX, char*, charW*>) {
		return 's';
	} else if constexpr (be::same<U, float>) {
		return 'f';
	} else if constexpr (be::same<U, double>) {
		return 'd';
	} else if constexpr (be::same<U, char>) {
		return (byte)-1;
	} else if constexpr (be::same<U, short>) {
		return (byte)-2;
	} else if constexpr (be::same<U, int>) {
		return (byte)-4;
	} else if constexpr (be::same<U, int64> || be::same<U, long long>) {
		return (byte)-8;
	} else if constexpr (be::same<U, uchar> || be::same<U, bool>) {
		return 1;
	} else if constexpr (be::same<U, ushort>) {
		return 2;
	} else if constexpr (be::same<U, uint>) {
		return 4;
	} else if constexpr (be::has__FB__<U>) {
		return 'b';
	} else {
		return (byte)sizeof(U);
	}
}

template<class T>
Bytes _FB_Array(const Arraybe<T>& aa)
{
	int n = aa.count;
	byte type = _FB_array_type<T>();
	if constexpr (be::has__FB__<T>) {
		Arraybe<Bytes> parts;
		for (int i = 0; i < n; i++) {
			parts.push(build_FBPart(aa[i]));
		}
		int k = (n + 2) * 4, m = k;
		Bytes out(m); byte* p = out.buf;
		*((int*)p) = n;
		for (int i = 0; i < n; i++) {
			p += 4; *((int*)p) = m;
			m += parts[i].size;
		}
		p += 4; *((int*)p) = m;
		out = out + Bytes(m - k + 1);
		p = out.buf + k;
		for (int i = 0; i < n; i++) {
			Bytes(p, BRef).copyFrom(parts[i]);
			p += parts[i].size;
		}
		*p = type;
		return out;
	} else {
		int m = 4 + n * sizeof(T) + 1;
		Bytes out(m); byte* p = out.buf;
		*((int*)p) = n;
		p += 4;
		for (int i = 0; i < n; i++) {
			*(T*)p = aa[i];
			p += sizeof(T);
		}
		*p = type;
		return out;
	}
}

/*FB可变参模板*/
template<typename... T>
Bytes FB(const T&... aa)
{
	Bytes parts[] = { build_FBPart(aa)... };
	int n = (int)(sizeof...(T));
	int k = (n + 2) * 4;
	int payload = 0;
	for (int i = 0; i < n; i++) payload += parts[i].size;

	Bytes out(k + payload);
	byte* p = out.buf;
	*((int*)p) = n;

	int m = k;
	for (int i = 0; i < n; i++)
	{
		p += 4;
		*((int*)p) = m;
		m += (int)parts[i].size;
	}
	p += 4;
	*((int*)p) = m;

	p = out.buf + k;
	for (int i = 0; i < n; i++)
	{
		Bytes(p, BRef).copyFrom(parts[i]);
		p += parts[i].size;
	}
	return out;
}

/*deFB解包提取*/
template<typename T>
void __deFB__(BR b, T& out) {
	if (b.p) out = *(T*)b.p;
}

void __deFB__(BR b, StrA& out) {
	out = ToStr(b);
}

void __deFB__(BR b, StrW& out) {
	out = ToStr<W>(b);
}

void __deFB__(BR b, Bytes& out) {
	out = Bytes(b.p, b.size);
}

template<class T>
void __deFB__(BR b, Arraybe<T>& out) {
	if (b.size < 4 || !b.p) return;
	byte* p = (byte*)b.p;
	int count = *(int*)p;
	out = Arraybe<T>();
	if constexpr (be::has__FB__<T>) {
		for (int j = 0; j < count; j++) {
			T item;
			size_t sz = 0;
			byte* item_p = gFB_p(p, j, sz);
			__deFB__(BR(item_p, sz), item);
			out.push(item);
		}
	} else {
		byte* data_ptr = p + 4;
		for (int j = 0; j < count; j++) {
			T item = *(T*)data_ptr;
			out.push(item);
			data_ptr += sizeof(T);
		}
	}
}

void _deFB_impl(byte* dat, int i) {} //递归终止

template<typename T, typename... Args>
void _deFB_impl(byte* dat, int i, T& first, Args&... rest) {
	BR br; br.p = gFB_p(dat, i, br.size);
	__deFB__(br, first);
	_deFB_impl(dat, i + 1, rest...);
}

template<typename... Args>
void deFB(byte* dat, Args&... args) {
	_deFB_impl(dat, 0, args...);
}

template<typename... Args>
void deFB(const Bytes& fbData, Args&... args) {
	if (fbData.buf) _deFB_impl(fbData.buf, 0, args...);
}

template<typename... Args>
void deFB(BR b, Args&... args) {
	if (b.p) _deFB_impl((byte*)b.p, 0, args...);
}