ARM_DATA = $3800        ; read: a byte from the ARM
ARM_SEND = $3802        ; write: a byte to the ARM
ARM_STAT = $3804        ; bit 0: ARM_DATA holds a byte; write 1, 0: reset
WAD_BANK = $C1
COLUMN_MAX = 64
VIEW_W = 80
VIEWBUF = $0A00         ; 80 columns of 64 bytes, in bank 0 so that the stack can write them
VIEWLEN = VIEW_W * 64
MAIN_SP = $01FF
.globalzp src
