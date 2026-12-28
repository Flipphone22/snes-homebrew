#include "common.h"
#include "narrow_text.h"

#define TEXT_SLOT_FREE 0xFFu

typedef struct {
    uint8_t cell; // TEXT_SLOT_FREE while unused; column 15 of the last row never holds text
    uint8_t left;
    uint8_t right;
} TextSlot;

static TextSlot s_text[TEXT_SLOTS];
static uint8_t s_textEnd; // slots from here on have never been used in this room

void text_forgetAll(void)
{
    uint8_t i;
    for (i = 0; i < TEXT_SLOTS; i++) {
        s_text[i].cell = TEXT_SLOT_FREE;
    }
    s_textEnd = 0;
}

void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    uint8_t cell = (uint8_t)(row << 4) | (uint8_t)(column >> 1);
    uint8_t index;
    TextSlot *slot;

    for (index = 0; index < s_textEnd && s_text[index].cell != cell; index++) {
    }
    if (index == s_textEnd) {
        if (character == 0u) {
            return;
        }
        for (index = 0; index < TEXT_SLOTS && s_text[index].cell != TEXT_SLOT_FREE; index++) {
        }
        if (index == TEXT_SLOTS) {
            return;
        }
        if (index >= s_textEnd) {
            s_textEnd = (uint8_t)(index + 1u);
        }
        s_text[index].cell = cell;
        s_text[index].left = 0;
        s_text[index].right = 0;
    }

    // Through the array, not slot: GBDK's compiler stores slot->left on the stack.
    if (column & 1u) {
        s_text[index].right = character;
    } else {
        s_text[index].left = character;
    }
    slot = &s_text[index];
    if (slot->left == 0u && slot->right == 0u) {
        slot->cell = TEXT_SLOT_FREE;
        console_updateCell(cell);
    } else {
        console_drawTextTile(index, cell, slot->left, slot->right);
    }
}
