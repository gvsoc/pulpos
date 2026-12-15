// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

// Startup of the CVA6 boards (rv64, M-mode): the testbench of the RTL starts
// the core of hart 0 at the start of the image (the link script puts
// .text.init there), the GVSoC boards at the ELF entry, the same address.
//
// With CONFIG_CVA6_MULTICORE (Cheshire), the other harts wait in the boot ROM
// until hart 0 starts them before main (hal.c): they come here too, each
// with its stack, CONFIG_CVA6_HART_STACK_SIZE bytes below the one of the hart
// before, and run main (__pi_cva6_hart_main).

    .section .text.init, "ax"
    .global _start
    .type   _start, @function
_start:
    la    sp, stack
#ifdef CONFIG_CVA6_MULTICORE
    csrr  t1, mhartid
    li    t0, CONFIG_CVA6_HART_STACK_SIZE
    mul   t0, t0, t1
    sub   sp, sp, t0
#endif

    // Any trap is fatal: reported and exited (hal.c)
    la    t0, __pi_cva6_trap_entry
    csrw  mtvec, t0

    // FS = Initial: the FPU is usable from main
    li    t0, 0x2000
    csrs  mstatus, t0
    csrw  fcsr, zero

#ifdef CONFIG_CVA6_VECTOR
    // VS = Initial: the vector unit (Ara) is usable from main
    li    t0, 0x200
    csrs  mstatus, t0
#endif

#ifdef CONFIG_CVA6_MULTICORE
    // The other harts: main only, the runtime is the one of hart 0
    bnez  t1, 2f
#endif

    // The other initializations, then main and the exit, from C code
    la    t0, __pi_init_start
    jalr  x1, t0
#ifdef CONFIG_CVA6_MULTICORE
    j     1f

2:
    mv    a0, t1
    la    t0, __pi_cva6_hart_main
    jalr  x1, t0
#endif

1:
    wfi
    j     1b

    .size   _start, . - _start


    .p2align 2
    .global __pi_cva6_trap_entry
__pi_cva6_trap_entry:
    la    sp, stack
#ifdef CONFIG_CVA6_MULTICORE
    csrr  t1, mhartid
    li    t0, CONFIG_CVA6_HART_STACK_SIZE
    mul   t0, t0, t1
    sub   sp, sp, t0
#endif
    csrr  a0, mcause
    csrr  a1, mepc
    csrr  a2, mtval
    la    t0, __pi_cva6_trap
    jalr  x1, t0
1:
    j     1b
