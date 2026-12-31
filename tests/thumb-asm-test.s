@ Assembled by tcc and by the GNU assembler, the result must be the same.
@ ".w" stands where the GNU assembler would take 16 bits otherwise.
    .syntax unified
    .cpu cortex-m33
    .fpu fpv5-sp-d16
    .text
    .align 2
    .global first
    .type first, %function
first:
    nop.w
    dmb
    dmb sy
    dmb ish
    dsb
    isb
    clrex
    svc #0
    svc 255
    udf #7
    bkpt #1
    and r1, r2, #0xff00ff
    and.w r1, r2, r3
    ands.w r1, r2, r3, lsr #32
    and r1, r2, #0xffffff00
    bic r10, r11, #0x80000000
    bic.w r0, r1
    orr r0, r1, #1
    orr r0, r1, r2, ror #31
    orn r0, r1, r2, asr #5
    orn r7, r8, #3
    eor.w lr, r12, r0
    eors r3, r4, #0x1fe
    add.w r0, r1, r2
    add r0, sp, r1, lsl #2
    add.w sp, sp, #1024
    add.w r0, r0, #1
    adds.w r0, r0, #256
    add r0, r1, #4095
    add r5, #0x12000
    add r3, pc
    add r12, pc
    add r1, r2, #-8
    adc.w r0, r1, r2
    adc r0, r1, #3
    sbcs.w r0, r1, r2
    sbc r4, r4, #0x55555555
    sub sp, sp, #4088
    sub.w sp, sp, #8
    subs.w r0, r1, r2, lsl #7
    sub r0, fp, #1020
    rsb r0, r1, #5
    rsbs r0, r1, r2, lsl #1
    mov.w r0, r1
    mov.w sp, r2
    mov.w r3, sp
    movs.w r0, #0
    movs.w r0, r1
    mov.w r0, #255
    mov r0, #0x3fc0000
    mov r0, #0xabcd
    mov r0, #-1
    mov r9, #0xff000000
    mvn r0, #5
    mvn.w sl, r1
    mvn r2, r3, lsl #4
    mov pc, r3
    tst.w r0, #4
    tst.w r0, r1
    teq r0, r1
    teq r0, #0x100
    cmn r0, #0x700
    cmp.w r0, #0
    cmp.w r0, r1
    cmp r8, #-20
    cmp r0, r1, lsl #3
    cmp.w sp, #16
    addw r0, r1, #4095
    subw r0, sp, #1
    movw r0, #65535
    movw ip, 0x1234
    movt lr, #0x8000
    lsl.w r0, r1, #0
    lsl.w r0, r1, #31
    lsrs.w r0, r1, #32
    asr.w r0, r1, r2
    ror r0, r1, #8
    ror.w r0, r1
    mul r0, r1, r2
    mul r0, r1, r0
    sdiv r0, r1, r2
    udiv r8, r9, r10
    mla r0, r1, r2, r3
    mls r0, r1, r2, r3
    smull r0, r1, r2, r3
    umull r0, r1, r2, r3
    smlal r0, r1, r2, r3
    umlal r0, r1, r2, r3
    smmla r0, r1, r2, r3
    smmlar r8, r9, r10, r12
    smmls r0, r1, r2, r3
    smmlsr r2, r2, r1, r2
    smmul r0, r1, r2
    smmulr r8, lr, r12
    sxtb.w r0, r1
    sxth.w r0, r9
    uxtb.w r0, r1
    uxth.w lr, r1
    sbfx r0, r1, #3, #7
    ubfx r0, r1, #31, #1
    bfi r0, r1, #8, #8
    bfc r0, #0, #3
    clz r0, r1
    rbit r2, r3
back:
    ldr.w r0, [r1]
    ldr.w r0, [r1, #4]
    ldr r0, [r1, #4095]
    ldr r0, [r1, #-255]
    ldr r0, [r1, #4]!
    ldr r0, [r1], #-4
    ldr r0, [r1, r2, lsl #3]
    ldr.w r0, [r1, r2]
    ldr.w pc, [r1]
    ldrb.w r0, [r1, #7]
    ldrh r8, [r1, #2]
    ldrsb r0, [r1, #2]
    ldrsh r0, [r1, r2, lsl #1]
    str.w r0, [sp, #4]
    str lr, [sp, #-4]!
    strb r0, [r1], #1
    strh r0, [fp, #-8]
    ldrd r0, r1, [r2, #8]
    strd r2, r5, [sp]
    ldrd r2, r5, [sp, #-1020]
    ldmia.w r0, {r1, r2}
    ldmia r0!, {r4-r11}
    ldm.w r3!, {r4, r5}
    ldmdb r0, {r1, r2, pc}
    stmia r0!, {r4, r5, r6, r7, r8, r9, r10, r11}
    stmdb.w sp!, {r4, r5, lr}
    push.w {r0, r1}
    push {r4-r11, lr}
    push {fp}
    pop {r4-r11, pc}
    pop {lr}
    ldrex r0, [r1]
    ldrex r0, [r1, #1020]
    strex r0, r1, [r2, #4]
    ldrexb r0, [r1]
    ldrexh r0, [r1]
    strexb r3, r1, [r2]
    strexh r3, r1, [r2]
    b.w back
    beq.w back
    bcs.w back
    bhs.w back
    blo.w back
    ble.w back
    bl back
    bl outside
    b.w outside
    bne.w outside
    bx lr
    blx r3
    it eq
    moveq.w r0, #1
    ite ne
    movne.w r0, #1
    moveq.w r0, #0
    itett gt
    addgt.w r0, r1, r2
    suble.w r0, r1, r2
    ldrgt.w r0, [r1]
    bgt.w back
    itt cs
    vaddcs.f32 s0, s1, s2
    bxcs lr
    vldr s1, [r0]
    vldr d15, [fp, #-1020]
    vstr s31, [sp, #1020]
    vstr d0, [r1, #8]
    vldmia r0, {s16-s31}
    vldmia r0!, {s1}
    vstmia r0, {s16-s31}
    vstmia r0!, {d8-d15}
    vldmdb r0!, {s2, s3}
    vstmdb r1!, {d1}
    vpush {s16-s31}
    vpop {d0, d1}
    vadd.f32 s0, s1, s31
    vsub.f32 s30, s3
    vmul.f32 s4, s5, s6
    vnmul.f32 s4, s5, s6
    vdiv.f32 s7, s8, s9
    vmov.f32 s1, s2
    vabs.f32 s1, s2
    vneg.f32 s2, s1
    vsqrt.f32 s31, s0
    vcvt.f32.u32 s1, s2
    vcvt.f32.s32 s1, s2
    vcvt.u32.f32 s1, s2
    vcvt.s32.f32 s1, s2
    vcmp.f32 s1, s2
    vcmpe.f32 s1, #0
    vmov s0, r1
    vmov r2, s31
    vmov r0, r1, d7
    vmov d8, r2, r3
    cdp p4, #0, c0, c0, c1, #0
    cdp p7, #15, c15, c14, c13, #7
    mcrr p4, #1, r0, r1, c0
    mcrr p0, #15, lr, lr, c15
    mrrc p4, #7, r12, lr, c0
    mrrc2 p4, 0, r2, r3, c8
    vmrs APSR_nzcv, fpscr
    vmrs r3, fpscr
1:  b.w 1b
    bne.w 1b
    .align 2
table:
    .word 1, 2, 0x12345678
    .hword 3, 4
    .byte 1, 2, 3, 4
    ldr.w r0, table
    .size first, .-first
    .word outside, first, table - ., outside + 8
