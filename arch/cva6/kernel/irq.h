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
