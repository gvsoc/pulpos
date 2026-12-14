// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

#pragma once

#include <pmsis/kernel/kernel.h>
#include <kernel/riscv.h>

// The global interrupt enable (mstatus.MIE) only: mstatus is 64 bits, and
// the state is an int

static inline int pi_irq_lock()
{
    int state;
    asm volatile("csrrc %0, mstatus, %1" : "=r" (state) : "I" (1 << CSR_MSTATUS_MIE_BIT) : "memory");
    return state & (1 << CSR_MSTATUS_MIE_BIT);
}

static inline void pi_irq_unlock(int state)
{
    asm volatile ("csrs mstatus, %0" : : "r" (state) : "memory");
}

#ifdef CONFIG_IRQ

// The interrupts of a CVA6 board with a CLINT (CONFIG_CVA6_CLINT), numbered by
// their cause (mcause, mie): software 3 (msip of the CLINT), timer 7 (mtimecmp of
// the CLINT, taken by the time services, time.c), external 11 (the PLIC)

#define PI_IRQ_SOFTWARE 3
#define PI_IRQ_TIMER    7
#define PI_IRQ_EXTERNAL 11

#define PI_CVA6_CLINT_MSIP     (CONFIG_CVA6_CLINT + 0x0)
#define PI_CVA6_CLINT_MTIMECMP (CONFIG_CVA6_CLINT + 0x4000)
#define PI_CVA6_CLINT_MTIME    (CONFIG_CVA6_CLINT + 0xBFF8)

void __pi_irq_init();

static inline void __pi_irq_global_enable()
{
    asm volatile ("csrsi mstatus, %0" : : "I" (1 << CSR_MSTATUS_MIE_BIT) : "memory");
}

static inline void pi_irq_enable(int irq)
{
    asm volatile ("csrs mie, %0" : : "r" (1UL << irq) : "memory");
}

static inline void pi_irq_disable(int irq)
{
    asm volatile ("csrc mie, %0" : : "r" (1UL << irq) : "memory");
}

// Only the software interrupt can be raised and cleared from here, the others
// from their source
static inline void pi_irq_set(int irq)
{
    if (irq == PI_IRQ_SOFTWARE)
    {
        *(volatile uint32_t *)PI_CVA6_CLINT_MSIP = 1;
    }
}

static inline void pi_irq_clear(int irq)
{
    if (irq == PI_IRQ_SOFTWARE)
    {
        *(volatile uint32_t *)PI_CVA6_CLINT_MSIP = 0;
    }
}

#endif
