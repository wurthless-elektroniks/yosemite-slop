/* Two segments, page-aligned in the file, as mkmacho.py expects. */
ENTRY(_start)
PHDRS { text PT_LOAD FLAGS(5); data PT_LOAD FLAGS(6); }
SECTIONS
{
	. = 0x1000 + 0x400;         /* the Mach-O header goes in front */
	.text : { *(.text .text.*) *(.rodata .rodata.*) } :text
	. = ALIGN(0x1000);
	.data : { *(.data .data.* .sdata .sdata.*) *(.got .got2 .fixup) } :data
	.bss : { *(.sbss .sbss.* .bss .bss.* COMMON) } :data
	/DISCARD/ : { *(.comment .note* .eh_frame* .gnu.attributes) }
}
