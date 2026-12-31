/* The memory functions of the run time ABI, by those of the C library. In a
   file of their own: a C library may have better ones. */

void *memcpy(void *, const void *, __SIZE_TYPE__);
void *memmove(void *, const void *, __SIZE_TYPE__);
void *memset(void *, int, __SIZE_TYPE__);

#define COPY(name, func) \
    void name(void *d, const void *s, __SIZE_TYPE__ n) { func(d, s, n); }
#define SET(name) \
    void name(void *d, __SIZE_TYPE__ n, int c) { memset(d, c, n); }
#define CLEAR(name) \
    void name(void *d, __SIZE_TYPE__ n) { memset(d, 0, n); }

COPY(__aeabi_memcpy, memcpy)
COPY(__aeabi_memcpy4, memcpy)
COPY(__aeabi_memcpy8, memcpy)
COPY(__aeabi_memmove, memmove)
COPY(__aeabi_memmove4, memmove)
COPY(__aeabi_memmove8, memmove)
SET(__aeabi_memset)
SET(__aeabi_memset4)
SET(__aeabi_memset8)
CLEAR(__aeabi_memclr)
CLEAR(__aeabi_memclr4)
CLEAR(__aeabi_memclr8)
