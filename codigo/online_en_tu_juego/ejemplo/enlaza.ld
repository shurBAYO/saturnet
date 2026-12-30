OUTPUT_FORMAT("elf32-sh") ENTRY(_inicio)
SECTIONS { . = 0x06004000; .text : { *(.inicio) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); } .bss : { __bss0 = .; *(.bss*) *(COMMON) . = ALIGN(4); __bss1 = .; } }
