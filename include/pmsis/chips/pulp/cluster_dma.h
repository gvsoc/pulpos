// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)
//
// PULP cluster DMA (iDMA) driver — callable from cluster code only.
//
// The DMA moves data between the cluster L1 TCDM (loc) and any address
// outside the cluster (ext, typically L2). A copy is enqueued with
// pi_cluster_dma_copy / pi_cluster_dma_copy_2d and joined with
// pi_cluster_dma_wait, which puts the calling core to sleep on the DMA
// end-of-transfer event:
//
//     pi_cluster_dma_copy_t copy;
//     pi_cluster_dma_copy((uint32_t)l2_buff, (uint32_t)l1_buff, size,
//         PI_CLUSTER_DMA_DIR_EXT2LOC, &copy);
//     // ... compute ...
//     pi_cluster_dma_wait(&copy);
//
// The cluster DMA of pulp-platform/pulp is the iDMA of pulp_cluster
// (idma_wrap.sv, module dmac_wrap): a reg32_3d register front-end in front of
// two half-duplex streams, stream 0 from the L1 to the outside (OBI to AXI),
// stream 1 from the outside to the L1 (AXI to OBI). Every core has its own
// copy of the registers behind the per-core demux, so the cores program their
// copies without sharing anything; reading NEXT_ID of a stream launches the
// copy programmed in the registers of the core on that stream and returns its
// id, and the copy is done once the DONE_ID counter of the stream has reached
// it. A stream executes its copies in order. Nothing is allocated: a copy is
// only an id, the wait does not need to release anything, and the launch
// stalls the core while the request queue of the stream is full. The DMA
// clock is gated at reset; pi_cluster_open enables it.

#pragma once

#include <stdint.h>
#include <arch/pulp/drivers/cluster_eu.h>

// Transfer direction
typedef enum
{
    PI_CLUSTER_DMA_DIR_LOC2EXT = 0,  // cluster L1 -> external memory
    PI_CLUSTER_DMA_DIR_EXT2LOC = 1   // external memory -> cluster L1
} pi_cluster_dma_dir_e;

// One enqueued copy: its id and the stream it was launched on.
typedef struct pi_cluster_dma_copy_s
{
    uint32_t id;
    uint32_t stream;
} pi_cluster_dma_copy_t;


// ---------------------------------------------------------------------------
// Implementation
// ---------------------------------------------------------------------------

// Per-core register port of the iDMA (periph_demux of pulp_cluster), right
// above the event-unit demux window. The shared ports are at 0x10201800
// (cluster peripheral interconnect) and 0x10201C00 (FC).
#define __PI_CLUSTER_IDMA_BASE          0x10204400u

// reg32_3d registers, as generated for 2 streams (idma_reg32_3d_reg_pkg.sv)
#define __PI_CLUSTER_IDMA_CONF          (__PI_CLUSTER_IDMA_BASE + 0x000u)
#define __PI_CLUSTER_IDMA_NEXT_ID(s)    (__PI_CLUSTER_IDMA_BASE + 0x00Cu + 4u * (s))
#define __PI_CLUSTER_IDMA_DONE_ID(s)    (__PI_CLUSTER_IDMA_BASE + 0x014u + 4u * (s))
#define __PI_CLUSTER_IDMA_DST_ADDR      (__PI_CLUSTER_IDMA_BASE + 0x0D0u)
#define __PI_CLUSTER_IDMA_SRC_ADDR      (__PI_CLUSTER_IDMA_BASE + 0x0D8u)
#define __PI_CLUSTER_IDMA_LENGTH        (__PI_CLUSTER_IDMA_BASE + 0x0E0u)
#define __PI_CLUSTER_IDMA_DST_STRIDE_2  (__PI_CLUSTER_IDMA_BASE + 0x0E8u)
#define __PI_CLUSTER_IDMA_SRC_STRIDE_2  (__PI_CLUSTER_IDMA_BASE + 0x0F0u)
#define __PI_CLUSTER_IDMA_REPS_2        (__PI_CLUSTER_IDMA_BASE + 0x0F8u)

// CONF fields
#define __PI_CLUSTER_IDMA_CONF_ENABLE_ND_BIT    10  // 0: 1D, 1: 2D, 2: 3D
#define __PI_CLUSTER_IDMA_CONF_SRC_PROT_BIT     12
#define __PI_CLUSTER_IDMA_CONF_DST_PROT_BIT     15
#define __PI_CLUSTER_IDMA_PROT_AXI      0u
#define __PI_CLUSTER_IDMA_PROT_OBI      1u

// CONF of each direction, 1D (add 1 << ENABLE_ND_BIT for 2D)
#define __PI_CLUSTER_IDMA_CONF_LOC2EXT \
    ((__PI_CLUSTER_IDMA_PROT_OBI << __PI_CLUSTER_IDMA_CONF_SRC_PROT_BIT) | \
     (__PI_CLUSTER_IDMA_PROT_AXI << __PI_CLUSTER_IDMA_CONF_DST_PROT_BIT))
#define __PI_CLUSTER_IDMA_CONF_EXT2LOC \
    ((__PI_CLUSTER_IDMA_PROT_AXI << __PI_CLUSTER_IDMA_CONF_SRC_PROT_BIT) | \
     (__PI_CLUSTER_IDMA_PROT_OBI << __PI_CLUSTER_IDMA_CONF_DST_PROT_BIT))

// The stream of a direction is the direction itself: stream 0 goes out of the
// L1 (LOC2EXT = 0), stream 1 into it (EXT2LOC = 1).

static inline void __pi_cluster_idma_write(uint32_t addr, uint32_t value)
{
    *(volatile uint32_t *)addr = value;
}

static inline uint32_t __pi_cluster_idma_read(uint32_t addr)
{
    return *(volatile uint32_t *)addr;
}

// Program the endpoints of a copy: src and dst from the direction.
static inline void __pi_cluster_idma_set(uint32_t ext, uint32_t loc,
                                         pi_cluster_dma_dir_e dir)
{
    __pi_cluster_idma_write(__PI_CLUSTER_IDMA_SRC_ADDR,
        dir == PI_CLUSTER_DMA_DIR_EXT2LOC ? ext : loc);
    __pi_cluster_idma_write(__PI_CLUSTER_IDMA_DST_ADDR,
        dir == PI_CLUSTER_DMA_DIR_EXT2LOC ? loc : ext);
}

// Launch the copy programmed in the registers on the stream of `dir`.
static inline void __pi_cluster_idma_launch(pi_cluster_dma_dir_e dir,
                                            pi_cluster_dma_copy_t *copy)
{
    __asm__ __volatile__("" ::: "memory");
    uint32_t id = __pi_cluster_idma_read(__PI_CLUSTER_IDMA_NEXT_ID(dir));
    if (copy)
    {
        copy->id = id;
        copy->stream = dir;
    }
}

// ---------------------------------------------------------------------------
// API
// ---------------------------------------------------------------------------

// Enqueue a 1D copy of `size` bytes between `ext` and `loc`.
static inline void pi_cluster_dma_copy(uint32_t ext, uint32_t loc, uint32_t size,
    pi_cluster_dma_dir_e dir, pi_cluster_dma_copy_t *copy)
{
    __pi_cluster_idma_set(ext, loc, dir);
    __pi_cluster_idma_write(__PI_CLUSTER_IDMA_LENGTH, size);
    __pi_cluster_idma_write(__PI_CLUSTER_IDMA_CONF,
        dir == PI_CLUSTER_DMA_DIR_EXT2LOC ? __PI_CLUSTER_IDMA_CONF_EXT2LOC
                                          : __PI_CLUSTER_IDMA_CONF_LOC2EXT);
    __pi_cluster_idma_launch(dir, copy);
}

// Enqueue a 2D copy: `size` bytes in total, walked on the ext side as lines
// of `length` bytes spaced by `stride` bytes. The loc side is linear.
static inline void pi_cluster_dma_copy_2d(uint32_t ext, uint32_t loc, uint32_t size,
    uint32_t stride, uint32_t length,
    pi_cluster_dma_dir_e dir, pi_cluster_dma_copy_t *copy)
{
    __pi_cluster_idma_set(ext, loc, dir);
    __pi_cluster_idma_write(__PI_CLUSTER_IDMA_LENGTH, length);
    __pi_cluster_idma_write(__PI_CLUSTER_IDMA_SRC_STRIDE_2,
        dir == PI_CLUSTER_DMA_DIR_EXT2LOC ? stride : length);
    __pi_cluster_idma_write(__PI_CLUSTER_IDMA_DST_STRIDE_2,
        dir == PI_CLUSTER_DMA_DIR_EXT2LOC ? length : stride);
    __pi_cluster_idma_write(__PI_CLUSTER_IDMA_REPS_2, size / length);
    __pi_cluster_idma_write(__PI_CLUSTER_IDMA_CONF,
        (1u << __PI_CLUSTER_IDMA_CONF_ENABLE_ND_BIT) |
        (dir == PI_CLUSTER_DMA_DIR_EXT2LOC ? __PI_CLUSTER_IDMA_CONF_EXT2LOC
                                           : __PI_CLUSTER_IDMA_CONF_LOC2EXT));
    __pi_cluster_idma_launch(dir, copy);
}

// True once the copy has completed (non-blocking).
static inline int pi_cluster_dma_done(pi_cluster_dma_copy_t *copy)
{
    uint32_t done = __pi_cluster_idma_read(__PI_CLUSTER_IDMA_DONE_ID(copy->stream));
    return (int32_t)(done - copy->id) >= 0;
}

// Block until the copy completed, sleeping on the DMA end-of-transfer event.
// The event is raised to every core at each completion, so the core checks
// its copy again after each one.
static inline void pi_cluster_dma_wait(pi_cluster_dma_copy_t *copy)
{
    while (!pi_cluster_dma_done(copy))
    {
        cluster_eu_evt_mask_wait_clear(1u << CLUSTER_EU_DMA0_EVENT);
    }
}

// Wait for the copy without sleeping the core: same completion as
// pi_cluster_dma_wait, polled. For measurements which count active cycles.
static inline void pi_cluster_dma_busy_wait(pi_cluster_dma_copy_t *copy)
{
    while (!pi_cluster_dma_done(copy))
        ;
}
