// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

#include <pmsis/kernel/kernel.h>
#include "thread_data.h"


    .section .text
    .global __pi_thread_start
    .type   __pi_thread_start, @function
__pi_thread_start:
    // Arguments:
    //     s0: thread entry function
    //     s1: thread entry function argument
    //     s2: return function which should be called when thread returns
    mv 	  a0, s1
    mv    ra, s2
    // This stub is used to start thread entry point with interrupts disabled.
    // This may not be needed anymore since context switch is now restoring mstatus.
    // TODO to be checked when threading test has been ported
    csrrsi  x0,mstatus,8
    jr    s0
    .size   __pi_thread_start, . - __pi_thread_start


	.global __pi_thread_switch
    .type   __pi_thread_switch, @function
__pi_thread_switch:
    // Arguments:
    //     a0: current thread
    //     a1: next thread

#ifdef CONFIG_THREAD_SAVE_FP
    // The callee-saved FP registers (lp64d), on the stack of the current
    // thread, popped below from the one of the next thread (a new thread
    // starts with such a frame, see __pi_thread_init)
    add   sp, sp, -PI_THREAD_FP_FRAME
    fsd   fs0,   0*8(sp)
    fsd   fs1,   1*8(sp)
    fsd   fs2,   2*8(sp)
    fsd   fs3,   3*8(sp)
    fsd   fs4,   4*8(sp)
    fsd   fs5,   5*8(sp)
    fsd   fs6,   6*8(sp)
    fsd   fs7,   7*8(sp)
    fsd   fs8,   8*8(sp)
    fsd   fs9,   9*8(sp)
    fsd   fs10, 10*8(sp)
    fsd   fs11, 11*8(sp)
#endif

    PI_REG_S ra, 0*PI_REGBYTES(a0)
    PI_REG_S s0, 1*PI_REGBYTES(a0)
    PI_REG_S s1, 2*PI_REGBYTES(a0)
    PI_REG_S s2, 3*PI_REGBYTES(a0)
    PI_REG_S s3, 4*PI_REGBYTES(a0)
    PI_REG_S s4, 5*PI_REGBYTES(a0)
    PI_REG_S s5, 6*PI_REGBYTES(a0)
    PI_REG_S s6, 7*PI_REGBYTES(a0)
    PI_REG_S s7, 8*PI_REGBYTES(a0)
    PI_REG_S s8, 9*PI_REGBYTES(a0)
    PI_REG_S s9, 10*PI_REGBYTES(a0)
    PI_REG_S s10, 11*PI_REGBYTES(a0)
    PI_REG_S s11, 12*PI_REGBYTES(a0)
    PI_REG_S sp, 13*PI_REGBYTES(a0)
    csrr  a2, 0x300
    csrr  a3, 0x341
    PI_REG_S a2, 14*PI_REGBYTES(a0)
    PI_REG_S a3, 15*PI_REGBYTES(a0)

    PI_REG_L ra, 0*PI_REGBYTES(a1)
    PI_REG_L s0, 1*PI_REGBYTES(a1)
    PI_REG_L s1, 2*PI_REGBYTES(a1)
    PI_REG_L s2, 3*PI_REGBYTES(a1)
    PI_REG_L s3, 4*PI_REGBYTES(a1)
    PI_REG_L s4, 5*PI_REGBYTES(a1)
    PI_REG_L s5, 6*PI_REGBYTES(a1)
    PI_REG_L s6, 7*PI_REGBYTES(a1)
    PI_REG_L s7, 8*PI_REGBYTES(a1)
    PI_REG_L s8, 9*PI_REGBYTES(a1)
    PI_REG_L s9, 10*PI_REGBYTES(a1)
    PI_REG_L s10, 11*PI_REGBYTES(a1)
    PI_REG_L s11, 12*PI_REGBYTES(a1)
    PI_REG_L sp, 13*PI_REGBYTES(a1)
    PI_REG_L a2, 14*PI_REGBYTES(a1)
    PI_REG_L a3, 15*PI_REGBYTES(a1)
    csrw  0x300, a2
    csrw  0x341, a3

#ifdef CONFIG_THREAD_SAVE_FP
    fld   fs0,   0*8(sp)
    fld   fs1,   1*8(sp)
    fld   fs2,   2*8(sp)
    fld   fs3,   3*8(sp)
    fld   fs4,   4*8(sp)
    fld   fs5,   5*8(sp)
    fld   fs6,   6*8(sp)
    fld   fs7,   7*8(sp)
    fld   fs8,   8*8(sp)
    fld   fs9,   9*8(sp)
    fld   fs10, 10*8(sp)
    fld   fs11, 11*8(sp)
    add   sp, sp, PI_THREAD_FP_FRAME
#endif

    ret

    .size   __pi_thread_switch, . - __pi_thread_switch
