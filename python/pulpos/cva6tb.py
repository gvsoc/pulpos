# SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
#
# SPDX-License-Identifier: Apache-2.0
#
# Authors: Germain Haugou (germain.haugou@gmail.com)

"""PulpOS on cva6tb, the board of the standalone testbench of the CVA6 RTL
(gvsoc/pulp/cva6tb.py, test/hw/cva6tb_soc.sv of pulp-platform/cva6)."""

from typing import Any, List, Tuple

from pulpos import cva6

BOARD = cva6.Cva6Board(
    name='cva6tb',
    mem_start=0x80000000, mem_size=0x10000000,
    # Its simulation console, a byte sink which prints a line at each newline
    console=0x10001000, console_width=4,
    # Its end-of-computation register, bit 0 ends the simulation
    eoc=0x10000004, eoc_tb=True,
)


def new_executable(name, target, parameters: List[Tuple[str, Any]] | None=None):
    return cva6.new_executable(name, target, BOARD, parameters=parameters)
