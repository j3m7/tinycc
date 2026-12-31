/* Leaving a scope with arrays of variable length and with cleanup functions: these still see the arrays, a goto cleans up
   only what was declared before it, a value from the scope survives, and the memory comes back. (A goto to a computed
   address gives none back, as in GCC.) */
#include <stdio.h>
int gk = 5; static int log_[16], nl;
struct h { int *p; int id; };
static void done(struct h *h) { volatile int pad[12]; int i; for (i = 0; i < 12; i++) pad[i] = -1; log_[nl++] = h->id * 1000 + (h->p ? *h->p : 0); }
#define H __attribute__((cleanup(done))) struct h
static int a(int n) { { int v[n]; H x = { &v[n - 1], 1 }; v[n - 1] = 77; if (n > 100) return 1; } return 0; }
static int b(int n, int c) { { int v[n]; H x = { &v[n - 1], 2 }; v[n - 1] = 78; if (c) goto out; nl += 0; } return 0; out: return 5; }
static int c(int n, int c) { { H x = { 0, 3 }; if (c) goto out; H y = { 0, 4 }; log_[nl++] = 9; } out: return n; }
static int d(int n) { int i = 0; again: { int v[n]; H x = { &v[n - 1], 5 }; v[n - 1] = 79; if (++i < 3) goto again; } return i; }
static int e(int n) { return ({ int v[n]; v[n - 1] = 80; v[n - 1]; }) + done, 0; }
static int id(int a, int b) { volatile int pad[12]; int i; for (i = 0; i < 12; i++) pad[i] = -1; return a * 1000 + b; }
struct s { int a[5]; };
static int f(int n) { struct s s; int r = id(({ int v[n]; v[n - 1] = 81; v[n - 1]; }), id(0, 7)); s = ({ struct s v[n]; v[n - 1].a[4] = 82; v[n - 1]; }); return r * 100 + s.a[4]; }
static long g(int n) { int i = 0; char *lo = (char *)__builtin_frame_address(0); long most = 0; again: { char v[n * 100]; v[0] = i; if (lo - v > most) most = lo - v; if (++i < 200) goto again; } return most < 3000; }
static long h(int n) { int i = 0; char *lo = (char *)__builtin_frame_address(0); long most = 0; static void *t[] = { &&again, &&out }; again: { char v[n * 100]; v[0] = i; if (lo - v > most) most = lo - v; i++; goto *t[i >= 50]; } out: return most < 3000; }
static long k(int n) { int i = 0; char *lo = (char *)__builtin_frame_address(0); long most = 0; for (i = 0; i < 100; i++) { char v[n * 40]; v[0] = i; { char w[n * 40]; w[0] = i; if (lo - w > most) most = lo - w; if (i & 1) goto next; } v[1] = 1; next: ; } for (i = 0; i < 100; i++) { { char v[n * 40]; { char w[n * 40]; w[0] = v[0] = i; if (lo - w > most) most = lo - w; if (i & 1) goto n2; } } n2: ; } return most < 3000; }
int main(void) { int i; a(gk); b(gk, 0); b(gk, 1); c(gk, 0); c(gk, 1); d(gk); for (i = 0; i < nl; i++) printf("%d ", log_[i]); printf("| %d | %ld %ld %ld\n", f(gk), g(gk), h(gk), k(gk)); return 0; }
