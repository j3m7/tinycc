/* Floats in packed structures, by every way to them: the FPU faults on an
   address that is no multiple of 4. */
#include <stdio.h>
#pragma pack(1)
struct s { char c; float f; double d; float a[3]; double e[2]; }; struct t { char c; struct s s[2]; };
#pragma pack()
static struct s g = { 1, 2.5f, 3.5, { 4, 5, 6 }, { 7, 8 } }; static struct t h;
static int one(void) { return 1; } static float id(float f) { return f; } static double idd(double d) { return d; }
static double viap(struct s *p, int i) { p->a[one()] += 1; p->e[one()] -= 1; p->f++; --p->d; return p->a[one()] * p->a[i] + p->e[one()] + id(p->a[i + one()]) + idd(p->e[i]) + p->f + p->d; }
static double nest(struct t *p, int i) { p->s[one()] = g; p->s[i].a[one()] = p->s[one()].f; return p->s[i].a[one()] + p->s[one()].e[i]; }
static double local(int i) { struct s l = { 1, 1.5f, 2.5, { i, i + 1, i + 2 }, { i * 2, i * 3 } }, m = l; struct t n = { 0, { l, m } }; float *q; double *r;
    m.f = l.a[2] + n.s[i].a[i]; m.d = m.f * n.s[1].e[one()]; q = &m.f; r = &m.d; return m.f + m.d + *q + *r + n.s[i].f; }
static float tern(struct s *p, int i) { return (i ? p->a[1] : p->f) + (i, p->a[2]) + (p->f = p->a[i]) + (float)p->d; }
int main(void) { printf("%g\n", viap(&g, 0)); printf("%g\n", nest(&h, 1)); printf("%g\n", local(1)); printf("%g\n", tern(&g, 1)); printf("%g\n", tern(&h.s[1], 0)); printf("%g %g %g %g\n", g.f, g.d, g.a[1], g.e[1]); return 0; }
