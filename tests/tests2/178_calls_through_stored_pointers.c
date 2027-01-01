/* The function's address is read from memory, and a structure passed by value
   goes to the registers where the way to that address was. */
#include <stdio.h>

struct one { int a; };
struct two { int a, b; };
struct five { int a[5]; };
struct ops {
    int pad;
    int (*one)(struct one);
    int (*two)(struct two, int);
    int (*three)(int, struct one);
    int (*five)(struct five, int);
    double (*real)(struct two, double);
};
static int f1(struct one x) { return x.a + 1; }
static int f2(struct two x, int n) { return x.a + 10 * x.b + 100 * n; }
static int f3(int n, struct one x) { return n * 10 + x.a; }
static int f5(struct five x, int n) { return x.a[0] + x.a[3] * 10 + x.a[4] * 100 + n * 1000; }
static double fr(struct two x, double d) { return x.a - x.b + d; }
static int f4(struct one x, int a, int b, int c) { return x.a * 1000 + a * 100 + b * 10 + c; }

typedef int four(struct one, int, int, int);
static int (*table[2])(struct one) = { f1, f1 };

static int member(struct ops *o, struct one v) { return o->one(v); }
static int member2(struct ops *o, struct two w) { return o->two(w, 7); }
static int member3(struct ops *o, struct one v) { return o->three(7, v); }
static int member5(struct ops *o, struct five w) { return o->five(w, 7); }
static int real(struct ops *o, struct two w) { return o->real(w, 0.5) * 2; }
static int element(int i, struct one v) { return table[i](v); }
static int pointer(four **p, struct one v) { return (*p)(v, 1, 2, 3); }
static int nested(struct ops *o, struct one v, struct two w)
{
    struct one x = { o->two(w, o->one(v)) };
    return o->one(x) + o->two(w, o->three(o->one(v), x));
}

int main(void)
{
    struct ops o = { 1, f1, f2, f3, f5, fr };
    struct one v = { 5 };
    struct two w = { 3, 4 };
    struct five z = { { 1, 2, 3, 4, 5 } };
    four *p = f4;

    printf("%d %d %d %d\n", member(&o, v), member2(&o, w), member3(&o, v), member5(&o, z));
    printf("%d %d %d %d\n", real(&o, w), element(1, v), pointer(&p, v), nested(&o, v, w));
    return 0;
}
