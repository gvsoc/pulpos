// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

#pragma once

// The size of an integer register, and in assembly the load and store of one:
// the kernel structures the assembly reaches (events, threads) are made of
// register-sized fields, 4 bytes on rv32, 8 on rv64.

#if __riscv_xlen == 64
#define PI_REGBYTES 8
#ifdef LANGUAGE_ASSEMBLY
#define PI_REG_L ld
#define PI_REG_S sd
#endif
#else
#define PI_REGBYTES 4
#ifdef LANGUAGE_ASSEMBLY
#define PI_REG_L lw
#define PI_REG_S sw
#endif
#endif
