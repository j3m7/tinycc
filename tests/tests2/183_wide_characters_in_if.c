/* Characters with a prefix. In #if and #elif every type acts as intmax_t or
   uintmax_t, as it is signed or not (C11 6.10.1p4): with wchar_t unsigned
   L'\0' - 1 is a large number. u'' is a char16_t, U'' a char32_t (6.4.4.4p9). */
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

#if L'\0' - 1 > 0
#define L_UNSIGNED 1
#else
#define L_UNSIGNED 0
#endif
#if U'\0' - 1 > 0 && u'\0' - 1 > 0 && U'\0' - 1 == 0xffffffffffffffff
int others = 1;
#endif
#if '\0' - 1 < 0 && 'a' << 40 != 0 && ~'\0' == -1
int plain = 1;
#endif
#define X U'b'
#define ID(c) c
#if X == 98 && ID(u'c') == 99 && L'd' == 100 && U'\xffffffff' == 4294967295 && u'\u20ac' == 0x20ac && U'\U0001F600' == 0x1f600 && u'"' == 34 && U'\'' == 39
int values = 1;
#endif
#if 0
U' u'x
#elif U'\0'
#error
#elif (0 ? L'a' : -1) > 0 || L'a' < 0
int condition = 1;
#else
int condition = 0;
#endif
#if u\
'e' == 101 && U\
\
'f' == 102
int continued = 1;
#endif
int u\
sual = 7, U\
= 8;
#define T(x) _Generic((x), unsigned short: "unsigned short", unsigned: "unsigned", int: "int", default: "other")
#define STR(x) #x
int main(void)
{
    int u = 3, U = 4, U1 = 5, uu = 6; /* names as before */
    printf("%d %d %d\n", L_UNSIGNED == ((wchar_t)-1 > 0), L'\0' - 1 > 0 == ((wchar_t)-1 > 0), condition == ((wchar_t)-1 > 0));
    printf("%d %d %d\n", others, plain, values);
    printf("%s %s %s %s\n", T(u'a'), T(U'a'), T(+u'a'), T('a'));
    printf("%d %d %d %d\n", (int)sizeof u'a', (int)sizeof U'a', u'\0' - 1 < 0, U'\0' - 1 > 0);
    printf("%d %x %x %x\n", u'z', u'\u20ac', U'\U0001F600', U'\xfffffffe');
    printf("%d %d %d %d %s %s\n", u, U, U1, uu, STR(u'a' U'\n' u 'b'), STR(U));
    printf("%d\n", WCHAR_MAX == (wchar_t)-1 || (wchar_t)-1 < 0);
    printf("%d %d %d\n", continued, usual, u\
'g');
    switch (u) { case u'\3': puts("case"); }
    return 0;
}
