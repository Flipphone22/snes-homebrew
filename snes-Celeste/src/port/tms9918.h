#ifndef PORT_TMS9918_H
#define PORT_TMS9918_H

// The video chip of the SG-1000, the ColecoVision and the MSX (tms9918.c),
// and what each of those consoles' own files give it.

#include <stdint.h>

#if defined(__MSX__)
#define TMS_PORT 0x98
#else
#define TMS_PORT 0xBE
#endif

static volatile __sfr __at(TMS_PORT) tmsData;
static volatile __sfr __at(TMS_PORT + 1) tmsControl;

void tms_init(void);

// The frame interrupt reads the chip's status, which spoils an address
// half written, so the console's file keeps it away while one is.
void machine_lockVideo(void);
void machine_unlockVideo(void);

// The graphics are in a bank of their own on some consoles; these show it
// at its address while they are read.
void machine_showGraphics(void);
void machine_hideGraphics(void);

#endif // PORT_TMS9918_H
