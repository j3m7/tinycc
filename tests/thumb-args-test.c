/* Alignment of arguments, AAPCS32 5.9 and 6.5: by the natural alignment. In two
   files, the called functions with -DCALLEE: each by another compiler. */
#include <stdarg.h>
#include <stdio.h>
typedef struct { int a, b; } __attribute__((aligned(8))) A; typedef struct { int a __attribute__((aligned(8))); int b; } B; typedef struct { A a; } C;
typedef int I8 __attribute__((aligned(8))); typedef struct { long long a; } __attribute__((packed)) P; typedef long long L4 __attribute__((aligned(4)));
typedef union { long long a; int b[3]; } U; typedef struct { long long x; int y; } __attribute__((aligned(16))) S; typedef struct { L4 a; } M; typedef struct { char c[16] __attribute__((aligned(16))); } Q;
#define EACH(X) X(A,a,.a=i,.b=i+1) X(B,a,.a=i,.b=i+1) X(C,a.a,.a={i,i+1}) X(P,a,.a=i) X(U,a,.a=i) X(S,x,.x=i,.y=i+1) X(M,a,.a=i) X(Q,c[0],.c={i})
#define F(T,m,...) int T##_f(int p, T a, int q, T b, int r); int T##_v(int p, ...);
EACH(F) int I_f(int p, I8 a, int q, L4 b, int r); int I_v(int p, ...);
#ifdef CALLEE
#undef F
#define F(T,m,...) int T##_f(int p, T a, int q, T b, int r) { return p + 10*(int)a.m + 100*q + 1000*(int)b.m + 10000*r; } \
 int T##_v(int p, ...) { va_list l; va_start(l,p); static T a, b; int q; a = va_arg(l,T); q = va_arg(l,int); b = va_arg(l,T); int r = va_arg(l,int); return p + 10*(int)a.m + 100*q + 1000*(int)b.m + 10000*r; }
EACH(F)
int I_f(int p, I8 a, int q, L4 b, int r) { return p+10*a+100*q+1000*(int)b+10000*r; }
int I_v(int p, ...) { va_list l; va_start(l,p); int a = va_arg(l,I8); int q = va_arg(l,int); L4 b = va_arg(l,L4); int r = va_arg(l,int); return p+10*a+100*q+1000*(int)b+10000*r; }
#else
int bad; void t(const char *n, int v) { if (v != 54321) bad++, printf("%s %d\n", n, v); }
int main(void) {
#undef F
#define F(T,m,...) { enum { i = 2 }; static T a = { __VA_ARGS__ }; { enum { i = 4 }; static T b = { __VA_ARGS__ }; t(#T "_f", T##_f(1,a,3,b,5)); t(#T "_v", T##_v(1,a,3,b,5)); } }
EACH(F) { I8 a = 2; L4 b = 4; t("I_f", I_f(1,a,3,b,5)); t("I_v", I_v(1,a,3,b,5)); } printf("%d bad\n", bad); return 0; }
#endif
