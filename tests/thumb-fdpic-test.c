/* Every kind of address there is, for -mfdpic: code and data lie at any distance
   from each other, r9 leads to the data (see thumb-fdpic-test.sh). It is right
   in today's form as well. The other half is thumb-fdpic-test2.c. */
#include "thumb-fdpic-test.h"
#include <setjmp.h>
#include <stdarg.h>

int bad, checks;
#define CHECK(...) (++checks, (__VA_ARGS__) ? (void)0 : (void)(++bad, printf("WRONG: line %d: %s\n", __LINE__, #__VA_ARGS__)))

/* small and large, with values and without, and all types */
#define VARS(T, n, v) \
    T n##_s = v, n##_z; static T n##_ls = v, n##_lz; \
    T n##_a[4000] = { v, v }, n##_b[4000]; static const T n##_c = v, n##_ca[3] = { v, v }; \
    static void n##_test(void) { \
        volatile T *p; T x; int i = 3999; \
        CHECK(n##_s == v && n##_z == 0 && n##_ls == v && n##_lz == 0); \
        n##_z = n##_s; n##_lz = n##_ls; n##_s = 0; n##_ls = 0; \
        CHECK(n##_z == v && n##_lz == v && !n##_s && !n##_ls); \
        CHECK(n##_a[0] == v && n##_a[1] == v && n##_a[2] == 0 && n##_a[3999] == 0 && n##_b[0] == 0); \
        n##_a[3999] = v; n##_b[3999] = v; n##_b[i - 1] = v; \
        CHECK(n##_a[i] == v && n##_b[i] == v && n##_b[3998] == v && n##_b[3997] == 0); \
        CHECK(n##_c == v && n##_ca[1] == v && n##_ca[2] == 0); \
        p = &n##_z; x = *p; *p = 0; CHECK(x == v && n##_z == 0); \
        p = &n##_c; CHECK(*p == v); \
        n##_z = 5; n##_z++; n##_z += 2; --n##_z; CHECK(n##_z == 7); \
        n##_b[7] = 5; n##_b[7]++; n##_b[7] *= 2; CHECK(n##_b[7] == 12); \
    }
VARS(signed char, sc, -7)
VARS(unsigned char, uc, 200)
VARS(short, ss, -3000)
VARS(unsigned short, us, 60000)
VARS(int, si, -70000)
VARS(unsigned, ui, 4000000000u)
VARS(long long, sl, -5000000000ll)
VARS(unsigned long long, ul, 0xfedcba9876543210ull)
VARS(float, fl, 1.5f)
VARS(double, db, -2.25)

/* at the limit between small and large, at both ends and one behind it */
char at_1023[1023] = { 1 }, at_1024[1024] = { 2 }, at_1025[1025] = { 3 };
static char st_1024[1024], st_1025[1025];
static void limits(void)
{
    at_1023[1022] = 11, at_1024[1023] = 12, at_1025[1024] = 13, st_1024[1023] = 14, st_1025[1024] = 15;
    CHECK(at_1023[0] == 1 && at_1024[0] == 2 && at_1025[0] == 3);
    CHECK(*(&at_1023[1023] - 1) == 11 && *(&at_1024[1024] - 1) == 12 && *(&at_1025[1025] - 1) == 13);
    CHECK(*(&st_1024[1024] - 1) == 14 && *(&st_1025[1025] - 1) == 15);
    CHECK(limits_from_outside() == 1 + 2 + 3 + 11 + 12 + 13);
}

/* far inside of large ones: more than the signed 16 bits of an instruction */
char huge[200000] = { 1 };
static int hole[40000], *volatile before, later_none[4];
static void far(void)
{
    huge[0x7fff] = 2, huge[0x8000] = 3, huge[0xffff] = 4, huge[0x10000] = 5, huge[199999] = 6;
    CHECK(huge[0x7fff] == 2 && huge[0x8000] == 3 && huge[0xffff] == 4 && huge[0x10000] == 5);
    CHECK(far_from_outside() == 1 + 2 + 3 + 4 + 5 + 6);
    hole[39999] = 7, hole[8191] = 8, hole[8192] = 9;
    CHECK((&hole[0])[39999] == 7 && hole[8191] + hole[8192] == 17);
    /* an address before and behind a small one, as in programs that count from 1 */
    CHECK((before = later_none - 5000)[5003] == 0 && (before = later_none + 9000)[-8997] == 0);
}

/* what is defined elsewhere, or later, or without its size here */
static void outside(void)
{
    CHECK(o_small == 21 && o_large[2999] == 22 && o_open[3] == 24 && o_openlarge[2500] == 25);
    o_small = 31, o_large[2998] = 32, o_open[2] = 34, o_openlarge[2499] = 35;
    CHECK(o_look() == 31 + 32 + 34 + 35);
    CHECK(o_const == 41 && o_consts[2] == 43 && !strcmp(o_text, "text") && !strcmp(o_texts[1], "two"));
    CHECK(o_constd == 4.5 && o_constll == 1234567890123ll && o_consts[(o_const & 1) + 1] == 43);
    CHECK(o_flex.n == 3 && o_flex.v[2] == 53 && o_flexlarge.v[1999] == 54);
    o_flexlarge.v[1998] = 55; CHECK(o_flexlarge_look() == 55);
    CHECK(o_struct.a == 1 && o_struct.b == 2.5 && o_struct.p == &o_small && *o_struct.p == 31);
    CHECK(o_section == 61 && o_sectionconst == 62);
    CHECK(later == 71 && later_const == 72 && later_large[1999] == 0);
    later_large[1999] = 73; CHECK(*(later_large + 1999) == 73);
}
int later = 71;
const int later_const = 72;
int later_large[2000];

/* names wanted or given weakly */
extern int nobody __attribute__((weak)), somebody __attribute__((weak));
extern void nofunction(void) __attribute__((weak)), somefunction(void) __attribute__((weak));
__attribute__((weak)) int mine_weak = 81, theirs_weak = 82;
void (*const maybe[])(void) = { nofunction, somefunction };
static void weak(void)
{
    CHECK(&nobody == 0 && &somebody != 0 && somebody == 83);
    CHECK(nofunction == 0 && somefunction != 0 && maybe[0] == 0 && maybe[1] == somefunction);
    CHECK(mine_weak == 81 && theirs_weak == 84);
    if (nofunction)
        nofunction();
    ran = 0; somefunction(); maybe[1](); CHECK(ran == 2);
}

/* pointers to functions: made here and there, in constants and variables, compared, called with all that a call can have */
static int one(int x) { return x + small_here; }
int two(int x) { return x + small_here * 2; }
int same(int) __attribute__((alias("two")));
static int (*const table[])(int) = { one, two, elsewhere };
static int (*var)(int) = one;
static const struct { int n; int (*f)(int); const char *name; } rows[] = { { 1, one, "one" }, { 2, elsewhere, "elsewhere" } };
int small_here = 100;
static struct five give(int (*f)(int), int n) { struct five s = { { f(n), f(n + 1), f(n + 2), f(n + 3), f(n + 4) } }; return s; }
typedef int (*function)(int);
static int sum(int n, ...)
{
    va_list v; int s = 0; function f;
    va_start(v, n);
    while (n--)
        f = va_arg(v, function), s += f(va_arg(v, int));
    va_end(v);
    return s + small_here;
}
static double mean(double (*f)(double, float, long long), double x) { return f(x, 2.5f, 1ll << 33) + small_here; }
static double mix(double a, float b, long long c) { return a + b + c + small_here; }
static int deep(int n, int (*f)(int)) { return n ? deep(n - 1, f) + f(n) + small_here : small_here; }
static void pointers(void)
{
    struct five s, (*g)(int (*)(int), int) = give;
    int (*p)(int) = one, i, t = 0;
    CHECK(p(1) == 101 && (*p)(2) == 102 && (**p)(3) == 103 && var(4) == 104 && one(5) == 105);
    CHECK(p == one && p != two && table[1] == two && table[2] == elsewhere && var == rows[0].f && two == same);
    CHECK(is_two(two) && is_two(same) && is_two(table[1]) && !is_two(one) && give_elsewhere() == elsewhere && elsewhere != 0);
    for (i = 0; i < 3; i++)
        t += table[i](i);
    CHECK(t == 100 + 201 + 1002);
    CHECK(rows[1].f(7) == 1007 && !strcmp(rows[1].name, "elsewhere"));
    s = g(two, 1); CHECK(s.v[0] == 201 && s.v[4] == 205);
    s = give(elsewhere, 1); CHECK(s.v[0] == 1001 && s.v[4] == 1005);
    CHECK(sum(3, one, 1, two, 2, elsewhere, 3) == 101 + 202 + 1003 + 100);
    CHECK(mean(mix, 1.5) == 1.5 + 2.5 + 8589934592.0 + 200);
    CHECK(deep(20, one) == 100 + 20 * 200 + 210);
    CHECK(call_there(one, 9) == 109 && call_there(elsewhere, 9) == 1009);
    CHECK((small_here ? one : two)(1) == 101 && ((int (*)(int))(void *)two)(1) == 201);
    var = two; CHECK(var(1) == 201); var = elsewhere; CHECK(var(1) == 1001);
    CHECK(((int (*)(int))((int)(void *)one + 0))(1) == 101);
}

/* r9 after a call through a pointer, in every form of a frame: a function of
   another module comes back with that one's r9 */
int spoils(int);
__asm__("   .text\n   .align 2\n   .global spoils\n   .type spoils, %function\nspoils: movw r9, #0xdead\n   movt r9, #0xbeef\n   bx lr\n");
static int nothing(int x) { return x; }
static int frame_none(int (*f)(int)) { f(1); return small_here; }
static int frame_large(int (*f)(int)) { char room[6000]; memset(room, 1, sizeof room); f(room[5999]); return small_here + room[17]; }
static int frame_args(int a, int b, int c, int d, int e, int (*f)(int), struct five g) { return f(a + e) + g.v[4] + small_here + b + c + d; }
static int frame_vla(int n, int (*f)(int)) { int v[n], i; for (i = 0; i < n; i++) v[i] = f(i) + small_here; return v[n - 1]; }
static int frame_many(int (*f)(int)) { return f(f(f(1))) + f(small_here) * f(2) + (f(0) || f(1) && small_here); }
static jmp_buf back;
static int jumps(int x) { if (x > 3) longjmp(back, x); return jumps(x + 1); }
static double frame_result(double (*f)(int), long long (*g)(int)) { double d = f(1); long long l = g(2); return d + l + small_here; }
static double result(int x) { return x + 0.5; }
static long long result2(int x) { return x + (1ll << 40); }
static void frames(int (*f)(int))
{
    struct five g = { { 0, 0, 0, 0, 5 } }; int r;
    CHECK(frame_result(result, result2) == 1.5 + 2 + 1099511627776.0 + 100);
    CHECK(frame_none(f) == 100 && frame_large(f) == 101 && frame_args(1, 2, 3, 4, 6, f, g) == 7 + 5 + 100 + 9);
    CHECK(frame_vla(5, f) == 104 && frame_vla(500, one) == 499 + 200 && frame_many(f) == 1 + 200 + 1);
    f = jumps; r = setjmp(back); if (!r) f(0); CHECK(r == 4 && small_here == 100);
}

/* jumps whose targets are in tables, strings, structures as a whole, the start and the end */
static int go(int i)
{
    static const void *const to[] = { &&a, &&b, &&c };
    goto *to[i];
a:  return 1;
b:  return 2 + small_here;
c:  return 3;
}
static int which(int i) { switch (i) { case 0: return 5; case 1: return small_here; case 2: return 7; case 3: return 8; case 1000: return 9; } return -1; }
struct five whole = { { 1, 2, 3, 4, 5 } }, whole2; static const struct five wholec = { { 6, 7, 8, 9, 10 } };
struct { char c[300]; int n; } mid = { "mid", 4 }, mid2; struct { char c[3000]; int n; } lar = { "large", 5 }, lar2;
char *words[] = { "a", "bc", "def" }, word[] = "word"; const char *const cwords[] = { "x", "yz" };
int *inside = &whole.v[2]; const int *insidec = &wholec.v[3]; char *insideh = &huge[70000];
struct { int b : 5, c : 11; unsigned long long d : 40; } bits = { -3, 500, 0xffffffffffull };
static int started; __attribute__((constructor)) static void start(void) { started += small_here; }
static void rest(void)
{
    static int count = 5, zero; static const char here[] = "here";
    CHECK(go(0) == 1 && go(1) == 102 && go(2) == 3);
    CHECK(which(0) == 5 && which(1) == 100 && which(3) == 8 && which(1000) == 9 && which(4) == -1);
    whole2 = whole; CHECK(whole2.v[4] == 5); whole2 = wholec; CHECK(whole2.v[4] == 10);
    mid2 = mid; lar2 = lar; CHECK(mid2.n == 4 && !strcmp(mid2.c, "mid") && lar2.n == 5 && !strcmp(lar2.c, "large"));
    CHECK(!strcmp(words[2], "def") && !strcmp(word, "word") && !strcmp(cwords[1], "yz") && "abc"[1] == 'b' && !strcmp(here, "here"));
    CHECK(*inside == 3 && *insidec == 9 && insideh == huge + 70000 && inside - whole.v == 2);
    CHECK(bits.b == -3 && bits.c == 500 && bits.d == 0xffffffffffull); bits.c = -7; bits.d = 1; CHECK(bits.b == -3 && bits.c == -7 && bits.d == 1);
    count++, zero--; CHECK(count == 6 && zero == -1 && started == 100 && started_there == 1);
    CHECK(((struct five){ { 1, small_here } }).v[1] == 100 && *(const int[]){ 4, 5 } == 4);
    CHECK(__func__[0] == 'r' && db_z / 2 * 3 + 0.1 > 10.5 && 3.7f * fl_z > 25);
}

/* declared first, used, and then with their values */
static const char *const first; static const int first_number; static int first_small, first_large[2000]; static const char *const first_none;
static int use_first(void) { return first[1] + first_number + first_small + first_large[1999] + !first_none; }
static const char *const first = "ab"; static const int first_number = 1000; static int first_small = 2000, first_large[2000] = { [1999] = 3000 };

int main(void)
{
    CHECK(use_first() == 'b' + 6001);
    sc_test(), uc_test(), ss_test(), us_test(), si_test(), ui_test(), sl_test(), ul_test(), fl_test(), db_test();
    limits(), far(), outside(), weak(), pointers(), frames(nothing), frames(spoils), rest();
    printf("%s: %d checks, %d wrong\n", bad ? "WRONG" : "right", checks, bad);
    return bad != 0;
}
