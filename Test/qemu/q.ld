MEMORY
{
  ROM (rx)  : ORIGIN = 0x10000000, LENGTH = 512K
  RAM (rwx) : ORIGIN = 0x28000000, LENGTH = 256K
}
SECTIONS
{
  .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) . = ALIGN(4); } > ROM
  _sidata = LOADADDR(.data);
  .data : { _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } > RAM AT > ROM
  .bss : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(8); _ebss = .; } > RAM
  .stk (NOLOAD) : { . = ALIGN(8); __StackLimit = .; . = . + 4K; __StackTop = .; } > RAM
}
