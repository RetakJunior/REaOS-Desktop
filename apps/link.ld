ENTRY(_entry)
SECTIONS {
 . = 0x20000000;
 .text : { KEEP(*(.entry)) *(.text .text.*) }
 .rodata : { *(.rodata .rodata.*) }
 .data : { *(.data .data.*) *(.got .got.*) }
 .bss (NOLOAD) : { *(.bss .bss.*) *(COMMON) }
 ASSERT(. < 0x20100000, "App image overlaps mailbox")
 /DISCARD/ : { *(.eh_frame*) *(.comment*) *(.note*) }
}
