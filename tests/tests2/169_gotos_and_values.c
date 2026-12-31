/* Gotos to one label from a block with an array of variable length and from one without, in every order; values of statement
   expressions that a goto may leave; alloca() in the scope of such an array */
#include <stdio.h>
#include <string.h>
#ifdef __TINYC__
void *alloca(__SIZE_TYPE__);
#else
#include <alloca.h>
#endif
static int f(int n, int c) { int r = 0; if (c == 1) goto out; { int a[n]; a[0] = c; if (c == 2) goto out; r += a[0]; } r += 100; out: return r; }
static int g(int n, int c) { int r = 0; { int a[n]; a[0] = c; if (c == 2) goto out; r += a[0]; } if (c == 1) goto out; r += 100; out: return r; }
static int calls;
static void done(int *p) { volatile int pad[8]; int i; for (i = 0; i < 8; i++) pad[i] = -1; calls += *p; }
#define D __attribute__((cleanup(done)))
static int h(int n, int c) { int r = 1; if (c == 1) goto out; { D int x = 10; if (c == 2) goto out; r += x; } if (c == 3) goto out; { int a[n]; D int y = 20; a[n - 1] = 5; if (c == 4) goto out; r += a[n - 1]; } r += 100; out: return r; }
static int mul(int a, int b) { return a * 10 + b; }
static int e1(int n, int c) { int v = 7; int r = mul(v + n, ({ D int x = 3; int a[n]; a[0] = 4; if (c) goto out; a[0] + x; })); return r; out: return -1; }
static int e2(int n, int c) { int v = 7; return v * n < ({ D int x = 3; if (c) goto out; x + 40; }) ? 5 : 6; out: return -2; }
static int e3(int n, int c) { return ({ int a[n]; D int x = 1; a[n - 1] = 9; if (c) goto out; a[n - 1] > x; }) + 2; out: return -3; }
static double e4(int n, int c) { double d = n + 0.5; return d * ({ double a[n]; D int x = 1; a[n - 1] = 1.5; if (c) goto out; a[n - 1]; }); out: return -4; }
struct B { int a : 5; unsigned b : 3; unsigned long long l : 34; };
static int b1(int n) { return ({ struct B v[n]; v[n - 1].b = 2; v[n - 1].b; }) - 4 < 0; }
static int b2(int n) { return ({ struct B v[n]; v[n - 1].a = -3; v[n - 1].a; }) < 0; }
static int al(int n, int c) {
    int i, bad = 0; char *p, *q = 0;
    {
        char v[n]; memset(v, 1, n);
        p = alloca(40); memset(p, 2, 40);
        if (c) { q = alloca(24); memset(q, 3, 24); }
        if (c == 5) goto on;
        v[0] = 1;
    on: ;
        { char w[n * 3]; memset(w, 4, sizeof w); if (c == 2) goto next; w[0] = 5; }
    next:
        mul(1, 2); { char x[64]; memset(x, 6, sizeof x); bad += x[0] != 6; } { char y[n]; memset(y, 7, n); }
        for (i = 0; i < n; i++) bad += v[i] != 1;
        for (i = 0; i < 40; i++) bad += p[i] != 2;
        if (c) for (i = 0; i < 24; i++) bad += q[i] != 3;
    }
    return bad;
}
static int back(int n) { int i = 0, bad = 0; char *lo = 0; { int a[n]; a[0] = 1; again: ; { int b[n * 20]; b[0] = 2; if (!lo) lo = (char *)b; bad += (char *)b != lo; bad += a[0] != 1; if (++i < 50) goto again; } } return bad; }
static int back2(int n) { int i = 0, bad = 0; char *lo = 0; int a[n]; a[0] = 1; again: ; int b[n * 20]; b[0] = 2; if (!lo) lo = (char *)b; bad += (char *)b != lo; bad += a[0] != 1; if (++i < 50) goto again; return bad; }
/* what is assigned to is not in the statement expression, so it isn't put aside with its value */
static int gl = 1;
static void spoil(int *p) { *p = 77; }
#define S __attribute__((cleanup(spoil)))
static int as(int n, int c) {
    int r = 1, i, a[3] = { 1, 2, 3 }, *p = a;
    r += ({ S int x = 5; x; }); gl = ({ S int y = 6; y; }); a[n - 3] += ({ { S int z = 1; } 5; }); *p = ({ S int q = 9; q; });
    r *= 2 + ({ { S int z = 1; } 1; }); r += ({ int v[n]; v[1] = 2; if (c) goto out; v[1]; });
    for (i = 0; i < 4; i++) r += (i + 1) * ({ int v[n]; v[0] = i; if (c == i) continue; v[0] + 1; });
    return r * 1000 + gl * 100 + a[1] * 10 + a[0]; out: return -r;
}
int main(void) {
    int c;
    for (c = 0; c < 5; c++) printf("%d %d %d\n", f(4, c), g(4, c), h(4, c));
    printf("%d\n", calls); printf("%d %d\n", e1(4, 0), e1(4, 1)); printf("%d %d %d\n", e2(4, 0), e2(9, 0), e2(4, 1)); printf("%d %d %.2f %.2f\n", e3(4, 0), e3(4, 1), e4(4, 0), e4(4, 1)); printf("%d\n", calls);
    printf("%d %d | %d %d %d %d | %d %d\n", b1(3), b2(3), al(30, 0), al(30, 1), al(30, 2), al(30, 5), back(3), back2(3));
    printf("%d %d", as(4, 0), as(4, 1)); printf(" %d\n", gl);
    return 0;
}
