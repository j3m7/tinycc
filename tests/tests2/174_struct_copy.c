/* Structures of all small sizes are copied: exactly their bytes, from and to
   any address, onto themselves, and with other values waiting meanwhile. */
#include <stdio.h>
#include <string.h>

static unsigned sum;
static int wrong;

static void check(const char *what, int n, int ok)
{
    if (!ok && wrong++ < 20)
        printf("%s, %d bytes: wrong\n", what, n);
}

static void fill(void *p, int n, int seed)
{
    unsigned char *c = p;
    while (n--)
        *c++ = seed = seed * 13 + 7;
}

static int all(const unsigned char *p, int n, int v)
{
    while (n--)
        if (*p++ != v)
            return 0;
    return 1;
}

static int add(int a, int b, int c, int d, int e) { return a + 2 * b + 3 * c + 4 * d + 5 * e; }

/* 'pack' makes its address any, also for a compiler that uses alignment */
#pragma pack(push, 1)
#define SIZE(n) \
struct S##n { unsigned char c[n]; }; \
struct P##n { char before; struct S##n s; char after; }; \
static struct S##n ga##n, gb##n; \
static struct S##n give##n(struct S##n s, int k, struct S##n t) { return k ? s : t; } \
static void test##n(void) \
{ \
    unsigned char from[n + 24], to[n + 24]; \
    struct S##n a, b, c, *p, *q; struct P##n x, y; volatile struct S##n v; \
    int i, j, k = n, r; \
    for (i = 0; i < 8; i++) for (j = 0; j < 8; j++) { \
        fill(from, sizeof from, i + j); memset(to, 0xa5, sizeof to); \
        p = (struct S##n *)(from + 8 + i), q = (struct S##n *)(to + 8 + j); \
        *q = *p; \
        check("by pointers", n, !memcmp(q, p, n) && all(to, 8 + j, 0xa5) && all(to + 8 + j + n, 16 - j, 0xa5)); \
        memset(to, 0x5a, sizeof to); a = *p, *q = a; \
        check("through the frame", n, !memcmp(q, p, n) && all(to, 8 + j, 0x5a) && all(to + 8 + j + n, 16 - j, 0x5a)); \
    } \
    fill(&a, n, 3); b = a; b = *&b; p = &b; *p = b; check("onto itself", n, !memcmp(&a, &b, n)); \
    memset(&x, 1, sizeof x); x.s = a; y = x; \
    check("a member", n, !memcmp(&y.s, &a, n) && x.before == 1 && x.after == 1 && y.before == 1 && y.after == 1); \
    ga##n = a; gb##n = ga##n; c = b = gb##n; check("in a row", n, !memcmp(&c, &a, n) && !memcmp(&b, &a, n)); \
    v = a; b = *(struct S##n *)&v; check("volatile", n, !memcmp(&b, &a, n)); \
    fill(&c, n, 9); b = give##n(a, 1, c); check("first argument", n, !memcmp(&b, &a, n)); \
    b = give##n(a, 0, c); check("last argument", n, !memcmp(&b, &c, n)); \
    b = k > 0 ? a : c; check("?:", n, !memcmp(&b, &a, n)); \
    b = ({ c; }); check("({ })", n, !memcmp(&b, &c, n)); \
    /* values in registers, a comparison and a condition wait for the copy */ \
    p = &b, q = &a; \
    r = add(k + 1, k * 2, k - 3, (*p = *q).c[0], k ^ 5); \
    check("among arguments", n, r == add(n + 1, n * 2, n - 3, a.c[0], n ^ 5) && !memcmp(&b, &a, n)); \
    r = (k + 1) * ((k + 2) * ((k + 3) * ((k + 4) + (*p = c, 1)) + (k ^ 6)) + (*p = a, k)); \
    check("in a sum", n, r == (n + 1) * ((n + 2) * ((n + 3) * (n + 5) + (n ^ 6)) + n) && !memcmp(&b, &a, n)); \
    r = (k < 100) + ((*p = c).c[n - 1] == c.c[n - 1]) + (k > 0 && (*p = *q, k)); \
    check("beside comparisons", n, r == 3 && !memcmp(&b, &a, n)); \
    for (i = 0; i < n; i++) sum = sum * 31 + b.c[i]; \
}
#define EACH(X) X(1) X(2) X(3) X(4) X(5) X(6) X(7) X(8) X(9) X(10) X(11) X(12) X(13) X(14) X(15) X(16) X(17) X(18) X(19) X(20) \
    X(21) X(22) X(23) X(24) X(25) X(26) X(27) X(28) X(29) X(30) X(31) X(32) X(33) X(34) X(35) X(36) X(40) X(63) X(64)
EACH(SIZE)
#pragma pack(pop)

struct W { int a; short b; char c; long long d; double e; };

/* places in the frame that a short offset doesn't reach, and just does */
#define FAR(n) \
static int far##n(int k) \
{ \
    struct W a; char gap[n]; struct W b, c; int r; \
    a.a = k, a.b = 2, a.c = 3, a.d = 4LL << 33, a.e = 5.5; gap[0] = k, gap[n - 1] = 7; \
    b = a, c = b, a.a = 0, a = c; \
    r = a.a + a.b + a.c + (int)(a.d >> 33) + (a.e == 5.5) + gap[n - 1] + gap[0]; \
    return r == 2 * k + 17; \
}
FAR(4) FAR(60) FAR(120) FAR(200) FAR(240) FAR(260) FAR(300) FAR(4000) FAR(4090) FAR(5000)

int main(void)
{
#define RUN(n) test##n();
    EACH(RUN)
#define F(n) check("far away", n, far##n(11));
    F(4) F(60) F(120) F(200) F(240) F(260) F(300) F(4000) F(4090) F(5000)
    printf("%u, %d wrong\n", sum, wrong);
    return 0;
}
