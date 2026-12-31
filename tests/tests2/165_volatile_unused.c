/* C11 5.1.2.3p2: reading a volatile object is a side effect, also when the
   value isn't used. The page is made unreadable, and a handler counts. */
#include <stdio.h>
#include <signal.h>
#include <setjmp.h>
#include <sys/mman.h>
struct r { int a; volatile int v; volatile unsigned b : 3, c : 5; volatile float f; volatile double d; volatile char k; volatile long long l; volatile int n[2]; };
static struct r *p; static volatile struct r *q; static sigjmp_buf at; static int n;
static void on(int s) { siglongjmp(at, 1); }
#define READS(...) do { n++; if (!sigsetjmp(at, 1)) { __VA_ARGS__; printf("%d: %s: not read\n", n, #__VA_ARGS__); } } while (0)
#define NOT(...) do { n++; if (!sigsetjmp(at, 1)) { __VA_ARGS__; } else printf("%d: %s: read\n", n, #__VA_ARGS__); } while (0)
int main(void)
{
    volatile int *i; int k;
    p = mmap(0, 4096, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); q = p; i = &p->v;
    signal(SIGSEGV, on); signal(SIGBUS, on);
    READS(p->v); READS((void)p->v); READS(*i); READS((void)*i); READS(i[3]); READS(p->b); READS(p->c); READS(p->f); READS(p->d); READS(p->k); READS(p->l); READS(p->n[1]);
    READS(q->a); READS(p->v, 1); READS(k = (p->v, 1)); READS((1, p->v)); READS(for (p->v; 0; ) ;); READS(for (k = 0; k < 1; p->v) k++); READS(({ p->v; 1; })); READS(({ 1; p->v; }));
    READS(k ? p->v : 0); READS(k && p->v); READS(!p->v); READS(p->v + 1);
    NOT(p->a); NOT((void)p->a); NOT(p->n); NOT(&p->v); NOT(sizeof p->v); NOT(sizeof (1, p->v)); NOT(*p);
    printf("%d\n", n);
    return 0;
}
