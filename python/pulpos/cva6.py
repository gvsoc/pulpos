# SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
#
# SPDX-License-Identifier: Apache-2.0
#
# Authors: Germain Haugou (germain.haugou@gmail.com)

"""PulpOS on the CVA6 boards: a single rv64 core in M-mode, the program in the
DRAM, host I/O and exit through two registers of the board. Each board has
its module (pulpos.cva6tb, pulpos.ara_v2), which gives a Cva6Board."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Any, List, Tuple

import pulpos
import gvrun.target
from gvrun.parameter import BuildParameter
from pulpos.toolchain import RiscvGccToolchain, RiscvLlvmToolchain, ToolchainConfig


_STACK_SIZE = 0x10000


@dataclass
class Cva6Board:
    """What the port needs to know about a board"""
    # Its name, CONFIG_CVA6_BOARD_<NAME>
    name: str
    # The DRAM, where the program is linked and started
    mem_start: int
    mem_size: int
    # The console: a character per write of console_width bytes
    console: int
    console_width: int
    # The end-of-computation register: a 32-bit write of (status << 1) | 1
    # (eoc_tb, the testbench of the CVA6 RTL) or a 64-bit write of the status
    eoc: int
    eoc_tb: bool
    # The Ara vector unit
    vector: bool = False
    # 'gcc' (riscv64-unknown-elf-gcc of $RISCV_GCC) or 'llvm' (clang of
    # $ARA_LLVM, which has the vector extension)
    toolchain: str = 'gcc'


# The march of the programs using the vector unit (Ara), as the Ara apps
MARCH_VECTOR = 'rv64gcv'


class Cva6PulposModule(pulpos.PulposModule):

    def __init__(self, target: gvrun.target.SystemTreeNode, container: pulpos.SourceContainer,
            board: Cva6Board):
        super().__init__(target, parent=container)

        self.add_define('CONFIG_CHIP_NAME', 'cva6')
        self.add_define('CONFIG_CHIP_FAMILY_NAME', 'cva6')
        self.add_define('CONFIG_CHIP_CVA6', '1')
        self.add_define(f'CONFIG_CVA6_BOARD_{board.name.upper()}', '1')
        self.add_define('CONFIG_CYCLE_INC', '<arch/cva6/kernel/cycle.h>')
        self.add_define('CONFIG_IRQ_INC', '<arch/cva6/kernel/irq.h>')
        self.add_define('CONFIG_STACK_SIZE', hex(_STACK_SIZE))
        self.add_define('CONFIG_CVA6_CONSOLE', f'0x{board.console:x}UL')
        self.add_define('CONFIG_CVA6_CONSOLE_WIDTH', str(board.console_width))
        self.add_define('CONFIG_CVA6_EOC', f'0x{board.eoc:x}UL')
        if board.eoc_tb:
            self.add_define('CONFIG_CVA6_EOC_TB', '1')
        if board.vector:
            self.add_define('CONFIG_CVA6_VECTOR', '1')
        self.add_define('__RV64__', '1')

        BuildParameter(self, 'linker_script', 'link.ld', 'Linker script')
        if self.get_parameter('linker_script'):
            linker_script = self.new_template_file('linker_script', 'link.ld',
                f'arch/cva6/{self.get_parameter("linker_script")}')
            linker_script.add_parameter('mem_start', f'0x{board.mem_start:x}')
            linker_script.add_parameter('mem_size', f'0x{board.mem_size:x}')
            linker_script.add_parameter('stack_size', hex(_STACK_SIZE))
            self.add_ldflags([f'-T{linker_script.get_path()}'])

        # Vector code only where a program asks for it, with
        # -march=MARCH_VECTOR in its own cflags (the last -march wins): the
        # compiler must not vectorize the rest by itself.
        march = BuildParameter(self, 'march', 'rv64gc', 'RISCV march used for compiling').value
        cflags = [f'-march={march}', '-mabi=lp64d', '-mcmodel=medany', '-fno-builtin']
        ldflags = [f'-march={march}', '-mabi=lp64d', '-mcmodel=medany']
        if board.toolchain == 'llvm':
            cflags += ['-mno-relax', '-mno-implicit-float', '-fno-vectorize',
                       '-fno-slp-vectorize', '-mllvm', '-scalable-vectorization=off']
            ldflags += ['-mno-relax', '-fuse-ld=lld', '-Wl,-z,norelro']
        else:
            # Code and data in the DRAM, in one RWX segment
            ldflags += ['-Wl,--no-warn-rwx-segments']
        self.add_cflags(cflags)
        self.add_ldflags(ldflags)
        if board.vector:
            self.add_define('CONFIG_CVA6_MARCH_VECTOR', MARCH_VECTOR)

        self.add_sources([
            'arch/cva6/kernel/crt0.S',
            'arch/cva6/kernel/hal.c',
        ])

        # The generic part of PulpOS
        self.add_subdirectory(pulpos.get_home(self), target)


class Cva6PulposExecutable(pulpos.PulposExecutable):

    def __init__(self, name: str, target: gvrun.target.SystemTreeNode, board: Cva6Board,
            parameters: list[tuple[str, Any]] | None=None):

        cva6_parameters: list[tuple[str, Any]] = [
            ('pulpos/kernel.threading', False),
            ('pulpos/kernel.event', False),
            # crt0 of the port (arch/cva6)
            ('pulpos/crt0', False),
        ]
        if parameters is not None:
            cva6_parameters = cva6_parameters + parameters

        super().__init__(name, target, parameters=cva6_parameters)

        if board.toolchain == 'llvm':
            self.set_toolchain(RiscvLlvmToolchain(ToolchainConfig(path_from_env='ARA_LLVM')))
        else:
            self.set_toolchain(RiscvGccToolchain(ToolchainConfig(path_from_env='RISCV_GCC'),
                prefix='riscv64-unknown-elf-'))

        self.pulpos = Cva6PulposModule(target, container=self, board=board)


def new_executable(name, target, board: Cva6Board,
        parameters: List[Tuple[str, Any]] | None=None):
    return Cva6PulposExecutable(name, target, board, parameters=parameters)
