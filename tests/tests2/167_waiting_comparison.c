/* A comparison whose result is used only after other code: of the other arm of
   a conditional expression, or of all of a switch. */
#include <stdio.h>
static int g(int x) { return x * 3; }
static int cond(int c, int x, int y, long long z)
{
    int r = 0;
    if (c ? x < y : g(x) == y)
        r |= 1;
    if (c ? (x < y ? 0 : x > 5) : (g(y), z > x))
        r |= 2;
    r |= (c ? x == y : !(z & 4)) << 2;
    if (1 ? x <= y : g(x))
        r |= 8;
    if ((c ? x != y : z != 7) ? z == 4 : (g(2), x >= y))
        r |= 16;
    return r;
}
static int sw(int x, int y, long long z)
{
    int r = 1;
    switch (x < y) {
    case 0: r = g(x) + 1; break;
    case 1: r = g(y) - 1; break;
    }
    switch (z == x) {
    default: r += 100; break;
    case 1: r += g(r); break;
    }
    switch (x > y ? z : x == y) {
    case 0: r += 1000;
    case 1: r += 2000;
    }
    return r;
}
int main(void)
{
    int c, x, y;
    for (c = 0; c < 2; c++)
        for (x = 0; x < 8; x += 3) {
            for (y = 0; y < 8; y += 2)
                printf("%d %d  ", cond(c, x, y, x + y + c), sw(x, y, x * c));
            printf("\n");
        }
    return 0;
}
