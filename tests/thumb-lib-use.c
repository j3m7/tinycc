#include <stdio.h>
#include <string.h>
#include "thumb-lib-one.h"
static int mine = 7;
int *const at = &table[2];
op const kept = add;
static int own(int v) { return v * mine; }
int main(void)
{
    int bad = 0;
#define T(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); bad++; } } while (0)
    T(add(1) == 6); T(twice(2) == 14); T(mine == 7);
    count = 10; T(add(1) == 11); T(mine == 7);
    T(apply(own, 3) == 21 + 3); T(pick(1)(1) == 22); T(pick(0)(1) == 11);
    T(pick(1) == twice); T(kept == add); T(kept(2) == 12);
    T(*at == 3); table[2] = 9; T(*at == 9); T(many(1, 2, 3, 4, 5, 6) == 91 + 10);
    T(half(5.0) == 2.5); T(wide(1ll << 33) == (3ll << 33) + 10); T(!strcmp(greeting, "hello")); T(name() == greeting);
    printf("%d bad\n", bad);
    return bad;
}
