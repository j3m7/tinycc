/* ------------------------------------------------------------------ */
/* WARNING: relative order of tokens is important.                    */

/* The registers' names. Instructions are found by their text, in the table of
   thumb-asm.c, and need no tokens. */

 DEF_ASM(r0)
 DEF_ASM(r1)
 DEF_ASM(r2)
 DEF_ASM(r3)
 DEF_ASM(r4)
 DEF_ASM(r5)
 DEF_ASM(r6)
 DEF_ASM(r7)
 DEF_ASM(r8)
 DEF_ASM(r9)
 DEF_ASM(r10)
 DEF_ASM(r11) /* fp */
 DEF_ASM(r12) /* ip[c] */
 DEF_ASM(r13) /* sp */
 DEF_ASM(r14) /* lr */
 DEF_ASM(r15) /* pc */

/* synonym register names */

 DEF_ASM(a1) /* argument/result/scratch register 1: alias for r0 */
 DEF_ASM(a2) /* argument/result/scratch register 2: alias for r1 */
 DEF_ASM(a3) /* argument/result/scratch register 3: alias for r2 */
 DEF_ASM(a4) /* argument/result/scratch register 4: alias for r3 */

 DEF_ASM(v1) /* variable register 1: alias for r4 */
 DEF_ASM(v2) /* variable register 2: alias for r5 */
 DEF_ASM(v3) /* variable register 3: alias for r6 */
 DEF_ASM(v4) /* variable register 4: alias for r7 */
 DEF_ASM(v5) /* ARM state variable register 5: alias for r8 */
 DEF_ASM(v6) /* ARM state variable register 6: alias for r9 */
 DEF_ASM(v7) /* ARM state variable register 7: alias for r10 */
 DEF_ASM(v8) /* ARM state variable register 8: alias for r11 */

/* special register names */

 DEF_ASM(sb) /* alias for r9  */
 DEF_ASM(sl) /* alias for r10 */
 DEF_ASM(fp) /* alias for r11 */
 DEF_ASM(ip) /* alias for r12 */
 DEF_ASM(sp) /* alias for r13 */
 DEF_ASM(lr) /* alias for r14 */
 DEF_ASM(pc) /* alias for r15 */
