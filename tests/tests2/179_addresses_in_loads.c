/* A load or store can have an index or an offset in it: here they are of every
   type, near and far, and things happen between the address and its use. */
#include <stdio.h>

struct in { short p; long long w; double d; };
struct s {
    signed char c; short h; int i; long long l; float f; double d; _Bool b;
    unsigned char uc; unsigned short uh; int a[5]; struct in in[3];
    int bit : 5; struct s *next;
    char far[4000]; int at4; long long l4; double d4; int last;
};
static struct s S[2];
static int g[16];
static int calls;

static int next(int *p) { calls++; *p += 1; return *p & 7; }

static int ints(int *p, unsigned char *b, short *h, signed char *c, int i, int j)
{
    p[i] = p[j] + b[i] - h[j] + c[i];
    b[i + 1] = p[i - 1];
    h[-i + 4] = (c + 8)[-j];
    c[j] -= 200;
    p[i]++;
    --p[j];
    p[i] <<= 2;
    p[i] += p[j]--;
    p[i] += c[j]++;
    return p[i] + p[j] + b[i + 1] + h[-i + 4] + c[j];
}

static int wide(long long *l, double *d, float *f, _Bool *b, int i, int j)
{
    l[i] += l[j] * 3;
    l[i + 1]++;
    d[i] = d[j] + f[i];
    f[j] *= 2;
    b[i] = l[j] & 1;
    b[j] = !b[i];
    return (int)(l[i] + l[i + 1]) + (int)(d[i] + f[j]) + b[i] * 2 + b[j];
}

static int members(struct s *s, int i)
{
    s->c = -3, s->h = s->c * 100, s->i = s->h + 7, s->l = (long long)s->i << 33;
    s->f = 1.5f, s->d = s->f * 2, s->b = s->i, s->uc = 300, s->uh = -1;
    s->a[i] = s->uh, s->a[i + 1] = s->a[i] >> 3;
    s->in[i].w = s->l + 1, s->in[i].d = s->d / 4, s->in[i].p = s->in[i].w;
    s->bit = i - 9, s->bit++;
    s->at4 = 11, s->l4 = -5, s->d4 = 2.25, s->last = s->at4 * 3;
    s->at4++, s->l4--, s->d4 += 1;
    s->next->i = s->next->next->i + 1;
    return s->i + (int)(s->l >> 32) + (int)(s->d * 2) + s->b + s->uc + s->a[i + 1]
        + (int)(s->in[i].w >> 31) + (int)(s->in[i].d * 8) + s->in[i].p + s->bit
        + s->at4 + (int)s->l4 + (int)(s->d4 * 4) + s->last + S[1].i;
}

/* the second value or a call stands between an address and its use */
static int between(int *p, int i, int j)
{
    int k = 2, *q;

    p[i] = next(&k);
    p[j] = p[j] + next(&k) * p[3];
    p[j] += p[next(&k)];
    p[i] = i > j ? p[j] : p[k];
    q = &p[i + 1];
    *q = p[i] + (i && j);
    p[i++] = j;
    p[j] = ({ int old = p[j], n = (j + 1) & 7; old + p[n]; });
    return p[i] + p[j] + *q + *&p[k & 3] + k + (&p[1])[i];
}

static int shifted(int i, int j, unsigned u)
{
    return (i << 2) + j + (j + i * 8) * 3 + (i * 16 + j) + (int)((u >> 2) + i)
        + ((i << 1) + (j << 3)) + (i * 4 - j) + ((i + 1) * 2 + 5) + (j - 300 + i * 4);
}

/* the address is used later too */
static int kept(struct s *s, int *p, int i)
{
    int *a = p + i, *b = &s->a[i], r = *a + *b;

    r = r * 10 + a[1] + b[1];
    a += 2;
    r = r * 10 + *a++;
    r = r * 10 + *--b;
    return r * 10 + (int)(a - p) + (int)(b - s->a);
}

/* far from the frame pointer */
static int bigframe(int *p, int i, int j)
{
    char x[5000];

    x[i] = 1, x[4999] = 2;
    p[i] = next(&p[j]) + x[i] + x[4999];
    p[i + j] = next(p) ? p[i] * 2 : p[j];
    return p[i + j] + p[j] + x[i];
}

static int volatiles(volatile int *p, volatile struct s *s, int i)
{
    p[i + 1];
    p[i] = p[i + 1];
    s->i++;
    return p[i] + s->i + s->a[i];
}

/* the variable of an open address is gone, and the next one has its register */
static int scopes(int *p, int n)
{
    *({ int *q = p + n, k = n + 1; q + k; }) = ({ int z = 50, y = z + n; y * z; });
    return *({ int *q = p + n; q + 2; }) + ({ int z = n * 7, y = z + 1; z ^ y; })
        + ({ int t = n + 3; t * 1; }) * ({ int z = n + 40, y = z * 2; z + y; });
}

int main(void)
{
    static unsigned char b[16]; static short h[16]; static signed char c[16];
    static long long l[16]; static double d[16]; static float f[16]; static _Bool o[16];
    int i, sum = 0;

    for (i = 0; i < 16; i++)
        g[i] = i * 5, b[i] = i * 20, h[i] = i * -300, c[i] = i * 9, l[i] = i * 77777777777ll, d[i] = i / 2.0, f[i] = i;
    S[0].next = S + 1, S[1].next = S, S[1].i = 40;
    for (i = 1; i < 4; i++) {
        printf("%d\n", ints(g, b, h, c, i, i + 2));
        printf("%d\n", wide(l, d, f, o, i, i * 2));
    }
    printf("%d\n", members(S, 1));
    printf("%d\n", members(S + 1, 2));
    printf("%d\n", between(g, 1, 4));
    printf("%d\n", between(g + 2, 5, 3));
    printf("%d %d\n", shifted(3, 7, 1000), shifted(-5, 11, -1u));
    printf("%d\n", kept(S, g, 2));
    printf("%d\n", bigframe(g, 3, 6));
    printf("%d\n", volatiles(g, S, 2));
    printf("%d\n", scopes(g, 2));
    for (i = 0; i < 16; i++)
        sum = sum * 3 + g[i] + b[i] + h[i] + c[i] + (int)l[i] + (int)d[i] + (int)f[i] + o[i];
    printf("%d %d\n", sum, calls);
    return 0;
}
