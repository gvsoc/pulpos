// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

#pragma once

// No interrupts on the cores of the port: nothing to mask
static inline int pi_irq_lock()
{
    return 0;
}

static inline void pi_irq_unlock(int state)
{
    (void)state;
}
