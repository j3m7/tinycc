unknown instruction 'foo'|foo r0, r1
unknown instruction 'movq.w'|movq.w r0, r1
unknown instruction 'vadd.f64'|vadd.f64 d0, d1, d2
unknown instruction 'cmps'|cmps r0, r1
'moveq' needs an it instruction before it|moveq r0, #1
'addne' hasn't the condition that the it block gives it|it eq; addne r0, r0, #1
'mov' hasn't the condition that the it block gives it|it eq; mov r0, #1
'mov' has no form for these operands|mov r0, #0x12345678
'mov' has no form for these operands|mov sp, #4
'add' has no form for these operands|add r0, r1, #0x12345
'add' has no form for these operands|add r0, r1, sp
'and' has no form for these operands|and sp, r1, r2
'adds' has no form for these operands|adds r0, pc
'add' has no form for these operands|add pc, pc
'orr' has no form for these operands|orr r0, r1, #0x101
'ldr' has no form for these operands|ldr r0, [r1, #4096]
'ldr' has no form for these operands|ldr r0, [r1, #-256]
'ldr' has no form for these operands|ldr r0, [r0, #4]!
'ldr' has no form for these operands|ldr r0, [r1, r2, lsl #4]
'ldrd' has no form for these operands|ldrd r0, r0, [r1]
'ldrd' has no form for these operands|ldrd r0, r1, [r1, #3]
'push' has no form for these operands|push {r0, sp}
'pop' has no form for these operands|pop {lr, pc}
'ldmia' has no form for these operands|ldmia r0!, {r0, r1}
'strex' has no form for these operands|strex r0, r0, [r1]
'svc' has no form for these operands|svc #256
'lsl' has no form for these operands|lsl r0, r1, #32
'bfi' has no form for these operands|bfi r0, r1, #30, #3
'smmlar' has no form for these operands|smmlar r0, r1, r2, pc
'smmulr' has no form for these operands|smmulr sp, r1, r2
'movw' has no form for these operands|movw r0, #65536
'vldr' has no form for these operands|vldr s0, [r0, #2]
'vmov' has no form for these operands|vmov d0, s1
'vstmdb' has no form for these operands|vstmdb r0, {s0}
'mrrc' has no form for these operands|mrrc p4, #1, r0, r0, c0
'mcrr' has no form for these operands|mcrr p10, #1, r0, r1, c0
'mcrr' has no form for these operands|mcrr p4, #16, r0, r1, c0
'cdp' has no form for these operands|cdp p4, #0, c0, c0, c1, #8
coprocessor p0 to p15 expected|mcrr r4, #1, r0, r1, c0
coprocessor register c0 to c15 expected|mcrr p4, #1, r0, r1, c16
isn't supported|ldr r0, =1234
register s0 to s31 expected|vadd.f32 s0, s1, s32
end of line expected|add r0, 5, r1
registers in ascending order expected|push {r4-r2}
only the unified syntax is supported|.syntax divided
'adds' has no form for these operands|adds pc, r0, #1
'orr' has no form for these operands|orr r0, pc, #1
'subs' has no form for these operands|subs pc, lr, #4
'beq' has to be the last|itt eq; beq x; moveq r0, #1; x:
'bxeq' has to be the last|itt eq; bxeq lr; moveq r0, #1
'moveq' has to be the last|itt eq; moveq pc, lr; moveq r0, #1
'ldreq' has to be the last|itt eq; ldreq pc, [r0]; moveq r0, #1
'popeq' has to be the last|itt eq; popeq {r0, pc}; moveq r0, #1
'popeq' has to be the last|itt eq; popeq {pc}; moveq r0, #1
'bkpteq' can't have a condition|it eq; bkpteq #1
an it block without all its instructions|ite eq; moveq r0, #1; .word 1
isn't defined yet|.set k2, k1
