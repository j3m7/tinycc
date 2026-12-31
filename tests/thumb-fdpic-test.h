/* thumb-fdpic-test.c and thumb-fdpic-test2.c */
#include <stdio.h>
#include <string.h>
struct five { int v[5]; };
struct flex { int n; int v[]; };
struct with_pointer { int a; double b; int *p; };
extern int bad, checks, ran, small_here, started_there;
extern char at_1023[1023], at_1024[], at_1025[1025], huge[];
int limits_from_outside(void), far_from_outside(void), o_look(void), o_flexlarge_look(void);
extern int o_small, o_large[3000], o_open[], o_openlarge[], o_section;
extern const int o_const, o_consts[], o_sectionconst;
extern const char o_text[], *const o_texts[2];
extern const double o_constd;
extern const long long o_constll;
extern struct flex o_flex, o_flexlarge;
extern const struct with_pointer o_struct;
extern int later, later_large[];
extern const int later_const;
int elsewhere(int), is_two(int (*)(int)), call_there(int (*)(int), int), (*give_elsewhere(void))(int);
