// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

// MAGIA v4 (pulpos.magia_v4): boot of the control core and the cluster
// driver.
//
// The cluster cores boot at __pi_cluster_entry (crt0.S) once
// pi_cluster_open set CLUSTER_BINARY and enabled their fetch; each reports
// it is up through CLUSTER_READY, which the control core waits for. Core 0
// then waits for CLUSTER_START (event 13), runs the task posted in the job
// slot and reports it through CLUSTER_DONE, an event of the control core,
// which sleeps on it. The other cores wait on the dispatch FIFO of the event
// unit for the forks of core 0, and join barrier 0 when their entry returns:
// the team API is the one of the PULP cluster, whose event unit the cluster
// has.

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <kernel/hal.h>

PI_BSP_CLUSTER_INST(pi_bsp_cluster_0, PI_BSP_CLUSTER_CONF(0));

// The PI_CL_L1_GLOBAL data, in the L1, and their image in the L2 (link.ld)
extern uint8_t __cluster_l1_data_start[];
extern uint8_t __cluster_l1_data_end[];
extern uint8_t __cluster_l1_data_load[];

extern void __pi_cluster_entry(void);

typedef struct
{
    void (*entry)(void *);
    void *arg;
    volatile int done;
} __pi_cluster_job_t;

// Shared by the control core and the cluster, in the L1 of the tile
static __attribute__((section(".l1"))) __pi_cluster_job_t __pi_cluster_job;
static __attribute__((section(".l1"))) volatile int __pi_cluster_team_nb_cores;

static int __pi_cluster_booted;

// A buffer per cluster core, and one for the control core
static char __pi_libc_buffer[CONFIG_CLUSTER_NB_CORE + 1][PI_LIBC_PUTC_BUFFER_SIZE];
static int __pi_libc_buffer_index[CONFIG_CLUSTER_NB_CORE + 1];

#define REG(addr) (*(volatile uint32_t *)(addr))

static inline uint32_t __pi_magia_elw(uint32_t addr)
{
    uint32_t value;
    __asm__ volatile ("cv.elw %0, 0(%1)" : "=r" (value) : "r" (addr) : "memory");
    return value;
}

void __pi_init_soc()
{
    size_t size = __cluster_l1_data_end - __cluster_l1_data_start;
    if (size)
    {
        memcpy(__cluster_l1_data_start, __cluster_l1_data_load, size);
    }
}


// ---------------------------------------------------------------------------
// Cluster side
// ---------------------------------------------------------------------------

void pi_cl_team_fork(int nb_cores, void (*entry)(void *), void *arg)
{
    if (nb_cores <= 0 || nb_cores > CONFIG_CLUSTER_NB_CORE)
    {
        nb_cores = CONFIG_CLUSTER_NB_CORE;
    }

    // Barrier 0 joins the team, core 0 included, the workers get entry and
    // arg from the dispatch FIFO
    uint32_t team_mask = (1u << nb_cores) - 1;
    uint32_t worker_mask = team_mask & ~1u;

    __pi_cluster_team_nb_cores = nb_cores;
    REG(MAGIA_CL_EU_BARRIER_TRIGGER_MASK) = team_mask;
    REG(MAGIA_CL_EU_BARRIER_TARGET_MASK) = team_mask;

    if (worker_mask)
    {
        __asm__ volatile ("" ::: "memory");
        REG(MAGIA_CL_EU_DISPATCH_TEAM) = worker_mask;
        REG(MAGIA_CL_EU_DISPATCH_FIFO) = (uint32_t)(uintptr_t)entry;
        REG(MAGIA_CL_EU_DISPATCH_FIFO) = (uint32_t)(uintptr_t)arg;
    }

    entry(arg);

    // The workers are done once they reached the closing barrier
    (void)__pi_magia_elw(MAGIA_CL_EU_BARRIER_WAIT_CLEAR);
    __pi_cluster_team_nb_cores = 1;
}

int pi_cl_team_nb_cores(void)
{
    return __pi_cluster_team_nb_cores;
}

// The C part of every cluster core (crt0.S), with its id
void __attribute__((noreturn)) __pi_cluster_main(int id)
{
    REG(MAGIA_CL_EU_MASK_OR) = (1u << MAGIA_CL_EVENT_BARRIER) | (1u << MAGIA_CL_EVENT_DISPATCH);

    if (id != 0)
    {
        REG(MAGIA_CLUSTER_READY) = 1;
        while (1)
        {
            void (*entry)(void *) = (void (*)(void *))__pi_magia_elw(MAGIA_CL_EU_DISPATCH_FIFO);
            void *arg = (void *)__pi_magia_elw(MAGIA_CL_EU_DISPATCH_FIFO);
            entry(arg);
            (void)__pi_magia_elw(MAGIA_CL_EU_BARRIER_WAIT_CLEAR);
        }
    }

    REG(MAGIA_CL_EU_MASK_OR) = 1u << MAGIA_CL_EVENT_START;
    __pi_cluster_team_nb_cores = 1;
    REG(MAGIA_CLUSTER_READY) = 1;
    while (1)
    {
        (void)__pi_magia_elw(MAGIA_CL_EU_EVENT_WAIT_CLEAR);
        if (__pi_cluster_job.entry && !__pi_cluster_job.done)
        {
            __pi_cluster_job.entry(__pi_cluster_job.arg);
            __pi_cluster_job.done = 1;
            __asm__ volatile ("" ::: "memory");
            REG(MAGIA_CLUSTER_DONE) = 1;
        }
    }
}


// ---------------------------------------------------------------------------
// Control core side
// ---------------------------------------------------------------------------

int pi_cluster_open(pi_device_t *dev)
{
    pi_cluster_t *device = (pi_cluster_t *)dev;

    if (device->open_count++ != 0 || __pi_cluster_booted)
    {
        return 0;
    }
    __pi_cluster_booted = 1;

    __pi_cluster_job.entry = NULL;
    __pi_cluster_job.done = 0;
    REG(MAGIA_FC_EU_MASK_OR) = 1u << MAGIA_FC_EVENT_CLUSTER_DONE;

    REG(MAGIA_CLUSTER_BINARY) = (uint32_t)(uintptr_t)__pi_cluster_entry;
    REG(MAGIA_CLUSTER_FETCH_EN) = 1;
    // Every core counted itself
    while (REG(MAGIA_CLUSTER_READY) == 0);

    return 0;
}

void pi_cluster_close(pi_device_t *dev)
{
    pi_cluster_t *device = (pi_cluster_t *)dev;
    if (device->open_count > 0)
    {
        device->open_count--;
    }
    // The cores stay in their wait loops, where the next open finds them
}

int pi_cluster_send_task_to_cl(pi_device_t *device, pi_cluster_task_t *task)
{
    (void)device;

    __pi_cluster_job.entry = task->entry;
    __pi_cluster_job.arg = task->arg;
    __pi_cluster_job.done = 0;
    __asm__ volatile ("" ::: "memory");
    REG(MAGIA_CLUSTER_START) = 1;

    while (!__pi_cluster_job.done)
    {
        (void)__pi_magia_elw(MAGIA_FC_EU_EVENT_WAIT_CLEAR);
    }
    REG(MAGIA_CLUSTER_START) = 0;

    return task->status;
}


// ---------------------------------------------------------------------------
// printf: a line per write, a buffer per core
// ---------------------------------------------------------------------------

int __pi_libc_fputc_safe(int c, FILE *stream)
{
    (void)stream;
    int core = pi_is_fc() ? CONFIG_CLUSTER_NB_CORE : pi_core_id();
    char *buffer = __pi_libc_buffer[core];
    int *index = &__pi_libc_buffer_index[core];

    buffer[*index] = c;
    *index = *index + 1;
    if (*index == PI_LIBC_PUTC_BUFFER_SIZE || c == '\n')
    {
        __pi_libc_write(1, (uint8_t *)buffer, *index);
        *index = 0;
    }
    return 0;
}
