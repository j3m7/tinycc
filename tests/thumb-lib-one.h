#pragma GCC visibility push(default)
extern int count, table[4];
extern const char greeting[];
typedef int (*op)(int);
int add(int), twice(int), apply(op f, int v);
op pick(int);
int many(int a, int b, int c, int d, int e, int f);
double half(double);
long long wide(long long);
const char *name(void);
#pragma GCC visibility pop
