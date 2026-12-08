// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

// Startup of the CVA6 boards (rv64, M-mode, a single core): the testbench of
// the RTL starts the core at the start of the image (the link script puts
// .text.init there), the GVSoC boards at the ELF entry, the same address.

    .section .text.init, "ax"
    .global _start
    .type   _start, @function
_start:
    la    sp, stack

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

    // The other initializations, then main and the exit, from C code
    la    t0, __pi_init_start
    jalr  x1, t0

1:
    wfi
    j     1b

    .size   _start, . - _start


    .p2align 2
    .global __pi_cva6_trap_entry
__pi_cva6_trap_entry:
    la    sp, stack
    csrr  a0, mcause
    csrr  a1, mepc
    csrr  a2, mtval
    la    t0, __pi_cva6_trap
    jalr  x1, t0
1:
    j     1b
