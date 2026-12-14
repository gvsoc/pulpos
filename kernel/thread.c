// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

#include <string.h>
#include <pmsis/kernel/thread.h>
#include <kernel/hal.h>
#include <stddef.h>

// The offsets the assembly uses (thread_data.h, event_data.h), on rv32 and rv64
_Static_assert(offsetof(pi_thread_t, regs.mepc) == PI_THREAD_T_REGS_MEPC, "thread layout");
_Static_assert(offsetof(pi_thread_t, next) == PI_THREAD_T_NEXT, "thread layout");
_Static_assert(offsetof(pi_thread_t, first_task) == PI_THREAD_T_FIRST_TASK, "thread layout");
_Static_assert(offsetof(pi_thread_t, status) == PI_THREAD_T_STATUS, "thread layout");
_Static_assert(offsetof(pi_thread_t, event) == PI_THREAD_T_EVENT, "thread layout");
_Static_assert(offsetof(pi_thread_t, not_waiting) == PI_THREAD_T_NOT_WAITING, "thread layout");
_Static_assert(offsetof(pi_evt_t, next) == PI_EVT_T_NEXT, "event layout");
_Static_assert(offsetof(pi_evt_t, thread) == PI_EVT_T_THREAD, "event layout");
#if defined(__PLATFORM_GVSOC__)
#if defined(__GVSOC_GUI__) || defined(CONFIG_STACK_CHECK)
#include <gvsoc.h>
#endif
#endif

#if defined(CONFIG_STACK_CHECK)
// Main stack bounds from the linker script
extern unsigned char stack_start[];
extern unsigned char stack[];
#endif

// Scheduler state, one instance per core (PI_CORE_LOCAL).
// Queues of ready thread, one per priority.
PI_CORE_LOCAL pi_thread_queue_t __pi_thread_ready_queues[PI_THREAD_MAX_PRIORITIES];
// Mask giving the queues containing at least one ready thread. One bit per queue.
PI_CORE_LOCAL uint_t __pi_thread_ready;
// Current thread which has been the last to execute. It can either be currently running or
// blocked if no other thread can be scheduled
PI_CORE_LOCAL pi_thread_t *__pi_thread_current;
// Tell if the current thread is running or not, as it could be the current but not running if
// no other thread can be scheduled
PI_CORE_LOCAL int __pi_thread_current_running;
// Set to 1 when we should check if a higher priority thread should be scheduled when leaving
// interrupt handler
PI_CORE_LOCAL char __pi_thread_resched;
// Set to 1 when we should force the scheduler to schedule a new thread when leaving the
// interrupt handler. This is used to end the current thread slice
PI_CORE_LOCAL char __pi_thread_force_resched;
// Thread storage for the thread the core starts with (main on the first core)
PI_CORE_LOCAL pi_thread_t __pi_thread_main;

#if defined(__PLATFORM_GVSOC__)
#if defined(__GVSOC_GUI__)
// Store the VCD trace used to send to the profiler information about thread lifecycle. Each core
// model has its own traces, so these are per-core.
PI_CORE_LOCAL int __pi_thread_vcd_lifecycle;
// Store the VCD trace used to tell the profiler the current thread
PI_CORE_LOCAL int __pi_thread_vcd_current;
#endif
#endif

// Send the thread name to the profiler
static void __pi_thread_name_set(pi_thread_t *thread, const char *name)
{
#if defined(__PLATFORM_GVSOC__)
#if defined(__GVSOC_GUI__)
    int irq = pi_irq_lock();
    gv_vcd_dump_trace(__pi_thread_vcd_lifecycle, 2);
    gv_vcd_dump_trace(__pi_thread_vcd_lifecycle, (uint32_t)thread);

    if (name)
    {
        while(1)
        {
            gv_vcd_dump_trace(__pi_thread_vcd_lifecycle, (uint32_t)*name);
            if (*name == 0)
            {
                break;
            }
            name++;
        }
    }
    else
    {
        gv_vcd_dump_trace(__pi_thread_vcd_lifecycle, 0);
    }
#endif
#endif
}

// Enqueue a thread to the tail of a thread queue.
static inline void __attribute__((always_inline)) __pi_thread_enqueue(pi_thread_queue_t *queue,
        pi_thread_t *thread)
{
    if (queue->first == NULL)
    {
        queue->first = thread;
    }
    else
    {
        queue->last->next = thread;
    }

    thread->next = NULL;
    queue->last = thread;
}

// Initialize a thread state after creation so that it is ready to be scheduled
static void __pi_thread_state_init(pi_thread_t *thread)
{
    thread->finished = 0;
    thread->priority = 0;
    thread->first_task = NULL;
    thread->ready = 0;
    thread->not_waiting = 1;
}

void pi_thread_yield()
{
    int irq = pi_irq_lock();
    if (__pi_thread_ready)
    {
        __pi_thread_switch_to_next();
    }
    pi_irq_unlock(irq);
}

void pi_thread_exit()
{
    pi_irq_lock();
    pi_thread_t *thread = __pi_thread_current;
    thread->finished = 1;
    thread->ready = 0;
    if (thread->event)
    {
        pi_evt_notify_unsafe(thread->event);
    }

#if defined(__PLATFORM_GVSOC__)
#if defined(__GVSOC_GUI__)
    gv_vcd_dump_trace(__pi_thread_vcd_lifecycle, 3);
    gv_vcd_dump_trace(__pi_thread_vcd_lifecycle, (uint32_t)thread);
#endif
#endif

    __pi_thread_deschedule();
}

// Init the thread saved context so that it can start executing after first context switch to it
static void __pi_thread_init(pi_thread_t *thread, void (*entry)(void *), void *arg,
    int priority, void *stack, unsigned int stack_size, pi_evt_t *event)
{
#ifdef CONFIG_THREAD_SAVE_FP
    // The frame of the FP registers which the first switch to it pops (thread_asm.S)
    thread->regs.sp = (long)stack + stack_size - PI_THREAD_FP_FRAME;
#else
    thread->regs.sp = (long)stack + stack_size;
#endif
#ifdef PI_THREAD_MSTATUS_INIT
    // The state the arch starts a thread with (its first switch restores it), e.g. the
    // privilege an mret returns to and the FPU state on a core with user mode and an FPU
    thread->regs.mstatus = PI_THREAD_MSTATUS_INIT;
#endif
    thread->regs.ra = (long)__pi_thread_start;
    thread->regs.s0 = (long)entry;
    thread->regs.s1 = (long)arg;
    thread->regs.s2 = (long)pi_thread_exit;
    thread->priority = priority;
    thread->event = event;
    thread->status = 0;
#if defined(CONFIG_STACK_CHECK)
    thread->stack_base = (uint_t)stack;
    thread->stack_size = stack_size;
#endif
}

// Init thread queue
static void __pi_thread_queue_init(pi_thread_queue_t *queue)
{
    queue->first = NULL;
}

void __pi_thread_sched_init()
{
    pi_thread_t *main_thread = &__pi_thread_main;

    for (int i=0; i<PI_THREAD_MAX_PRIORITIES; i++)
    {
        __pi_thread_queue_init(&__pi_thread_ready_queues[i]);
    }
    __pi_thread_ready = 0;

#if defined(__PLATFORM_GVSOC__)
#if defined(__GVSOC_GUI__)
    // The traces of the calling core: the simulator resolves their names relative to it
    __pi_thread_vcd_lifecycle = gv_vcd_open_trace("thread_lifecycle");
    __pi_thread_vcd_current = gv_vcd_open_trace("thread_current");

    // Set main thread tid
    gv_vcd_dump_trace(__pi_thread_vcd_lifecycle, 4);
    gv_vcd_dump_trace(__pi_thread_vcd_lifecycle, (uint32_t)main_thread);
#endif
#endif

    // Initialize the main thread so that it is handled like any other thread
    __pi_thread_current = main_thread;
    __pi_thread_state_init(main_thread);
#if defined(CONFIG_STACK_CHECK)
    main_thread->stack_base = (uint_t)stack_start;
    main_thread->stack_size = (uint_t)(stack - stack_start);
#endif
    main_thread->ready = 1;
    main_thread->priority = 0;
    __pi_thread_current_running = 1;
    __pi_thread_resched = 0;
    __pi_thread_force_resched = 0;
}

int pi_thread_create(pi_thread_t *thread, const char *name, void (*entry)(void *), void *arg, int priority,
    void *stack, unsigned int stack_size, pi_evt_t *event)
{
    int irq = pi_irq_lock();
    __pi_thread_state_init(thread);
    __pi_thread_init(thread, entry, arg, priority, stack, stack_size, event);
    __pi_thread_enqueue_ready(thread);

#if defined(__PLATFORM_GVSOC__)
#if defined(__GVSOC_GUI__)
    gv_vcd_dump_trace(__pi_thread_vcd_lifecycle, 1);
    gv_vcd_dump_trace(__pi_thread_vcd_lifecycle, (uint32_t)thread);
    __pi_thread_name_set(thread, name);
#endif
#endif

    pi_irq_unlock(irq);

    return 0;
}

// Dequeue and get highest priority ready thread
static pi_thread_t *__pi_thread_dequeue_ready()
{
    int priority = __pi_thread_get_highest_prio();
    // Get and dequeue from queue
    pi_thread_t *thread = __pi_thread_dequeue_first(&__pi_thread_ready_queues[priority]);
    // And update the mask so that the scheduler do not try to schedule from this queue if it is
    // empty
    if (__pi_thread_ready_queues[priority].first == NULL)
    {
        __pi_thread_ready = __BITCLR_R(__pi_thread_ready, 1, priority);
    }
    return thread;
}

void __pi_thread_enqueue_ready(pi_thread_t *thread)
{
    int priority = thread->priority;
    thread->ready = 1;
    // Enqueue to the right priority
    __pi_thread_enqueue(&__pi_thread_ready_queues[priority], thread);
    // Update the priority mask so that the scheduler knows a thread is ready there
    __pi_thread_ready = __BITSET_R(__pi_thread_ready, 1, priority);
}

void __pi_thread_switch_to_next()
{
    pi_thread_t *current = __pi_thread_current;
    pi_thread_t *next = __pi_thread_dequeue_ready();
    __pi_thread_current = next;

    // Only switch if next thread is different
    if (next != current)
    {
        // Current thread may still be ready, in which case it needs to be in the ready queue
        if (current->ready)
        {
            __pi_thread_enqueue_ready(current);
        }

        // If the current thread is currently blocked in the sleep loop, we have to make sure
        // it will go out of the loop the next time it is scheduled.
        // For that we modified the curent mepc since it will be saved by __pi_thread_switch
        if (!__pi_thread_current_running)
        {
            asm volatile ("csrw %0, %1" :  : "I" (0x341), "r" (__pi_thread_sleep_wakeup) );
        }

        __pi_thread_current_running = 1;

        // We might have entered irq handler from fast mode. Since we're breaking
        // control flow, we need to switch back to normal mode. Vectored mode
        // (bit 0), as in event_asm.S: cores like the CV32E40P need it.
        asm volatile ("csrw %0, %1" :  : "I" (CSR_MTVEC), "r" (__pi_linker_irq_vector_base() | 1) );

#if defined(__PLATFORM_GVSOC__)
#if defined(__GVSOC_GUI__)
        gv_vcd_dump_trace(__pi_thread_vcd_current, (uint32_t)next);
#endif
#endif

#if defined(CONFIG_STACK_CHECK)
        // Declare the next thread's stack before switching; the simulator arms
        // the checks once SP lands inside it (the sp restore in
        // __pi_thread_switch)
        gv_stack_set((void *)next->stack_base, next->stack_size);
#endif

        // Now do the actual switch
        __pi_thread_switch(current, next);
    }
}

void __pi_thread_deschedule()
{
    if (!__pi_thread_ready)
    {
        __pi_thread_sleep();
    }
    else
    {
        __pi_thread_switch_to_next();
    }
}

void __pi_thread_slice_check()
{
    // Check if a ready thread is higher priority than current thread.
    if (__pi_thread_ready)
    {
        if (!__pi_thread_current || __pi_thread_current->priority <= __pi_thread_get_highest_prio())
        {
            __pi_thread_force_resched = 1;
        }
    }
}
