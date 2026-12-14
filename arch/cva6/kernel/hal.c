// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

#include <stdio.h>
#include <stdint.h>
#include <kernel/hal.h>

// The board registers (pulpos/cva6.py):
// - CONFIG_CVA6_CONSOLE: a character per write, CONFIG_CVA6_CONSOLE_WIDTH
//   bytes wide, or, with CONFIG_CVA6_UART, a 16550 UART (registers 4 bytes
//   apart) set up at its first use (8N1, CONFIG_CVA6_UART_DIVISOR);
// - CONFIG_CVA6_EOC: the end of computation, a 32-bit write of
//   (status << 1) | 1 with CONFIG_CVA6_EOC_TB (the testbench of the CVA6
//   RTL), or a 64-bit write of the status.

static char __pi_libc_buffer[PI_LIBC_PUTC_BUFFER_SIZE];
static int __pi_libc_buffer_index = 0;

void __pi_init_soc()
{
}

#ifdef CONFIG_CVA6_UART

#define UART_REG(offset) (*(volatile uint8_t *)(CONFIG_CVA6_CONSOLE + (offset) * 4))
#define UART_THR 0
#define UART_DLL 0
#define UART_IER 1
#define UART_DLM 1
#define UART_FCR 2
#define UART_LCR 3
#define UART_MCR 4
#define UART_LSR 5
#define UART_LSR_THRE 0x20
#define UART_LSR_TEMT 0x40

static int __pi_cva6_uart_ready = 0;

static void __pi_cva6_uart_init()
{
    UART_REG(UART_IER) = 0x00;
    // Divisor latch access
    UART_REG(UART_LCR) = 0x80;
    UART_REG(UART_DLL) = CONFIG_CVA6_UART_DIVISOR & 0xff;
    UART_REG(UART_DLM) = (CONFIG_CVA6_UART_DIVISOR >> 8) & 0xff;
    // 8 bits, no parity, one stop bit
    UART_REG(UART_LCR) = 0x03;
    // FIFOs enabled and cleared
    UART_REG(UART_FCR) = 0xC7;
    UART_REG(UART_MCR) = 0x00;
    __pi_cva6_uart_ready = 1;
}

// Waits until what was written has left the UART, the last stop bit included
static void __pi_cva6_uart_flush()
{
    if (__pi_cva6_uart_ready)
    {
        while ((UART_REG(UART_LSR) & (UART_LSR_THRE | UART_LSR_TEMT)) !=
            (UART_LSR_THRE | UART_LSR_TEMT));
    }
}

#endif

void __pi_cva6_write(uint8_t *buffer, int len)
{
#ifdef CONFIG_CVA6_UART
    if (!__pi_cva6_uart_ready)
    {
        __pi_cva6_uart_init();
    }
#endif
    for (int i = 0; i < len; i++)
    {
#ifdef CONFIG_CVA6_UART
        while (!(UART_REG(UART_LSR) & UART_LSR_THRE));
        UART_REG(UART_THR) = buffer[i];
#elif CONFIG_CVA6_CONSOLE_WIDTH == 4
        *(volatile uint32_t *)CONFIG_CVA6_CONSOLE = buffer[i];
#else
        *(volatile uint8_t *)CONFIG_CVA6_CONSOLE = buffer[i];
#endif
    }
}

void __pi_cva6_exit(int status)
{
    // The console is written by stores which may still be in flight
    __asm__ volatile ("fence" ::: "memory");
#ifdef CONFIG_CVA6_UART
    __pi_cva6_uart_flush();
#endif
#ifdef CONFIG_CVA6_EOC_TB
    *(volatile uint32_t *)CONFIG_CVA6_EOC = ((uint32_t)status << 1) | 1;
#else
    *(volatile uint64_t *)CONFIG_CVA6_EOC = (uint64_t)(int64_t)status;
#endif
    while (1)
    {
        __asm__ volatile ("wfi");
    }
}

// Any trap (crt0.S)
void __pi_cva6_trap(uint64_t cause, uint64_t epc, uint64_t tval)
{
    printf("Trap: mcause 0x%lx mepc 0x%lx mtval 0x%lx\n", (unsigned long)cause,
           (unsigned long)epc, (unsigned long)tval);
    __pi_cva6_exit(-1);
}

int __pi_libc_fputc_safe(int c, FILE *stream)
{
    char *buffer = __pi_libc_buffer;
    int *index = &__pi_libc_buffer_index;

    buffer[*index] = c;
    *index = *index + 1;

    if (*index == PI_LIBC_PUTC_BUFFER_SIZE || c == '\n')
    {
        __pi_libc_write(1, (uint8_t *)buffer, *index);
        *index = 0;
    }

    return 0;
}
