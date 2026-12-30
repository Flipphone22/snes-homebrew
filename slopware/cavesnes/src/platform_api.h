#ifndef CS_PLATFORM_API_H
#define CS_PLATFORM_API_H
/* Shared declarations are essential for register-based calling conventions:
   implicit int promotions change the argument register allocation. */
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include "initsnes.h"

void consoleInitText(uint8_t palnum, uint8_t palsize, uint8_t *tiles, uint8_t *palette);
void consoleSetTextGfxPtr(uint16_t address);
void consoleSetTextMapPtr(uint16_t address);
void consoleClear(void);
void consoleVblank(void);
uint8_t cs_console_idle(void);
void consoleDrawText(uint16_t x, uint16_t y, const char *format, ...);
void minimal_vsprintf(char *out, const char *format, va_list args);
void bgSetGfxPtr(uint8_t bg, uint16_t address);
void bgSetMapPtr(uint8_t bg, uint16_t address, uint8_t size);
void game_main(uint8_t load);
void manual_oam_clear(void);
void manual_oam_upload(void);
void manual_oam_set(uint8_t id, int16_t x, int16_t y, uint8_t priority,
                    uint8_t hflip, uint8_t vflip, uint16_t tile,
                    uint8_t palette, uint8_t size);
struct Weapon;
void sheets_load_weapon(struct Weapon *weapon);
void sheets_refresh_weapon(struct Weapon *weapon);
void tsc_load_stage(uint8_t id);
void error_oom(void);
#endif
