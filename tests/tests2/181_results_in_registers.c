/* A result that is stored in a variable at once is made in the variable's
   register, unless the old value or the other copy is still wanted. */
#include <stdio.h>

unsigned char bytes[8] = { 1, 200, 3, 250, 5, 6, 7, 8 };
short halves[4] = { -3, 400, -500, 6 };
int words[8] = { 10, 20, 30, 40, 50, 60, 70, 80 };

int old_value(int a, int b, int c)
{
    a = b + (c = c * a);
    b = a + (c = b - a);
    c = (a = a + 1) * (b = b + 2) + c;
    a = (c = c - b, b = c ^ a, c + b);
    return a * 3 + b * 5 + c * 7 + a + b + c;
}

int twice(int a, int b, int *p)
{
    int c, d;
    c = d = a * b;
    c += d;
    p[c & 7] = d = c - b;
    a = (c = d ^ a) + d;
    return a + b * 3 + c * 5 + d * 7 + a + b;
}

int truths(int a, int b)
{
    int x = a && b, y = a || b, z = a < b, w = !a, v;
    v = a > 3 ? a + b : a - b;
    x = (a && b) + (y = b && a);
    v = v + x, z = z * v + y, w = w - z;
    return x + y * 2 + z * 4 + w * 8 + v * 16 + x + y + z + w + v;
}

int loads(int i, int n)
{
    int a = 0, b = 0, c = 0;
    for (; i < n; i++) {
        a = bytes[i & 7];
        b = halves[i & 3];
        c = words[a & 7] + b;
        a = (signed char)a;
        b = (unsigned short)b;
        c = c + a % 7, a = a / 3, b = b >> 2;
        words[i & 7] = a + b + c;
    }
    return a + b * 3 + c * 5 + a + b + c;
}

int carries(unsigned a, unsigned b, int n)
{
    unsigned long long sum = a;
    unsigned high = 0, low = 0;
    for (; n > 0; n--) {
        sum = sum * b + high;
        high = sum >> 32, low = sum;
        a = a + b, b = b ^ low;
    }
    return high + low * 3 + a * 5 + b * 7 + high + low;
}

int main(void)
{
    int i;
    printf("%d %d\n", old_value(3, 5, 7), old_value(-2, 9, 4));
    printf("%d %d\n", twice(3, 5, words), twice(-7, 2, words));
    for (i = 0; i < 9; i++)
        printf("%d%c", truths(i % 3 * 2, i / 3), i % 3 == 2 ? '\n' : ' ');
    printf("%d\n", loads(0, 9));
    printf("%d\n", loads(2, 31)); /* goes on with what the first one left */
    printf("%d %d\n", carries(1234567, 7654321, 1), carries(99, 0xfffffff1, 12));
    return 0;
}
