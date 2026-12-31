/* The value of ++, --, = and the rest on a bit-field narrower than int is an
   int, as the bit-field itself would be (C11 6.3.1.1p2): with a negative
   operand, widened, divided, shifted. Values that a cleanup changes behind
   them. Float parameters of old-style definitions. alloca() beside arrays of
   variable length. */
#include <stdio.h>
#include <string.h>

volatile int m = -10, two = 2;

#define USE(x) \
    n = v, p->f = v, printf(" %d", ((x) < m) + 2 * (((x) - 90) < 0)), \
    p->f = v, printf(" %lld", (long long)((x) + m)), \
    p->f = v, printf(" %d", (int)(((x) + m) / 3)), \
    p->f = v, printf(" %d", (int)(((x) + m) >> 1)), \
    p->f = v, printf(" %g", (double)((x) + m)), \
    p->f = v, printf(" %lld", (long long)(x))

#define TEST(name, type, width) \
static void name(int v) \
{ \
    struct { int a : 3; type f : width; int z : 5; } s, *p = &s; \
    int n; \
    s.a = 1, s.z = -7; \
    printf(#type ":" #width " %d\n  ", v); \
    USE(s.f); USE(s.f++); USE(p->f--); printf("\n  "); \
    USE(++s.f); USE(--p->f); USE(s.f = 5); printf("\n  "); \
    USE(s.f += 3); USE(s.f -= 3); USE(s.f ^= 1); printf("\n  "); \
    USE(({ s.f++; })); USE(({ int a[two]; a[0] = 1; s.f; })); \
    USE((n, s.f--)); \
    printf("\n  %d %d\n", s.a, s.z); \
}
TEST(uc3, unsigned char, 3)
TEST(sc3, signed char, 3)
TEST(us9, unsigned short, 9)
TEST(ss9, short, 9)
TEST(b1, _Bool, 1)
TEST(u5, unsigned, 5)
TEST(i5, int, 5)
TEST(ul5, unsigned long, 5)

static int shared;
static void unlock(int *g) { shared = 0; }
static int *get(void) { shared = 5; return &shared; }
struct P { int x, y[3]; double d; unsigned char b : 3; } ps;
static struct P *getp(void)
{
    ps.x = 7, ps.y[2] = 9, ps.d = 1.5, ps.b = 6;
    return &ps;
}
static void wipe(int *g) { memset(&ps, 0, sizeof ps); }
#define WITH(f) __attribute__((cleanup(f))) int g = 0

static void cleanups(void)
{
    struct P s;
    int r = ({ WITH(unlock); *get(); });
    printf("%d %d", r, shared);
    r = 1;
    r += ({ WITH(unlock); int q = r; *get() + q; });
    printf(" %d", r);
    r = ({ WITH(wipe); getp()->x; });
    printf(" %d %d", r, ps.x);
    printf(" %d", ({ WITH(wipe); getp()->y[2]; }) + 1);
    printf(" %d", ({ WITH(wipe); getp()->b; }) - 10 < 0);
    printf(" %g", ({ WITH(wipe); getp()->d; }) * 2);
    s = ({ WITH(wipe); *getp(); });
    printf(" %d %d %g %d\n", s.x, s.y[2], s.d, s.b);
}

static int k1(a, f, b) int a; float f; int b;
{
    float *p = &f;
    f += 1;
    return a + (int)*p * 10 + b * 100 + (int)sizeof f * 1000;
}
static double k2(a, d, f, g, h) char a; double d; const float f; float g; short h;
{
    const float *q = &f;
    return a + d + *q * 100 + g * 1000 + h;
}

static void eat(int n)
{
    char b[200];
    memset(b, 'x', sizeof b);
    if (n)
        eat(n - 1);
}

static void hold(int n)
{
    char *p, *q, *r;
    int i;
    {
        int a[n];
        a[0] = 1;
        p = __builtin_alloca(64);
        strcpy(p, "still here");
        {
            int b[n];
            b[0] = 2;
            q = __builtin_alloca(32);
            strcpy(q, "inner");
            if (n > 2)
                goto out;
        }
    }
out:
    for (i = 0; i < 3; i++) {
        int d[n + i];
        d[0] = i;
        if (i == 1) {
            r = __builtin_alloca(16);
            strcpy(r, "loop");
            continue;
        }
        if (i == 2)
            break;
    }
    eat(3);
    printf("%s, %s, %s\n", p, q, r);
}

int main(void)
{
    int v;
    for (v = -1; v < 3; v++) {
        uc3(v), sc3(v), us9(v), ss9(v), b1(v), u5(v), i5(v), ul5(v);
    }
    cleanups();
    printf("%d %g\n", k1(1, 2.5f, 3), k2('A', 0.5, 1.25f, 2.5f, -3));
    hold(2);
    hold(5);
    return 0;
}
