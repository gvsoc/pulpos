// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

// Interrupts of the CVA6 boards with a CLINT (rv64, M-mode): mtvec in vectored
// mode, an interrupt of cause N entering at the base of the table + 4 * N
// (software 3, timer 7, external 11), an exception at its base. As on the PULP
// arch (arch/pulp/kernel/irq_asm.S), two tables: the normal one, whose stub
// saves the caller-saved registers, and the fast one, used while the core sleeps
// in __pi_thread_sleep, which saves nothing. After the handler, both run the
// event callbacks it made ready and switch threads when asked to.

#include <pmsis/kernel/kernel.h>
#include <kernel/thread_data.h>
#include <kernel/event_data.h>
#include <kernel/core_data.h>

#ifdef CONFIG_IRQ

// The frame of the normal stub: ra, t0-t6, a0-a7 and, with the FPU
// (CONFIG_THREAD_SAVE_FP), ft0-ft11, fa0-fa7 and fcsr: a preempted thread may
// have any of them live
#ifdef CONFIG_THREAD_SAVE_FP
#define IRQ_FRAME (38*8)
#else
#define IRQ_FRAME (16*8)
#endif

    .section .text

    // a0 <- the argument, t1 <- the handler of the interrupt of mcause
    .macro irq_handler_get
    csrr   t0, mcause
    // The interrupt bit (63) shifted out: the cause times 8
    slli   t0, t0, 3
    la     t1, __pi_irq_handlers_arg
    add    t1, t1, t0
    ld     a0, 0(t1)
    la     t1, __pi_irq_handlers
    add    t1, t1, t0
    ld     t1, 0(t1)
    .endm

    // Event callbacks made ready, thread switch asked for, then \end
    .macro irq_callbacks_check end
#ifdef CONFIG_THREAD
    PI_CORE_LOCAL_LOAD(lb, t2, __pi_thread_resched)
    PI_CORE_LOCAL_LOAD(lb, t3, __pi_thread_force_resched)
    bnez   t2, __pi_irq_resched_check
    bnez   t3, __pi_irq_resched_do
#endif
#ifdef CONFIG_EVENT
    PI_CORE_LOCAL_LOAD(ld, a0, __pi_evt_ready_first)
    beqz   a0, \end
    ld     t5, PI_EVT_T_NEXT(a0)
    ld     t6, PI_EVT_T_CALLBACK(a0)
    PI_CORE_LOCAL_STORE(sd, t5, __pi_evt_ready_first, t4)
    // The callback returns to the check (ra)
    jr     t6
#else
    j      \end
#endif
    .endm


    .global __pi_irq_handler_stub
    .type   __pi_irq_handler_stub, @function
__pi_irq_handler_stub:
    add    sp, sp, -IRQ_FRAME
    sd     ra,  0*8(sp)
    sd     t0,  1*8(sp)
    sd     t1,  2*8(sp)
    sd     t2,  3*8(sp)
    sd     t3,  4*8(sp)
    sd     t4,  5*8(sp)
    sd     t5,  6*8(sp)
    sd     t6,  7*8(sp)
    sd     a0,  8*8(sp)
    sd     a1,  9*8(sp)
    sd     a2, 10*8(sp)
    sd     a3, 11*8(sp)
    sd     a4, 12*8(sp)
    sd     a5, 13*8(sp)
    sd     a6, 14*8(sp)
    sd     a7, 15*8(sp)
#ifdef CONFIG_THREAD_SAVE_FP
    fsd    ft0,  16*8(sp)
    fsd    ft1,  17*8(sp)
    fsd    ft2,  18*8(sp)
    fsd    ft3,  19*8(sp)
    fsd    ft4,  20*8(sp)
    fsd    ft5,  21*8(sp)
    fsd    ft6,  22*8(sp)
    fsd    ft7,  23*8(sp)
    fsd    ft8,  24*8(sp)
    fsd    ft9,  25*8(sp)
    fsd    ft10, 26*8(sp)
    fsd    ft11, 27*8(sp)
    fsd    fa0,  28*8(sp)
    fsd    fa1,  29*8(sp)
    fsd    fa2,  30*8(sp)
    fsd    fa3,  31*8(sp)
    fsd    fa4,  32*8(sp)
    fsd    fa5,  33*8(sp)
    fsd    fa6,  34*8(sp)
    fsd    fa7,  35*8(sp)
    frcsr  t0
    sd     t0,  36*8(sp)
#endif

    irq_handler_get
    jalr   ra, t1

__pi_irq_handler_callbacks_check:
    irq_callbacks_check __pi_irq_restore

__pi_irq_restore:
#ifdef CONFIG_THREAD_SAVE_FP
    ld     t0,  36*8(sp)
    fscsr  t0
    fld    ft0,  16*8(sp)
    fld    ft1,  17*8(sp)
    fld    ft2,  18*8(sp)
    fld    ft3,  19*8(sp)
    fld    ft4,  20*8(sp)
    fld    ft5,  21*8(sp)
    fld    ft6,  22*8(sp)
    fld    ft7,  23*8(sp)
    fld    ft8,  24*8(sp)
    fld    ft9,  25*8(sp)
    fld    ft10, 26*8(sp)
    fld    ft11, 27*8(sp)
    fld    fa0,  28*8(sp)
    fld    fa1,  29*8(sp)
    fld    fa2,  30*8(sp)
    fld    fa3,  31*8(sp)
    fld    fa4,  32*8(sp)
    fld    fa5,  33*8(sp)
    fld    fa6,  34*8(sp)
    fld    fa7,  35*8(sp)
#endif
    ld     ra,  0*8(sp)
    ld     t0,  1*8(sp)
    ld     t1,  2*8(sp)
    ld     t2,  3*8(sp)
    ld     t3,  4*8(sp)
    ld     t4,  5*8(sp)
    ld     t5,  6*8(sp)
    ld     t6,  7*8(sp)
    ld     a0,  8*8(sp)
    ld     a1,  9*8(sp)
    ld     a2, 10*8(sp)
    ld     a3, 11*8(sp)
    ld     a4, 12*8(sp)
    ld     a5, 13*8(sp)
    ld     a6, 14*8(sp)
    ld     a7, 15*8(sp)
    add    sp, sp, IRQ_FRAME
    mret

#ifdef CONFIG_THREAD
    // Is a thread of higher priority ready, or the current one not ready
    // anymore? Returns to the check (ra) otherwise.
__pi_irq_resched_check:
    PI_CORE_LOCAL_LOAD(ld, t3, __pi_thread_ready)
    PI_CORE_LOCAL_LOAD(ld, t2, __pi_thread_current)
    PI_CORE_LOCAL_STORE(sb, x0, __pi_thread_resched, t4)
    beqz   t3, __pi_irq_resched_check_end
    lb     t4, PI_THREAD_T_READY(t2)
    lb     t6, PI_THREAD_T_PRIORITY(t2)
    beqz   t4, __pi_irq_resched_do
    // A ready thread above the current priority: a bit of the ready mask
    // above it
    addi   t6, t6, 1
    srl    t5, t3, t6
    bnez   t5, __pi_irq_resched_do
__pi_irq_resched_check_end:
    jr     ra

    // The switch to the next thread, which returns to the check (ra)
__pi_irq_resched_do:
    PI_CORE_LOCAL_STORE(sb, x0, __pi_thread_force_resched, t4)
    j      __pi_thread_switch_to_next
#endif

    .size   __pi_irq_handler_stub, . - __pi_irq_handler_stub


    .global __pi_irq_fast_handler_stub
    .type   __pi_irq_fast_handler_stub, @function
    // The core sleeps (__pi_thread_sleep), its state in callee-saved
    // registers: the handler is called without saving anything
__pi_irq_fast_handler_stub:
    irq_handler_get
    jalr   ra, t1

__pi_irq_fast_handler_callbacks_check:
    irq_callbacks_check __pi_irq_fast_handler_end

__pi_irq_fast_handler_end:
    mret

    .size   __pi_irq_fast_handler_stub, . - __pi_irq_fast_handler_stub


    // The tables, 32 entries each as on the PULP arch: the link script puts the
    // fast one 0x100 after the normal one, both 256-byte aligned (a vectored
    // mtvec of CVA6 keeps bits 8 and above). An exception (entry 0) is fatal
    // (crt0.S).
    .section .vectors, "ax"
    .option push
    .option norvc
    j      __pi_cva6_trap_entry
    .rept 31
    j      __pi_irq_handler_stub
    .endr
    .option pop

    .section .fast_vectors, "ax"
    .option push
    .option norvc
    j      __pi_cva6_trap_entry
    .rept 31
    j      __pi_irq_fast_handler_stub
    .endr
    .option pop

#endif
