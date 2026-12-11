# SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
#
# SPDX-License-Identifier: Apache-2.0
#
# Authors: Germain Haugou (germain.haugou@gmail.com)

"""PulpOS for MAGIA v4 (pulp.chips.magia_v4, target magia_v4).

The application runs on the control core of tile 0 (CV32E40P), the control
cores of the other tiles end at once. The PULP cluster of the tile is the
PulpOS cluster: pi_cluster_open boots its cores, pi_cluster_send_task_to_cl
runs a task on its core 0, which forks teams with pi_cl_team_fork, through
the cluster event unit (the one of the PULP cluster). See
arch/magia/kernel/hal.c.

Code and data are in the L2, where the loader writes the binary (the cores
boot at its start, the reset entry at +0x80, as the magia-sdk), the stacks
in the stack window of the tile, and the PI_CL_L1_GLOBAL data in the L1 of
tile 0, copied there from their image in the L2 at boot. printf and the exit
code go through the stdout address and the exit area of the testbench, on
the model as on the RTL.
"""

from __future__ import annotations

from typing import Any, List, Tuple

import gvrun.target
from gvrun.parameter import BuildParameter

import pulpos
from pulpos.toolchain import RiscvGccToolchain, ToolchainConfig


# Code and data, in the two areas of the L2 the RTL testbench preloads, as
# the magia-sdk (MEM_START, INSTR_SIZE, DATA_BASE, DATA_SIZE of
# tests/magia_v4/rtl/magia_v4_rtl.py): the code from the boot address
# (MagiaArch.BOOT_ADDR), the data after it
_INSTR = (0xCC00_0000, 0x8000)
_DATA = (0xCC01_0000, 0x6_0000)
# The exit area of the testbench, a halfword per hart
_EXIT_ADDR = 0xCCFF_0000
# The L1 of tile 0 (MagiaArch.L1_ADDR_START, L1_SIZE)
_L1_START = 0x0002_0000
_L1_SIZE = 0x000E_0000
# Stacks, at the top of the stack window of the tile (0x1_0000-0x1_FFFF):
# the control core's, then one per cluster core below
_STACK_TOP = 0x0002_0000
_FC_STACK_SIZE = 0x2000
_CL_STACK_SIZE = 0x1000

# The cores of the tile: CV32E40P with the CORE-V PULP extensions and the FPU
# on the integer registers, as the magia-sdk builds them (PULP_XTEN of
# cmake/pulp_config.cmake)
_MARCH = ('rv32imc_zicsr_zifencei_xcvalu_xcvbi_xcvbitmanip_xcvhwlp_xcvmac_xcvmem'
          '_xcvsimd_xcvelw_zfinx_zhinxmin')


class MagiaV4PulposModule(pulpos.PulposModule):

    def __init__(self, target: gvrun.target.SystemTreeNode, container: pulpos.SourceContainer):
        super().__init__(target, parent=container)

        tree = target.get_attributes()
        nb_cl_cores = int(tree.nb_pulp_cores)
        if nb_cl_cores == 0:
            raise RuntimeError('magia_v4: PulpOS needs the PULP cluster (nb_pulp_cores > 0)')

        self.add_define('CONFIG_CHIP_NAME', 'magia_v4')
        self.add_define('CONFIG_CHIP_FAMILY_NAME', 'magia')
        self.add_define('CONFIG_CHIP_MAGIA_V4', '1')
        self.add_define('__RV32__', '1')
        self.add_define('CONFIG_CYCLE_INC', '<arch/magia/kernel/cycle.h>')
        self.add_define('CONFIG_IRQ_INC', '<arch/magia/kernel/irq.h>')
        self.add_define('CONFIG_BOARD_INC', 'pmsis/chips/magia/cluster.h')

        # Hart ids (tile.py): the control core of tile t is t, core k of the
        # cluster of tile t is 2 * instance_count + t * nb_pulp_cores + k
        self.add_define('CONFIG_MAGIA_CLUSTER_HART_BASE', str(2 * int(tree.instance_count)))
        self.add_define('CONFIG_CLUSTER_NB_CORE', str(nb_cl_cores))
        self.add_define('CONFIG_MAGIA_EXIT_ADDR', hex(_EXIT_ADDR))
        self.add_define('CONFIG_MAGIA_STACK_TOP', hex(_STACK_TOP))
        self.add_define('CONFIG_MAGIA_FC_STACK_SIZE', hex(_FC_STACK_SIZE))
        self.add_define('CONFIG_MAGIA_CL_STACK_SIZE', hex(_CL_STACK_SIZE))
        self.add_define('CONFIG_MAGIA_CL_STACK_SIZE_LOG2', str(_CL_STACK_SIZE.bit_length() - 1))

        BuildParameter(self, 'linker_script', 'link.ld', 'Linker script')
        if self.get_parameter('linker_script'):
            linker_script = self.new_template_file('linker_script', 'link.ld',
                f'arch/magia/{self.get_parameter("linker_script")}')
            linker_script.add_parameter('instr_start', hex(_INSTR[0]))
            linker_script.add_parameter('instr_size', hex(_INSTR[1]))
            linker_script.add_parameter('data_start', hex(_DATA[0]))
            linker_script.add_parameter('data_size', hex(_DATA[1]))
            linker_script.add_parameter('l1_start', hex(_L1_START))
            linker_script.add_parameter('l1_size', hex(_L1_SIZE))
            self.add_ldflags([f'-T{linker_script.get_path()}'])

        # The compiler makes hardware loops of the loops: neither the control
        # core nor the cluster cores take interrupts
        flags = [f'-march={_MARCH}', '-mabi=ilp32']
        # -fno-builtin: no loop turned into libc calls PulpOS lacks.
        self.add_cflags(flags + ['-fno-builtin', '-fno-math-errno'])
        self.add_ldflags(flags + ['-nostartfiles', '-Wl,--no-warn-rwx-segments'])

        self.add_sources([
            'arch/magia/kernel/crt0.S',
            'arch/magia/kernel/hal.c',
        ])

        self.add_subdirectory(pulpos.get_home(self), target)


class MagiaV4PulposExecutable(pulpos.PulposExecutable):

    def __init__(self, name: str, target: gvrun.target.SystemTreeNode,
            parameters: list[tuple[str, Any]] | None=None):

        magia_parameters: list[tuple[str, Any]] = [
            # No interrupt on the cores: no thread scheduling nor events
            ('pulpos/kernel.threading', False),
            ('pulpos/kernel.event', False),
            # The crt0 of the port, for the control cores and the cluster
            ('pulpos/crt0', False),
        ]
        if parameters is not None:
            magia_parameters = magia_parameters + parameters

        super().__init__(name, target, parameters=magia_parameters)

        # The CORE-V GCC, as the magia-sdk on the CI
        self.set_toolchain(RiscvGccToolchain(ToolchainConfig(path_from_env='COREV_GCC_TOOLCHAIN')))

        self.pulpos = MagiaV4PulposModule(target, container=self)


def new_executable(name, target,
        parameters: List[Tuple[str, Any]] | None=None):
    return MagiaV4PulposExecutable(name, target, parameters=parameters)
