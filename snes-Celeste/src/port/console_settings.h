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
// PORT_TITLE_START_Y     where the title screen's "press start" goes
// PORT_TITLE_CREDITS_Y   where its credits go: two lines, or three in Old Site
// PORT_SCORE_DOWN        how much lower the score is drawn at the end
// PORT_SCORE_ICON_DOWN   the same for the strawberry beside it, a sprite
// TICKS_PER_FRAME        how far the sounds move on each frame, in 1/120 seconds
// PORT_COLLISION_FROM_ROM    collision read from the room data, not kept in RAM
// PORT_ENABLE_DEDICATION     0 leaves out the title screen's secret
// BADELINE_HAIR              0 draws Badeline, in Old Site, without her hair
// PICO8_SOUND_TRIMMED        the smaller copy of the music, for consoles short of space

#if defined(__SMS__)
#define HAIR_DRAWN 3u // only 8 sprites fit on a line
#define SNOW_COUNT 6u
#define PORT_MONUMENT_TEXT_Y 72u // the screen shows three quarters of the room's height
#elif defined(__NES_COMMON__)
#define HAIR_DRAWN 3u // only 8 sprites fit on a line
#define SNOW_COUNT 6u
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
#elif defined(__LYNX__) && OLD_SITE // the program and its data share the RAM
#define SNOW_COUNT 20u
#define GLOBAL_OBJ_LIST_SIZE 20
#define PICO8_SOUND_TRIMMED
#elif defined(__AVR__)
#define HAIR_DRAWN 5u
#define SNOW_COUNT 8u
#define GLOBAL_OBJ_LIST_SIZE 16
#define PORT_TITLE_CREDITS_Y 88u
#define PORT_COLLISION_FROM_ROM
#define PICO8_SOUND_TRIMMED
#if OLD_SITE // is larger, and the flash is full
#define PORT_ENABLE_DEDICATION 0
#define BADELINE_HAIR 0
#endif
#elif defined(__POKEMINI__)
#define HAIR_DRAWN 3u // 24 sprites in all
#define SNOW_COUNT 4u
#define TEXT_SLOTS 32u // text tiles in the RAM, after the room's
#if OLD_SITE
#define GLOBAL_OBJ_LIST_SIZE 15 // Badeline needs some of the RAM
#else
#define GLOBAL_OBJ_LIST_SIZE 16
#endif
#define PORT_TITLE_CREDITS_Y 88u
#define TICKS_PER_FRAME 4u // 30 times a second, which leaves the game more of the processor
#define PORT_COLLISION_FROM_ROM
#elif defined(__SG1000__) || defined(__COLECO__) || defined(__MSX__)
#define HAIR_DRAWN 5u
#define SNOW_COUNT 8u // drawn into the room's tiles, as other sprites
#elif defined(__GENESIS__) || defined(__NEOGEO__)
#define SOUND_VOICE_COUNT 4u
#endif

// Old Site has a third line of credits, which must be on the screen too.
#if OLD_SITE && (defined(__AVR__) || defined(__POKEMINI__))
#define PORT_TITLE_START_Y 72u
#undef PORT_TITLE_CREDITS_Y
#define PORT_TITLE_CREDITS_Y 80u
#elif OLD_SITE && (defined(__SMS__) || defined(__LYNX__) || defined(__NEOGEO__))
#define PORT_TITLE_START_Y 72u
#define PORT_TITLE_CREDITS_Y 88u
#endif

// Old Site ends at the bottom of its last room, where a small screen does not show the top.
#if OLD_SITE && (defined(__AVR__) || defined(__POKEMINI__))
#define PORT_SCORE_DOWN 56u
#elif OLD_SITE && defined(__SMS__)
#define PORT_SCORE_DOWN 32u
#elif OLD_SITE && defined(__LYNX__)
#define PORT_SCORE_DOWN 24u
#elif OLD_SITE && (defined(__SNES_COMMON__) || defined(__NES_COMMON__) || defined(__GENESIS__) || defined(__PCE__))
#define PORT_SCORE_DOWN 16u
#elif OLD_SITE && defined(__NEOGEO__) // whose text does not move with the room
#define PORT_SCORE_DOWN 0u
#define PORT_SCORE_ICON_DOWN 16u
#else
#define PORT_SCORE_DOWN 0u
#endif
#ifndef PORT_SCORE_ICON_DOWN
#define PORT_SCORE_ICON_DOWN PORT_SCORE_DOWN
#endif

// The rest are the same everywhere else.
#ifndef BADELINE_HAIR
#define BADELINE_HAIR 1
#endif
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
#ifndef PORT_TITLE_START_Y
#define PORT_TITLE_START_Y 80u
#endif
#ifndef PORT_TITLE_CREDITS_Y
#define PORT_TITLE_CREDITS_Y 96u
#endif
#ifndef TICKS_PER_FRAME
#define TICKS_PER_FRAME 2u // PICO-8 counts note lengths in 1/120 seconds
#endif

#endif // PORT_CONSOLE_SETTINGS_H
