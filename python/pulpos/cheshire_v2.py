# SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
#
# SPDX-License-Identifier: Apache-2.0
#
# Authors: Germain Haugou (germain.haugou@gmail.com)

"""PulpOS on Cheshire (pulp-platform/cheshire), the GVSoC target cheshire_v2
(gvsoc/pulp/cheshire_v2.py) and its RTL with the simulation testbench, which
loads the program through JTAG and starts the core at its entry point."""

from typing import Any, List, Tuple

from pulpos import cva6

BOARD = cva6.Cva6Board(
    name='cheshire',
    # The DRAM (behind the LLC), as Cheshire's *.dram programs: room for the
    # programs and their data, the SPM having 64 KB
    mem_start=0x80000000, mem_size=0x00800000,
    # Its UART, on the 200 MHz clock of the testbench, at the baud rate of
    # the testbench (vip_cheshire_soc.sv), which prints its lines
    console=0x03002000, console_width=1,
    uart=True, uart_freq=200000000, uart_baud=115200,
    # SCRATCH_2 of the SoC registers: (status << 1) | 1, which the testbench
    # waits for and the model ends the simulation with, as Cheshire's crt0
    eoc=0x03000008, eoc_tb=True,
    # The testbench loads the whole image through JTAG, the stack and the
    # .bss included (zeros), at about 4 KB/s of wall time: a stack of 16 KB
    # rather than 64 KB takes 12 s off each run
    stack_size=0x4000,
    # Its CLINT, on the 32768 Hz RTC of the testbench
    clint=0x02040000, rtc_freq=32768,
    # Up to 4 cores (cheshire_v2's soc/nb_cores, the testbench configurations
    # 4 and 5 of the RTL): with the multicore option, every hart runs main on
    # a stack of 8 KB
    max_harts=4, soc_regs=0x03000000, hart_stack_size=0x2000,
)


def new_executable(name, target, parameters: List[Tuple[str, Any]] | None=None):
    return cva6.new_executable(name, target, BOARD, parameters=parameters)
