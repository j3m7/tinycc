/* #pragma pack takes effect where it stands, also inside of an inline function,
   which is compiled at the end of the file. */
#include <stdio.h>
static inline int in(void)
{
    struct a { char c; int i; };
#pragma pack(push, 1)
    struct b { char c; int i; };
#pragma pack(pop)
    struct d { char c; int i; };
    return sizeof(struct a) * 100 + sizeof(struct b) * 10 + sizeof(struct d);
}
static inline int left(void)
{
    struct a { char c; int i; };
#pragma pack(1)
    return sizeof(struct a);
}
struct after { char c; int i; };
#pragma pack()
int main(void)
{
    int i, s = 0;
    /* and the third expression of a loop, which is kept until after the body */
#pragma pack(2)
    for (i = 0; i < 2; i++, s += sizeof(struct { char c; int i; })) {
#pragma pack(1)
        s += 100 * sizeof(struct { char c; int i; });
    }
#pragma pack()
    printf("%d %d %d %d\n", in(), left(), (int)sizeof(struct after), s);
    return 0;
}
