.section .rodata
.balign 16
.global relay_drum_pcm
.hidden relay_drum_pcm
.type relay_drum_pcm, %object
relay_drum_pcm:
.incbin "vendor/drums/machines.pcm"
.size relay_drum_pcm, . - relay_drum_pcm
.long RELAY_DRUM_CRC
.section .note.GNU-stack,"",%progbits
