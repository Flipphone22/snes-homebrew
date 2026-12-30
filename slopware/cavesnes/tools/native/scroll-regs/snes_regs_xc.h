#ifndef CS_TEST_SCROLL_REGS_H
#define CS_TEST_SCROLL_REGS_H
#include "../../../shared/src/snes_regs_xc.h"
extern volatile uint8_t scroll_registers[8];
#undef REG_BG1HOFS
#undef REG_BG1VOFS
#undef REG_BG2HOFS
#undef REG_BG2VOFS
#undef REG_BG3HOFS
#undef REG_BG3VOFS
#undef REG_BG4HOFS
#undef REG_BG4VOFS
#define REG_BG1HOFS scroll_registers[0]
#define REG_BG1VOFS scroll_registers[1]
#define REG_BG2HOFS scroll_registers[2]
#define REG_BG2VOFS scroll_registers[3]
#define REG_BG3HOFS scroll_registers[4]
#define REG_BG3VOFS scroll_registers[5]
#define REG_BG4HOFS scroll_registers[6]
#define REG_BG4VOFS scroll_registers[7]
extern volatile uint8_t hdma_registers[4];
extern volatile uint16_t hdma_address;
extern volatile uint8_t scroll_hvbjoy;
#undef REG_HVBJOY
#define REG_HVBJOY scroll_hvbjoy
#undef REG_HDMAEN
#undef REG_DMAP7
#undef REG_BBAD7
#undef REG_A1T7
#undef REG_A1B7
#define REG_HDMAEN hdma_registers[0]
#define REG_DMAP7 hdma_registers[1]
#define REG_BBAD7 hdma_registers[2]
#define REG_A1T7 hdma_address
#define REG_A1B7 hdma_registers[3]
extern volatile uint8_t video_controls[7];
#undef REG_BG1SC
#undef REG_BG2SC
#undef REG_BG3SC
#undef REG_BG4SC
#undef REG_BG12NBA
#undef REG_BG34NBA
#undef REG_TM
#define REG_BG1SC video_controls[0]
#define REG_BG2SC video_controls[1]
#define REG_BG3SC video_controls[2]
#define REG_BG4SC video_controls[3]
#define REG_BG12NBA video_controls[4]
#define REG_BG34NBA video_controls[5]
#define REG_TM video_controls[6]
#endif
