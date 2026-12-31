/* The third expression of a 'for', which is compiled behind the body: what it
   may contain, what the body may see of it and it of the body, and what
   'continue', 'break' and 'goto' do. */
#include <stdio.h>
#define STEP(x) (x)++, STEP2(x)
#define STEP2(x) ((void)0)
#define EACH(i, n) for (int i = 0; i < (n); i++)
struct node { struct node *next; int v; };
enum { X = 1 };
static int calls;
static int f(int a) { calls++; return a + 1; }
static int first(int n)
{
    for (int i = 0; ; i++)
        if (i * i > n)
            return i;
}
int main(void)
{
    struct node c = { 0, 3 }, b = { &c, 2 }, a = { &b, 1 };
    int i, j, n, s;

    for (void *p = &a; p; p = ((struct node *)p)->next)
        printf("%d ", ((struct node *)p)->v);
    for (i = 0; i < 9; STEP(i)) {
        if (i == 2)
            continue;
        if (i == 5)
            break;
        printf("%d ", i);
    }
    printf("%d\n", i);
    /* nothing but the third; nothing at all */
    for (i = 0; ; i += 2) {
        if (i > 7)
            goto out;
    }
out:
    for (;;) { i++; if (i > 11) break; }
    printf("%d %d\n", i, first(50));
    /* commas, calls, parentheses, strings, statement expressions */
    for (i = j = 0, s = 0; i < 6; i = f(i), j += (i, (i + 1)) * 2, s += ")"[0] + ';')
        s ^= j;
    printf("%d %d %d %d\n", i, j, s, calls);
    for (i = 0, s = 0; i < 5; ({ int k = i; for (int q = 0; q < 2; q++) k += q; i = k; }))
        s = s * 10 + i;
    printf("%d %d\n", i, s);
    /* the third declares: the body sees it */
    for (i = 0, s = 0; i < 8; i += sizeof(struct t { char x[2]; })) {
        struct t v = { { 4, 5 } };
        s += v.x[1];
    }
    for (i = 0; i < 3; i += sizeof(enum { Y = 7 }) / sizeof(int))
        s += Y;
    printf("%d\n", s);
    /* a body without braces declares: the third doesn't see it */
    for (i = 0, s = 0; i < 4; i += X)
        s += sizeof(enum { X = 2 }) / sizeof(int) * X;
    printf("%d %d\n", i, s);
    /* a declaration in the body hides the loop's */
    for (int k = 0; k < 3; k++) { int k = 9; s += k; }
    /* loops in loops and in macros, lines, switch, dead code */
    EACH(p, 3) EACH(q, 3) { if (q == 1) continue; s += p * q; }
    for (i = 0, n = 0; i < 3; i++,
         n += __LINE__)
        ;
    printf("%d %d %d\n", s, i, n / __LINE__);
    for (i = 0; i < 6; i++) {
        switch (i) { case 1: continue; case 3: s++; case 4: break; default: s += 10; }
        s += 100;
    }
    for (i = 0; 0; i++)
        s = 0;
    for (i = 0; i < 3; i++) {
        int v[i + 1];
        v[i] = i;
        if (i == 1)
            continue;
        s += v[i] + sizeof v;
    }
    if (s) goto in;
    for (i = 0; 0; s++) {
in:     s += 1000;
    }
    printf("%d\n", s);
#ifdef __OPTIMIZE__
    printf("moved\n");
#endif
    return 0;
}
