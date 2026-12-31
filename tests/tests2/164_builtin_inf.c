#include <stdio.h>
static double i = __builtin_inf(), n = __builtin_nan(""), h = -__builtin_huge_val();
static float f = __builtin_inff(), g = __builtin_nanf(""), e[] = { 1, -__builtin_huge_valf() };
int main(void)
{
    volatile double big = 1e308; volatile float bf = 3e38f;
    printf("%d %d %d %d %d %d\n", i > big, h < -big, n != n, f > bf, g != g, e[1] < -bf);
    printf("%d %d %d\n", (int)sizeof __builtin_inff(), (int)sizeof __builtin_nan(""), 1 / __builtin_inf() == 0);
    return 0;
}
