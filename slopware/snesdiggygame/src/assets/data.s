.section .graphics,"a",@progbits
.incbin "src/assets/graphics.bin"
.section .audio_lo,"a",@progbits
.incbin "audio/build/payload.bin",0,32768
.section .audio_hi,"a",@progbits
.incbin "audio/build/payload.bin",32768
.section .lighting,"a",@progbits
.incbin "src/assets/lighting.bin"
