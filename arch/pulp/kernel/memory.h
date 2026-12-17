// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

#pragma once

#ifndef PI_MEMORY_TINY
// The variables are in the tiny section, at the bottom of the address space.
// With the tiny attribute (GAP GCC), they are reached with a single
// instruction from x0; the compilers without it (LLVM) reach them as any other.
#if defined(__has_attribute)
#if __has_attribute(tiny)
#define PI_MEMORY_TINY  __attribute__((section(".data_tiny"))) __attribute__((tiny))
#endif
#endif
#ifndef PI_MEMORY_TINY
#define PI_MEMORY_TINY  __attribute__((section(".data_tiny")))
#endif
#endif
