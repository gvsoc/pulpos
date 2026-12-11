// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

// Boot of MAGIA v4 (pulpos.magia_v4). The control cores of all tiles boot at
// the reset entry (start of the binary + 0x80), the trap vector being at its
// start: the one of tile 0 runs the runtime and main, the others report a
// status of 0 and sleep. The cluster cores of tile 0 boot at
// __pi_cluster_entry, once pi_cluster_open enabled their fetch (hal.c).

#include <arch/magia/kernel/hal_regs.h>

    .section .text.vectors, "ax"
    .option push
    .option norvc
    .global __pi_magia_vectors
__pi_magia_vectors:
    // Traps (no interrupt is enabled)
    j       __pi_magia_trap
    .org    0x80
    // Reset entry
    j       _start
    .option pop

    .section .text.start, "ax"
    .global _start
    .type   _start, @function
_start:
    // The cycle counter counts (mcountinhibit)
    csrw    0x320, zero
    csrr    a0, mhartid
    bnez    a0, __pi_magia_tile_exit

    li      sp, CONFIG_MAGIA_STACK_TOP
    la      t0, __pi_init_start
    jalr    ra, t0
1:
    j       1b

    // The control cores of the other tiles: a status of 0
__pi_magia_tile_exit:
    li      a1, 0
    j       __pi_magia_exit
    .size   _start, . - _start

    // A trap: the status 0x7ff
__pi_magia_trap:
    csrr    a0, mhartid
    li      a1, 0x7ff

    // Exit code of hart a0, status a1: the testbench (and the kill module of
    // the model) ends the simulation once every tile wrote (status & 0x7ff)
    // ^ 0x800 to its halfword of the exit area. Then sleeps on the event
    // unit of the control core, with no event enabled.
    .global __pi_magia_exit
__pi_magia_exit:
    andi    a1, a1, 0x7ff
    li      a2, 0x800
    xor     a1, a1, a2
    li      a2, CONFIG_MAGIA_EXIT_ADDR
    add     a2, a2, a0
    add     a2, a2, a0
    sh      a1, 0(a2)
    li      a2, MAGIA_FC_EU_EVENT_WAIT
2:
    cv.elw  zero, 0(a2)
    j       2b

    // The cluster cores of tile 0, from CLUSTER_BINARY: their stack, below
    // the control core's one, then the C loop of the controller or of the
    // workers, with the core id in a0
    .global __pi_cluster_entry
    .type   __pi_cluster_entry, @function
    .balign 4
__pi_cluster_entry:
    csrw    0x320, zero
    csrr    a0, mhartid
    li      t0, CONFIG_MAGIA_CLUSTER_HART_BASE
    sub     a0, a0, t0
    li      sp, CONFIG_MAGIA_STACK_TOP - CONFIG_MAGIA_FC_STACK_SIZE
    slli    t0, a0, CONFIG_MAGIA_CL_STACK_SIZE_LOG2
    sub     sp, sp, t0
    la      t0, __pi_cluster_main
    jr      t0
    .size   __pi_cluster_entry, . - __pi_cluster_entry
