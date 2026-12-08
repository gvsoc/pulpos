# SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
#
# SPDX-License-Identifier: Apache-2.0
#
# Authors: Germain Haugou (germain.haugou@gmail.com)

"""PulpOS on ara_v2, CVA6 with the Ara vector unit (gvsoc/pulp/ara_v2.py), with
the memory map of the Ara apps (apps/common/link.ld of pulp-platform/ara)."""

from typing import Any, List, Tuple

from pulpos import cva6

BOARD = cva6.Cva6Board(
    name='ara',
    mem_start=0x80000000, mem_size=0x02000000,
    # fake_uart of the Ara apps
    console=0xC0000000, console_width=1,
    # eoc_address_reg of the Ara apps
    eoc=0xD0000000, eoc_tb=False,
    vector=True, toolchain='llvm',
)


def new_executable(name, target, parameters: List[Tuple[str, Any]] | None=None):
    return cva6.new_executable(name, target, BOARD, parameters=parameters)
