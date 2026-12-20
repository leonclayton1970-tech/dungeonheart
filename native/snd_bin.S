    .section .rodata
    .global snd_bin
    .balign 4
snd_bin:
    .incbin "build/snd.bin"
    .section .note.GNU-stack,"",%progbits
