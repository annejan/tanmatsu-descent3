/* The whole engine as one bare program for tools/rv/rvsim.c: everything in one piece of memory at 0x10000000. */
ENTRY(_start)
PHDRS { all PT_LOAD FLAGS(7); tls PT_TLS; }
SECTIONS {
  . = 0x10000000;
  .text : { *(.text._start) *(.text .text.* .gnu.linkonce.t.*) } :all
  .rodata : { *(.rodata .rodata.* .gnu.linkonce.r.* .srodata .srodata.* .srodata2 .srodata2.*) } :all
  .eh_frame : { KEEP(*(.eh_frame)) } :all
  .gcc_except_table : { *(.gcc_except_table .gcc_except_table.*) } :all
  . = ALIGN(16);
  .init_array : { __init_array_start = .; KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*))) KEEP(*(.init_array .ctors)) __init_array_end = .; } :all
  .tdata : { *(.tdata .tdata.*) } :all :tls
  .tbss : { *(.tbss .tbss.* .tcommon) } :all :tls
  .data : { *(.data .data.*) . = ALIGN(8); __global_pointer$ = . + 0x800; *(.sdata .sdata.* .sbss .sbss.*) } :all
  .bss : { *(.bss.plugin_area) bare_guard = .; . += 0x10000; bare_guard_end = .; *(.bss .bss.* COMMON) . = ALIGN(64); } :all
  bare_heap = .;
  .riscv.attributes 0 : { *(.riscv.attributes) } :NONE
  /DISCARD/ : { *(.comment .note.*) }
}
