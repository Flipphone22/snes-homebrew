#ifndef CS_NATIVE_PRESENT_H
#define CS_NATIVE_PRESENT_H
#include <stdint.h>
/* Late-frame overlap: an update that missed its VBlank does not idle until the
 * next one. The following update starts at once, and the finished frame is
 * presented from a checkpoint as soon as a VBlank arrives. */
extern uint8_t cs_present_late;           /* a finished frame waits for a VBlank */
extern uint8_t cs_present_text;           /* and what of the text layer it still uploads: */
#define CS_PRESENT_CANVAS 1               /* new text on the dialogue canvas */
#define CS_PRESENT_MAP 2                  /* the text map, for a wipe or a closed window */
extern uint16_t cs_present_blank_open;    /* the next VBlank has shown no frame yet */
extern uint16_t cs_present_overlaps;      /* updates that ended without waiting */
/* After preparing a frame: nonzero if it was left waiting, zero if the caller
 * must wait for VBlank and present it itself. */
uint8_t cs_present_defer(void);
/* Checkpoint, called between the steps of an update. Two of them should never
 * be more than about 50 scanlines apart, or a whole VBlank can go by unseen. */
void cs_present_poll(void);
#ifdef CS_NATIVE65816
#include "snes_regs_xc.h"
/* The same, without a call unless a frame waits and this is its VBlank. The
 * byte store is enough to make the word nonzero, and needs no 16-bit code. */
#define CS_PRESENT_POLL() do { \
    if(!(REG_HVBJOY&0x80)) *(volatile uint8_t *)&cs_present_blank_open=1; \
    else if(cs_present_late && cs_present_blank_open) cs_present_poll(); \
} while(0)
#else
#define CS_PRESENT_POLL()
#endif
/* Nonzero inside a VBlank that has shown nothing yet and has time for a whole
 * frame: presenting need not wait for the next one. */
uint8_t cs_present_blank_usable(void);
/* Present the waiting frame, if any, before its buffers are reused. */
void cs_present_finish(void);
/* The caller presented a frame in this VBlank. */
void cs_present_done(void);
#endif
