// what the compiler calls for and a freestanding program has not (the remainder is never asked for of a 64-bit division)
extern "C"
{
void* memcpy(void* to, const void* from, size_t n)	{ char* t = (char*) to; const char* f = (const char*) from; if ((((uintptr_t) t | (uintptr_t) f) & 3) == 0) for (; n >= 4; n -= 4, t += 4, f += 4) *(uint32_t*) t = *(const uint32_t*) f; while (n-- > 0) *t++ = *f++; return to; }
void* memset(void* to, int v, size_t n)				{ char* t = (char*) to; const uint32_t w = (uint8_t) v * 0x01010101u; for (; n > 0 && ((uintptr_t) t & 3) != 0; n--) *t++ = (char) v; for (uint32_t* p = (uint32_t*) t; n >= 16; n -= 16, p += 4, t += 16) p[0] = w, p[1] = w, p[2] = w, p[3] = w; for (; n >= 4; n -= 4, t += 4) *(uint32_t*) t = w; while (n-- > 0) *t++ = (char) v; return to; }
int memcmp(const void* a, const void* b, size_t n)	{ const uint8_t* p = (const uint8_t*) a; const uint8_t* q = (const uint8_t*) b; for (; n > 0; n--, p++, q++) if (*p != *q) return *p - *q; return 0; }
int strcmp(const char* a, const char* b)			{ while (*a != 0 && *a == *b) a++, b++; return (uint8_t) *a - (uint8_t) *b; }
void __aeabi_memcpy(void* t, const void* f, size_t n)	{ memcpy(t, f, n); }
void __aeabi_memcpy4(void* t, const void* f, size_t n)	{ memcpy(t, f, n); }
void __aeabi_memcpy8(void* t, const void* f, size_t n)	{ memcpy(t, f, n); }
void __aeabi_memset(void* t, size_t n, int v)		{ memset(t, v, n); }
void __aeabi_memset4(void* t, size_t n, int v)		{ memset(t, v, n); }
void __aeabi_memset8(void* t, size_t n, int v)		{ memset(t, v, n); }
void __aeabi_memclr(void* t, size_t n)				{ memset(t, 0, n); }
void __aeabi_memclr4(void* t, size_t n)				{ memset(t, 0, n); }
void __aeabi_memclr8(void* t, size_t n)				{ memset(t, 0, n); }
unsigned __aeabi_uidiv(unsigned a, unsigned b)
{		// (four bits of it at a time)
	unsigned q = 0; int more = 0; if (b == 0) return 0;
	while (a >> 4 >= b) b <<= 4, more++;
	for (;; b >>= 4, q <<= 4)
	{
		if (a >> 3 >= b) a -= b << 3, q += 8;
		if (a >> 2 >= b) a -= b << 2, q += 4;
		if (a >> 1 >= b) a -= b << 1, q += 2;
		if (a >= b) a -= b, q++;
		if (--more < 0) return q;
	}
}
int __aeabi_idiv(int a, int b)	{ const unsigned q = __aeabi_uidiv(a < 0 ? 0u - (unsigned) a : (unsigned) a, b < 0 ? 0u - (unsigned) b : (unsigned) b); return (int) ((a < 0) != (b < 0) ? 0u - q : q); }
uint64_t __aeabi_uldivmod(uint64_t a, uint64_t b)
{ uint64_t q = 0, bit = 1; if (b == 0) return 0; if ((a >> 32 | b >> 32) == 0) return __aeabi_uidiv((unsigned) a, (unsigned) b); while (b < a && !(b >> 63)) b <<= 1, bit <<= 1; for (; bit != 0; bit >>= 1, b >>= 1) if (a >= b) a -= b, q |= bit; return q; }
int64_t __aeabi_ldivmod(int64_t a, int64_t b)	{ const uint64_t q = __aeabi_uldivmod(a < 0 ? 0u - (uint64_t) a : (uint64_t) a, b < 0 ? 0u - (uint64_t) b : (uint64_t) b); return (int64_t) ((a < 0) != (b < 0) ? 0u - q : q); }
uint64_t __aeabi_llsl(uint64_t a, int n)	{ uint32_t h = (uint32_t) (a >> 32), l = (uint32_t) a; if (n >= 32) h = l << (n - 32), l = 0; else if (n > 0) h = h << n | l >> (32 - n), l <<= n; return (uint64_t) h << 32 | l; }
uint64_t __aeabi_llsr(uint64_t a, int n)	{ uint32_t h = (uint32_t) (a >> 32), l = (uint32_t) a; if (n >= 32) l = h >> (n - 32), h = 0; else if (n > 0) l = l >> n | h << (32 - n), h >>= n; return (uint64_t) h << 32 | l; }
}
