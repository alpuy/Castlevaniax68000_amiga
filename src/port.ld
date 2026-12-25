SECTIONS{
 . = FBASE + 0x380000;
 .text : { *(.start) *(.text*) *(.rodata*) }
 .data ALIGN(4) : { *(.data*) }
 _etext = ALIGN(4);
 .bss ALIGN(4) (NOLOAD) : { __bss = .; *(.bss*) *(COMMON) . = ALIGN(4); __ebss = .; }
}
ASSERT(__ebss < FBASE + 0x408000,"motor grande")
