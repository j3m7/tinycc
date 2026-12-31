/* The alignment that a typedef sets is that of its own type, not that of a
   pointer to it. */
#include <stdio.h>
typedef unsigned u1 __attribute__((aligned(1)));
typedef short s8 __attribute__((aligned(8)));
struct plain { char c; void *p; };
struct a { char c; u1 *p; };
struct b { char c; s8 *p; };
struct c { char c; u1 (*f)(void); };
struct d { char c; u1 *p[2]; u1 v; };
struct e { char c; s8 v; };
#define SAME(s, m) printf("%s: %d\n", #s, __builtin_offsetof(struct s, m) == __builtin_offsetof(struct plain, p) \
    && __alignof__(struct s) == __alignof__(struct plain))
int main(void)
{
    SAME(a, p);
    SAME(b, p);
    SAME(c, f);
    SAME(d, p);
    printf("%d\n", (int)(__builtin_offsetof(struct d, v) == __builtin_offsetof(struct d, p) + 2 * sizeof(void *)));
    printf("%d %d\n", (int)__builtin_offsetof(struct e, v), (int)sizeof(struct e));
    return 0;
}
