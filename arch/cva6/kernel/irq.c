// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

#include <stdio.h>
#include <stdint.h>
#include <pmsis/kernel/irq.h>
#include <kernel/riscv.h>
#include <kernel/hal.h>

#ifdef CONFIG_IRQ

// Count of leading zeros, which the compiler calls for __builtin_clz without
// the B extension (the thread scheduler, __FL1): the one of libgcc, built
// medlow, cannot reach its table from the DRAM at 0x8000_0000
int __clzdi2(unsigned long value)
{
    int count = 0;
    if (value == 0)
    {
        return 64;
    }
    while (!(value & (1UL << 63)))
    {
        value <<= 1;
        count++;
    }
    return count;
}

// The handlers, by cause, which irq_asm.S calls
uint_t __pi_irq_handlers[32];
uint_t __pi_irq_handlers_arg[32];

static void __pi_irq_unexpected(void *arg)
{
    uint64_t cause;
    asm volatile ("csrr %0, mcause" : "=r" (cause));
    printf("Unexpected interrupt: mcause 0x%lx\n", (unsigned long)cause);
    __pi_cva6_exit(-1);
}

void pi_irq_handler_set(int irq, void (*handler)(void *arg), void *arg)
{
    __pi_irq_handlers[irq] = (uint_t)handler;
    __pi_irq_handlers_arg[irq] = (uint_t)arg;
}

void __pi_irq_init()
{
    asm volatile ("csrw mie, zero");

    for (int i = 0; i < 32; i++)
    {
        pi_irq_handler_set(i, __pi_irq_unexpected, NULL);
    }

    // The CLINT as the loader left it: no software interrupt, no timer one
    *(volatile uint32_t *)PI_CVA6_CLINT_MSIP = 0;
    *(volatile uint32_t *)PI_CVA6_CLINT_MTIMECMP = 0xffffffff;
    *(volatile uint32_t *)(PI_CVA6_CLINT_MTIMECMP + 4) = 0xffffffff;

    // Vectored (irq_asm.S)
    asm volatile ("csrw mtvec, %0" : : "r" (__pi_linker_irq_vector_base() | 1));
}

#endif
