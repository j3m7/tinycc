/* Local variables may live in registers: which ones, and when such a register
   belongs to another variable, must not show. */
#include <stdio.h>
#include <setjmp.h>
#include <string.h>

static int calls;
static int f(int x) { int a = x, b = x + 1, c = x + 2; for (calls++; a < 3; a++) b += c; return a + b + c; }
static void set(int *p, int v) { *p = v; }
static int many(int a, int b, int c, int d, int e, int g) { int i; for (i = 0; i < 3; i++) a += e, e += g, g += b + c + d; return a + e + g; }

/* the address is taken in each of these ways, and the variable is used a lot */
static void addresses(void)
{
    int a = 1, b = 2, c = 3, d = 4, e = 5, i, *p;
    for (i = 0; i < 3; i++) {
        set(&a, a + 1); set(&(b), b + 1); set(& ((c)), c + 1);
        p = i & 1 ? &d : &e; *p += 10;
        a += a & b; b += b & c; c += (c) & d;
    }
    printf("%d %d %d %d %d\n", a, b, c, d, e);
}

/* one name for several variables, some with their address taken */
static int names(int x)
{
    int s = 0, i;
    for (i = 0; i < 3; i++) { int x = i * 2; s += x; { int x = s + 1; x++; s += x; } s += x; }
    { char x = (char)(s + 300); s += x; x++; s += x; }
    { int *x = &s; *x += 2; *x += 3; }
    return s + x;
}

/* the value of a statement expression waits while another one is computed */
static int waiting(int a)
{
    int r = ({ int t = a * 3; t++; t; }) + ({ int t = a * 5; t--; t; });
    r += ({ ({ int t = f(a); t; }); }) + ({ int t = f(a + 1); t; });
    r += ({ int t = a + 7; t; }) * ({ int t = a + 9; t *= 2; t; });
    return r;
}

/* the value of an assignment waits while the variable it came from changes,
   and that of a switch while its pointer does */
static int changes(int *p)
{
    int x = 3, y = 4, r = 0, i;
    for (i = 0; i < 4; i++) {
        switch (*p) { case 1: p++; r += *p; break; case 2: p += 2; r += p[-1]; break; default: r += 100; p--; }
        r = (x = y, y = r, x) + r;
        r += *p++ * 2; r -= *--p; x += r ? ++y : y--;
    }
    return r + x + y;
}

static int narrow(int a, unsigned b)
{
    int i, s = 0;
    for (i = 0; i < 3; i++) { a = (int)(a * 77u + i); b = b * 99 + a; s += (unsigned char)a + (signed char)b + (short)a + (unsigned short)b; s ^= (_Bool)a; }
    return s;
}

static int big(int n) { int i = n, s = 0; for (; i > -3000000; i -= 1000001) s += i; i += 0x12345; return s + i; }

static jmp_buf env;
static int jumps(int n)
{
    volatile int v = 0; int i;
    if (setjmp(env) < 3) { v += n; longjmp(env, v / n); }
    for (i = 0; i < 3; i++) v += i;
    return v;
}
static int keeps(int n) { int i, a = n, b = n + 1; for (i = 0; i < 2; i++) { a += jumps(n); b += a; } return a + b; }

static int sizes(int n, int a[][n], int (*p)[n]) { int i, s = 0; for (i = 0; i < 2; i++, p++) s += a[i][1] + (*p)[n - 1]; return s; }
static int pointers(int (*g)(int), int n) { int i, s = 0; for (i = 0; i < n; i++) s += g(i) + (*g)(s & 1) + n; return s; }

/* the value of 'i++;' isn't wanted, but a jump ends right behind it */
static int labels(int c, int n)
{
    int i = 0, j = 0, k;
    while (n--) {
        ({ if (c) goto A; i++; A:; }); j += i;
        ({ if (c) goto B; i++; B: i++; }); j += i;
        j += ({ if (c) goto C; i++; C: j++; 0; });
        k = c; j += ({ i++; { D: j += 2; } if (k++ < 2) goto D; j & 3; });
        c = !c;
    }
    return i * 1000 + j;
}

/* nothing is in the frame, and sp moves */
static int fill(char *p, int n) { memset(p, 1, n); return p[n - 1] + n; }
static int room(int n)
{
    int r = fill(__builtin_alloca(n), n), i;
    for (i = 1; i < 4; i++) r += fill(__builtin_alloca(n + i * 8), n);
    return r + n;
}

/* GNU C's old designators */
static int designators(void)
{
    int x = 1, y = 2, z = 3, t[] = { 4, 7 }, i = 1;
    int *a[2] = { [0] &x, [1] &y }, *b[2][1] = { [1] { &z } };
    ++*a[0], ++*a[1], ++*b[1][0];
    return x * 1000 + y * 100 + z * 10 + (t[i] & i);
}

int main(void)
{
    int a[] = { 1, 2, 3, 1, 5, 6, 7, 8 }, b[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } };
    addresses();
    printf("%d %d %d\n", names(5), waiting(2), changes(a));
    printf("%d %d %d\n", narrow(123456, 7), big(5), keeps(4));
    printf("%d %d %d\n", sizes(3, b, b), pointers(f, 4), many(1, 2, 3, 4, 5, 6));
    printf("%d\n", calls);
    printf("%d %d %d %d %d\n", labels(0, 9), labels(1, 9), room(40), room(100), designators());
    return 0;
}
