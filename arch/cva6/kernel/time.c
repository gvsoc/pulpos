// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

// The time services of the CVA6 boards with a CLINT (CONFIG_CVA6_CLINT): the
// uptime, the delayed events and the thread slices, on its mtime, which counts at
// CONFIG_CVA6_RTC_FREQ (the 32768 Hz RTC of Cheshire: a tick of 30.5 us, to which
// the delays are rounded up). Its only comparator, mtimecmp, is armed for the
// nearest of the first delayed event and the end of the slice. The CLINT is
// accessed in 32-bit halves, as Cheshire's drivers do (sw/lib/dif/clint.c).

#include <stdint.h>
#include <stddef.h>
#include <pmsis/kernel/irq.h>
#include <pmsis/kernel/event.h>
#include <pmsis/kernel/time.h>
#include <kernel/hal.h>
#ifdef CONFIG_THREAD
#include <pmsis/kernel/thread.h>
#endif

#if defined(CONFIG_IRQ) && defined(CONFIG_EVENT)

#if defined(CONFIG_THREAD_PREEMPTION)
#define PI_TIME_SLICE_US (CONFIG_THREAD_SLICE)
#endif

typedef struct
{
    // The delayed events, by increasing time (mtime ticks, in their time field)
    pi_evt_t *first_event_delayed;
#if defined(PI_TIME_SLICE_US)
    // The end of the current slice, and the length of one, in ticks
    uint64_t slice_end;
    uint64_t slice_ticks;
#endif
} __pi_time_data_t;

static __pi_time_data_t __pi_time_data;

static inline uint64_t __pi_time_ticks()
{
    volatile uint32_t *mtime = (volatile uint32_t *)PI_CVA6_CLINT_MTIME;
    uint32_t hi, lo;
    do
    {
        hi = mtime[1];
        lo = mtime[0];
    } while (hi != mtime[1]);
    return ((uint64_t)hi << 32) | lo;
}

static inline void __pi_time_cmp_set(uint64_t value)
{
    volatile uint32_t *cmp = (volatile uint32_t *)PI_CVA6_CLINT_MTIMECMP;
    // No intermediate value below the target
    cmp[0] = 0xffffffff;
    cmp[1] = value >> 32;
    cmp[0] = (uint32_t)value;
}

static inline uint64_t __pi_time_us_to_ticks(uint64_t us)
{
    uint64_t ticks = (us * CONFIG_CVA6_RTC_FREQ + 999999) / 1000000;
    return ticks ? ticks : 1;
}

// The comparator, for the nearest deadline
static void __pi_time_arm()
{
    uint64_t next = UINT64_MAX;

    if (__pi_time_data.first_event_delayed)
    {
        next = __pi_time_data.first_event_delayed->time;
    }
#if defined(PI_TIME_SLICE_US)
    if (__pi_time_data.slice_end < next)
    {
        next = __pi_time_data.slice_end;
    }
#endif

    __pi_time_cmp_set(next);
}

static void __pi_time_handler(void *arg)
{
    (void)arg;
    uint64_t now = __pi_time_ticks();

    // The delayed events whose time has come
    while (__pi_time_data.first_event_delayed &&
        __pi_time_data.first_event_delayed->time <= now)
    {
        pi_evt_t *event = __pi_time_data.first_event_delayed;
        // Dequeued before being notified, in case it is a callback
        __pi_time_data.first_event_delayed = event->next;
        pi_evt_notify_unsafe(event);
    }

#if defined(PI_TIME_SLICE_US)
    // The end of the slice: the next one, missed ones skipped
    if (now >= __pi_time_data.slice_end)
    {
        do
        {
            __pi_time_data.slice_end += __pi_time_data.slice_ticks;
        } while (now >= __pi_time_data.slice_end);

        pi_thread_slice_check();
    }
#endif

    __pi_time_arm();
}

uint64_t pi_time_get_us()
{
    return __pi_time_ticks() * 1000000 / CONFIG_CVA6_RTC_FREQ;
}

void pi_evt_notify_delayed_unsafe(pi_evt_t *event, uint32_t delay)
{
    uint64_t time = __pi_time_ticks() + __pi_time_us_to_ticks(delay);
    pi_evt_t *current = __pi_time_data.first_event_delayed, *prev = NULL;

    event->time = time;

    // After the events of the same time or before
    while (current && current->time <= time)
    {
        prev = current;
        current = current->next;
    }

    event->next = current;
    if (prev)
    {
        prev->next = event;
    }
    else
    {
        __pi_time_data.first_event_delayed = event;
        __pi_time_arm();
    }
}

void pi_evt_timed_cancel_unsafe(pi_evt_t *event)
{
    pi_evt_t *current = __pi_time_data.first_event_delayed, *prev = NULL;

    while (current)
    {
        if (current == event)
        {
            if (prev)
            {
                prev->next = current->next;
            }
            else
            {
                __pi_time_data.first_event_delayed = current->next;
            }
            break;
        }

        prev = current;
        current = current->next;
    }
}

void pi_time_wait_us(int time)
{
    int irq = pi_irq_lock();
    pi_evt_t event;
    pi_evt_notify_delayed_unsafe(pi_evt_sig_init(&event), time);
    pi_evt_sig_wait_unsafe(&event);
    pi_irq_unlock(irq);
}

// After __pi_irq_init (constructors run after it, kernel/init.c)
void __attribute__((constructor)) __pi_time_init()
{
    __pi_time_data.first_event_delayed = NULL;
#if defined(PI_TIME_SLICE_US)
    __pi_time_data.slice_ticks = __pi_time_us_to_ticks(PI_TIME_SLICE_US);
    __pi_time_data.slice_end = __pi_time_ticks() + __pi_time_data.slice_ticks;
#endif
    __pi_time_arm();

    pi_irq_handler_set(PI_IRQ_TIMER, __pi_time_handler, NULL);
    pi_irq_enable(PI_IRQ_TIMER);
}

#endif
