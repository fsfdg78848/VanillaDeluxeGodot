#if defined(__aarch64__)
    .text
    .align 2
    .global vd::runtime::fiber_context_switch
    .global fiber_context_switch
    .type fiber_context_switch, %function
fiber_context_switch:
    mov x2, sp
    str x2, [x0, #0]
    stp x19, x20, [x0, #8]
    stp x21, x22, [x0, #24]
    stp x23, x24, [x0, #40]
    stp x25, x26, [x0, #56]
    stp x27, x28, [x0, #72]
    stp x29, x30, [x0, #88]
    stp d8, d9, [x0, #104]
    stp d10, d11, [x0, #120]
    stp d12, d13, [x0, #136]
    stp d14, d15, [x0, #152]
    mrs x2, fpcr
    str x2, [x0, #168]
    mrs x2, fpsr
    str x2, [x0, #176]

    ldp x19, x20, [x1, #8]
    ldp x21, x22, [x1, #24]
    ldp x23, x24, [x1, #40]
    ldp x25, x26, [x1, #56]
    ldp x27, x28, [x1, #72]
    ldp x29, x30, [x1, #88]
    ldp d8, d9, [x1, #104]
    ldp d10, d11, [x1, #120]
    ldp d12, d13, [x1, #136]
    ldp d14, d15, [x1, #152]
    ldr x2, [x1, #168]
    msr fpcr, x2
    ldr x2, [x1, #176]
    msr fpsr, x2
    ldr x2, [x1, #0]
    mov sp, x2
    ret
    .size fiber_context_switch, .-fiber_context_switch

    .global vd_fiber_bootstrap_entry
    .type vd_fiber_bootstrap_entry, %function
vd_fiber_bootstrap_entry:
    mov x0, x19
    b vd_fiber_bootstrap_c
    .size vd_fiber_bootstrap_entry, .-vd_fiber_bootstrap_entry
#elif defined(__x86_64__)
    .text
    .p2align 4
    .globl fiber_context_switch
    .type fiber_context_switch,@function
fiber_context_switch:
    movq %rsp, 0(%rdi)
    movq %rbx, 8(%rdi)
    movq %rbp, 16(%rdi)
    movq %r12, 24(%rdi)
    movq %r13, 32(%rdi)
    movq %r14, 40(%rdi)
    movq %r15, 48(%rdi)
    stmxcsr 168(%rdi)
    fnstcw 172(%rdi)

    movq 8(%rsi), %rbx
    movq 16(%rsi), %rbp
    movq 24(%rsi), %r12
    movq 32(%rsi), %r13
    movq 40(%rsi), %r14
    movq 48(%rsi), %r15
    ldmxcsr 168(%rsi)
    fldcw 172(%rsi)
    movq 0(%rsi), %rsp
    ret
    .size fiber_context_switch, .-fiber_context_switch

    .globl vd_fiber_bootstrap_entry
    .type vd_fiber_bootstrap_entry,@function
vd_fiber_bootstrap_entry:
    movq %r12, %rdi
    jmp vd_fiber_bootstrap_c
    .size vd_fiber_bootstrap_entry, .-vd_fiber_bootstrap_entry
#else
    #error Unsupported architecture for fiber context switch
#endif

    .section .note.GNU-stack,"",%progbits
