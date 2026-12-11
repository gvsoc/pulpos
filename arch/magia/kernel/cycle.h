// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

#pragma once

#include <stdint.h>
#include <pmsis/kernel/kernel.h>

// mcycle of the core, counting from boot (crt0.S clears mcountinhibit):
// start, stop and reset do nothing, measurements are differences between two
// reads.

ALWAYS_INLINE void pi_cycle_start() {
}

ALWAYS_INLINE void pi_cycle_stop() {
}

ALWAYS_INLINE void pi_cycle_reset() {
}

ALWAYS_INLINE uint32_t pi_cycle_get32() {
    uint32_t val;
    __asm__ volatile("csrr %0, mcycle" : "=r"(val));
    return val;
}

ALWAYS_INLINE uint64_t pi_cycle_get64() {
    return pi_cycle_get32();
}
