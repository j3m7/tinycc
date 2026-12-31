/* What compilers for this processor got wrong before, one check each. */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#ifdef __FDPIC__ /* a pointer to a function leads to its address, and has no such bit */
#define IS_THUMB 0
#else
#define IS_THUMB (sizeof(void *) == 4)
#endif
static int bad;
#define OK(n, c) do { if (!(c)) { bad++; printf("wrong: %s\n", n); } } while (0)

/* results of 1 to 4 bytes come back in r0, wherever the object lies (AAPCS32 6.4) */
struct b1 { char c[1]; }; struct b2 { char c[2]; }; struct b3 { char c[3]; }; struct h1 { short h; char c; };
static struct { char pad; struct b1 a; struct b2 b; struct b3 c; char d; } __attribute__((packed)) g = { 1, {{2}}, {{3, 4}}, {{5, 6, 7}}, 8 };
struct b1 f1(void) { return g.a; } struct b2 f2(void) { return g.b; } struct b3 f3(void) { return g.c; }
static struct h1 gh = { -2, 3 }; struct h1 fh(void) { return gh; }

/* arrays of variable length: the stack comes back, SP stays a multiple of 8 (AAPCS32 6.2.1.2) */
static int spbad;
static void __attribute__((noinline)) usesp(void *p) { unsigned sp; __asm__("mov %0, sp" : "=r"(sp)); spbad |= sp & 7; memset(p, 1, 1); }
static int vla(int n) { int i, s = 0; for (i = 1; i < n; i++) { char a[i]; usesp(a); a[i - 1] = i; s += a[i - 1] + (int)sizeof a; { short b[i][3]; b[i - 1][2] = i; s += b[i - 1][2] + (int)sizeof b; } } return s; }
static ptrdiff_t vsub(int n) { int a[n][n + 1]; return &a[n - 1] - &a[0] + (&a[2][1] - &a[1][0]); }

/* a type with 16 byte alignment in variable arguments: passed with 8 (AAPCS32 6.5, 7.1.3) */
typedef struct { long long a, b; } __attribute__((aligned(16))) al16;
typedef struct { long long a; int b; } al8;
static long long vs(int n, ...) { va_list ap; long long s = 0; static al16 x; al8 y; va_start(ap, n);
    s = va_arg(ap, int); x = va_arg(ap, al16); s = s * 7 + x.a; s = s * 7 + x.b; s = s * 7 + va_arg(ap, int);
    y = va_arg(ap, al8); s = s * 7 + y.a; s = s * 7 + y.b; s = s * 7 + va_arg(ap, long long); s += (int)va_arg(ap, double); va_end(ap); return s; }

/* carries, with many values alive */
static uint64_t carry(uint64_t a, uint64_t b, int i, int j, int k, int l)
{ return (a + b) + ((uint64_t)(i + (j ^ (k + (l * i)))) - (a - b)) + (a + (b + (a - (b + (uint64_t)i * j)))); }
static int assign(int a, int b) { int r = 0; if (a = b) r = a; while (a == b) { r += 10; a = a - 1; } return r; }

/* branches back over few and over many bytes; a branch over more than CBZ's and Bcc's reach */
static int back(unsigned n) { int c = 0; do { c++; } while (n -= 1); while (c && c != 3) c--; return c; }
#define T4(x) x x x x
#define T256(x) T4(T4(T4(T4(x))))
static int far(int a, volatile int *p) { int r = 0; again: if (a) { T256(*p += a; r ^= *p;) a--; goto again; } T256(*p -= 3; if (*p == 77) goto out;) r++; out: return r; }

/* addresses with an addend, near and far, before and after */
extern char big[70000]; static char *const ends[] = { big + 69999, big + 65536, big - 4 };
static int addends(void) { char *volatile b = big; return big + 69999 == b + 69999 && &big[65535] == b + 65535 && big - 4 == ends[2] && ends[0] - ends[1] == 4463; }
char big[70000];

static int plus1(int x) { return x + 1; }
static int bigframe(int n) { char a[5000]; int z[3000]; a[4999] = n; z[2999] = n * 2; a[0] = 1; z[0] = 2; return a[4999] + z[2999] + a[0] + z[0]; }
static int weak_there(void) { extern int not_there(int) __attribute__((weak)); return not_there != 0; }

/* "The preferred type of wchar_t is unsigned int" (AAPCS32, "Arithmetic Types"): the typedef, a character and a string agree */
#define UINT(x) _Generic((x), unsigned int: 1, default: 0)
static wchar_t ws[] = L"a\xfffffff0";

/* the frames of callers */
static void * __attribute__((noinline)) up(void) { return __builtin_frame_address(1); }
static void * __attribute__((noinline)) back_to(int l) { return l ? __builtin_return_address(1) : 0; }

/* the value of a character constant is that of a char, which has no sign here (C11 6.4.4.4p10; AAPCS32, "Arithmetic Types") */
#if '\xff' != 255 || '\377' < 0
#error '\xff' has a sign
#endif
static int which(char c) { switch (c) { case '\xe9': return 1; case '\0': return 2; } return 0; }

int main(void)
{
    { char c = '\xff'; OK("a character constant", c == '\xff' && '\xff' == 255 && which('\xe9') == 1 && which((char)0xe9) == 1 && sizeof '\xff' == sizeof(int)); }
    OK("frame of the caller", up() == __builtin_frame_address(0));
    OK("return address of the caller", back_to(1) == __builtin_return_address(0));
    OK("wchar_t", UINT(ws[0]) && UINT(L'a') && UINT(*L"a") && (wchar_t)-1 > 0 && L'\xffffffff' > 0 && ws[1] == 0xfffffff0u && sizeof ws == 12);
    OK("WCHAR_MAX", WCHAR_MAX == (wchar_t)-1 && WCHAR_MIN == 0);
    struct b1 a = f1(); struct b2 b = f2(); struct b3 c = f3(); struct h1 h = fh(); volatile int v = 5; int (*volatile fp)(int) = plus1; int i; uint64_t s;
    OK("1 byte", a.c[0] == 2 && f1().c[0] == 2); OK("2 bytes", b.c[0] == 3 && b.c[1] == 4);
    OK("3 bytes", c.c[0] == 5 && c.c[1] == 6 && c.c[2] == 7 && f3().c[2] == 7); OK("short and char", h.h == -2 && h.c == 3);
    OK("vla", vla(20) == 1710); OK("sp", !spbad); OK("vla subtraction", vsub(4) == 9);
    { static al16 x = { 11, 12 }; al8 y = { 13, 14 }; long long w = 1; w = w * 7 + 11; w = w * 7 + 12; w = w * 7 + 2; w = w * 7 + 13; w = w * 7 + 14; w = w * 7 + 15; OK("aligned va_arg", vs(1, 1, x, 2, y, 15LL, 3.0) == w + 3); }
    s = 0; for (i = 0; i < 50; i++) s = s * 31 + carry(0xffffffffull * i + 3, 0x80000001ull * (i ^ 5), i, i - 7, i * 3, ~i);
    printf("%016llx\n", (unsigned long long)s);
    OK("= and ==", assign(3, 4) == 14 && assign(3, 0) == 10); OK("back", back(9) == 3); i = far(2, &v); printf("%d %d\n", i, v);
    OK("addends", addends()); OK("pointer", fp(4) == 5 && fp == plus1 && ((uintptr_t)fp & 1) == IS_THUMB); OK("frame", bigframe(9) == 30); OK("weak", !weak_there());
    if (v == 12345) ((void (*)(void))0x20001)(), (*(int (**)(int))0x40000000)(1);
    printf(bad ? "%d wrong\n" : "right\n", bad); return bad != 0;
}
