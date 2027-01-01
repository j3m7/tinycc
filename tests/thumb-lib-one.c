#include "thumb-lib-one.h"
int count = 5, table[4] = { 1, 2, 3, 4 };
const char greeting[] = "hello";
static int hidden_calls;
static int inner(int v) { hidden_calls++; return v + count; }
int add(int v) { return inner(v); }
int twice(int v) { return add(v) * 2; }
int apply(op f, int v) { return f(v) + hidden_calls; }
op pick(int n) { return n ? twice : inner; }
int many(int a, int b, int c, int d, int e, int f) { return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + count; }
double half(double d) { return d / 2; }
long long wide(long long v) { return v * 3 + count; }
const char *name(void) { return greeting; }
