/* What waits for a statement expression's value must be there whichever way the
   code in it takes: also a comparison, which is in the flags at first. */
#include <stdio.h>

int g1 = 5, g2 = 3, sum;

void leave(int **p) { sum += **p; }

int a(int x, int y) { return (x > y) + ({ int w = 8; if (g1 < g2) return 9; w; }); }
int b(int x, int y) { return (x && y) + ({ int w = 8; if (g1 < g2) return 9; w; }); }
int c(int x, int y) { return (x || y) * 4 + ({ int w = 8; if (g1 < g2) return 9; w; }); }
int d(int x, int y) { return !x - ({ int w = 8; if (g1 < g2) return 9; w; }); }
int e(double x, double y) { return (x > y) + ({ int w = 8; if (g1 < g2) return 9; w; }); }
int f(long long x, long long y) { return (x > y) + ({ int w = 8; if (g1 < g2) return 9; w; }); }

int g(int x, int y)
{
    int i = 0;
    do {
        y -= (x > y) + ({
            int z = i + 1;
            __attribute__((cleanup(leave))) int *q = &z;
            int w = 20;
            if (g1 < g2 + i)
                continue;
            if (i > 3)
                break;
            w;
        });
    } while (i++ < 6);
    return y;
}

int main(void)
{
    int i;
    for (i = 0; i < 3; i++) {
        printf("%d %d %d %d ", a(i, 1), b(i, 1), c(i, 0), d(i, 0));
        printf("%d %d %d\n", e(i, 1), f(i, 1), g(i, 1));
    }
    g2 = 7;
    printf("%d %d %d %d ", a(2, 1), b(2, 1), c(2, 0), d(2, 0));
    printf("%d %d %d\n", e(2, 1), f(2, 1), g(2, 1));
    printf("%d\n", sum);
    return 0;
}
