#ifndef PORT_CONSOLE_SETTINGS_H
#define PORT_CONSOLE_SETTINGS_H

// What differs between the consoles built on common.c, all in one place.
//
// HAIR_DRAWN             circles of hair drawn, of the five the game moves
// SNOW_COUNT             snowflakes
// SOUND_VOICE_COUNT      voices played at once, music and sound effects
// SOUND_EFFECT_VOICE     the voice sound effects use
// TEXT_SLOTS             tiles for narrow_text.c's letters
// GLOBAL_OBJ_LIST_SIZE   objects there is room for
// PORT_MONUMENT_TEXT_Y   where the monument's text goes
// PORT_TITLE_CREDITS_Y   where the title screen's credits go
// TICKS_PER_FRAME        how far the sounds move on each frame, in 1/120 seconds
// PORT_COLLISION_FROM_ROM    collision read from the room data, not kept in RAM
// PICO8_SOUND_TRIMMED        the smaller copy of the music, for consoles short of space

#if defined(__SMS__)
#define HAIR_DRAWN 3u // only 8 sprites fit on a line
#define SNOW_COUNT 6u
#define PORT_MONUMENT_TEXT_Y 72u // the screen shows three quarters of the room's height
#elif defined(__GAMEBOY__)
#define HAIR_DRAWN 5u
#define SNOW_COUNT 6u
#elif defined(__PCE__)
#define HAIR_DRAWN 5u
#define SNOW_COUNT 12u
#define SOUND_VOICE_COUNT 4u
#elif defined(__ATARI7800__)
#define HAIR_DRAWN 3u // the graphics chip has time for only a few sprites on a line
#define SNOW_COUNT 8u
#elif defined(__ATARI5200__) || defined(__ATARI8__)
#define HAIR_DRAWN 3u // the hair is drawn in a strip 8 pixels wide
#define SNOW_COUNT 8u
#elif defined(__C64__)
#define HAIR_DRAWN 5u
#define SNOW_COUNT 8u // drawn in the bitmap, as other sprites
#elif defined(__AVR__)
#define HAIR_DRAWN 5u
#define SNOW_COUNT 8u
#define GLOBAL_OBJ_LIST_SIZE 16
#define PORT_TITLE_CREDITS_Y 88u
#define PORT_COLLISION_FROM_ROM
#define PICO8_SOUND_TRIMMED
#elif defined(__POKEMINI__)
#define HAIR_DRAWN 3u // 24 sprites in all
#define SNOW_COUNT 4u
#define TEXT_SLOTS 32u // text tiles in the RAM, after the room's
#define GLOBAL_OBJ_LIST_SIZE 16
#define PORT_TITLE_CREDITS_Y 88u
#define TICKS_PER_FRAME 4u // 30 times a second, which leaves the game more of the processor
#define PORT_COLLISION_FROM_ROM
#elif defined(__SG1000__) || defined(__COLECO__) || defined(__MSX__)
#define HAIR_DRAWN 5u
#define SNOW_COUNT 8u // drawn into the room's tiles, as other sprites
#elif defined(__GENESIS__) || defined(__NEOGEO__)
#define SOUND_VOICE_COUNT 4u
#endif

// The rest are the same everywhere else.
#ifndef HAIR_DRAWN
#define HAIR_DRAWN 5u
#endif
#ifndef SNOW_COUNT
#define SNOW_COUNT 20u
#endif
#ifndef SOUND_VOICE_COUNT
#define SOUND_VOICE_COUNT 3u
#define SOUND_EFFECT_VOICE 1u // with only three tone channels, sound effects borrow the second
#else
#define SOUND_EFFECT_VOICE 3u
#endif
#ifndef TEXT_SLOTS
#define TEXT_SLOTS 64u // text tiles in video memory
#endif
#if !defined(GLOBAL_OBJ_LIST_SIZE) && defined(__SDCC)
#define GLOBAL_OBJ_LIST_SIZE 20
#endif
#ifndef PORT_MONUMENT_TEXT_Y
#define PORT_MONUMENT_TEXT_Y 88u
#endif
#ifndef PORT_TITLE_CREDITS_Y
#define PORT_TITLE_CREDITS_Y 96u
#endif
#ifndef TICKS_PER_FRAME
#define TICKS_PER_FRAME 2u // PICO-8 counts note lengths in 1/120 seconds
#endif

#endif // PORT_CONSOLE_SETTINGS_H
