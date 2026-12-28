#ifndef PORT_NARROW_TEXT_H
#define PORT_NARROW_TEXT_H

// Text for consoles that show the room at its own size, where a tile is
// 8 pixels wide and a character only 4. Each text tile is put together
// from two characters. narrow_text.c implements console_drawChar with it.

#include <stdint.h>
#include "console_settings.h"

// Forget all text, when a new room replaces the background.
void text_forgetAll(void);

// Implemented by the console. Character 0 is an empty half.
void console_drawTextTile(uint8_t slot, uint8_t cell, uint8_t leftCharacter, uint8_t rightCharacter);

#endif // PORT_NARROW_TEXT_H
