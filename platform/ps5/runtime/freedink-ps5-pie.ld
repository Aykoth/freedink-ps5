OUTPUT_FORMAT("elf64-x86-64")
OUTPUT_ARCH(i386:x86-64)

PHDRS {
    text PT_LOAD FLAGS (0x5);
    ro PT_LOAD FLAGS (0x4);
    relro PT_LOAD FLAGS (0x6);
    data PT_LOAD FLAGS (0x6);
    dynamic PT_DYNAMIC FLAGS (0x6);
}

SECTIONS {
    PROVIDE(__image_start = 0);

    .text 0 : ALIGN(CONSTANT(MAXPAGESIZE)) {
        QUAD(0xcccccccccccccccc)
        QUAD(0xcccccccccccccccc)
        *(.text .text.*)
        *(.plt .plt.*)
        *(__lcxx_override)
    } : text

    .eh_frame_hdr : ALIGN(CONSTANT(MAXPAGESIZE)) {
        PROVIDE_HIDDEN(__eh_frame_hdr_start = .);
        KEEP(*(.eh_frame_hdr))
        PROVIDE_HIDDEN(__eh_frame_hdr_end = .);
    } : ro

    .eh_frame : {
        PROVIDE_HIDDEN(__eh_frame_start = .);
        KEEP(*(.eh_frame))
        PROVIDE_HIDDEN(__eh_frame_end = .);
    } : ro

    .gcc_except_table : {
        *(.gcc_except_table .gcc_except_table.*)
    } : ro

    .rodata : {
        *(.rodata .rodata.*)
    } : ro

    . = ALIGN(CONSTANT(MAXPAGESIZE));

    .data.rel.ro : {
        *(.data.rel.ro .data.rel.ro.*)
    } : relro

    .got : {
        *(.got)
    } : relro

    .got.plt : {
        *(.got.plt)
    } : relro

    .preinit_array : {
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array))
        PROVIDE_HIDDEN(__preinit_array_end = .);
    } : relro

    .init_array : {
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))
        KEEP(*(.init_array .ctors))
        PROVIDE_HIDDEN(__init_array_end = .);
    } : relro

    .fini_array : {
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(SORT_BY_INIT_PRIORITY(.fini_array.*) SORT_BY_INIT_PRIORITY(.dtors.*)))
        KEEP(*(.fini_array .dtors))
        PROVIDE_HIDDEN(__fini_array_end = .);
    } : relro

    .dynsym : {
        *(.dynsym)
    } : relro

    .gnu.hash : {
        *(.gnu.hash)
    } : relro

    .dynstr : {
        *(.dynstr)
    } : relro

    .rela.dyn : {
        *(.rela.dyn)
    } : relro

    .rela.plt : {
        *(.rela.plt)
    } : relro

    . = ALIGN(CONSTANT(MAXPAGESIZE));

    .dynamic : {
        *(.dynamic)
    } : data : dynamic

    .data : {
        *(.data .data.*)
    } : data

    .tdata : {
        *(.tdata .tdata.*)
    } : data

    .tbss : {
        *(.tbss .tbss.*)
    } : data

    .bss : {
        PROVIDE(__bss_start = .);
        *(.bss .bss.*)
        *(COMMON)
        PROVIDE(__bss_end = .);
        PROVIDE(__image_end = .);
    } : data
}
