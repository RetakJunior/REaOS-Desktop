ENTRY(_start)
SECTIONS {
 . = 0x1000000;
 .text : { KEEP(*(.entry)) *(.text .text.*) }
 .rodata : { *(.rodata .rodata.*) }
 .data : { *(.data .data.*) *(.got .got.*) }
 .bss (NOLOAD) : { *(.bss .bss.*) *(COMMON) }
 ASSERT(. < 0x1e00000, "Kernel overlaps bootstrap stack")
 /DISCARD/ : { *(.eh_frame*) *(.comment*) *(.note*) }
}
