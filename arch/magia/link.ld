/*
 * SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Authors: Germain Haugou (germain.haugou@gmail.com)
 */

OUTPUT_ARCH(riscv)
ENTRY( _start )

MEMORY
{
  instr         : ORIGIN = @instr_start@, LENGTH = @instr_size@
  mem           : ORIGIN = @data_start@, LENGTH = @data_size@
  l1            : ORIGIN = @l1_start@, LENGTH = @l1_size@
}

/*
 * MAGIA v4: code and data in the L2, where the loader writes the binary, in
 * the two areas the RTL testbench preloads (as the magia-sdk): the code,
 * starting with the trap vector and the reset entry at +0x80 where the cores
 * boot, then the data. The
 * stacks are in the stack window of the tile (crt0.S). The PI_CL_L1_GLOBAL
 * data (.l1_data) are in the L1 of tile 0, their image in the L2, copied at
 * boot (hal.c); the .l1 section is not initialized.
 */

SECTIONS
{
  .text :
  {
    KEEP(*(.text.vectors))
    KEEP(*(.text.start))
    . = ALIGN(16);
    _stext = .;
    *(.text)
    *(.text.*)
    *(.gnu.linkonce.t.*)
    _etext  =  .;
    *(.lit)
    *(.shdata)
    . = ALIGN(16);
    _endtext = .;
  } > instr

  .init :
  {
    . = ALIGN(8);
    KEEP( *(.init) )
    . = ALIGN(8);
  } > mem

  .fini :
  {
    . = ALIGN(8);
    KEEP( *(.fini) )
    . = ALIGN(8);
  } > mem

  .preinit_array : {
    . = ALIGN(8);
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array))
    PROVIDE_HIDDEN (__preinit_array_end = .);
    . = ALIGN(8);
  } > mem

  .init_array : {
    . = ALIGN(8);
    PROVIDE_HIDDEN (__init_array_start = .);
    __CTOR_LIST__ = .;
    LONG((__CTOR_END__ - __CTOR_LIST__) / 4 - 2)
    KEEP(*(.ctors.start))
    KEEP(*(.ctors))
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array ))
    LONG(0)
    __CTOR_END__ = .;
    PROVIDE_HIDDEN (__init_array_end = .);
    . = ALIGN(8);
  } > mem

  .fini_array : {
    . = ALIGN(8);
    PROVIDE_HIDDEN (__fini_array_start = .);
    __DTOR_LIST__ = .;
    LONG((__DTOR_END__ - __DTOR_LIST__) / 4 - 2)
    KEEP(*(.dtors.start))
    KEEP(*(.dtors))
    LONG(0)
    __DTOR_END__ = .;
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array ))
    PROVIDE_HIDDEN (__fini_array_end = .);
    . = ALIGN(8);
  } > mem

  .rodata : {
    . = ALIGN(8);
    *(.rodata);
    *(.rodata.*)
    *(.srodata);
    *(.srodata.*)
    *(.eh_frame*)
    *(.gnu.linkonce.r.*)
    . = ALIGN(8);
  } > mem

  .got : {
    . = ALIGN(8);
    *(.got.plt) * (.igot.plt) *(.got) *(.igot)
    . = ALIGN(8);
  } > mem

  .data : {
    . = ALIGN(8);
    sdata  =  .;
    _sdata  =  .;
    *(.data);
    *(.data.*)
    *(.sdata);
    *(.sdata.*)
    . = ALIGN(8);
    edata  =  .;
    _edata  =  .;
  } > mem

  .bss : {
    . = ALIGN(8);
    _bss_start = .;
    *(.bss)
    *(.bss.*)
    *(.sbss)
    *(.sbss.*)
    *(COMMON)
    . = ALIGN(8);
    _bss_end = .;
  } > mem

  .vectors (NOLOAD) : {
    . = ALIGN(256);
    __pi_irq_vector_base = .;
    __pi_fast_irq_vector_base = .;
  } > mem

  /* The initialized L1 data, loaded in the L2 after the rest */
  .l1_data : {
    . = ALIGN(8);
    __cluster_l1_data_start = .;
    *(.l1_data)
    *(.l1_data.*)
    . = ALIGN(8);
    __cluster_l1_data_end = .;
  } > l1 AT> mem
  __cluster_l1_data_load = LOADADDR(.l1_data);

  .l1 (NOLOAD) : {
    . = ALIGN(8);
    *(.l1)
    *(.l1.*)
  } > l1
}
