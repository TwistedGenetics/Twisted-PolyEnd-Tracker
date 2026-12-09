/* Twisted: QEMU mps2-an500 (Cortex-M7). Code in SSRAM1 (4 MB at 0), everything else in PSRAM (16 MB). */
MEMORY
{
  CODE (rx)  : ORIGIN = 0x00000000, LENGTH = 4M
  RAM  (rwx) : ORIGIN = 0x60000000, LENGTH = 16M
}
ENTRY(Reset_Handler)
SECTIONS
{
  .text : {
    KEEP(*(.vectors))
    *(.text*) *(.audio_ram_functions*) *(.ramfunc*)
    *(.rodata*)
    KEEP(*(.init)) KEEP(*(.fini))
    . = ALIGN(4);
    __preinit_array_start = .; KEEP(*(.preinit_array)) __preinit_array_end = .;
    __init_array_start = .; KEEP(*(SORT(.init_array.*))) KEEP(*(.init_array)) __init_array_end = .;
    __fini_array_start = .; KEEP(*(.fini_array)) __fini_array_end = .;
  } > CODE
  .ARM.exidx : { __exidx_start = .; *(.ARM.exidx*) __exidx_end = .; } > CODE
  __data_load = LOADADDR(.data);
  .data : { __data_start = .; *(.data*) . = ALIGN(4); __data_end = .; } > RAM AT > CODE
  .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(8); __bss_end = .; } > RAM
  .noinit (NOLOAD) : { *(.noinit*) . = ALIGN(8); } > RAM   /* the reverb's first buffer (graph bench): not zeroed, as on the Tracker */
  end = .; _end = .;
  __stack_top = ORIGIN(RAM) + LENGTH(RAM);
  __heap_limit = __stack_top - 0x10000;
}
