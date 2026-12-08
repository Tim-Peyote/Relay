.section .rodata
.balign 16
.global relay_drum_pcm
.hidden relay_drum_pcm
.type relay_drum_pcm, %object
relay_drum_pcm:
.incbin "vendor/drums/machines.pcm"
.size relay_drum_pcm, . - relay_drum_pcm
.long RELAY_DRUM_CRC
.balign 16
.global relay_keys_pcm
.hidden relay_keys_pcm
.type relay_keys_pcm, %object
relay_keys_pcm:
.incbin "vendor/keys/club-keys.pcm"
.size relay_keys_pcm, . - relay_keys_pcm
.long RELAY_KEYS_CRC
.section .note.GNU-stack,"",%progbits
