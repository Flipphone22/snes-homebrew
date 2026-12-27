; Shared with the SA-1: sa1/protocol.h. The SA-1's I-RAM is at $3000 for both.
SHARED = $3100
Q_WRITE = SHARED + 0        ; the SA-1's place in the queue, in bytes
Q_READ = SHARED + 2         ; ours
TICS = SHARED + 4           ; 1/35 s
PAD = SHARED + 6
FRAMES = SHARED + 8         ; vertical blanks
VIEWS_SHOWN = SHARED + 10
LIST_N = SHARED + $2D2        ; columns the SA-1 has put in the list
LIST_DONE = SHARED + $2D4     ; and we have drawn
LISTLEN = 256 * 12          ; a view's list: CMD_VIEW has where it starts
QUEUE = $3200               ; 32 commands of 8 bytes
SA1_RESET = $F800           ; sa1/link.ld
VIEWLEN = 80 * 64
MAIN_SP = $01FF
.globalzp src
