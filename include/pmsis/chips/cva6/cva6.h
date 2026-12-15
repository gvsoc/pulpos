// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

// The harts of the CVA6 boards (pulpos/cva6.py)

#pragma once

#include <stdint.h>

// The hart running the code
static inline int pi_cva6_hart_id()
{
    uint64_t hart;
    __asm__ volatile ("csrr %0, mhartid" : "=r" (hart));
    return (int)hart;
}

// The harts running main: all of them with the multicore option (Cheshire's
// NUM_INT_HARTS), 1 otherwise. On the other harts, main runs on its stack
// with neither the runtime nor interrupts; the data cache not being coherent,
// what the harts share goes through atomics or cache-block operations
// (cbo.flush, cbo.inval), and only hart 0 prints.
int pi_cva6_nb_harts();

// The cache-block operations of Zicbom on the line of the data cache holding
// addr (the HPDcache of Cheshire), encoded with .insn for the toolchains
// without Zicbom: MISC-MEM, funct3 2, rd x0, the operation in the immediate.
// Followed by a fence, what they write back has reached the memory.

// Writes the line back if it is dirty, and invalidates it
static inline void pi_cva6_dcache_flush_line(volatile void *addr)
{
    __asm__ volatile (".insn i 0x0F, 2, x0, %0, 2" :: "r"(addr) : "memory");
}

// Invalidates the line, without writing it back: what this hart wrote there and
// did not write back is lost
static inline void pi_cva6_dcache_inval_line(volatile void *addr)
{
    __asm__ volatile (".insn i 0x0F, 2, x0, %0, 0" :: "r"(addr) : "memory");
}
