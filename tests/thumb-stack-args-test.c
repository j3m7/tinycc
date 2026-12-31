/* Arguments on the stack in many shapes, each function by GCC or by us (-DCALLEE) */
#include <stdio.h>
#include <string.h>
typedef struct { char c[1]; } S1; typedef struct { int a; } S4; typedef struct { char c[7]; } S7; typedef struct { long long a; int b; } S16; typedef struct { int a[5]; } S20; typedef struct { char c[100]; } S100; typedef struct { double d; float f; } SD;
#define P(n) unsigned n
#define L(X) X(1,S1 a,S1 b,S1 c,S1 d,S1 e) X(2,S4 a,S7 b,S16 c,int d,S1 e) X(3,S7 a,S20 b,long long c,S4 d,char e) X(4,int a,S20 b,S4 c,float d,S16 e) X(5,S20 a,S1 b,S100 c,double d,S7 e) X(6,char a,S7 b,S7 c,S7 d,S7 e) X(7,S16 a,S20 b,S20 c,S20 d,float e) X(8,float a,double b,S1 c,float d,double e) X(9,S100 a,S100 b,char c,long long d,S1 e) X(10,int a,int b,int c,S20 d,S16 e) X(11,int a,int b,int c,SD d,SD e) X(12,long long a,S1 b,S16 c,S4 d,short e)
unsigned sum(unsigned h, void *p, int n); 
#define D(i,a,b,c,d,e) unsigned f##i(a,b,c,d,e);
L(D)
#ifdef CALLEE
unsigned sum(unsigned h, void *p, int n) { unsigned char *c = p; while (n--) h = (h ^ *c++) * 16777619u; return h; }
#define F(i,A,B,C,D,E) unsigned f##i(A,B,C,D,E) { unsigned h = i; h = sum(h,&a,sizeof a); h = sum(h,&b,sizeof b); h = sum(h,&c,sizeof c); h = sum(h,&d,sizeof d); return sum(h,&e,sizeof e); }
L(F)
#else
static unsigned char pat[200]; static int bad;
#define V(x) A##x
#define F(i,A,B,C,D,E) { union { struct { A; } v; } ua; union { struct { B; } v; } ub; union { struct { C; } v; } uc; union { struct { D; } v; } ud; union { struct { E; } v; } ue; unsigned h = i; \
 memcpy(&ua, pat+1, sizeof ua); memcpy(&ub, pat+20, sizeof ub); memcpy(&uc, pat+40, sizeof uc); memcpy(&ud, pat+63, sizeof ud); memcpy(&ue, pat+77, sizeof ue); \
 h = sum(h,&ua.v.a,sizeof ua.v.a); h = sum(h,&ub.v.b,sizeof ub.v.b); h = sum(h,&uc.v.c,sizeof uc.v.c); h = sum(h,&ud.v.d,sizeof ud.v.d); h = sum(h,&ue.v.e,sizeof ue.v.e); \
 if (f##i(ua.v.a,ub.v.b,uc.v.c,ud.v.d,ue.v.e) != h) bad++, printf("wrong: %d\n", i); }
int main(void) { int i; for (i = 0; i < 200; i++) pat[i] = i * 37 % 101 + 7; L(F) printf("%d bad\n", bad); return 0; }
#endif
