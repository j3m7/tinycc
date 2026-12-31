/* The minus sign of floats: only the sign changes, also that of zeros and NaNs
   (IEEE 754-2008 5.5.1), of variables, members and results. Its output has to be:
80000000 ffc00001 80000000 8000000000000000 bff0000000000000 80000000 00000000 4000000000000000 */
#include <stdio.h>
#include <string.h>
#pragma pack(1)
struct p { char c; float f; double d; } g = { 1, 0.0f, 0.0 };
#pragma pack()
static unsigned fb(float f) { unsigned u; memcpy(&u, &f, 4); return u; }
static unsigned long long db(double f) { unsigned long long u; memcpy(&u, &f, 8); return u; }
float ff(float x) { return -x; } double fd(double x) { return -x; }
int main(void) { volatile float z = 0, n; volatile double y = 0; unsigned q = 0x7fc00001; memcpy((void *)&n, &q, 4); float *p = (float *)&z;
 printf("%08x %08x %08x %016llx %016llx %08x %08x %016llx\n", fb(-z), fb(-n), fb(- *p), db(-y), db(-(y + 1)), fb(-g.f), fb(ff(-0.0f)), db(-g.d) ^ db(fd(2)));
 return 0; }
