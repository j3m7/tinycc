/* the other half of thumb-fdpic-test.c: what is defined outside of it */
#include "thumb-fdpic-test.h"
int limits_from_outside(void) { return at_1023[0] + at_1024[0] + at_1025[0] + at_1023[1022] + at_1024[1023] + at_1025[1024]; }
int far_from_outside(void) { return huge[0] + huge[0x7fff] + huge[0x8000] + huge[0xffff] + huge[0x10000] + huge[199999]; }
int o_small = 21, o_large[3000] = { [2999] = 22 }, o_open[4] = { 0, 0, 0, 24 }, o_openlarge[2501] = { [2500] = 25 };
int o_look(void) { return o_small + o_large[2998] + o_open[2] + o_openlarge[2499]; }
const int o_const = 41, o_consts[3] = { 41, 42, 43 };
const char o_text[] = "text", *const o_texts[2] = { "one", "two" };
const double o_constd = 4.5;
const long long o_constll = 1234567890123ll;
struct flex o_flex = { 3, { 51, 52, 53 } }, o_flexlarge = { 2000, { [1999] = 54 } };
int o_flexlarge_look(void) { return o_flexlarge.v[1998]; }
const struct with_pointer o_struct = { 1, 2.5, &o_small };
__attribute__((section("own_data"))) int o_section = 61;
__attribute__((section("own_const"))) const int o_sectionconst = 62;
int somebody = 83, theirs_weak = 84, ran, started_there;
void somefunction(void) { ran++; }
int two(int);
static int there = 1000;
int elsewhere(int x) { return x + there; }
int is_two(int (*f)(int)) { return f == two; }
int (*give_elsewhere(void))(int) { return elsewhere; }
int call_there(int (*f)(int), int x) { int r = f(x); return there == 1000 ? r : -1; }
__attribute__((constructor)) static void start_there(void) { started_there++; }
