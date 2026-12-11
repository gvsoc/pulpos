// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

#pragma once

#include <stdint.h>
#include <kernel/riscv.h>
#include <arch/magia/kernel/hal_regs.h>
#include <pmsis/chips/magia/cluster.h>

#define PI_LIBC_PUTC_BUFFER_SIZE 64

// The character output of the testbench, a byte per write
static inline void __pi_libc_write(int fd, uint8_t *buffer, int len)
{
    (void)fd;
    for (int i = 0; i < len; i++)
    {
        *(volatile uint8_t *)MAGIA_STDOUT = buffer[i];
    }
}

void __attribute__((noreturn)) __pi_magia_exit(int hartid, int status);

static inline void __attribute__((noreturn)) __pi_init_platform_exit(int status)
{
    __pi_magia_exit(0, status);
}

extern unsigned char __pi_irq_vector_base;
static inline uint_t __pi_linker_irq_vector_base()
{
    return (long)&__pi_irq_vector_base;
}

extern unsigned char __pi_fast_irq_vector_base;
static inline uint_t __pi_linker_fast_irq_vector_base()
{
    return (long)&__pi_fast_irq_vector_base;
}
