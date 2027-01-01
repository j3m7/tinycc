/* Functions that call nothing: their frame may have only what they use, and the
   caller's registers, its stack and the way back must be right all the same. */
#include <stdio.h>
#include <stdarg.h>

struct two { int a, b; };
struct big { int v[6]; };

int g, h;
short far_away[40000];
struct big s1, s2;

int nothing(void) { return 7; }
void empty(void) { }
int get(void) { return g; }
void set(int x) { g = x; }
void set_far(int i, int x) { far_away[39000 + i] = x; }
int rest(int a, int b) { return a % b; }
unsigned urest(unsigned a, unsigned b) { return a % b; }
int fifth(int a, int b, int c, int d, int e) { return e - a; }
int seventh(int a, int b, int c, int d, int e, int f, int g) { int x = e * f; x += g; return x + x; }
int member(struct two t) { return t.b; }
int last(int a, struct big s) { return s.v[5] + a; }
struct two pair(int a) { struct two t = { a, a + 1 }; return t; }
struct big whole(void) { return s1; }
long long wide(long long a, int b) { return a + b; }
void copy(void) { s2 = s1; }
int *address(int *p) { int **q = &p; return *q + 1; }

int far_frame(int i)
{
    char x[6000];
    x[i] = 3;
    x[i + 5000] = 4;
    return x[i] + x[i + 5000];
}

int compare(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    return x < y ? -1 : x > y;
}

int variable(int n)
{
    int far[1000], sum = 0;
    far[n] = 2;
    while (n) {
        int a[n + 1];
        a[n] = n, a[0] = 1;
        sum += a[n] + a[0] + far[n];
        far[--n] = sum & 7;
    }
    return sum;
}

/* a call on one way only, and one that the compiler adds */
int sometimes(int n) { if (n < 0) return n; return sometimes(n - 9) + n; }
double half(int n) { return n / 2.0; }

int all_used(int a, int b, int c, int d)
{
    int e = a + b, f = b + c, i = c + d, j = d + a, k = 0;
    for (; a < 20; a++)
        k += e ^ f, e += i, f += j, i ^= b, j ^= c, g = k & 255;
    return k + e + f + i + j + d;
}

int varargs(int n, ...)
{
    va_list ap;
    int sum = 0;
    va_start(ap, n);
    while (n--)
        sum += va_arg(ap, int);
    va_end(ap);
    return sum;
}

int returns(int n)
{
    if (n == 1)
        return 10;
    for (;; n--) {
        if (n == 5)
            return g;
        if (n == 2)
            return n;
        g += n;
    }
}

int main(void)
{
    int a = 1, b = 2, c = 3, d = 4, e = 5, f = 6, i;
    int v[3] = { 4, 9, 4 };
    int (*p)(void) = nothing;

    for (i = 0; i < 6; i++)
        s1.v[i] = i * i;
    for (i = 0; i < 2; i++) {
        empty();
        set(a + i);
        set_far(i, 300 + i);
        printf("%d %d %d\n", p(), get(), far_away[39000 + i]);
        printf("%d %u %d %d\n", rest(-17, 5), urest(-17, 5), fifth(a, b, c, d, e), seventh(a, b, c, d, e, f, g));
        printf("%d %d %d %d\n", member(pair(a)), last(1, whole()), pair(8).a, (int)(wide(1ll << 33, -5) >> 2));
        copy();
        printf("%d %d %d\n", s2.v[4], *address(v), far_frame(7));
        printf("%d %d %d\n", compare(v, v + 1), compare(v + 1, v), compare(v, v + 2));
        printf("%d %d %g %d\n", variable(6), sometimes(20), half(5), all_used(a, b, c, d));
        printf("%d %d %d\n", varargs(5, 1, 2, 3, 4, 5), returns(1), returns(4));
        printf("%d\n", returns(8));
        printf("%d %d %d %d %d %d\n", a, b, c, d, e, f);
    }
    return 0;
}
