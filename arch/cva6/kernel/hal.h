// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

#pragma once

#include <stdint.h>
#include <kernel/riscv.h>
#include <pmsis/chips/cva6/cva6.h>

#define PI_LIBC_PUTC_BUFFER_SIZE 128

// The mstatus a thread starts with (kernel/thread.c): an mret (the end of an
// interrupt which preempted it) returns to M-mode (MPP = 3, the core also having
// U and S modes), and the FPU is usable (FS = Initial)
#define PI_THREAD_MSTATUS_INIT 0x3800

// Host I/O and exit go through two registers of the board, the same on the
// model and on the RTL testbench (see pulpos/cva6.py): a console, written a
// character at a time, and an end-of-computation register.

void __pi_cva6_write(uint8_t *buffer, int len);
void __attribute__((noreturn)) __pi_cva6_exit(int status);

static inline void __pi_init_platform_exit(int status)
{
    __pi_cva6_exit(status);
}

static inline void __pi_libc_write(int fd, uint8_t *buffer, int len)
{
    (void)fd;
    __pi_cva6_write(buffer, len);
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
