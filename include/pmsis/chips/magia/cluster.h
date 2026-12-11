// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

/*
 * The PULP cluster of a MAGIA v4 tile (pulpos.magia_v4), through the
 * PulpOS cluster API: the control core opens the cluster and sends it tasks,
 * which run on cluster core 0 and fork teams on the cluster cores. The
 * synchronous subset of the API: no asynchronous task, no task sent back to
 * the control core, no L1 allocator (the data go to the L1 with
 * PI_CL_L1_GLOBAL, or the .l1 section for uninitialized ones).
 */

#pragma once

#include <stdint.h>
#include <stddef.h>
#include <pmsis/kernel/kernel.h>
#include <arch/magia/kernel/hal_regs.h>

typedef struct pi_cluster_conf
{
    int cid;
} pi_cluster_conf_t;

typedef struct pi_cluster
{
    pi_cluster_conf_t conf;
    int open_count;
} pi_cluster_t;

#define PI_CL_NB_CORE                   CONFIG_CLUSTER_NB_CORE
#define PI_CL_NB_PE                     PI_CL_NB_CORE
#define PI_CL_DEFAULT_SLAVE_STACK_SIZE  CONFIG_MAGIA_CL_STACK_SIZE

#define PI_BSP_CLUSTER_CONF(user_cid) { .cid = (user_cid) }
#define PI_BSP_CLUSTER_INST(instance_name, user_conf) \
pi_cluster_t instance_name = { .conf = user_conf }
#define PI_BSP_CLUSTER_DECL(instance_name) extern pi_cluster_t instance_name

PI_BSP_CLUSTER_DECL(pi_bsp_cluster_0);
#define PI_BSP_CLUSTER(x) ((pi_device_t *)(&pi_bsp_cluster_##x))

// Initialized data in the L1 of the tile, copied from the L2 at boot
#define PI_CL_L1_GLOBAL  __attribute__((section(".l1_data")))

typedef struct pi_cluster_task
{
    void (*entry)(void *arg);     // runs on cluster core 0
    void *arg;
    struct pi_cluster_task *next;
    // The stacks of the cluster cores are fixed (CONFIG_MAGIA_CL_STACK_SIZE)
    unsigned int slave_stack_size;
    int status;
} pi_cluster_task_t;

int pi_cluster_open(pi_device_t *device);
void pi_cluster_close(pi_device_t *device);

static inline pi_cluster_task_t *pi_cluster_task(pi_cluster_task_t *task,
                                                 void (*entry)(void *), void *arg)
{
    task->entry = entry;
    task->arg = arg;
    task->next = NULL;
    task->slave_stack_size = PI_CL_DEFAULT_SLAVE_STACK_SIZE;
    task->status = 0;
    return task;
}

static inline pi_cluster_task_t *pi_cluster_task_stacks(pi_cluster_task_t *task,
                                                        unsigned int stack_size)
{
    task->slave_stack_size = stack_size;
    return task;
}

// Runs the task on cluster core 0 and returns once it is done
int pi_cluster_send_task_to_cl(pi_device_t *device, pi_cluster_task_t *task);

// Runs entry(arg) on cluster cores 0 to nb_cores - 1 (all of them for 0),
// from cluster core 0, and returns once all have returned
void pi_cl_team_fork(int nb_cores, void (*entry)(void *arg), void *arg);

// The hardware barrier of the cores of the current team
static inline void pi_cl_team_barrier(void)
{
    int value;
    __asm__ volatile ("cv.elw %0, 0(%1)" : "=r" (value)
        : "r" (MAGIA_CL_EU_BARRIER_WAIT_CLEAR) : "memory");
    (void)value;
}

int pi_cl_team_nb_cores(void);

static inline int __pi_magia_hartid(void)
{
    int hartid;
    __asm__ volatile ("csrr %0, mhartid" : "=r" (hartid));
    return hartid;
}

// Id of a cluster core in its cluster, of a control core its tile
static inline int pi_core_id(void)
{
    int hartid = __pi_magia_hartid();
    if (hartid >= CONFIG_MAGIA_CLUSTER_HART_BASE)
    {
        return (hartid - CONFIG_MAGIA_CLUSTER_HART_BASE) % CONFIG_CLUSTER_NB_CORE;
    }
    return hartid;
}

static inline int pi_cluster_id(void)
{
    return 0;
}

static inline int pi_is_fc(void)
{
    return __pi_magia_hartid() < CONFIG_MAGIA_CLUSTER_HART_BASE;
}
