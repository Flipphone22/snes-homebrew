// Define __NES__ before including headers to get NES-specific enum values
#ifndef __NES__
#define __NES__
#endif

#include "port.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <mapper.h>
// FamiStudio's sound engine: its functions take their arguments in registers
extern void famistudio_init(void);       // songs in X (low) and Y (high)
extern void famistudio_music_play(void); // song in A
extern void famistudio_music_stop(void);
extern void famistudio_update(void);
extern void famistudio_sfx_init(void); // effects in X (low) and Y (high)
extern void famistudio_sfx_play(void); // effect in A, the engine's effect channel in X
// Made by python/convertNesSound.py, in the sound engine's bank. Songs and effects are
// looked up by their numbers in the PICO-8 game.
extern const uint8_t nesSongCount;
extern const uint8_t nesSongPatterns[];
extern const uint8_t nesSongDataLow[];
extern const uint8_t nesSongDataHigh[];
extern const uint8_t nesSongIndexes[];
extern const uint8_t nesEffectCount;
extern const uint8_t nesEffectNumbers[];
extern const uint8_t nesEffectHolds[];
extern const uint8_t nesEffectData[];
extern volatile uint8_t s_inputState;

static void nes_show_credits(void);
static void nes_title_begin(void);
static void nes_title_set_mode(bool enabled);
static void nes_gameplay_screen_begin(void);

#define NES_STRAWBERRY_OAM_ATTR 0x00u
#define NES_STRAWBERRY_TILE_TL NES_TILE_STRAWBERRY_TL
#define NES_STRAWBERRY_TILE_TR NES_TILE_STRAWBERRY_TR
#define NES_STRAWBERRY_TILE_BL NES_TILE_STRAWBERRY_BL
#define NES_STRAWBERRY_TILE_BR NES_TILE_STRAWBERRY_BR
#define NES_GLOBAL_FRUIT_COUNT 30u
#define NES_SPRING_BOUNCE_SPEED (-0x000335C2L)
#define NES_SPRING_SFX_ID 8u
#define PRG_BANK_STACK_SIZE 8u
static char s_prgBankStack[PRG_BANK_STACK_SIZE];
static uint8_t s_prgBankStackDepth = 0u;
extern uint8_t GLOBAL_GotFruitBits[4];
extern uint8_t GLOBAL_FruitCount;
extern bool GLOBAL_DoubleDashUnlocked;

void port_prg_bank_switch(uint8_t bank) {
    set_prg_bank((char)bank);
}

void port_prg_bank_push(uint8_t bank) {
    s_prgBankStack[s_prgBankStackDepth++] = set_prg_bank((char)bank);
}

void port_prg_bank_pop(void) {
    if (s_prgBankStackDepth != 0u) {
        set_bank_state(s_prgBankStack[--s_prgBankStackDepth]);
    } else {
        set_prg_bank(0);
    }
}

#define TITLE_START_EFFECT 38u // plays when the music has stopped, so it is a song here

// In the sound engine's bank
#define SOUND_CODE __attribute__((noinline, section(".prg_rom_5.text")))

// The effects to start at the next update, as their number and 1, or 0 for none
static uint8_t s_smallEffect;
static uint8_t s_mainEffect;
static uint8_t s_soundCatchUp; // the last frame was missed, so its sound is still to be played
static uint8_t s_effectHold; // for how many frames small effects may not cut a main one off

SOUND_CODE static void nes_initSound(void) {
    uint8_t low = (uint8_t)(uintptr_t)nesEffectData;
    uint8_t high = (uint8_t)((uintptr_t)nesEffectData >> 8);
    __asm__ volatile("ldx %0\nldy %1\njsr famistudio_sfx_init\n" : : "r"(low), "r"(high) : "a", "x", "y", "c", "v");
}

SOUND_CODE static void nes_playSong(uint8_t pattern) {
    for (uint8_t i = 0u; i < nesSongCount; i++) {
        if (nesSongPatterns[i] == pattern) {
            uint8_t low = nesSongDataLow[i];
            uint8_t high = nesSongDataHigh[i];
            uint8_t song = nesSongIndexes[i];
            __asm__ volatile("ldx %0\nldy %1\njsr famistudio_init\n" : : "r"(low), "r"(high) : "a", "x", "y", "c", "v");
            __asm__ volatile("lda %0\njsr famistudio_music_play\n" : : "r"(song) : "a", "x", "y", "c", "v");
            return;
        }
    }
}

SOUND_CODE static void nes_updateSound(void) {
    uint8_t effect = s_smallEffect;

    if (s_effectHold != 0u) {
        s_effectHold--;
        effect = 0u;
    }
    if (s_mainEffect != 0u) {
        effect = s_mainEffect;
    }
    s_smallEffect = 0u;
    s_mainEffect = 0u;
    if (effect == TITLE_START_EFFECT + 1u) {
        nes_playSong(TITLE_START_EFFECT);
    } else if (effect != 0u) {
        for (uint8_t i = 0u; i < nesEffectCount; i++) {
            if (nesEffectNumbers[i] == effect - 1u) {
                if (nesEffectHolds[i] != 0u) {
                    s_effectHold = nesEffectHolds[i];
                }
                __asm__ volatile("lda %0\nldx #0\njsr famistudio_sfx_play\n" : : "r"(i) : "a", "x", "y", "c", "v");
                break;
            }
        }
    }
    famistudio_update();
    if (s_soundCatchUp != 0u) {
        s_soundCatchUp = 0u;
        famistudio_update();
    }
}

void port_audioInit(void) {
    char prevBank = set_prg_bank(BANK_MUSIC);
    nes_initSound();
    set_bank_state(prevBank);
}

void port_audioUpdate(void) {
    char prevBank = set_prg_bank(BANK_MUSIC);
    nes_updateSound();
    set_bank_state(prevBank);
}

void port_audioPlayMusic(uint8_t pattern) {
    char prevBank = set_prg_bank(BANK_MUSIC);
    nes_playSong(pattern);
    set_bank_state(prevBank);
}

// The small effects are the player's moves and what they touch. The original game does
// not let them cut off the main ones.
static bool isSmallEffect(uint8_t sfxID) {
    return (sfxID >= 1u && sfxID <= 3u) || (sfxID >= 6u && sfxID <= 9u) || sfxID == 15u || sfxID == 54u;
}

// Only stores the number, to be small where it is inlined.
void port_audioPlaySfx(uint8_t sfxID) {
    if (isSmallEffect(sfxID)) {
        s_smallEffect = sfxID + 1u;
    } else {
        s_mainEffect = sfxID + 1u;
    }
}

void port_audioStopAll(void) {
    char prevBank = set_prg_bank(BANK_MUSIC);
    famistudio_music_stop();
    set_bank_state(prevBank);
}

void port_showTitleScreen(void) {
    set_prg_bank(0);
    nes_show_credits();
    nes_title_begin();
}

void port_showGameplayScreen(void) {
    nes_gameplay_screen_begin();
}

void port_setTitleMode(bool enabled) {
    nes_title_set_mode(enabled);
}

bool port_gameplayEnabled(void) {
    return true;
}

void port_idle(void) {
    port_vblank();
    port_audioUpdate();
}

uint8_t port_getInputLo(void) {
    return s_inputState;
}

bool port_isDisplayEnablePending(void) {
    return false;
}

void port_syncCameraFromPlayer(const struct sPlayerData *player);

void port_loadHairAssets(void) {
}

// The squares that fly out where the player died, and the puff of smoke at the end of the
// hop into a level. Both follow the SNES version. nes_drawEffects draws them.
#define NES_SQUARES_STEPS 10u
#define NES_PUFF_STEPS 14u
static uint8_t s_nesSquaresTime; // steps left, 0 if there are none
static int16_t s_nesSquaresX;
static int16_t s_nesSquaresY;
static uint8_t s_nesPuffTime;
static int16_t s_nesPuffX;
static int16_t s_nesPuffY;

void port_spawnDeadParticles(int16_t cx, int16_t cy) {
    s_nesSquaresX = cx;
    s_nesSquaresY = cy;
    s_nesSquaresTime = NES_SQUARES_STEPS - 1u;
}

void port_spawnLandingPuff(int16_t x, int16_t y) {
    s_nesPuffX = x;
    s_nesPuffY = y;
    s_nesPuffTime = NES_PUFF_STEPS;
}

void port_tickDeadParticles(void) {
    if (s_nesSquaresTime != 0u) {
        s_nesSquaresTime--;
    }
    // The puff waits until the player can move, as all objects do.
    if (s_nesPuffTime != 0u && GLOBAL_PlayerData.spawnState == 0xFFu) {
        s_nesPuffTime--;
    }
}

void port_showDedicationScreen(void) {
}

void port_endDedicationScreen(void) {
}

void port_drawDedicationText(void) {
}

void port_applyTitleFlash(int8_t flash);


// sprite_animation_enums_nes.h is included by port.h when __NES__ is defined
#include "../../python/object_sprite_dict_shared_nes.h"
#include "../../python/nes_sprite_tiles.h"
#include "../../python/tilemap_level1_nes.h"
#include "../../python/tilemap_level2_nes.h"
#include "../../python/tilemap_level3_nes.h"
#include "../../python/tilemap_level4_nes.h"
#include "../../python/tilemap_level5_nes.h"
#include "../../python/tilemap_level6_nes.h"
#include "../../python/tilemap_level7_nes.h"
#include "../../python/tilemap_level8_nes.h"
#include "../../python/tilemap_level9_nes.h"
#include "../../python/tilemap_level10_nes.h"
#include "../../python/tilemap_level11_nes.h"
#include "../../python/tilemap_level12_nes.h"
#include "../../python/tilemap_level13_nes.h"
#include "../../python/tilemap_level14_nes.h"
#include "../../python/tilemap_level15_nes.h"
#include "../../python/tilemap_level16_nes.h"
#include "../../python/tilemap_level17_nes.h"
#include "../../python/tilemap_level18_nes.h"
#include "../../python/tilemap_level19_nes.h"
#include "../../python/tilemap_level20_nes.h"
#include "../../python/tilemap_level21_nes.h"
#include "../../python/tilemap_level22_nes.h"
#include "../../python/tilemap_level23_nes.h"
#include "../../python/tilemap_level24_nes.h"
#include "../../python/tilemap_level25_nes.h"
#include "../../python/tilemap_level26_nes.h"
#include "../../python/tilemap_level27_nes.h"
#include "../../python/tilemap_level28_nes.h"
#include "../../python/tilemap_level29_nes.h"
#include "../../python/tilemap_level30_nes.h"
#include "../../python/tilemap_level31_nes.h"
#include "../../python/nes_level_preview_data.h"

#ifndef _WIN32 //Fix linter
#include <neslib.h>
#endif

#define PPU_CTRL   (*(volatile uint8_t *)0x2000)
#define PPU_MASK   (*(volatile uint8_t *)0x2001)
#define PPU_STATUS (*(volatile uint8_t *)0x2002)
#define OAM_ADDR   (*(volatile uint8_t *)0x2003)
#define OAM_DATA   (*(volatile uint8_t *)0x2004)
#define OAM_DMA    (*(volatile uint8_t *)0x4014)
#define PPU_SCROLL (*(volatile uint8_t *)0x2005)
#define PPU_ADDR   (*(volatile uint8_t *)0x2006)
#define PPU_DATA   (*(volatile uint8_t *)0x2007)
extern unsigned char PPUCTRL_VAR;
extern unsigned char PPUMASK_VAR;

static void nes_nmi_off_direct(void) {
    PPUCTRL_VAR &= (uint8_t)~0x80u;
    PPU_CTRL = PPUCTRL_VAR;
}

extern uint8_t OAM_BUF[];
volatile uint8_t NES_OAM_DMA_ENABLE = 1u;
volatile uint8_t nesFrameInterrupts; // counted by nes_oam_update.s

volatile uint8_t s_inputState = 0;
static uint8_t s_scrollY = 0; // Vertical scroll position
static bool s_nesTitleMode = false;
static bool s_nesRendererActive = false;
static uint8_t s_nesArtVariant = 0;
static uint8_t s_nesTitleAnimFrame = 0;
static uint8_t s_nesTitleFrameTimer = 0;
static uint8_t s_nesTitlePrevRawInput = 0xFFu;
static uint8_t s_nesTitlePaletteDirty = 0u;
static uint8_t s_nesTitleColors[16]; // the title's own colours, without flashes and fades
static uint8_t s_nesRendererRoom = 1;
static uint8_t s_nesRendererAnimFrame = 0;
static uint8_t s_nesRendererVisibleAnimFrame = 0;
static uint8_t s_nesRendererFrameTimer = 0;
static uint8_t s_nesPlatMovFrame = 0;
static uint8_t s_nesRendererScrollCurrent = 0;
static uint8_t s_nesRendererScrollTarget = 0;
#define NES_BREAKABLE_DIRTY_CLEAR 1u
#define NES_BREAKABLE_DIRTY_RESTORE 2u
#define NES_TILE_DIRTY_COLLAPSE 4u
#define NES_TILE_DIRTY_BIG_CHEST 5u
#define NES_BIG_CHEST_ROOM 22u
#define NES_FLAG_SPRITE_TILE_BASE 232u // three frames of four tiles
#define NES_COLLAPSE_PENDING_BYTES ((GLOBAL_OBJ_LIST_SIZE + 7u) / 8u)
#define NES_COLLAPSE_PENDING_GET(arr, index) ((uint8_t)(((arr)[(uint8_t)((index) >> 3u)] >> ((index) & 7u)) & 1u))
#define NES_COLLAPSE_PENDING_SET(arr, index) do { \
    (arr)[(uint8_t)((index) >> 3u)] |= (uint8_t)(1u << ((index) & 7u)); \
} while (0)
#define NES_COLLAPSE_PENDING_CLEAR(arr, index) do { \
    (arr)[(uint8_t)((index) >> 3u)] &= (uint8_t)~(uint8_t)(1u << ((index) & 7u)); \
} while (0)
#define NES_COLLAPSE_DYNAMIC_TILE_COUNT 12u
static uint8_t s_nesBreakableClearDirty = 0u;
static uint8_t s_nesBreakableTileXY = 0u;
static uint8_t s_nesBreakableBroken = 0u;
static uint8_t s_nesRoomChrTileCount = 0u;
static uint8_t s_nesCollapsePalette = 0u;
static uint8_t s_nesDirtyTileIndex = 0u;
static uint8_t s_nesCollapsePending[NES_COLLAPSE_PENDING_BYTES];
static uint8_t s_nesCollapseWrittenState[GLOBAL_OBJ_LIST_SIZE];
static uint8_t s_nesBigChestWrittenOpen = 0u;
static uint8_t s_nesBigChestOpened = 0u; // the background is dark red from then on
static uint8_t s_nesDirtyColorCount = 0u; // background colours in palette_ram still to be shown
static uint8_t s_nesSelectHeld = 0u;
static uint8_t s_nesBigChestIndex = PORT_EXTRA_SLOT_UNUSED;
static uint8_t s_nesDoubleDashOrbIndex = PORT_EXTRA_SLOT_UNUSED;
static uint8_t s_nesFlagPanelRowsWritten = 0u;
static uint8_t s_nesFlagPanelPending = 0u;
uint8_t g_nesFlagIndex = PORT_EXTRA_SLOT_UNUSED;
uint8_t g_nesFlyingBerryCallIndex = PORT_EXTRA_SLOT_UNUSED;
uint8_t g_nesMonumentCallIndex = PORT_EXTRA_SLOT_UNUSED;
void nes_initFlyingBerryObjectBanked(void);
void nes_updateFlyingBerryObjectBanked(void);
void nes_monumentInitBanked(void);
void nes_monumentUpdateBanked(void);
void nes_initFlagObjectBanked(void);

extern uint8_t g_nesTextPending;
extern bool GLOBAL_MonumentTextDisplayed;
extern bool GLOBAL_FlagOverlayShow;
extern bool GLOBAL_FlagOverlayDirty;
extern uint8_t GLOBAL_FlagOverlayLine0Len;
extern uint8_t GLOBAL_FlagOverlayLine1Len;
extern uint8_t GLOBAL_FlagOverlayLine2Len;
extern unsigned char GLOBAL_FlagOverlayLine0[17];
extern unsigned char GLOBAL_FlagOverlayLine1[17];
extern unsigned char GLOBAL_FlagOverlayLine2[17];
extern uint16_t GLOBAL_DeathCount;
extern uint8_t GLOBAL_TimerSeconds;
extern uint16_t GLOBAL_TimerMinutes;
void nes_text_show_letter_banked(unsigned char letter);
void nes_text_clear_banked(void);
void nes_text_prepare_banked(void);
void nes_text_flush_banked(void);
void nes_text_reset_banked(void);
void nes_text_draw_credits_banked(void);
void nes_text_load_monument_banked(uint8_t variant);
void nes_text_preload_flag_sprite_banked(void);
void nes_text_preload_monument_sprite_banked(void);

// Sprite flickering via alternating OAM write direction.
// Player sprites occupy OAM slots 0-3 (bytes 0-15); hair reserves slots 4-7.
// Even frames: objects write forward from low OAM slots (first object = highest priority).
// Odd frames:  objects write backward from high OAM slots (first object = lowest priority).
// This flips OAM priority order every frame, giving even 50/50 flicker when
// the hardware 8-per-scanline limit forces sprite drops.
#define NES_HAIR_COUNT 4u
#define NES_HAIR_OAM_START 16u
#define NES_HAIR_OAM_BYTES (NES_HAIR_COUNT * 4u)
#define OAM_PLAYER_END (NES_HAIR_OAM_START + NES_HAIR_OAM_BYTES)
#define OAM_LAST_SLOT  252  // Last valid OAM byte offset (slot 63)
#define NES_PLAYER_SPRITE_Y_BIAS 223 // the rooms scroll by 224 to 239
#define NES_HAIR_PROPS 0x03u
static uint8_t s_oamCursor = OAM_PLAYER_END;
static int8_t  s_oamDirection = 4;  // +4 = forward, -4 = backward
static uint8_t s_rotateOffset = 0;
static uint8_t s_nesHairReady = 0u;
static int16_t s_nesHairX[NES_HAIR_COUNT];
static int16_t s_nesHairY[NES_HAIR_COUNT];

PORT_FUNC_HAIR
static void nes_hidePlayerHair(void) {
    for (uint8_t i = 0u; i < NES_HAIR_COUNT; i++) {
        OAM_BUF[NES_HAIR_OAM_START + (i << 2u)] = 240u;
    }
}

PORT_FUNC_HAIR
void port_resetPlayerHair(struct sPlayerData *player) {
    int8_t facing;
    int16_t x_fx;
    int16_t y_fx;
    if (player == NULL) {
        s_nesHairReady = 0u;
        nes_hidePlayerHair();
        return;
    }
    facing = player->isFliped ? -1 : 1;
    x_fx = (int16_t)((int16_t)(player->objData.pos.x + 4 - facing * 2) << 8);
    y_fx = (int16_t)((int16_t)(player->objData.pos.y + 3) << 8);
    for (uint8_t i = 0u; i < NES_HAIR_COUNT; i++) {
        s_nesHairX[i] = x_fx;
        s_nesHairY[i] = y_fx;
    }
    s_nesHairReady = 1u;
}

PORT_FUNC_HAIR
static void nes_drawPlayerHair(struct sPlayerData *player) {
    int8_t facing;
    uint8_t scrollY;
    int16_t anchor_x;
    int16_t anchor_y;
    int16_t prev_x;
    int16_t prev_y;
    int16_t last_x;
    int16_t last_y;
    if (player == NULL) {
        s_nesHairReady = 0u;
        nes_hidePlayerHair();
        return;
    }
    if (GLOBAL_ActiveLevel.currentRoomID == 31u) {
        port_resetPlayerHair(player);
        nes_hidePlayerHair();
        return;
    }
    if (!s_nesHairReady) {
        port_resetPlayerHair(player);
    }

    facing = player->isFliped ? -1 : 1;
    anchor_x = (int16_t)((int16_t)(player->objData.pos.x + 4 - facing * 2) << 8);
    anchor_y = (int16_t)((int16_t)(player->objData.pos.y + 3) << 8);
    scrollY = s_nesRendererActive ? s_nesRendererScrollCurrent : s_scrollY;

    last_x = anchor_x;
    last_y = anchor_y;
    for (uint8_t i = 0u; i < NES_HAIR_COUNT; i++) {
        uint8_t oam = (uint8_t)(NES_HAIR_OAM_START + (i << 2u));
        int16_t sx;
        int16_t sy;
        prev_x = s_nesHairX[i];
        prev_y = s_nesHairY[i];
        s_nesHairX[i] = (int16_t)(s_nesHairX[i] + ((last_x - s_nesHairX[i]) >> 1));
        s_nesHairY[i] = (int16_t)(s_nesHairY[i] + ((last_y - s_nesHairY[i]) >> 1));

        sx = (int16_t)((s_nesHairX[i] >> 7) - 4);
        sy = (int16_t)((s_nesHairY[i] >> 7) - (int16_t)scrollY + NES_PLAYER_SPRITE_Y_BIAS - 4);
        if (sx < 0) {
            sx = 0; // as the player at the left edge
        }
        if (sx > 248 || sy < 0 || sy > 231) {
            OAM_BUF[oam + 0u] = 240u;
        } else {
            OAM_BUF[oam + 0u] = (uint8_t)sy;
            OAM_BUF[oam + 1u] = (uint8_t)(NES_HAIR_TILE_BASE + i);
            OAM_BUF[oam + 2u] = NES_HAIR_PROPS;
            OAM_BUF[oam + 3u] = (uint8_t)sx;
        }
        last_x = (int16_t)(prev_x - (int16_t)facing * 128);
        last_y = prev_y;
    }
}

// The effects' tiles, which no other sprite uses: a sprite slot that has one is an effect's.
#define NES_EFFECT_TILE_BASE 164u
#define NES_SQUARE_TILE_COUNT 4u // large and small in the first colour, then in the second
#define NES_PUFF_TILE_BASE (NES_EFFECT_TILE_BASE + NES_SQUARE_TILE_COUNT)
#define NES_PUFF_FRAMES 3u
#define NES_EFFECT_TILE_COUNT (NES_SQUARE_TILE_COUNT + NES_PUFF_FRAMES * 4u)
#define NES_SQUARE_COUNT 8u
#define NES_PUFF_PROPS 0x02u
#define NES_SPRITE_HIDDEN_Y 240u

static bool nes_isEffectTile(uint8_t tile) {
    return (uint8_t)(tile - NES_EFFECT_TILE_BASE) < NES_EFFECT_TILE_COUNT;
}

// Draws one tile of an effect in a sprite slot that is free. In a level where the objects
// use all of them it borrows one, from the last slot down. The object has it back when it
// is drawn again. slot is where to look first, and the result is where to go on.
PORT_FUNC_HAIR
static uint8_t nes_drawEffectTile(uint8_t slot, uint8_t tile, uint8_t props, int16_t x, int16_t y) {
    uint8_t oam;
    if (x < 0 || x > 248 || y < 0 || y > 231) {
        return slot;
    }
    while (slot != 0u && OAM_BUF[slot] < NES_SPRITE_HIDDEN_Y) {
        slot += 4u;
    }
    oam = slot;
    if (slot != 0u) {
        slot += 4u;
    } else {
        do {
            oam -= 4u;
        } while (nes_isEffectTile(OAM_BUF[oam + 1u]));
    }
    OAM_BUF[oam] = (uint8_t)y;
    OAM_BUF[oam + 1u] = tile;
    OAM_BUF[oam + 2u] = props;
    OAM_BUF[oam + 3u] = (uint8_t)x;
    return slot;
}

// Call after the objects are drawn: what they leave free is known then.
PORT_FUNC_HAIR
static void nes_drawEffects(void) {
    // How far a square goes each step, as an index in distance
    __attribute__((section(".prg_rom_1.rodata")))
    static const uint8_t directionsX[NES_SQUARE_COUNT] = {0u, 1u, 2u, 1u, 0u, 3u, 4u, 3u};
    static bool shown;
    uint8_t slot = OAM_PLAYER_END;
    int16_t scroll = (int16_t)s_nesRendererScrollCurrent - NES_PLAYER_SPRITE_Y_BIAS;
    bool puffVisible = s_nesPuffTime != 0u && GLOBAL_PlayerData.spawnState == 0xFFu;

    if (shown) {
        for (uint8_t oam = OAM_PLAYER_END; oam != 0u; oam += 4u) {
            if (nes_isEffectTile(OAM_BUF[oam + 1u])) {
                OAM_BUF[oam] = NES_SPRITE_HIDDEN_Y;
                OAM_BUF[oam + 1u] = 0u;
            }
        }
    }
    shown = false;
    if (s_nesSquaresTime != 0u) {
        uint8_t elapsed = (uint8_t)(NES_SQUARES_STEPS - s_nesSquaresTime);
        int16_t distance[5]; // on the screen: two pixels for each of the game's
        int16_t x = (int16_t)(s_nesSquaresX * 2 - 4);
        int16_t y = (int16_t)(s_nesSquaresY * 2 - 4 - scroll);
        uint8_t tile = NES_EFFECT_TILE_BASE;
        uint8_t props = 0u;
        if (s_nesSquaresTime < NES_SQUARES_STEPS / 2u) {
            tile++;
        }
        if (s_nesSquaresTime & 1u) {
            tile += 2u;
            props = 3u;
        }
        distance[0] = 0;
        distance[1] = (int16_t)(elapsed * 4u);
        distance[2] = (int16_t)(elapsed * 6u);
        distance[3] = (int16_t)-distance[1];
        distance[4] = (int16_t)-distance[2];
        for (uint8_t i = 0u; i < NES_SQUARE_COUNT; i++) {
            slot = nes_drawEffectTile(slot, tile, props,
                                      (int16_t)(x + distance[directionsX[i]]),
                                      (int16_t)(y + distance[directionsX[(i + 2u) & 7u]]));
        }
        shown = true;
    }
    if (puffVisible) {
        int16_t x = (int16_t)(s_nesPuffX * 2);
        int16_t y = (int16_t)(s_nesPuffY * 2 - scroll);
        uint8_t tile = NES_PUFF_TILE_BASE;
        if (s_nesPuffTime <= 10u) {
            tile += 4u;
        }
        if (s_nesPuffTime <= 5u) {
            tile += 4u;
        }
        for (uint8_t i = 0u; i < 4u; i++) {
            slot = nes_drawEffectTile(slot, (uint8_t)(tile + i), NES_PUFF_PROPS,
                                      (int16_t)(x + ((i & 1u) ? 8 : 0)), (int16_t)(y + ((i & 2u) ? 8 : 0)));
        }
        shown = true;
    }
}

PORT_FUNC_HAIR
void port_updatePlayerHair(struct sPlayerData *player) {
    nes_drawPlayerHair(player);
    nes_drawEffects();
}


extern struct sActiveLevelData GLOBAL_ActiveLevel;
extern struct sPlayerData GLOBAL_PlayerData;
extern OBJ_DATA GLOBAL_OBJList[];

// Palette data stored in RAM (for background and sprite palettes)
// Lower 16 bytes (0-15): 4 background palettes * 4 colors
// Upper 16 bytes (16-31): 4 sprite palettes * 4 colors
uint8_t palette_ram[32];

static void nes_write_palette_range_direct(uint8_t start, const unsigned char *data, uint8_t count) {
    (void)PPU_STATUS;
    PPU_ADDR = 0x3f;
    PPU_ADDR = start;
    for (uint8_t i = 0; i < count; i++) {
        PPU_DATA = data[i];
    }
}

static void nes_write_palette_color_direct(uint8_t index, uint8_t color) {
    (void)PPU_STATUS;
    PPU_ADDR = 0x3f;
    PPU_ADDR = index;
    PPU_DATA = color;
}

static void nes_title_set_color(uint8_t index, uint8_t color) {
    if (palette_ram[index] != color) {
        palette_ram[index] = color;
        s_nesTitlePaletteDirty = 1u;
    }
}

static void nes_title_flush_palette_update(void) {
    if (s_nesTitlePaletteDirty) {
        nes_write_palette_range_direct(0u, palette_ram, sizeof(s_nesTitleColors));
        s_nesTitlePaletteDirty = 0u;
    }
}

static void nes_title_capture_base_palette(void) {
    memcpy(s_nesTitleColors, palette_ram, sizeof(s_nesTitleColors));
}

// The mountain, the logo and "press start" use the first three palettes.
#define TITLE_FLASH_COLORS 12u

void port_applyTitleFlash(int8_t flash) {
    uint8_t color = 0u;
    if (!s_nesTitleMode) {
        return;
    }
    if (flash > 10) {
        color = 0x20u;
    } else if (flash > 5) {
        color = 0x14u;
    } else if (flash > 0) {
        color = 0x12u;
    }
    for (uint8_t i = 1u; i < TITLE_FLASH_COLORS; i++) {
        nes_title_set_color(i, (color != 0u) ? color : s_nesTitleColors[i]);
    }
}

// Fixed level dimensions (all levels are 16x16 = 256 tiles)
#define LEVEL_WIDTH 16
#define LEVEL_HEIGHT 16
#define LEVEL_TILE_COUNT 256

typedef struct {
    const unsigned char *tilemap_compressed;
    const unsigned char *collision_compressed;
    uint8_t collision_bank;
    const unsigned char *objects;
    uint16_t object_count;
    const unsigned char (*bg_palettes)[4];
    uint8_t spawn_x;
    uint8_t spawn_y;
} LevelData;

#define NES_ACTIVE_LEVEL_OBJECT_CAPACITY ((uint8_t)(sizeof(GLOBAL_ActiveLevel.objectData) / 3u))
#define NES_ACTIVE_LEVEL_OBJECT_COUNT(object_count) \
    (((object_count) > NES_ACTIVE_LEVEL_OBJECT_CAPACITY) ? NES_ACTIVE_LEVEL_OBJECT_CAPACITY : (uint8_t)(object_count))

static void nes_load_collision_flags(const LevelData *level) {
    const unsigned char *collision_compressed = level->collision_compressed;
    uint8_t collision_bank = level->collision_bank;
    uint16_t in_idx = 0u;
    uint16_t out_idx = 0u;
    char prevBank = set_prg_bank((char)collision_bank);
    while (out_idx < LEVEL_TILE_COUNT) {
        uint8_t count = collision_compressed[in_idx++];
        uint8_t flag = collision_compressed[in_idx++];
        while (count != 0u && out_idx < LEVEL_TILE_COUNT) {
            GLOBAL_ActiveLevel.collisionFlagsArr[out_idx++] = flag;
            count--;
        }
    }
    set_bank_state(prevBank);
}

__attribute__((section(".prg_rom_1")))
static const LevelData level_data[] = {
    // Level 1
    {
        tilemap_level1_compressed,
        collision_level1_nes_rle, COLLISION_LEVEL1_NES_BANK,
        object_level1, OBJECT_LEVEL1_COUNT,
        palette_background_level1,
        SPAWN_X_LEVEL1, SPAWN_Y_LEVEL1
    },
    // Level 2
    {
        tilemap_level2_compressed,
        collision_level2_nes_rle, COLLISION_LEVEL2_NES_BANK,
        object_level2, OBJECT_LEVEL2_COUNT,
        palette_background_level2,
        SPAWN_X_LEVEL2, SPAWN_Y_LEVEL2
    },
    // Level 3
    {
        tilemap_level3_compressed,
        collision_level3_nes_rle, COLLISION_LEVEL3_NES_BANK,
        object_level3, OBJECT_LEVEL3_COUNT,
        palette_background_level3,
        SPAWN_X_LEVEL3, SPAWN_Y_LEVEL3
    },
    // Level 4
    {
        tilemap_level4_compressed,
        collision_level4_nes_rle, COLLISION_LEVEL4_NES_BANK,
        object_level4, OBJECT_LEVEL4_COUNT,
        palette_background_level4,
        SPAWN_X_LEVEL4, SPAWN_Y_LEVEL4
    },
    // Level 5
    {
        tilemap_level5_compressed,
        collision_level5_nes_rle, COLLISION_LEVEL5_NES_BANK,
        object_level5, OBJECT_LEVEL5_COUNT,
        palette_background_level5,
        SPAWN_X_LEVEL5, SPAWN_Y_LEVEL5
    },
    // Level 6
    {
        tilemap_level6_compressed,
        collision_level6_nes_rle, COLLISION_LEVEL6_NES_BANK,
        object_level6, OBJECT_LEVEL6_COUNT,
        palette_background_level6,
        SPAWN_X_LEVEL6, SPAWN_Y_LEVEL6
    },
    // Level 7
    {
        tilemap_level7_compressed,
        collision_level7_nes_rle, COLLISION_LEVEL7_NES_BANK,
        object_level7, OBJECT_LEVEL7_COUNT,
        palette_background_level7,
        SPAWN_X_LEVEL7, SPAWN_Y_LEVEL7
    },
    // Level 8
    {
        tilemap_level8_compressed,
        collision_level8_nes_rle, COLLISION_LEVEL8_NES_BANK,
        object_level8, OBJECT_LEVEL8_COUNT,
        palette_background_level8,
        SPAWN_X_LEVEL8, SPAWN_Y_LEVEL8
    },
    // Level 9
    {
        tilemap_level9_compressed,
        collision_level9_nes_rle, COLLISION_LEVEL9_NES_BANK,
        object_level9, OBJECT_LEVEL9_COUNT,
        palette_background_level9,
        SPAWN_X_LEVEL9, SPAWN_Y_LEVEL9
    },
    // Level 10
    {
        tilemap_level10_compressed,
        collision_level10_nes_rle, COLLISION_LEVEL10_NES_BANK,
        object_level10, OBJECT_LEVEL10_COUNT,
        palette_background_level10,
        SPAWN_X_LEVEL10, SPAWN_Y_LEVEL10
    },
    // Level 11
    {
        tilemap_level11_compressed,
        collision_level11_nes_rle, COLLISION_LEVEL11_NES_BANK,
        object_level11, OBJECT_LEVEL11_COUNT,
        palette_background_level11,
        SPAWN_X_LEVEL11, SPAWN_Y_LEVEL11
    },
    // Level 12
    {
        tilemap_level12_compressed,
        collision_level12_nes_rle, COLLISION_LEVEL12_NES_BANK,
        object_level12, OBJECT_LEVEL12_COUNT,
        palette_background_level12,
        SPAWN_X_LEVEL12, SPAWN_Y_LEVEL12
    },
    // Level 13
    {
        tilemap_level13_compressed,
        collision_level13_nes_rle, COLLISION_LEVEL13_NES_BANK,
        object_level13, OBJECT_LEVEL13_COUNT,
        palette_background_level13,
        SPAWN_X_LEVEL13, SPAWN_Y_LEVEL13
    },
    // Level 14
    {
        tilemap_level14_compressed,
        collision_level14_nes_rle, COLLISION_LEVEL14_NES_BANK,
        object_level14, OBJECT_LEVEL14_COUNT,
        palette_background_level14,
        SPAWN_X_LEVEL14, SPAWN_Y_LEVEL14
    },
    // Level 15
    {
        tilemap_level15_compressed,
        collision_level15_nes_rle, COLLISION_LEVEL15_NES_BANK,
        object_level15, OBJECT_LEVEL15_COUNT,
        palette_background_level15,
        SPAWN_X_LEVEL15, SPAWN_Y_LEVEL15
    },
    // Level 16
    {
        tilemap_level16_compressed,
        collision_level16_nes_rle, COLLISION_LEVEL16_NES_BANK,
        object_level16, OBJECT_LEVEL16_COUNT,
        palette_background_level16,
        SPAWN_X_LEVEL16, SPAWN_Y_LEVEL16
    },
    // Level 17
    {
        tilemap_level17_compressed,
        collision_level17_nes_rle, COLLISION_LEVEL17_NES_BANK,
        object_level17, OBJECT_LEVEL17_COUNT,
        palette_background_level17,
        SPAWN_X_LEVEL17, SPAWN_Y_LEVEL17
    },
    // Level 18
    {
        tilemap_level18_compressed,
        collision_level18_nes_rle, COLLISION_LEVEL18_NES_BANK,
        object_level18, OBJECT_LEVEL18_COUNT,
        palette_background_level18,
        SPAWN_X_LEVEL18, SPAWN_Y_LEVEL18
    },
    // Level 19
    {
        tilemap_level19_compressed,
        collision_level19_nes_rle, COLLISION_LEVEL19_NES_BANK,
        object_level19, OBJECT_LEVEL19_COUNT,
        palette_background_level19,
        SPAWN_X_LEVEL19, SPAWN_Y_LEVEL19
    },
    // Level 20
    {
        tilemap_level20_compressed,
        collision_level20_nes_rle, COLLISION_LEVEL20_NES_BANK,
        object_level20, OBJECT_LEVEL20_COUNT,
        palette_background_level20,
        SPAWN_X_LEVEL20, SPAWN_Y_LEVEL20
    },
    // Level 21
    {
        tilemap_level21_compressed,
        collision_level21_nes_rle, COLLISION_LEVEL21_NES_BANK,
        object_level21, OBJECT_LEVEL21_COUNT,
        palette_background_level21,
        SPAWN_X_LEVEL21, SPAWN_Y_LEVEL21
    },
    // Level 22
    {
        tilemap_level22_compressed,
        collision_level22_nes_rle, COLLISION_LEVEL22_NES_BANK,
        object_level22, OBJECT_LEVEL22_COUNT,
        palette_background_level22,
        SPAWN_X_LEVEL22, SPAWN_Y_LEVEL22
    },
    // Level 23
    {
        tilemap_level23_compressed,
        collision_level23_nes_rle, COLLISION_LEVEL23_NES_BANK,
        object_level23, OBJECT_LEVEL23_COUNT,
        palette_background_level23,
        SPAWN_X_LEVEL23, SPAWN_Y_LEVEL23
    },
    // Level 24
    {
        tilemap_level24_compressed,
        collision_level24_nes_rle, COLLISION_LEVEL24_NES_BANK,
        object_level24, OBJECT_LEVEL24_COUNT,
        palette_background_level24,
        SPAWN_X_LEVEL24, SPAWN_Y_LEVEL24
    },
    // Level 25
    {
        tilemap_level25_compressed,
        collision_level25_nes_rle, COLLISION_LEVEL25_NES_BANK,
        object_level25, OBJECT_LEVEL25_COUNT,
        palette_background_level25,
        SPAWN_X_LEVEL25, SPAWN_Y_LEVEL25
    },
    // Level 26
    {
        tilemap_level26_compressed,
        collision_level26_nes_rle, COLLISION_LEVEL26_NES_BANK,
        object_level26, OBJECT_LEVEL26_COUNT,
        palette_background_level26,
        SPAWN_X_LEVEL26, SPAWN_Y_LEVEL26
    },
    // Level 27
    {
        tilemap_level27_compressed,
        collision_level27_nes_rle, COLLISION_LEVEL27_NES_BANK,
        object_level27, OBJECT_LEVEL27_COUNT,
        palette_background_level27,
        SPAWN_X_LEVEL27, SPAWN_Y_LEVEL27
    },
    // Level 28
    {
        tilemap_level28_compressed,
        collision_level28_nes_rle, COLLISION_LEVEL28_NES_BANK,
        object_level28, OBJECT_LEVEL28_COUNT,
        palette_background_level28,
        SPAWN_X_LEVEL28, SPAWN_Y_LEVEL28
    },
    // Level 29
    {
        tilemap_level29_compressed,
        collision_level29_nes_rle, COLLISION_LEVEL29_NES_BANK,
        object_level29, OBJECT_LEVEL29_COUNT,
        palette_background_level29,
        SPAWN_X_LEVEL29, SPAWN_Y_LEVEL29
    },
    // Level 30
    {
        tilemap_level30_compressed,
        collision_level30_nes_rle, COLLISION_LEVEL30_NES_BANK,
        object_level30, OBJECT_LEVEL30_COUNT,
        palette_background_level30,
        SPAWN_X_LEVEL30, SPAWN_Y_LEVEL30
    },
    // Level 31
    {
        tilemap_level31_compressed,
        collision_level31_nes_rle, COLLISION_LEVEL31_NES_BANK,
        object_level31, OBJECT_LEVEL31_COUNT,
        palette_background_level31,
        SPAWN_X_LEVEL31, SPAWN_Y_LEVEL31
    }
};

#define LEVEL_DATA_COUNT (sizeof(level_data) / sizeof(level_data[0]))

static const unsigned char* get_object_sprite_data(uint8_t tile_index);
static void nes_drawRuntimeStrawberryOam(void);
static void nes_drawRuntimePlatMovOam(void);
static void nes_drawRuntimeKeyOam(void);
static void nes_drawRuntimeChestOam(void);
static void nes_drawRuntimeBalloonOam(void);
static void nes_drawRuntimeDoubleDashOrbOam(void);
static void nes_drawRuntimeAuxOam(void);
static void nes_drawFlagTextOam(void);
static void nes_write_2x2_oam(uint8_t oam, uint8_t x, uint8_t y, uint8_t props, uint8_t tl, uint8_t tr, uint8_t bl, uint8_t br);

// get_object_sprite_data must stay in fixed bank - it switches to bank 5
// while executing, and banked code cannot safely do that inline.
// object_sprite_lookup_table and object_sprite_dict_compact are in bank 5
// Note: This function switches to bank 5 and does NOT switch back - caller must switch back after using the sprite data
static const unsigned char* get_object_sprite_data(uint8_t tile_index) {
    set_prg_bank(5);
    if (tile_index >= OBJECT_SPRITE_DICT_LOOKUP_TABLE_SIZE) return NULL;
    uint8_t compact_idx = object_sprite_lookup_table[tile_index];
    if (compact_idx == 0xFF || compact_idx >= OBJECT_SPRITE_DICT_COMPACT_COUNT) {
        set_prg_bank(0);  // Switch back to fixed bank on error
        return NULL;
    }
    return &object_sprite_dict_compact[compact_idx][0];
    // Note: Bank 5 remains active - caller must switch back to bank 0 after using the sprite data
}

// --- Title Screen ---

#define TITLE_ANIM_SPEED 3
#define TITLE_FRAME_COUNT NES_LEVEL0_PREVIEW_FRAME_COUNT
#define GAME_ANIM_SPEED 20
#define NES_GAME_ANIM_TICKS_PER_SECOND 60
#define NES_ENABLE_GAMEPLAY_SPRITE_LAYER 1
#define TITLE_TEXT_FADE_BASE 0xFFu

static const uint8_t title_text_fade[TITLE_FRAME_COUNT] = {
    TITLE_TEXT_FADE_BASE, TITLE_TEXT_FADE_BASE, TITLE_TEXT_FADE_BASE,
    TITLE_TEXT_FADE_BASE, TITLE_TEXT_FADE_BASE, TITLE_TEXT_FADE_BASE,
    TITLE_TEXT_FADE_BASE,
    0x10u, 0x00u, 0x0Fu,
    0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu,
    0x00u, 0x10u, TITLE_TEXT_FADE_BASE,
    TITLE_TEXT_FADE_BASE, TITLE_TEXT_FADE_BASE, TITLE_TEXT_FADE_BASE,
    TITLE_TEXT_FADE_BASE, TITLE_TEXT_FADE_BASE, TITLE_TEXT_FADE_BASE,
    TITLE_TEXT_FADE_BASE, TITLE_TEXT_FADE_BASE, TITLE_TEXT_FADE_BASE,
    TITLE_TEXT_FADE_BASE, TITLE_TEXT_FADE_BASE, TITLE_TEXT_FADE_BASE,
};

static void copy_to_ppu(uint16_t ppu_addr, const unsigned char *src, uint16_t count);

static void update_player_hair_color(void);
static void nes_renderer_load_authored_room(uint8_t roomID, uint8_t artVariant);

uint8_t s_delta_active;

static void nes_set_oam_dma_enabled(uint8_t enabled) {
    NES_OAM_DMA_ENABLE = enabled ? 1u : 0u;
}

// Turns the screen on at the start of a frame, with the sprites up to date: the video
// chip forgets them while it is off. The colours are set here as well, because writing
// them while a blank screen is drawn shows as streaks.
static void nes_show_screen(uint8_t scrollY) {
    nes_set_oam_dma_enabled(1u);
    (void)PPU_STATUS;
    PPUCTRL_VAR |= 0x80u;
    PPU_CTRL = PPUCTRL_VAR;
    ppu_wait_nmi();
    nes_write_palette_range_direct(0u, palette_ram, 32u);
    (void)PPU_STATUS;
    PPU_CTRL = PPUCTRL_VAR;
    PPU_SCROLL = 0u;
    PPU_SCROLL = scrollY;
    PPUMASK_VAR = 0x1Eu;
    PPU_MASK = PPUMASK_VAR;
}

// A game step that takes slightly longer than a frame misses an interrupt. Counting that
// frame too lets the next step start on time, in place of a frame late, and lets the
// sound catch up.
static PORT_NOINLINE void nes_waitFrame(void) {
    static uint8_t lastInterrupt;
    uint8_t interrupt;
    ppu_wait_nmi();
    interrupt = nesFrameInterrupts;
    GLOBAL_FrameCount++;
    if ((uint8_t)(interrupt - lastInterrupt) > 1u) {
        GLOBAL_FrameCount++;
        s_soundCatchUp = 1u;
    }
    lastInterrupt = interrupt;
}

static void nes_set_oam_dma_for_tile_frame(void) {
    nes_set_oam_dma_enabled((uint8_t)(s_delta_active | s_nesBreakableClearDirty) == 0u);
}

extern void nes_level_preview_flush_ppu_writes(uint8_t level, uint8_t variant);
extern void nes_level_preview_prepare_delta(uint8_t level, uint8_t variant, uint8_t anim_frame);

static void nes_title_queue_text_fade(uint8_t anim_frame) {
    uint8_t color;
    if (anim_frame >= TITLE_FRAME_COUNT) {
        anim_frame = 0u;
    }
    color = title_text_fade[anim_frame];
    if (color == TITLE_TEXT_FADE_BASE) {
        color = s_nesTitleColors[14u];
    }
    nes_title_set_color(14u, color);
}

static void nes_renderer_apply_deltas_full(uint8_t rendererLevel, uint8_t variant, uint8_t frameCount) {
    for (uint8_t f = 0u; f < frameCount; f++) {
        nes_level_preview_prepare_delta(rendererLevel, variant, f);
        while (s_delta_active) {
            nes_level_preview_flush_ppu_writes(rendererLevel, variant);
        }
    }
    set_prg_bank(0);
}


// The PICO-8 game's sprites, in 2 bits per pixel, and the sprite and quarter that each tile
// shows. The sprites are 8 x 8 pixels and are shown at twice that size.
__attribute__((section(".prg_rom_7.rodata")))
static const uint8_t s_nesOriginalSprites[NES_ORIGINAL_SPRITE_COUNT][16] = {
#include "../../python/sprite_chr_original.inc"
};
__attribute__((section(".prg_rom_7.rodata")))
static const uint8_t s_nesOriginalTileSources[NES_SPRITE_TILE_COUNT] = {
#include "../../python/sprite_original_sources.inc"
};
__attribute__((section(".prg_rom_7.rodata")))
static const uint8_t s_nesDoubledPixels[16] = {
    0x00u, 0x03u, 0x0Cu, 0x0Fu, 0x30u, 0x33u, 0x3Cu, 0x3Fu, 0xC0u, 0xC3u, 0xCCu, 0xCFu, 0xF0u, 0xF3u, 0xFCu, 0xFFu
};

__attribute__((noinline, section(".prg_rom_7.text")))
static void nes_put_original_tile(uint8_t source) {
    const uint8_t *sprite = s_nesOriginalSprites[source >> 2];
    if (source & 2u) {
        sprite += 4;
    }
    for (uint8_t row = 0u; row < 16u; row++) {
        // Each row twice, first all rows of plane 0 and then those of plane 1
        uint8_t pixels = sprite[(row >> 1) + ((row & 8u) >> 1)];
        PPU_DATA = s_nesDoubledPixels[(source & 1u) ? (pixels & 0x0Fu) : (pixels >> 4)];
    }
}

__attribute__((noinline, section(".prg_rom_7.text")))
static void nes_load_original_sprites(void) {
    (void)PPU_STATUS;
    PPU_ADDR = 0x10u;
    PPU_ADDR = 0x00u;
    for (uint8_t tile = 0u; tile < NES_SPRITE_TILE_COUNT; tile++) {
        nes_put_original_tile(s_nesOriginalTileSources[tile]);
    }
    if (s_nesRendererRoom == 31u) {
        PPU_ADDR = (uint8_t)((0x1000u + NES_FLAG_SPRITE_TILE_BASE * 16u) >> 8);
        PPU_ADDR = (uint8_t)(NES_FLAG_SPRITE_TILE_BASE * 16u);
        for (uint8_t source = (NES_ORIGINAL_SPRITE_COUNT - 3u) * 4u; source < NES_ORIGINAL_SPRITE_COUNT * 4u; source++) {
            nes_put_original_tile(source);
        }
    }
}

// The puff of smoke, from the PICO-8 game
__attribute__((section(".prg_rom_7.rodata")))
static const uint8_t s_nesPuffPixels[NES_PUFF_FRAMES][8] = {
    {0x00u, 0x30u, 0x3Au, 0x7Eu, 0x7Eu, 0x7Eu, 0x5Cu, 0x00u},
    {0x00u, 0x64u, 0x70u, 0x60u, 0x08u, 0x06u, 0x16u, 0x80u},
    {0x80u, 0x41u, 0x00u, 0x00u, 0x00u, 0x00u, 0x42u, 0x00u}
};

// The squares are 6 and 2 pixels wide.
static uint8_t nes_square_pixels(uint8_t small, uint8_t row) {
    if (small) {
        return (row == 3u || row == 4u) ? 0x18u : 0u;
    }
    return (row == 0u || row == 7u) ? 0u : 0x7Eu;
}

__attribute__((noinline, section(".prg_rom_7.text")))
static void nes_load_effect_tiles(void) {
    (void)PPU_STATUS;
    PPU_ADDR = (uint8_t)((0x1000u + NES_EFFECT_TILE_BASE * 16u) >> 8);
    PPU_ADDR = (uint8_t)(NES_EFFECT_TILE_BASE * 16u);
    for (uint8_t tile = 0u; tile < NES_SQUARE_TILE_COUNT; tile++) {
        for (uint8_t row = 0u; row < 16u; row++) {
            bool filled = (row >> 3) == (tile >> 1); // colour 1 is in plane 0 and colour 2 in plane 1
            PPU_DATA = filled ? nes_square_pixels(tile & 1u, row & 7u) : 0u;
        }
    }
    for (uint8_t tile = 0u; tile < NES_PUFF_FRAMES * 4u; tile++) {
        const uint8_t *pixels = &s_nesPuffPixels[tile >> 2][(tile & 2u) << 1];
        for (uint8_t row = 0u; row < 8u; row++) {
            PPU_DATA = 0u;
        }
        for (uint8_t row = 0u; row < 8u; row++) {
            uint8_t byte = pixels[row >> 1];
            PPU_DATA = s_nesDoubledPixels[(tile & 1u) ? (byte & 0x0Fu) : (byte >> 4)];
        }
    }
}

// Copy data to PPU CHR-RAM at a given address (call with PPU off)
static PORT_NOINLINE void copy_to_ppu(uint16_t ppu_addr, const unsigned char *src, uint16_t count) {
    uint8_t pages = (uint8_t)(count >> 8);
    uint8_t tail = (uint8_t)count;
    (void)PPU_STATUS;
    PPU_ADDR = (uint8_t)(ppu_addr >> 8);
    PPU_ADDR = (uint8_t)ppu_addr;
    while (pages != 0u) {
        uint8_t i = 0;
        do {
            PPU_DATA = *src++;
            ++i;
        } while (i != 0u);
        --pages;
    }
    while (tail != 0u) {
        PPU_DATA = *src++;
        --tail;
    }
}

// Load the tiles of the art style's sprites to CHR-RAM (call with PPU off)
// Not inlined: it switches banks, so it must not become part of its caller in bank 0.
static PORT_NOINLINE void nes_load_sprite_chr(void) {
    extern const unsigned char game_chr_data[];
    set_prg_bank(5);
    copy_to_ppu(0x1000u, game_chr_data, NES_SPRITE_TILE_COUNT * 16u);
    copy_to_ppu(0x1000u + NES_HAIR_TILE_BASE * 16u,
                &game_chr_data[NES_SPRITE_TILE_COUNT * 16u], NES_EXTRA_TILE_COUNT * 16u);
    copy_to_ppu(0x1000u + NES_SCORE_TILE_BASE * 16u,
                &game_chr_data[(NES_SPRITE_TILE_COUNT + NES_EXTRA_TILE_COUNT) * 16u], NES_EXTRA_TILE_COUNT * 16u);
    set_prg_bank(7);
    if (s_nesArtVariant != 0u) {
        nes_load_original_sprites();
    }
    nes_load_effect_tiles();
    set_prg_bank(0);
}

static void nes_load_room_metadata(uint16_t roomID) {
    uint16_t level_idx = (roomID > 0u) ? (uint16_t)(roomID - 1u) : 0u;
    const LevelData *level;

    if (level_idx >= LEVEL_DATA_COUNT) {
        level_idx = 0u;
        roomID = 1u;
    }

    GLOBAL_ActiveLevel.currentRoomID = roomID;
    GLOBAL_ActiveLevel.roomSizeX = LEVEL_WIDTH;
    GLOBAL_ActiveLevel.roomSizeY = LEVEL_HEIGHT;

    set_prg_bank(1);
    level = &level_data[level_idx];
    nes_load_collision_flags(level);

    set_prg_bank(1);
    level = &level_data[level_idx];
    GLOBAL_ActiveLevel.playerSpawnX = level->spawn_x;
    GLOBAL_ActiveLevel.playerSpawnY = level->spawn_y;
    GLOBAL_ActiveLevel.objectCount = NES_ACTIVE_LEVEL_OBJECT_COUNT(level->object_count);
    memcpy(GLOBAL_ActiveLevel.objectData, level->objects, (uint16_t)GLOBAL_ActiveLevel.objectCount * 3u);
    GLOBAL_ActiveLevel.scrollPointY = 72u;
    set_prg_bank(0);
}

static void nes_renderer_decode_packbits_to_ppu(const unsigned char *packed_data, uint16_t ppu_addr, uint16_t total_tiles) {
    uint16_t tiles_written = 0u;
    uint16_t idx = 0u;
    vram_adr(ppu_addr);
    while (tiles_written < total_tiles) {
        uint8_t control = packed_data[idx++];
        uint8_t count = (uint8_t)((control & 0x7Fu) + 1u);
        if (control & 0x80u) {
            uint8_t tile = packed_data[idx++];
            for (uint8_t i = 0u; i < count && tiles_written < total_tiles; i++) {
                vram_put(tile);
                tiles_written++;
            }
        } else {
            for (uint8_t i = 0u; i < count && tiles_written < total_tiles; i++) {
                vram_put(packed_data[idx++]);
                tiles_written++;
            }
        }
    }
}

static void nes_renderer_copy_chr_tiles(const uint8_t *tile_stream, uint16_t tile_count, uint8_t data_bank) {
    uint16_t tile = 0u;
    while (tile < tile_count) {
        set_prg_bank(data_bank);
        uint8_t command = *tile_stream++;
        uint8_t count = (uint8_t)((command & 0x7Fu) + 1u);
        if (command & 0x80u) {
            uint16_t global_tile_id = *tile_stream++;
            global_tile_id |= (uint16_t)((uint16_t)(*tile_stream++ & 0x03u) << 8);
            for (uint8_t i = 0u; i < count && tile < tile_count; i++) {
                set_prg_bank(NES_PREVIEW_GLOBAL_CHR_BANK);
                copy_to_ppu((uint16_t)(tile << 4), &nes_preview_global_chr[(uint16_t)(global_tile_id << 4)], 16u);
                tile++;
                global_tile_id++;
            }
        } else {
            const uint8_t *lows = tile_stream;
            const uint8_t *highs = tile_stream + count;
            for (uint8_t i = 0u; i < count && tile < tile_count; i++) {
                set_prg_bank(data_bank);
                uint16_t global_tile_id = lows[i];
                global_tile_id |= (uint16_t)(((highs[i >> 2] >> ((i & 3u) << 1)) & 0x03u) << 8);
                set_prg_bank(NES_PREVIEW_GLOBAL_CHR_BANK);
                copy_to_ppu((uint16_t)(tile << 4), &nes_preview_global_chr[(uint16_t)(global_tile_id << 4)], 16u);
                tile++;
            }
            tile_stream = highs + ((count + 3u) >> 2);
        }
    }
}

static uint8_t nes_renderer_data_bank(uint8_t roomID) {
    switch (roomID) {
    case 0u: return NES_LEVEL0_PREVIEW_DATA_BANK;
    case 2u: return NES_LEVEL2_PREVIEW_DATA_BANK;
    case 3u: return NES_LEVEL3_PREVIEW_DATA_BANK;
    case 4u: return NES_LEVEL4_PREVIEW_DATA_BANK;
    case 5u: return NES_LEVEL5_PREVIEW_DATA_BANK;
    case 6u: return NES_LEVEL6_PREVIEW_DATA_BANK;
    case 7u: return NES_LEVEL7_PREVIEW_DATA_BANK;
    case 8u: return NES_LEVEL8_PREVIEW_DATA_BANK;
    case 9u: return NES_LEVEL9_PREVIEW_DATA_BANK;
    case 10u: return NES_LEVEL10_PREVIEW_DATA_BANK;
    case 11u: return NES_LEVEL11_PREVIEW_DATA_BANK;
    case 12u: return NES_LEVEL12_PREVIEW_DATA_BANK;
    case 13u: return NES_LEVEL13_PREVIEW_DATA_BANK;
    case 14u: return NES_LEVEL14_PREVIEW_DATA_BANK;
    case 15u: return NES_LEVEL15_PREVIEW_DATA_BANK;
    case 16u: return NES_LEVEL16_PREVIEW_DATA_BANK;
    case 17u: return NES_LEVEL17_PREVIEW_DATA_BANK;
    case 18u: return NES_LEVEL18_PREVIEW_DATA_BANK;
    case 19u: return NES_LEVEL19_PREVIEW_DATA_BANK;
    case 20u: return NES_LEVEL20_PREVIEW_DATA_BANK;
    case 21u: return NES_LEVEL21_PREVIEW_DATA_BANK;
    case 22u: return NES_LEVEL22_PREVIEW_DATA_BANK;
    case 23u: return NES_LEVEL23_PREVIEW_DATA_BANK;
    case 24u: return NES_LEVEL24_PREVIEW_DATA_BANK;
    case 25u: return NES_LEVEL25_PREVIEW_DATA_BANK;
    case 26u: return NES_LEVEL26_PREVIEW_DATA_BANK;
    case 27u: return NES_LEVEL27_PREVIEW_DATA_BANK;
    case 28u: return NES_LEVEL28_PREVIEW_DATA_BANK;
    case 29u: return NES_LEVEL29_PREVIEW_DATA_BANK;
    case 30u: return NES_LEVEL30_PREVIEW_DATA_BANK;
    case 31u: return NES_LEVEL31_PREVIEW_DATA_BANK;
    default: return NES_LEVEL1_PREVIEW_DATA_BANK;
    }
}

static uint8_t nes_renderer_frame_count(uint8_t roomID) {
    switch (roomID) {
    case 0u: return NES_LEVEL0_PREVIEW_FRAME_COUNT;
    case 2u: return NES_LEVEL2_PREVIEW_FRAME_COUNT;
    case 3u: return NES_LEVEL3_PREVIEW_FRAME_COUNT;
    case 4u: return NES_LEVEL4_PREVIEW_FRAME_COUNT;
    case 5u: return NES_LEVEL5_PREVIEW_FRAME_COUNT;
    case 6u: return NES_LEVEL6_PREVIEW_FRAME_COUNT;
    case 7u: return NES_LEVEL7_PREVIEW_FRAME_COUNT;
    case 8u: return NES_LEVEL8_PREVIEW_FRAME_COUNT;
    case 9u: return NES_LEVEL9_PREVIEW_FRAME_COUNT;
    case 10u: return NES_LEVEL10_PREVIEW_FRAME_COUNT;
    case 11u: return NES_LEVEL11_PREVIEW_FRAME_COUNT;
    case 12u: return NES_LEVEL12_PREVIEW_FRAME_COUNT;
    case 13u: return NES_LEVEL13_PREVIEW_FRAME_COUNT;
    case 14u: return NES_LEVEL14_PREVIEW_FRAME_COUNT;
    case 15u: return NES_LEVEL15_PREVIEW_FRAME_COUNT;
    case 16u: return NES_LEVEL16_PREVIEW_FRAME_COUNT;
    case 17u: return NES_LEVEL17_PREVIEW_FRAME_COUNT;
    case 18u: return NES_LEVEL18_PREVIEW_FRAME_COUNT;
    case 19u: return NES_LEVEL19_PREVIEW_FRAME_COUNT;
    case 20u: return NES_LEVEL20_PREVIEW_FRAME_COUNT;
    case 21u: return NES_LEVEL21_PREVIEW_FRAME_COUNT;
    case 22u: return NES_LEVEL22_PREVIEW_FRAME_COUNT;
    case 23u: return NES_LEVEL23_PREVIEW_FRAME_COUNT;
    case 24u: return NES_LEVEL24_PREVIEW_FRAME_COUNT;
    case 25u: return NES_LEVEL25_PREVIEW_FRAME_COUNT;
    case 26u: return NES_LEVEL26_PREVIEW_FRAME_COUNT;
    case 27u: return NES_LEVEL27_PREVIEW_FRAME_COUNT;
    case 28u: return NES_LEVEL28_PREVIEW_FRAME_COUNT;
    case 29u: return NES_LEVEL29_PREVIEW_FRAME_COUNT;
    case 30u: return NES_LEVEL30_PREVIEW_FRAME_COUNT;
    case 31u: return NES_LEVEL31_PREVIEW_FRAME_COUNT;
    default: return NES_LEVEL1_PREVIEW_FRAME_COUNT;
    }
}

static uint8_t nes_renderer_scroll_min(uint8_t roomID) {
    switch (roomID) {
    case 0u: return NES_LEVEL0_PREVIEW_SCROLL_Y;
    case 2u: return NES_LEVEL2_PREVIEW_SCROLL_Y;
    case 3u: return NES_LEVEL3_PREVIEW_SCROLL_Y;
    case 4u: return NES_LEVEL4_PREVIEW_SCROLL_Y;
    case 5u: return NES_LEVEL5_PREVIEW_SCROLL_Y;
    case 6u: return NES_LEVEL6_PREVIEW_SCROLL_Y;
    case 7u: return NES_LEVEL7_PREVIEW_SCROLL_Y;
    case 8u: return NES_LEVEL8_PREVIEW_SCROLL_Y;
    case 9u: return NES_LEVEL9_PREVIEW_SCROLL_Y;
    case 10u: return NES_LEVEL10_PREVIEW_SCROLL_Y;
    case 11u: return NES_LEVEL11_PREVIEW_SCROLL_Y;
    case 12u: return NES_LEVEL12_PREVIEW_SCROLL_Y;
    case 13u: return NES_LEVEL13_PREVIEW_SCROLL_Y;
    case 14u: return NES_LEVEL14_PREVIEW_SCROLL_Y;
    case 15u: return NES_LEVEL15_PREVIEW_SCROLL_Y;
    case 16u: return NES_LEVEL16_PREVIEW_SCROLL_Y;
    case 17u: return NES_LEVEL17_PREVIEW_SCROLL_Y;
    case 18u: return NES_LEVEL18_PREVIEW_SCROLL_Y;
    case 19u: return NES_LEVEL19_PREVIEW_SCROLL_Y;
    case 20u: return NES_LEVEL20_PREVIEW_SCROLL_Y;
    case 21u: return NES_LEVEL21_PREVIEW_SCROLL_Y;
    case 22u: return NES_LEVEL22_PREVIEW_SCROLL_Y;
    case 23u: return NES_LEVEL23_PREVIEW_SCROLL_Y;
    case 24u: return NES_LEVEL24_PREVIEW_SCROLL_Y;
    case 25u: return NES_LEVEL25_PREVIEW_SCROLL_Y;
    case 26u: return NES_LEVEL26_PREVIEW_SCROLL_Y;
    case 27u: return NES_LEVEL27_PREVIEW_SCROLL_Y;
    case 28u: return NES_LEVEL28_PREVIEW_SCROLL_Y;
    case 29u: return NES_LEVEL29_PREVIEW_SCROLL_Y;
    case 30u: return NES_LEVEL30_PREVIEW_SCROLL_Y;
    case 31u: return NES_LEVEL31_PREVIEW_SCROLL_Y;
    default: return NES_LEVEL1_PREVIEW_SCROLL_Y;
    }
}


PORT_NOINLINE
static bool nes_current_room_fruit_collected(void) {
    uint16_t roomID = GLOBAL_ActiveLevel.currentRoomID;
    uint8_t fruitIndex;
    if (roomID == 0u || roomID > NES_GLOBAL_FRUIT_COUNT) {
        return false;
    }
    fruitIndex = (uint8_t)(roomID - 1u);
    return (GLOBAL_GotFruitBits[fruitIndex >> 3] & (uint8_t)(1u << (fruitIndex & 7u))) != 0u;
}

PORT_NOINLINE
static void nes_renderer_find_breakable(void) {
    uint8_t objectBytes = (GLOBAL_ActiveLevel.objectCount <= 13u) ? (uint8_t)(GLOBAL_ActiveLevel.objectCount * 3u) : 39u;
    s_nesBreakableTileXY = 0u;
    s_nesBreakableBroken = 0u;
    for (uint8_t i = 0u; i < objectBytes; i = (uint8_t)(i + 3u)) {
        if (GLOBAL_ActiveLevel.objectData[i] == (uint8_t)OBJ_BREAKABLE_WALL) {
            uint8_t tile_x = GLOBAL_ActiveLevel.objectData[i + 1u];
            uint8_t tile_y = GLOBAL_ActiveLevel.objectData[i + 2u];
            if (tile_x < 15u && tile_y < 15u) {
                s_nesBreakableTileXY = (uint8_t)(((tile_y << 4) | tile_x) + 1u);
                return;
            }
        }
    }
}

PORT_NOINLINE
static void nes_breakable_remove_collected_room_objects(void) {
    uint8_t objectBytes = (GLOBAL_ActiveLevel.objectCount <= 13u) ? (uint8_t)(GLOBAL_ActiveLevel.objectCount * 3u) : 39u;
    for (uint8_t i = 0u; i < objectBytes; i = (uint8_t)(i + 3u)) {
        if (GLOBAL_ActiveLevel.objectData[i] == (uint8_t)OBJ_BREAKABLE_WALL) {
            GLOBAL_ActiveLevel.objectData[i] = 0u;
        }
    }
}

PORT_FUNC_NES6
static bool nes_prepare_collected_breakable_clear(void) {
    if (s_nesBreakableTileXY && nes_current_room_fruit_collected()) {
        s_nesBreakableBroken = 1u;
        nes_breakable_remove_collected_room_objects();
        return true;
    }
    return false;
}

// One wall state in nes_breakable_state_tiles: 4x4 tiles, then 2x2 attribute bytes.
#define NES_BREAKABLE_STATE_BYTES 20u

PORT_NOINLINE
__attribute__((section(".prg_rom_0")))
static void nes_renderer_write_cached_breakable_direct(uint8_t restore) {
    uint8_t src = NES_BREAKABLE_STATE_OFFSET(s_nesRendererRoom);
    uint8_t tile_xy = s_nesBreakableTileXY;
    uint8_t tile_x;
    uint8_t tile_y;
    uint8_t nes_tile_x;
    uint8_t nes_tile_y;
    uint8_t attr_addr;
    if (tile_xy == 0u) {
        return;
    }
    if (s_nesArtVariant & 1u) {
        src = (uint8_t)(src + 2u * NES_BREAKABLE_STATE_BYTES);
    }
    if (!restore) {
        src = (uint8_t)(src + NES_BREAKABLE_STATE_BYTES);
    }
    tile_xy--;
    tile_x = (uint8_t)(tile_xy & 0x0Fu);
    tile_y = (uint8_t)(tile_xy >> 4);
    nes_tile_x = (uint8_t)(tile_x << 1);
    nes_tile_y = (uint8_t)((tile_y << 1) + (nes_renderer_scroll_min(s_nesRendererRoom) >> 3));
    PPU_CTRL = PPUCTRL_VAR;
    (void)PPU_STATUS;
    for (uint8_t row = 0u; row < 4u; row++) {
        uint8_t y = (uint8_t)(nes_tile_y + row);
        uint16_t addr = (y < 30u)
            ? (uint16_t)(0x2000u + (((uint16_t)y) << 5) + nes_tile_x)
            : (uint16_t)(0x2800u + (((uint16_t)(y - 30u)) << 5) + nes_tile_x);
        PPU_ADDR = (uint8_t)(addr >> 8);
        PPU_ADDR = (uint8_t)addr;
        PPU_DATA = nes_breakable_state_tiles[src++];
        PPU_DATA = nes_breakable_state_tiles[src++];
        PPU_DATA = nes_breakable_state_tiles[src++];
        PPU_DATA = nes_breakable_state_tiles[src++];
    }
    // Every breakable wall is in the lower nametable, whose attributes start at $2BC0.
    attr_addr = (uint8_t)(0xC0u + (((uint8_t)(nes_tile_y - 30u) >> 2) << 3) + (nes_tile_x >> 2));
    PPU_ADDR = 0x2Bu;
    PPU_ADDR = attr_addr;
    PPU_DATA = nes_breakable_state_tiles[src++];
    PPU_DATA = nes_breakable_state_tiles[src++];
    PPU_ADDR = 0x2Bu;
    PPU_ADDR = (uint8_t)(attr_addr + 8u);
    PPU_DATA = nes_breakable_state_tiles[src++];
    PPU_DATA = nes_breakable_state_tiles[src];
}

__attribute__((used, noinline, section(".prg_rom_0")))
static void nes_renderer_write_collapse_tiles_direct(uint8_t tile_x, uint8_t tile_y, uint8_t frame, uint8_t hidden) {
    uint8_t nes_tile_x;
    uint8_t nes_tile_y;
    uint8_t attr_y;
    uint8_t attr_local_y;
    uint8_t attr_shift;
    uint8_t attr_byte;
    uint8_t collapse_base;
    uint16_t addr;

    nes_tile_x = (uint8_t)(tile_x << 1);
    nes_tile_y = (uint8_t)((tile_y << 1) + (nes_renderer_scroll_min(s_nesRendererRoom) >> 3));
    collapse_base = (uint8_t)(s_nesRoomChrTileCount - NES_COLLAPSE_DYNAMIC_TILE_COUNT);
    if (frame > 2u) {
        frame = 0u;
    }
    collapse_base = (uint8_t)(collapse_base + (uint8_t)(frame << 2));

    PPU_CTRL = PPUCTRL_VAR;
    (void)PPU_STATUS;
    addr = (nes_tile_y < 30u)
        ? (uint16_t)(0x2000u + (((uint16_t)nes_tile_y) << 5) + nes_tile_x)
        : (uint16_t)(0x2800u + (((uint16_t)(nes_tile_y - 30u)) << 5) + nes_tile_x);
    PPU_ADDR = (uint8_t)(addr >> 8);
    PPU_ADDR = (uint8_t)addr;
    PPU_DATA = hidden ? 0u : collapse_base;
    PPU_DATA = hidden ? 0u : (uint8_t)(collapse_base + 1u);

    nes_tile_y++;
    addr = (nes_tile_y < 30u)
        ? (uint16_t)(0x2000u + (((uint16_t)nes_tile_y) << 5) + nes_tile_x)
        : (uint16_t)(0x2800u + (((uint16_t)(nes_tile_y - 30u)) << 5) + nes_tile_x);
    PPU_ADDR = (uint8_t)(addr >> 8);
    PPU_ADDR = (uint8_t)addr;
    PPU_DATA = hidden ? 0u : (uint8_t)(collapse_base + 2u);
    PPU_DATA = hidden ? 0u : (uint8_t)(collapse_base + 3u);

    if (hidden) {
        return;
    }

    nes_tile_y--;
    attr_y = nes_tile_y;
    addr = (attr_y < 30u)
        ? (uint16_t)(0x23C0u + (((uint16_t)(attr_y >> 2u)) << 3) + (nes_tile_x >> 2u))
        : (uint16_t)(0x2BC0u + (((uint16_t)((uint8_t)(attr_y - 30u) >> 2u)) << 3) + (nes_tile_x >> 2u));
    attr_local_y = (attr_y < 30u) ? attr_y : (uint8_t)(attr_y - 30u);
    attr_shift = (uint8_t)(((attr_local_y & 2u) << 1u) | (nes_tile_x & 2u));
    (void)PPU_STATUS;
    PPU_ADDR = (uint8_t)(addr >> 8);
    PPU_ADDR = (uint8_t)addr;
    (void)PPU_DATA;
    attr_byte = PPU_DATA;
    attr_byte = (uint8_t)((attr_byte & (uint8_t)~(uint8_t)(3u << attr_shift)) | (uint8_t)(s_nesCollapsePalette << attr_shift));
    PPU_ADDR = (uint8_t)(addr >> 8);
    PPU_ADDR = (uint8_t)addr;
    PPU_DATA = attr_byte;
}

__attribute__((used, noinline, section(".prg_rom_0")))
static void nes_renderer_write_collapse_direct(uint8_t index) {
    OBJ_DATA *tile;
    uint8_t frame;
    uint8_t hidden;
    if (index >= GLOBAL_OBJ_LIST_SIZE) {
        return;
    }
    tile = &GLOBAL_OBJList[index];
    frame = 0u;
    if (tile->oamTile >= COLLAPSE_TILE_SPRITE_1 && tile->oamTile <= COLLAPSE_TILE_SPRITE_3) {
        frame = (uint8_t)(tile->oamTile - COLLAPSE_TILE_SPRITE_1);
    }
    hidden = (tile->data.collapseTile.state == 2u) ? 1u : 0u;
    nes_renderer_write_collapse_tiles_direct(
        (uint8_t)(tile->pos.x >> 3),
        (uint8_t)((tile->pos.y + 1) >> 3),
        frame,
        hidden);
    s_nesCollapseWrittenState[index] = hidden ? 3u : frame;
}

// Clears the upper half of the chest: four tiles in each of two rows.
__attribute__((noinline, section(".prg_rom_0")))
static void nes_renderer_write_big_chest_direct(void) {
    for (uint8_t row = 0x10u; row <= 0x30u; row += 0x20u) {
        PPU_ADDR = 0x2Au;
        PPU_ADDR = row;
        PPU_DATA = 0u;
        PPU_DATA = 0u;
        PPU_DATA = 0u;
        PPU_DATA = 0u;
    }
    s_nesBigChestWrittenOpen = 1u;
}

static uint8_t nes_collapse_desired_state(uint8_t index) {
    OBJ_DATA *tile;
    if (index >= GLOBAL_OBJ_LIST_SIZE) {
        return 0u;
    }
    tile = &GLOBAL_OBJList[index];
    if (tile->eType != OBJ_COLLAPSE_TILE) {
        return 0u;
    }
    if (tile->data.collapseTile.state == 2u) {
        return 3u;
    }
    if (tile->oamTile >= COLLAPSE_TILE_SPRITE_1 && tile->oamTile <= COLLAPSE_TILE_SPRITE_3) {
        return (uint8_t)(tile->oamTile - COLLAPSE_TILE_SPRITE_1);
    }
    return 0u;
}

PORT_NOINLINE
static void nes_schedule_pending_collapse_tile(void) {
    uint8_t i;
    uint8_t pending = 0u;
    if (s_nesBreakableClearDirty != 0u) {
        return;
    }
    for (i = 0u; i < NES_COLLAPSE_PENDING_BYTES; ++i) {
        pending |= s_nesCollapsePending[i];
    }
    if (pending == 0u) {
        return;
    }
    for (i = 1u; i < GLOBAL_OBJ_LIST_SIZE; ++i) {
        if (NES_COLLAPSE_PENDING_GET(s_nesCollapsePending, i) != 0u) {
            if (nes_collapse_desired_state(i) == s_nesCollapseWrittenState[i]) {
                NES_COLLAPSE_PENDING_CLEAR(s_nesCollapsePending, i);
                continue;
            }
            s_nesDirtyTileIndex = i;
            s_nesBreakableClearDirty = NES_TILE_DIRTY_COLLAPSE;
            break;
        }
    }
}

__attribute__((used, noinline, section(".prg_rom_0")))
static void nes_renderer_write_queued_tile_direct(void) {
    uint8_t dirty = s_nesBreakableClearDirty;
    if (dirty == NES_TILE_DIRTY_COLLAPSE) {
        nes_renderer_write_collapse_direct(s_nesDirtyTileIndex);
        NES_COLLAPSE_PENDING_CLEAR(s_nesCollapsePending, s_nesDirtyTileIndex);
    } else if (dirty == NES_TILE_DIRTY_BIG_CHEST) {
        nes_renderer_write_big_chest_direct();
    } else {
        nes_renderer_write_cached_breakable_direct((uint8_t)(dirty - 1u));
    }
}

#define NES_FLAG_PANEL_X_TILE 4u
#define NES_FLAG_PANEL_Y_TILE 0u
#define NES_FLAG_PANEL_W_TILES 24u
#define NES_FLAG_PANEL_H_TILES 8u

__attribute__((used, noinline, section(".prg_rom_7.text")))
static void nes_renderer_write_flag_panel_row_direct(void) {
    uint16_t sy = (uint16_t)(((uint16_t)(NES_FLAG_PANEL_Y_TILE + s_nesFlagPanelRowsWritten) << 3) + s_nesRendererScrollCurrent);
    uint16_t base = 0x2000u;
    uint16_t addr;
    if (sy >= 240u) {
        sy = (uint16_t)(sy - 240u);
        base = 0x2800u;
    }
    addr = (uint16_t)(base + ((sy >> 3) << 5) + NES_FLAG_PANEL_X_TILE);
    (void)PPU_STATUS;
    PPU_ADDR = (uint8_t)(addr >> 8);
    PPU_ADDR = (uint8_t)addr;
    for (uint8_t i = 0u; i < NES_FLAG_PANEL_W_TILES; i++) {
        PPU_DATA = 0u;
    }
    s_nesFlagPanelRowsWritten++;
    s_nesFlagPanelPending = (s_nesFlagPanelRowsWritten < NES_FLAG_PANEL_H_TILES) ? 1u : 0u;
}

void port_syncCameraFromPlayer(const struct sPlayerData *player) {
    if (!s_nesRendererActive || player == NULL) {
        return;
    }

    int16_t playerRenderY = (int16_t)(player->objData.pos.y << 1);
    int16_t scrollCalc = playerRenderY - 16 - (int16_t)GLOBAL_ActiveLevel.scrollPointY;
    uint8_t scrollOffset = (uint8_t)CLAMP(scrollCalc, 0, 15);
    s_nesRendererScrollTarget = (uint8_t)(nes_renderer_scroll_min(s_nesRendererRoom) + scrollOffset);
}

typedef struct {
    const uint8_t *chr_stream;
    const unsigned char *palette_data;
    const unsigned char *nt0_pb;
    const unsigned char *nt2_pb;
    const unsigned char *attr0_pb;
    const unsigned char *attr2_pb;
    uint16_t chr_tile_count;
} NesRoomArt;

#define NES_ROOM_ART(n) { \
    {nes_level##n##_preview_chr_stream_a, nes_level##n##_preview_palette_a, \
      nes_level##n##_preview_nt0_pb_a, nes_level##n##_preview_nt2_pb_a, \
      nes_level##n##_preview_attr0_pb_a, nes_level##n##_preview_attr2_pb_a, \
      NES_LEVEL##n##_PREVIEW_CHR_TILE_COUNT_A}, \
    {nes_level##n##_preview_chr_stream_b, nes_level##n##_preview_palette_b, \
      nes_level##n##_preview_nt0_pb_b, nes_level##n##_preview_nt2_pb_b, \
      nes_level##n##_preview_attr0_pb_b, nes_level##n##_preview_attr2_pb_b, \
      NES_LEVEL##n##_PREVIEW_CHR_TILE_COUNT_B} \
}

PORT_DATA_BANK0
static const NesRoomArt s_nesRoomArt[32][2] = {
    NES_ROOM_ART(0), NES_ROOM_ART(1), NES_ROOM_ART(2), NES_ROOM_ART(3), NES_ROOM_ART(4), NES_ROOM_ART(5), NES_ROOM_ART(6), NES_ROOM_ART(7),
    NES_ROOM_ART(8), NES_ROOM_ART(9), NES_ROOM_ART(10), NES_ROOM_ART(11), NES_ROOM_ART(12), NES_ROOM_ART(13), NES_ROOM_ART(14), NES_ROOM_ART(15),
    NES_ROOM_ART(16), NES_ROOM_ART(17), NES_ROOM_ART(18), NES_ROOM_ART(19), NES_ROOM_ART(20), NES_ROOM_ART(21), NES_ROOM_ART(22), NES_ROOM_ART(23),
    NES_ROOM_ART(24), NES_ROOM_ART(25), NES_ROOM_ART(26), NES_ROOM_ART(27), NES_ROOM_ART(28), NES_ROOM_ART(29), NES_ROOM_ART(30), NES_ROOM_ART(31),
};

#undef NES_ROOM_ART

static void nes_renderer_load_authored_room(uint8_t roomID, uint8_t artVariant) {
    NesRoomArt art;
    const unsigned char *palette_data;
    uint16_t chr_tile_count;
    uint8_t data_bank;
    uint8_t saved_ppuctrl;

    set_prg_bank(0);
    art = s_nesRoomArt[roomID][artVariant];
    palette_data = art.palette_data;
    chr_tile_count = art.chr_tile_count;
    data_bank = nes_renderer_data_bank(roomID);
    s_nesRoomChrTileCount = (uint8_t)chr_tile_count;
    set_prg_bank(data_bank);
    s_nesCollapsePalette = palette_data[16u] & 3u;
    nes_renderer_copy_chr_tiles(art.chr_stream, chr_tile_count, data_bank);
    set_prg_bank(data_bank);
    for (uint8_t i = 0u; i < 16u; i++) {
        palette_ram[i] = palette_data[i];
        palette_ram[16u + i] = 0x0Fu;
    }
    palette_ram[16] = palette_ram[0]; // both are the background's colour
    saved_ppuctrl = PPUCTRL_VAR;
    PPUCTRL_VAR = 0x80u;
    PPU_CTRL = PPUCTRL_VAR;
    nes_renderer_decode_packbits_to_ppu(art.nt0_pb, NTADR_A(0, 0), 960u);
    nes_renderer_decode_packbits_to_ppu(art.nt2_pb, 0x2800u, 960u);
    nes_renderer_decode_packbits_to_ppu(art.attr0_pb, 0x23C0u, 64u);
    nes_renderer_decode_packbits_to_ppu(art.attr2_pb, 0x2BC0u, 64u);
    memset(s_nesCollapsePending, 0, sizeof(s_nesCollapsePending));
    memset(s_nesCollapseWrittenState, 0, sizeof(s_nesCollapseWrittenState));
    s_nesBigChestWrittenOpen = 0u;
    PPUCTRL_VAR = saved_ppuctrl;
    PPU_CTRL = PPUCTRL_VAR;
    nes_renderer_find_breakable();
    set_prg_bank(6);
    if (nes_prepare_collected_breakable_clear()) {
        set_prg_bank(0);
        nes_renderer_write_cached_breakable_direct(0u);
    }
    set_prg_bank(0);
}


static uint8_t nes_map_pad_state(uint8_t raw_state) {
    uint8_t mapped_state = 0u;
    if (raw_state & PAD_A)      mapped_state |= PORT_INPUT_B_MASK;
    if (raw_state & PAD_B)      mapped_state |= PORT_INPUT_Y_MASK;
    if (raw_state & PAD_SELECT) mapped_state |= PORT_INPUT_SELECT_MASK;
    if (raw_state & PAD_START)  mapped_state |= PORT_INPUT_START_MASK;
    if (raw_state & PAD_UP)     mapped_state |= PORT_INPUT_UP_MASK;
    if (raw_state & PAD_DOWN)   mapped_state |= PORT_INPUT_DOWN_MASK;
    if (raw_state & PAD_LEFT)   mapped_state |= PORT_INPUT_LEFT_MASK;
    if (raw_state & PAD_RIGHT)  mapped_state |= PORT_INPUT_RIGHT_MASK;
    return mapped_state;
}

static uint8_t nes_poll_input_mapped(void) {
    volatile uint8_t raw = (uint8_t)pad_poll(0);
    __asm__ __volatile__("" ::: "memory");
    s_inputState = nes_map_pad_state(raw);
    return s_inputState;
}

static void nes_title_set_mode(bool enabled) {
    s_nesTitleMode = enabled;
    if (enabled) {
        s_nesRendererActive = false;
    }
}

static void nes_gameplay_screen_begin(void) {
    s_nesTitleMode = false;
}

// Shows the credits for five seconds, or until a button is pressed.
#define CREDITS_FRAMES 300u
__attribute__((noinline, section(".prg_rom_0")))
static void nes_show_credits(void) {
    uint16_t framesLeft = CREDITS_FRAMES;
    uint8_t held;
    ppu_off();
    nes_nmi_off_direct();
    nes_text_draw_credits_banked();
    palette_ram[3] = 0x30u; // the names
    palette_ram[7] = 0x21u; // the lines around them
    PPUCTRL_VAR = 0x80u;
    nes_show_screen(0u);
    do {
        nes_waitFrame();
        held = nes_poll_input_mapped();
        if (held != 0u) {
            framesLeft = 0u; // goes on when the button is let go, so that it does not start the game
        } else if (framesLeft != 0u) {
            framesLeft--;
        }
    } while (framesLeft != 0u || held != 0u);
}

static void nes_title_begin(void) {
    ppu_off();
    nes_nmi_off_direct();
    oam_clear();
    s_nesArtVariant = 0u;
    s_nesBigChestOpened = 0u;
    s_nesTitleAnimFrame = 0u;
    s_nesTitleFrameTimer = 0u;
    s_nesTitlePrevRawInput = 0xFFu;
    s_delta_active = 0u;
    nes_renderer_load_authored_room(NES_TITLE_RENDERER_LEVEL, s_nesArtVariant);
    nes_title_capture_base_palette();
    s_nesTitlePaletteDirty = 0u;
    PPUCTRL_VAR = 0x80u;
    nes_show_screen(0u);
    s_nesTitleMode = true;
    s_nesRendererActive = false;
}

static void nes_title_vblank(void) {
    nes_set_oam_dma_for_tile_frame();
    nes_waitFrame();
    nes_title_flush_palette_update();
    if (s_delta_active) {
        nes_level_preview_flush_ppu_writes(NES_TITLE_RENDERER_LEVEL, s_nesArtVariant);
    }

    PPU_CTRL = 0x80u;
    PPU_SCROLL = 0u;
    PPU_SCROLL = 0u;

    uint8_t input = nes_poll_input_mapped();
    uint8_t pressed = (uint8_t)(input & (uint8_t)~s_nesTitlePrevRawInput);
    s_nesTitlePrevRawInput = input;

    if (pressed & PORT_INPUT_SELECT_MASK) {
        s_nesArtVariant ^= 1u;
        s_delta_active = 0u;
        ppu_off();
        nes_renderer_load_authored_room(NES_TITLE_RENDERER_LEVEL, s_nesArtVariant);
        nes_title_capture_base_palette();
        nes_renderer_apply_deltas_full(NES_TITLE_RENDERER_LEVEL, s_nesArtVariant, s_nesTitleAnimFrame);
        PPUCTRL_VAR = 0x80u;
        nes_show_screen(0u);
        nes_title_queue_text_fade(s_nesTitleAnimFrame);
    }

    if (!s_delta_active) {
        s_nesTitleFrameTimer++;
        if (s_nesTitleFrameTimer >= TITLE_ANIM_SPEED) {
            s_nesTitleFrameTimer = 0u;
            nes_level_preview_prepare_delta(NES_TITLE_RENDERER_LEVEL, s_nesArtVariant, s_nesTitleAnimFrame);
            s_nesTitleAnimFrame++;
            if (s_nesTitleAnimFrame >= TITLE_FRAME_COUNT) {
                s_nesTitleAnimFrame = 0u;
            }
            nes_title_queue_text_fade(s_nesTitleAnimFrame);
        }
    }
    set_prg_bank(0);
}

static uint8_t nes_player_hair_color(void) {
    static const uint8_t colors[2][3] = {{0x12u, 0x15u, 0x1Au}, {0x21u, 0x16u, 0x2Au}};
    uint8_t dashesLeft = GLOBAL_PlayerData.dashesLeft;
    return colors[s_nesArtVariant][(dashesLeft > 2u) ? 2u : dashesLeft];
}

// The sprites' colours in the two art styles. The player's hair changes colour.
PORT_DATA_BANK0
static const uint8_t s_nesSpritePalettes[2][16] = {
    {0x0Fu, 0x15u, 0x36u, 0x1Bu, 0x0Fu, 0x28u, 0x15u, 0x0Cu, 0x0Fu, 0x27u, 0x31u, 0x00u, 0x0Fu, 0x15u, 0x36u, 0x1Bu},
    {0x0Fu, 0x16u, 0x30u, 0x2Au, 0x0Fu, 0x28u, 0x27u, 0x16u, 0x0Fu, 0x27u, 0x30u, 0x10u, 0x0Fu, 0x16u, 0x36u, 0x1Au}
};

// The big chest's room is drawn in the colours it has once the chest is open. Before that
// it has the ones of the levels before it.
#define NES_CHEST_SCHEME_COLORS 8u
PORT_DATA_BANK0
static const uint8_t s_nesClosedChestPalettes[2][NES_CHEST_SCHEME_COLORS] = {
    {0x0Fu, 0x1Cu, 0x21u, 0x20u, 0x0Fu, 0x18u, 0x13u, 0x21u},
    {0x0Fu, 0x00u, 0x21u, 0x20u, 0x0Fu, 0x00u, 0x21u, 0x21u}
};

// Loads the current room's tiles, sprites and colours in the current art style. The screen is off.
__attribute__((noinline, section(".prg_rom_0")))
static void nes_load_room_graphics(void) {
    uint8_t room = s_nesRendererRoom;
    nes_renderer_load_authored_room(room, s_nesArtVariant);
    if (room == 12u) {
        nes_text_load_monument_banked(s_nesArtVariant);
    } else if (room == 31u) {
        nes_text_preload_flag_sprite_banked();
        nes_text_preload_monument_sprite_banked();
    }
    nes_load_sprite_chr();
    for (uint8_t i = 1u; i < 16u; i++) {
        palette_ram[16u + i] = s_nesSpritePalettes[s_nesArtVariant][i];
    }
    palette_ram[16u + 3u * 4u + 1u] = nes_player_hair_color();
    if (room == 31u) {
        // The text of the results
        palette_ram[16u + 9u] = 0x0Fu;
        palette_ram[16u + 10u] = 0x10u;
        palette_ram[16u + 11u] = 0x30u;
    }
    if (room == NES_BIG_CHEST_ROOM && s_nesBigChestOpened == 0u) {
        for (uint8_t i = 0u; i < NES_CHEST_SCHEME_COLORS; i++) {
            palette_ram[i] = s_nesClosedChestPalettes[s_nesArtVariant][i];
        }
        palette_ram[16] = palette_ram[0];
    }
    s_nesDirtyColorCount = 0u;
}

// Shows the room, as it is now, in the other art style.
__attribute__((noinline, section(".prg_rom_0")))
static void nes_switch_art(void) {
    uint8_t wallTileXY = s_nesBreakableTileXY;
    uint8_t wallBroken = s_nesBreakableBroken;

    ppu_off();
    nes_nmi_off_direct();
    s_delta_active = 0u;
    s_nesBreakableClearDirty = 0u;
    s_nesArtVariant ^= 1u;
    nes_load_room_graphics();
    nes_renderer_apply_deltas_full(s_nesRendererRoom, s_nesArtVariant, s_nesRendererAnimFrame);
    s_nesRendererVisibleAnimFrame = s_nesRendererAnimFrame;

    // The parts of the background that the player has changed
    s_nesBreakableTileXY = wallTileXY;
    s_nesBreakableBroken = wallBroken;
    if (wallBroken != 0u) {
        nes_renderer_write_cached_breakable_direct(0u);
    }
    for (uint8_t i = 1u; i < GLOBAL_OBJ_LIST_SIZE; i++) {
        if (nes_collapse_desired_state(i) != 0u) {
            nes_renderer_write_collapse_direct(i);
        }
    }
    if (s_nesBigChestIndex < GLOBAL_OBJ_LIST_SIZE && GLOBAL_OBJList[s_nesBigChestIndex].data.bigChest.state != 0u) {
        nes_renderer_write_big_chest_direct();
    }
    if (s_nesFlagPanelRowsWritten != 0u) {
        s_nesFlagPanelRowsWritten = 0u;
        s_nesFlagPanelPending = 1u;
    }
    nes_show_screen(s_nesRendererScrollCurrent);
}

__attribute__((noinline, section(".prg_rom_0")))
static void nes_check_art_switch(void) {
    uint8_t held = s_inputState & PORT_INPUT_SELECT_MASK;
    if (held != 0u && s_nesSelectHeld == 0u) {
        nes_switch_art();
    }
    s_nesSelectHeld = held;
}

static void nes_renderer_load_room(uint16_t roomID) {
    uint8_t render_room = (roomID >= NES_LEVEL_PREVIEW_FIRST_LEVEL && roomID <= NES_LEVEL_PREVIEW_LAST_LEVEL)
        ? (uint8_t)roomID
        : NES_LEVEL_PREVIEW_FIRST_LEVEL;

    ppu_off();
    nes_nmi_off_direct();
    set_vram_update(0);
    s_delta_active = 0u;
    s_nesBreakableClearDirty = 0u;
    s_nesBreakableTileXY = 0u;
    s_nesBreakableBroken = 0u;
    s_nesBigChestWrittenOpen = 0u;
    s_nesBigChestIndex = PORT_EXTRA_SLOT_UNUSED;
    s_nesDoubleDashOrbIndex = PORT_EXTRA_SLOT_UNUSED;
    s_nesFlagPanelRowsWritten = 0u;
    s_nesFlagPanelPending = 0u;
    g_nesFlagIndex = PORT_EXTRA_SLOT_UNUSED;
    {
        char prevBank = set_prg_bank(0);
        nes_text_reset_banked();
        set_bank_state(prevBank);
    }
    s_scrollY = 0u;
    bank_bg(0);
    bank_spr(NES_ENABLE_GAMEPLAY_SPRITE_LAYER ? 1 : 0);
    oam_clear();

    s_nesRendererActive = true;
    s_nesTitleMode = false;
    s_nesRendererRoom = render_room;
    s_nesRendererAnimFrame = 0u;
    s_nesRendererVisibleAnimFrame = 0u;
    s_nesRendererFrameTimer = 0u;
    s_nesPlatMovFrame = 0u;
    s_nesRendererScrollCurrent = nes_renderer_scroll_min(render_room);
    s_nesRendererScrollTarget = s_nesRendererScrollCurrent;

    GLOBAL_ActiveLevel.currentRoomID = render_room;
    GLOBAL_ActiveLevel.roomSizeX = LEVEL_WIDTH;
    GLOBAL_ActiveLevel.roomSizeY = LEVEL_HEIGHT;
    GLOBAL_ActiveLevel.isLevelLoadedVRAM = true;

    set_prg_bank(0);
    nes_load_room_graphics();
    PPUCTRL_VAR = NES_ENABLE_GAMEPLAY_SPRITE_LAYER ? 0x88u : 0x80u;
    nes_show_screen(s_nesRendererScrollCurrent);
    set_prg_bank(0);
}

#define NES_SCROLL_MIN 224u // the rooms' pictures begin here, near the end of the first screen
#define NES_SCROLL_END 240u

static void nes_renderer_vblank(void) {
    uint8_t didPpuWork = 0u;
    uint8_t scrollX = 0u;
    uint8_t scrollY = s_nesRendererScrollCurrent;
    // The picture shakes, but not the sprites, after a death and as the player lands.
    if (GLOBAL_ActiveLevel.shakeFrames > 0 && GLOBAL_PlayerData.spawnState != 0xFFu) {
        scrollX = (GLOBAL_FrameCount & 1u) ? 2u : (uint8_t)-2;
        scrollY += scrollX;
        if (scrollY < NES_SCROLL_MIN || scrollY >= NES_SCROLL_END) {
            scrollY = s_nesRendererScrollCurrent; // there is no picture beyond
        }
    }
    nes_set_oam_dma_for_tile_frame();
    nes_waitFrame();
    if (s_delta_active) {
        nes_level_preview_flush_ppu_writes(s_nesRendererRoom, s_nesArtVariant);
        didPpuWork = 1u;
        if (!s_delta_active) {
            s_nesRendererVisibleAnimFrame = s_nesRendererAnimFrame;
        }
    } else if (s_nesBreakableClearDirty) {
        nes_renderer_write_queued_tile_direct();
        s_nesBreakableClearDirty = 0u;
        didPpuWork = 1u;
    } else if (s_nesFlagPanelPending) {
        set_prg_bank(7);
        nes_renderer_write_flag_panel_row_direct();
        didPpuWork = 1u;
    } else if (s_nesDirtyColorCount != 0u) {
        nes_write_palette_range_direct(0u, palette_ram, s_nesDirtyColorCount);
        s_nesDirtyColorCount = 0u;
    } else if (g_nesTextPending != 0u) {
        nes_text_flush_banked();
        didPpuWork = 1u;
    }
    if (!didPpuWork) {
        update_player_hair_color();
    }
    set_vram_update(0);
    PPU_CTRL = PPUCTRL_VAR;
    PPU_SCROLL = scrollX;
    PPU_SCROLL = scrollY;
    PPU_MASK = PPUMASK_VAR;
    nes_poll_input_mapped();
    set_prg_bank(0);
    nes_text_prepare_banked();
    nes_check_art_switch();
}

void port_nesRendererAdvance(void) {
    if (!s_nesRendererActive) {
        return;
    }

    if (s_nesRendererScrollCurrent < s_nesRendererScrollTarget) {
        s_nesRendererScrollCurrent++;
    } else if (s_nesRendererScrollCurrent > s_nesRendererScrollTarget) {
        s_nesRendererScrollCurrent--;
    }

    if (!s_delta_active) {
        s_nesRendererFrameTimer = (uint8_t)(s_nesRendererFrameTimer + GAME_ANIM_SPEED);
        if (s_nesRendererFrameTimer >= NES_GAME_ANIM_TICKS_PER_SECOND) {
            s_nesRendererFrameTimer = (uint8_t)(s_nesRendererFrameTimer - NES_GAME_ANIM_TICKS_PER_SECOND);
            nes_level_preview_prepare_delta(s_nesRendererRoom, s_nesArtVariant, s_nesRendererAnimFrame);
            s_nesRendererAnimFrame++;
            if (s_nesRendererAnimFrame >= nes_renderer_frame_count(s_nesRendererRoom)) {
                s_nesRendererAnimFrame = 0u;
            }
        }
    }
}

void port_levelAnimAdvance(void) {
    port_nesRendererAdvance();
}

void port_init(void) {
    ppu_off();
    nes_nmi_off_direct();
    memset(&GLOBAL_ActiveLevel, 0, sizeof(GLOBAL_ActiveLevel));
    GLOBAL_ActiveLevel.isLevelLoadedVRAM = true;

    oam_clear();

    memset(palette_ram, 0x0F, 32u);

    bank_bg(0);
    bank_spr(0);
    nes_show_screen(0u);  // First NMI sets NTSC_MODE — must happen before music init

    port_audioInit();

    s_nesTitleMode = false;
}

void port_beginSpriteBuild(const struct sPlayerData *playerObj) {
    (void)playerObj;
    // Hide all non-player OAM entries; visible sprites overwrite them.
    memset(&OAM_BUF[OAM_PLAYER_END], 240, 256 - OAM_PLAYER_END);
    // Alternate write direction each frame:
    // Even frames: write forward from low OAM (object 1 gets highest priority)
    // Odd frames:  write backward from high OAM (object 1 gets lowest priority)
    if (s_rotateOffset & 1) {
        s_oamCursor = OAM_LAST_SLOT;
        s_oamDirection = -4;
    } else {
        s_oamCursor = OAM_PLAYER_END;
        s_oamDirection = 4;
    }
}

void port_finishSpriteBuild(void) {
    s_rotateOffset++;
}

// First object of each drawn type, NULL when the room has none.
static OBJ_DATA *s_nesDrawFruit;
static OBJ_DATA *s_nesDrawKey;
static OBJ_DATA *s_nesDrawChest;
static OBJ_DATA *s_nesDrawOrb;
static OBJ_DATA *s_nesDrawPlatMov;
static OBJ_DATA *s_nesDrawFlag;
static OBJ_DATA *s_nesDrawBalloon;
static uint8_t s_nesDrawBalloonCount;

PORT_NOINLINE
static void nes_findDrawnObjects(void) {
    OBJ_DATA *obj = &GLOBAL_OBJList[GLOBAL_OBJ_LIST_SIZE - 1u];
    s_nesDrawFruit = NULL;
    s_nesDrawKey = NULL;
    s_nesDrawChest = NULL;
    s_nesDrawOrb = NULL;
    s_nesDrawPlatMov = NULL;
    s_nesDrawFlag = NULL;
    s_nesDrawBalloon = NULL;
    s_nesDrawBalloonCount = 0u;
    // Backwards, so the first of each type is the one left stored.
    for (uint8_t i = GLOBAL_OBJ_LIST_SIZE - 1u; i != 0u; i--, obj--) {
        uint8_t eType = (uint8_t)obj->eType;
        if (eType == OBJ_UNUSED) {
            continue;
        }
        if (eType == OBJ_BALLOON) {
            s_nesDrawBalloon = obj;
            s_nesDrawBalloonCount++;
        } else if (eType == OBJ_STRAWBERRY || eType == OBJ_FLYING_BERRY) {
            s_nesDrawFruit = obj;
        } else if (PORT_IS_PLATMOV(eType)) {
            s_nesDrawPlatMov = obj;
        } else if (eType == OBJ_KEY) {
            s_nesDrawKey = obj;
        } else if (eType == OBJ_CHEST) {
            s_nesDrawChest = obj;
        } else if (eType == OBJ_DOUBLE_JUMP_ORB) {
            s_nesDrawOrb = obj;
        } else if (eType == OBJ_FLAG) {
            s_nesDrawFlag = obj;
        }
    }
}

// The tiles of a 2 x 2 sprite: top left, top right, bottom left and bottom right.
#define NES_SPRITE_TILES(name) NES_TILE_##name##_TL, NES_TILE_##name##_TR, NES_TILE_##name##_BL, NES_TILE_##name##_BR
enum {FRUIT_PART_WINGS_UP, FRUIT_PART_WINGS_MID, FRUIT_PART_WINGS_DOWN, FRUIT_PART_BERRY, FRUIT_PART_FLYING_BERRY, FRUIT_PART_SCORE};
__attribute__((section(".prg_rom_4.rodata")))
static const uint8_t s_nesFruitTiles[][4] = {
    {NES_SPRITE_TILES(WING_1)}, {NES_SPRITE_TILES(WING_2)}, {NES_SPRITE_TILES(WING_3)},
    {NES_SPRITE_TILES(STRAWBERRY)}, {NES_SPRITE_TILES(FLYING_BERRY)},
    {NES_SCORE_TILE_BASE, NES_SCORE_TILE_BASE + 1u, NES_SCORE_TILE_BASE + 2u, NES_SCORE_TILE_BASE + 3u}
};

__attribute__((noinline, section(".prg_rom_4")))
static void nes_draw_fruit_part(uint8_t oam, uint8_t part, int16_t x, int16_t y, uint8_t props) {
    uint8_t mirror = (props & 0x40u) ? 1u : 0u;
    for (uint8_t i = 0u; i < 4u; i++) {
        int16_t tileX = (int16_t)(x + ((i & 1u) << 3));
        int16_t tileY = (int16_t)(y + ((i & 2u) << 2));
        // A tile outside the screen would come back in at the other side.
        bool visible = tileX >= 0 && tileX < 256 && tileY >= 0 && tileY < 240;
        OAM_BUF[oam++] = visible ? (uint8_t)tileY : 240u;
        OAM_BUF[oam++] = s_nesFruitTiles[part][i ^ mirror];
        OAM_BUF[oam++] = props;
        OAM_BUF[oam++] = (uint8_t)tileX;
    }
}

__attribute__((noinline, section(".prg_rom_4")))
static void nes_drawRuntimeStrawberryOam(void) {
    enum { NES_STRAWBERRY_OAM_START = OAM_PLAYER_END };
    enum { NES_FLYING_BERRY_WING_LEFT_OAM_START = OAM_PLAYER_END + 80u };
    enum { NES_FLYING_BERRY_WING_RIGHT_OAM_START = OAM_PLAYER_END + 96u };
    // The wings end where the berry starts.
    enum { WING_OFFSET_X = 14u, WING_OFFSET_Y = 4u };
    OBJ_DATA *fruit = s_nesDrawFruit;
    uint8_t part = FRUIT_PART_BERRY;
    uint8_t props = 0u;
    int16_t x;
    int16_t y;
    OAM_BUF[NES_STRAWBERRY_OAM_START + 0] = 240u;
    OAM_BUF[NES_STRAWBERRY_OAM_START + 4] = 240u;
    OAM_BUF[NES_STRAWBERRY_OAM_START + 8] = 240u;
    OAM_BUF[NES_STRAWBERRY_OAM_START + 12] = 240u;
    if (fruit == NULL) {
        return;
    }

    x = (int16_t)(fruit->pos.x << 1);
    y = (int16_t)((fruit->pos.y << 1) - s_nesRendererScrollCurrent + 224);
    if (fruit->eType == OBJ_FLYING_BERRY) {
        part = fruit->data.flyingBerry.isCollected ? FRUIT_PART_SCORE : FRUIT_PART_FLYING_BERRY;
        y += (int8_t)fruit->data.flyingBerry.remY >> 1; // in quarters of a PICO-8 pixel
    } else if (fruit->data.strawberry.isCollected) {
        part = FRUIT_PART_SCORE;
    }
    if (part == FRUIT_PART_SCORE) {
        props = 2u;
    }
    nes_draw_fruit_part(NES_STRAWBERRY_OAM_START, part, x, y, props);

    if (part == FRUIT_PART_FLYING_BERRY) {
        part = (uint8_t)(fruit->oamTile - FLYING_BERRY_WING_UP);
        y -= WING_OFFSET_Y;
        nes_draw_fruit_part(NES_FLYING_BERRY_WING_LEFT_OAM_START, part, x - WING_OFFSET_X, y, 0x42u);
        nes_draw_fruit_part(NES_FLYING_BERRY_WING_RIGHT_OAM_START, part, x + WING_OFFSET_X, y, 2u);
    }
}

__attribute__((noinline, section(".prg_rom_7.text")))
static void nes_drawRuntimePlatMovOam(void) {
    enum { NES_PLATMOV_OAM_START = OAM_PLAYER_END };
    uint8_t room = (uint8_t)GLOBAL_ActiveLevel.currentRoomID;
    OBJ_DATA *plat = s_nesDrawPlatMov;

    if (room != 11u && room != 18u) {
        return;
    }

    if (plat == NULL) {
        return;
    }

    uint8_t scrollY = s_nesRendererActive ? s_nesRendererScrollCurrent : s_scrollY;
    uint8_t baseX = (uint8_t)(plat->pos.x << 1);
    uint8_t baseY = (uint8_t)((int16_t)(plat->pos.y << 1) - (int16_t)scrollY - 32);
    if (baseY > 231u) {
        return;
    }

    OAM_BUF[NES_PLATMOV_OAM_START + 0u] = baseY;
    OAM_BUF[NES_PLATMOV_OAM_START + 1u] = NES_TILE_PLATFORM_1_TL;
    OAM_BUF[NES_PLATMOV_OAM_START + 2u] = 2u;
    OAM_BUF[NES_PLATMOV_OAM_START + 3u] = baseX;
    OAM_BUF[NES_PLATMOV_OAM_START + 4u] = baseY;
    OAM_BUF[NES_PLATMOV_OAM_START + 5u] = NES_TILE_PLATFORM_1_TR;
    OAM_BUF[NES_PLATMOV_OAM_START + 6u] = 2u;
    OAM_BUF[NES_PLATMOV_OAM_START + 7u] = (uint8_t)(baseX + 8u);
    OAM_BUF[NES_PLATMOV_OAM_START + 8u] = baseY;
    OAM_BUF[NES_PLATMOV_OAM_START + 9u] = NES_TILE_PLATFORM_2_TL;
    OAM_BUF[NES_PLATMOV_OAM_START + 10u] = 2u;
    OAM_BUF[NES_PLATMOV_OAM_START + 11u] = (uint8_t)(baseX + 16u);
    OAM_BUF[NES_PLATMOV_OAM_START + 12u] = baseY;
    OAM_BUF[NES_PLATMOV_OAM_START + 13u] = NES_TILE_PLATFORM_2_TR;
    OAM_BUF[NES_PLATMOV_OAM_START + 14u] = 2u;
    OAM_BUF[NES_PLATMOV_OAM_START + 15u] = (uint8_t)(baseX + 24u);
}

__attribute__((noinline, section(".prg_rom_30")))
static void nes_drawRuntimeKeyOam(void) {
    enum { NES_KEY_OAM_START = OAM_PLAYER_END + 16u };
    OBJ_DATA *key = s_nesDrawKey;
    OAM_BUF[NES_KEY_OAM_START + 0] = 240u;
    OAM_BUF[NES_KEY_OAM_START + 4] = 240u;
    OAM_BUF[NES_KEY_OAM_START + 8] = 240u;
    OAM_BUF[NES_KEY_OAM_START + 12] = 240u;
    if (key == NULL) {
        return;
    }

    uint8_t scrollY = s_nesRendererActive ? s_nesRendererScrollCurrent : s_scrollY;
    uint8_t baseX = (uint8_t)(key->pos.x << 1);
    uint8_t baseY = (uint8_t)((int16_t)(key->pos.y << 1) - (int16_t)scrollY - 32);
    if (baseY > 231u) {
        return;
    }

    uint8_t props = (uint8_t)((key->oamProps & 0x40u) | (s_nesArtVariant ? 1u : 2u));
    bool flipH = (key->oamProps & 0x40u) != 0u;
    uint8_t t0 = NES_TILE_KEY_1_TL;
    uint8_t t1 = NES_TILE_KEY_1_TR;
    uint8_t t2 = NES_TILE_KEY_1_BL;
    uint8_t t3 = NES_TILE_KEY_1_BR;
    if (key->oamTile == KEY_SPRITE_2) {
        t0 = NES_TILE_KEY_2_TL;
        t1 = NES_TILE_KEY_2_TR;
        t2 = NES_TILE_KEY_2_BL;
        t3 = NES_TILE_KEY_2_BR;
    } else if (key->oamTile == KEY_SPRITE_3) {
        t0 = NES_TILE_KEY_3_TL;
        t1 = NES_TILE_KEY_3_TR;
        t2 = NES_TILE_KEY_3_BL;
        t3 = NES_TILE_KEY_3_BR;
    }
    if (flipH) {
        uint8_t tmp;
        tmp = t0; t0 = t1; t1 = tmp;
        tmp = t2; t2 = t3; t3 = tmp;
    }
    OAM_BUF[NES_KEY_OAM_START + 0] = baseY;
    OAM_BUF[NES_KEY_OAM_START + 1] = t0;
    OAM_BUF[NES_KEY_OAM_START + 2] = props;
    OAM_BUF[NES_KEY_OAM_START + 3] = baseX;
    OAM_BUF[NES_KEY_OAM_START + 4] = baseY;
    OAM_BUF[NES_KEY_OAM_START + 5] = t1;
    OAM_BUF[NES_KEY_OAM_START + 6] = props;
    OAM_BUF[NES_KEY_OAM_START + 7] = (uint8_t)(baseX + 8u);
    OAM_BUF[NES_KEY_OAM_START + 8] = (uint8_t)(baseY + 8u);
    OAM_BUF[NES_KEY_OAM_START + 9] = t2;
    OAM_BUF[NES_KEY_OAM_START + 10] = props;
    OAM_BUF[NES_KEY_OAM_START + 11] = baseX;
    OAM_BUF[NES_KEY_OAM_START + 12] = (uint8_t)(baseY + 8u);
    OAM_BUF[NES_KEY_OAM_START + 13] = t3;
    OAM_BUF[NES_KEY_OAM_START + 14] = props;
    OAM_BUF[NES_KEY_OAM_START + 15] = (uint8_t)(baseX + 8u);
}

__attribute__((noinline, section(".prg_rom_30")))
static void nes_drawRuntimeChestOam(void) {
    enum { NES_CHEST_OAM_START = OAM_PLAYER_END + 32u };
    OBJ_DATA *chest = s_nesDrawChest;
    OAM_BUF[NES_CHEST_OAM_START + 0] = 240u;
    OAM_BUF[NES_CHEST_OAM_START + 4] = 240u;
    OAM_BUF[NES_CHEST_OAM_START + 8] = 240u;
    OAM_BUF[NES_CHEST_OAM_START + 12] = 240u;
    if (chest == NULL) {
        return;
    }

    uint8_t scrollY = s_nesRendererActive ? s_nesRendererScrollCurrent : s_scrollY;
    uint8_t baseX = (uint8_t)(chest->pos.x << 1);
    uint8_t baseY = (uint8_t)((int16_t)(chest->pos.y << 1) - (int16_t)scrollY - 32);
    if (baseY > 231u) {
        return;
    }

    nes_write_2x2_oam(NES_CHEST_OAM_START, baseX, baseY, 1u, NES_TILE_CHEST_TL, NES_TILE_CHEST_TR, NES_TILE_CHEST_BL, NES_TILE_CHEST_BR);
}

__attribute__((noinline, section(".prg_rom_30")))
static void nes_write_2x2_oam(uint8_t oam, uint8_t x, uint8_t y, uint8_t props, uint8_t tl, uint8_t tr, uint8_t bl, uint8_t br) {
    OAM_BUF[oam + 0u] = y;
    OAM_BUF[oam + 1u] = tl;
    OAM_BUF[oam + 2u] = props;
    OAM_BUF[oam + 3u] = x;
    OAM_BUF[oam + 4u] = y;
    OAM_BUF[oam + 5u] = tr;
    OAM_BUF[oam + 6u] = props;
    OAM_BUF[oam + 7u] = (uint8_t)(x + 8u);
    OAM_BUF[oam + 8u] = (uint8_t)(y + 8u);
    OAM_BUF[oam + 9u] = bl;
    OAM_BUF[oam + 10u] = props;
    OAM_BUF[oam + 11u] = x;
    OAM_BUF[oam + 12u] = (uint8_t)(y + 8u);
    OAM_BUF[oam + 13u] = br;
    OAM_BUF[oam + 14u] = props;
    OAM_BUF[oam + 15u] = (uint8_t)(x + 8u);
}

__attribute__((noinline, section(".prg_rom_30")))
static void nes_drawRuntimeBalloonOam(void) {
    enum { NES_BALLOON_OAM_START = OAM_PLAYER_END + 48u };
    enum { NES_BALLOON_OAM_BYTES = 32u };
    enum { NES_BALLOON_MAX_VISIBLE = 6u };
    uint8_t slot = NES_BALLOON_OAM_START;
    uint8_t visible = 0u;
    // Hide every sprite from the first balloon to the end of OAM, four at a time for speed.
    for (uint8_t oam = NES_BALLOON_OAM_START; oam != 0u; oam = (uint8_t)(oam + 16u)) {
        OAM_BUF[oam + 0u] = 240u;
        OAM_BUF[oam + 4u] = 240u;
        OAM_BUF[oam + 8u] = 240u;
        OAM_BUF[oam + 12u] = 240u;
    }
    if (s_nesDrawBalloonCount > NES_BALLOON_MAX_VISIBLE) {
        s_nesDrawBalloonCount = NES_BALLOON_MAX_VISIBLE;
    }
    for (OBJ_DATA *balloon = s_nesDrawBalloon; visible < s_nesDrawBalloonCount; balloon++) {
        uint8_t stringTile;
        uint8_t scrollY;
        uint8_t baseX;
        uint8_t baseY;
        uint8_t stringY;
        if (balloon->eType != OBJ_BALLOON) {
            continue;
        }
        if (balloon->data.balloon.state == 1u || balloon->data.balloon.hideFrameCount != 0u) {
            visible++;
            slot = (uint8_t)(slot + NES_BALLOON_OAM_BYTES);
            continue;
        }
        scrollY = s_nesRendererScrollCurrent;
        baseX = (uint8_t)(balloon->pos.x << 1);
        baseY = (uint8_t)((uint8_t)(balloon->pos.y << 1) - scrollY - 32u + (uint8_t)balloon->data.balloon.spriteYOffset);
        stringY = (uint8_t)(baseY + 14u);
        if (baseY <= 231u) {
            nes_write_2x2_oam(slot, baseX, baseY, 0u, NES_TILE_BALLOON_TL, NES_TILE_BALLOON_TR, NES_TILE_BALLOON_BL, NES_TILE_BALLOON_BR);
        }
        if (stringY <= 231u) {
            stringTile = balloon->data.balloon.stringTile;
            if (stringTile == BALLOON_STRING_2) {
                nes_write_2x2_oam((uint8_t)(slot + 16u), baseX, stringY, 2u, NES_TILE_STRING_2_TL, NES_TILE_STRING_2_TR, NES_TILE_STRING_2_BL, NES_TILE_STRING_2_BR);
            } else if (stringTile == BALLOON_STRING_3) {
                nes_write_2x2_oam((uint8_t)(slot + 16u), baseX, stringY, 2u, NES_TILE_STRING_3_TL, NES_TILE_STRING_3_TR, NES_TILE_STRING_3_BL, NES_TILE_STRING_3_BR);
            } else {
                nes_write_2x2_oam((uint8_t)(slot + 16u), baseX, stringY, 2u, NES_TILE_STRING_1_TL, NES_TILE_STRING_1_TR, NES_TILE_STRING_1_BL, NES_TILE_STRING_1_BR);
            }
        }
        visible++;
        slot = (uint8_t)(slot + NES_BALLOON_OAM_BYTES);
    }
}

__attribute__((noinline, section(".prg_rom_7.text")))
static void nes_drawRuntimeDoubleDashOrbOam(void) {
    enum { NES_ORB_OAM_START = OAM_LAST_SLOT - 20u };
    OBJ_DATA *orb = s_nesDrawOrb;
    OAM_BUF[NES_ORB_OAM_START + 0] = 240u;
    OAM_BUF[NES_ORB_OAM_START + 4] = 240u;
    OAM_BUF[NES_ORB_OAM_START + 8] = 240u;
    OAM_BUF[NES_ORB_OAM_START + 12] = 240u;
    if (orb == NULL) {
        return;
    }
    uint8_t scrollY = s_nesRendererActive ? s_nesRendererScrollCurrent : s_scrollY;
    uint8_t baseX = (uint8_t)(orb->pos.x << 1);
    uint8_t baseY = (uint8_t)((int16_t)(orb->pos.y << 1) - (int16_t)scrollY - 32);
    if (baseY > 231u) {
        return;
    }
    OAM_BUF[NES_ORB_OAM_START + 0u] = baseY;
    OAM_BUF[NES_ORB_OAM_START + 1u] = NES_TILE_DOUBLE_JUMP_ORB_TL;
    OAM_BUF[NES_ORB_OAM_START + 2u] = 0u;
    OAM_BUF[NES_ORB_OAM_START + 3u] = baseX;
    OAM_BUF[NES_ORB_OAM_START + 4u] = baseY;
    OAM_BUF[NES_ORB_OAM_START + 5u] = NES_TILE_DOUBLE_JUMP_ORB_TR;
    OAM_BUF[NES_ORB_OAM_START + 6u] = 0u;
    OAM_BUF[NES_ORB_OAM_START + 7u] = (uint8_t)(baseX + 8u);
    OAM_BUF[NES_ORB_OAM_START + 8u] = (uint8_t)(baseY + 8u);
    OAM_BUF[NES_ORB_OAM_START + 9u] = NES_TILE_DOUBLE_JUMP_ORB_BL;
    OAM_BUF[NES_ORB_OAM_START + 10u] = 0u;
    OAM_BUF[NES_ORB_OAM_START + 11u] = baseX;
    OAM_BUF[NES_ORB_OAM_START + 12u] = (uint8_t)(baseY + 8u);
    OAM_BUF[NES_ORB_OAM_START + 13u] = NES_TILE_DOUBLE_JUMP_ORB_BR;
    OAM_BUF[NES_ORB_OAM_START + 14u] = 0u;
    OAM_BUF[NES_ORB_OAM_START + 15u] = (uint8_t)(baseX + 8u);
}

// The rooms list their springs first. No room has more than three.
__attribute__((noinline, section(".prg_rom_30")))
static void nes_drawSprings(void) {
    // After the second balloon, or in the key's and the chest's place: a room with more
    // balloons has neither.
    uint8_t oam = (s_nesDrawBalloonCount > 2u) ? (OAM_PLAYER_END + 16u) : (OAM_PLAYER_END + 112u);
    for (const OBJ_DATA *spring = &GLOBAL_OBJList[1]; spring->eType == OBJ_SPRING; spring++) {
        uint8_t y = (uint8_t)((uint8_t)(spring->pos.y << 1) - s_nesRendererScrollCurrent - 33u);
        if (!spring->data.spring.isDisabled && y <= 231u) {
            bool pressed = spring->oamTile == SPRING_SPRITE_2;
            nes_write_2x2_oam(oam, (uint8_t)(spring->pos.x << 1), y, 2u,
                              pressed ? NES_TILE_SPRING_2_TL : NES_TILE_SPRING_1_TL,
                              pressed ? NES_TILE_SPRING_2_TR : NES_TILE_SPRING_1_TR,
                              pressed ? NES_TILE_SPRING_2_BL : NES_TILE_SPRING_1_BL,
                              pressed ? NES_TILE_SPRING_2_BR : NES_TILE_SPRING_1_BR);
        }
        oam += 16u;
    }
}

__attribute__((noinline, section(".prg_rom_30")))
static void nes_drawRuntimeAuxOam(void) {
    nes_drawRuntimeKeyOam();
    nes_drawRuntimeChestOam();
    nes_drawRuntimeBalloonOam();
    nes_drawSprings();
}

// Where a row of tiles goes on the screen: one outside it is hidden, and does not come back
// in at the other side.
static uint8_t nes_sprite_row_y(int16_t y) {
    return (y < 0 || y >= 240) ? 240u : (uint8_t)y;
}

void port_updatePlayerSprite(const struct sPlayerData *playerObj) {
    nes_findDrawnObjects();
    set_prg_bank(30);
    nes_drawRuntimeAuxOam();
    set_prg_bank(4);
    nes_drawRuntimeStrawberryOam();
    set_prg_bank(7);
    nes_drawRuntimeDoubleDashOrbOam();
    nes_drawRuntimePlatMovOam();
    nes_drawFlagTextOam();
    set_prg_bank(0);
    if (playerObj == NULL) {
        return;
    }

    const struct sOBJ_DATA *playerData = &playerObj->objData;
    // The player can be a pixel outside the left edge, where the NES cannot draw a sprite.
    uint8_t baseX = (playerData->pos.x < 0) ? 0u : (uint8_t)(playerData->pos.x << 1);
    int16_t y = (int16_t)((playerData->pos.y << 1) - s_nesRendererScrollCurrent + NES_PLAYER_SPRITE_Y_BIAS);
    uint8_t topY = nes_sprite_row_y(y);
    uint8_t bottomY = nes_sprite_row_y((int16_t)(y + 8));
    const unsigned char *sd = get_object_sprite_data(playerData->oamTile);
    if (sd == NULL) {
        set_prg_bank(0);
        memset(OAM_BUF, 240, OAM_PLAYER_END);
        return;
    }
    // Write player directly to OAM slots 0-3 (fixed, no rotation)
    uint8_t props = playerData->oamProps & 0x43u;
    bool flipH = (props & 0x40u) != 0u;
    uint8_t t0 = flipH ? sd[2] : sd[1], t1 = flipH ? sd[1] : sd[2];
    uint8_t t2 = flipH ? sd[4] : sd[3], t3 = flipH ? sd[3] : sd[4];
    OAM_BUF[0]=topY;    OAM_BUF[1]=t0; OAM_BUF[2]=props;  OAM_BUF[3]=baseX;
    OAM_BUF[4]=topY;    OAM_BUF[5]=t1; OAM_BUF[6]=props;  OAM_BUF[7]=baseX+8;
    OAM_BUF[8]=bottomY; OAM_BUF[9]=t2; OAM_BUF[10]=props; OAM_BUF[11]=baseX;
    OAM_BUF[12]=bottomY;OAM_BUF[13]=t3;OAM_BUF[14]=props; OAM_BUF[15]=baseX+8;
    set_prg_bank(0);
}

__attribute__((section(".prg_rom_6")))
void port_buildUnused(uint8_t index) {
    // Clear dirty flag - no sprites to push for unused objects
    GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
}

__attribute__((section(".prg_rom_6")))
void port_buildSmoke(uint8_t index) {
}

__attribute__((section(".prg_rom_6")))
void port_buildBreakableWall(uint8_t index) {
}

__attribute__((section(".prg_rom_6")))
void port_buildBalloon(uint8_t index) {
    if (index < GLOBAL_OBJ_LIST_SIZE) {
        GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
    }
}

__attribute__((section(".prg_rom_6")))
void port_buildMonument(uint8_t index) {
    // Monuments render as background tiles, not sprites
    // They are handled by the background tile update system (port_updateCollapseTileNametable)
    (void)index;
}

__attribute__((section(".prg_rom_6")))
void port_buildChest(uint8_t index) {
    if (index < GLOBAL_OBJ_LIST_SIZE) {
        GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
    }
}

// As the big chest opens the background flashes: a colour for each five steps, as in the
// PICO-8 game. Then the room gets its new colours.
#define NES_CHEST_FLASH_STEPS 5u
#define NES_CHEST_FLASH_COLORS 6u
__attribute__((section(".prg_rom_6.rodata")))
static const uint8_t s_nesChestFlashColors[NES_CHEST_FLASH_COLORS] = {0x0Fu, 0x01u, 0x05u, 0x1Au, 0x17u, 0x00u};
__attribute__((section(".prg_rom_6.rodata")))
static const uint8_t s_nesOpenChestPalettes[NES_CHEST_SCHEME_COLORS] = {
    0x05u, 0x00u, 0x21u, 0x20u, 0x05u, 0x00u, 0x15u, 0x21u
};

__attribute__((noinline, section(".prg_rom_6")))
static void nes_color_opening_chest(const OBJ_DATA *chest) {
    static uint8_t color;
    static uint8_t stepsLeft;
    if (chest->data.bigChest.state == 2u) {
        if (s_nesBigChestOpened != 0u && palette_ram[0] == s_nesOpenChestPalettes[0]) {
            return;
        }
        s_nesBigChestOpened = 1u;
        memcpy(palette_ram, s_nesOpenChestPalettes, NES_CHEST_SCHEME_COLORS);
        s_nesDirtyColorCount = NES_CHEST_SCHEME_COLORS;
        stepsLeft = 0u;
        color = 0u;
        return;
    }
    if (stepsLeft == 0u) {
        stepsLeft = NES_CHEST_FLASH_STEPS;
        palette_ram[0] = s_nesChestFlashColors[color];
        s_nesDirtyColorCount = 1u;
        color = (color == NES_CHEST_FLASH_COLORS - 1u) ? 0u : (uint8_t)(color + 1u);
    }
    stepsLeft--;
}

__attribute__((section(".prg_rom_6")))
void port_buildBigChest(uint8_t index) {
    if (index >= GLOBAL_OBJ_LIST_SIZE) {
        return;
    }
    if (GLOBAL_OBJList[index].data.bigChest.state != 0u) {
        nes_color_opening_chest(&GLOBAL_OBJList[index]);
    }
    if (GLOBAL_OBJList[index].data.bigChest.state != 0u && !s_nesBigChestWrittenOpen) {
        if (s_nesBreakableClearDirty != 0u) {
            return;
        }
        s_nesDirtyTileIndex = index;
        s_nesBreakableClearDirty = NES_TILE_DIRTY_BIG_CHEST;
    }
    GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
}

__attribute__((section(".prg_rom_6")))
void port_buildKey(uint8_t index) {
    if (index < GLOBAL_OBJ_LIST_SIZE) {
        GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
    }
}

__attribute__((section(".prg_rom_6")))
void port_buildSpring(uint8_t index) {
    if (index < GLOBAL_OBJ_LIST_SIZE) {
        GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
    }
}

// Queue a background tile object update (called from mainBankZero.c when state changes)
// Handles collapse tiles, breakable walls, and other background tile objects
PORT_NOINLINE void port_updateCollapseTileNametable(uint8_t index) {
    if (index < GLOBAL_OBJ_LIST_SIZE && GLOBAL_OBJList[index].eType == OBJ_COLLAPSE_TILE) {
        uint8_t desired = nes_collapse_desired_state(index);
        if (desired != s_nesCollapseWrittenState[index]) {
            NES_COLLAPSE_PENDING_SET(s_nesCollapsePending, index);
            nes_schedule_pending_collapse_tile();
        }
        GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
    } else if (index < GLOBAL_OBJ_LIST_SIZE && GLOBAL_OBJList[index].eType == OBJ_BIG_CHEST) {
        if (GLOBAL_OBJList[index].data.bigChest.state != 0u && !s_nesBigChestWrittenOpen &&
            s_nesBreakableClearDirty == 0u) {
            s_nesDirtyTileIndex = index;
            s_nesBreakableClearDirty = NES_TILE_DIRTY_BIG_CHEST;
        }
    }
}

__attribute__((section(".prg_rom_6")))
void port_initCollapseTileNametable(uint8_t index) {
    if (index < GLOBAL_OBJ_LIST_SIZE) {
        GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
    }
}


__attribute__((section(".prg_rom_6")))
void port_buildCollapseTile(uint8_t index) {
    if (index < GLOBAL_OBJ_LIST_SIZE) {
        if (GLOBAL_OBJList[index].eType == OBJ_COLLAPSE_TILE) {
            uint8_t desired = nes_collapse_desired_state(index);
            if (desired != s_nesCollapseWrittenState[index]) {
                NES_COLLAPSE_PENDING_SET(s_nesCollapsePending, index);
            }
            nes_schedule_pending_collapse_tile();
        }
        GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
    }
}

__attribute__((section(".prg_rom_6")))
void port_buildStrawberry(uint8_t index) {
    GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
}

__attribute__((section(".prg_rom_6")))
void port_buildPlatMov(uint8_t index) {
    if (index < GLOBAL_OBJ_LIST_SIZE) {
        GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
    }
}

__attribute__((noinline, section(".prg_rom_6")))
void port_initFlyingBerryObject(uint8_t index) {
    g_nesFlyingBerryCallIndex = index;
    banked_call(7, nes_initFlyingBerryObjectBanked);
}

__attribute__((noinline, section(".prg_rom_6")))
void port_updateFlyingBerryObject(uint8_t index) {
    g_nesFlyingBerryCallIndex = index;
    banked_call(7, nes_updateFlyingBerryObjectBanked);
}

__attribute__((noinline, section(".prg_rom_6")))
void port_initFlagObject(uint8_t index) {
    g_nesFlagIndex = index;
    banked_call(7, nes_initFlagObjectBanked);
}

__attribute__((noinline))
void port_initMonumentObject(uint8_t index) {
    OBJ_DATA *obj;
    if (index >= GLOBAL_OBJ_LIST_SIZE) {
        return;
    }
    obj = &GLOBAL_OBJList[index];
    obj->extraSpriteBase = PORT_EXTRA_SLOT_UNUSED;
    obj->extraSpriteCount = 0u;
    obj->oamTile = MONUMENT_SPRITE_1;
    obj->oamProps = 0x36u;
    obj->flags &= (uint8_t)~OBJ_FLAG_DIRTY;
    port_updateCollapseTileNametable(index);
}

__attribute__((noinline))
void port_updateMonumentObject(uint8_t index) {
    g_nesMonumentCallIndex = index;
    banked_call(0, nes_monumentUpdateBanked);
}

PORT_NOINLINE
void port_updatePlatMovPosition(uint8_t index, OBJ_DATA *obj, int8_t *platDelta) {
    int16_t baseX;
    int16_t offset;
    int16_t period;
    int16_t wrappedX;
    int16_t delta;
    (void)index;

    baseX = obj->data.platMov.acc;
    if (GLOBAL_ActiveLevel.currentRoomID != 7u) {
        period = 128;
        offset = (uint8_t)((s_nesPlatMovFrame >> 1) & 0x7Fu);
        s_nesPlatMovFrame++;
        wrappedX = obj->data.platMov.isMovingLeft ? (baseX - offset) : (baseX + offset);
        if (obj->data.platMov.isMovingLeft) {
            if (wrappedX <= (int16_t)(baseX - period)) {
                wrappedX += period;
            }
        } else if (wrappedX >= (int16_t)(baseX + period)) {
            wrappedX -= period;
        }
    } else {
        // The authored art loops every 144px: 128px of room plus one platform width.
        period = 144;
        offset = (int16_t)(s_nesRendererVisibleAnimFrame << 1);
        wrappedX = obj->data.platMov.isMovingLeft ? (baseX - offset) : (baseX - 8 + offset);
        if (wrappedX < -16) {
            wrappedX += period;
        } else if (wrappedX >= 128) {
            wrappedX -= period;
        }
        // The top row is drawn 4px above its map tile.
        if (obj->pos.y == 40) {
            obj->pos.y = 36;
        }
    }

    delta = wrappedX - obj->pos.x;
    if (delta > (period >> 1)) {
        delta -= period;
    } else if (delta < -(period >> 1)) {
        delta += period;
    }

    obj->pos.x = wrappedX;
    *platDelta = (int8_t)delta;
}

__attribute__((section(".prg_rom_6")))
void port_buildFlyingBerry(uint8_t index) {
    if (index < GLOBAL_OBJ_LIST_SIZE) {
        GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
    }
}

__attribute__((section(".prg_rom_6")))
void port_buildDoubleDashOrb(uint8_t index) {
    if (index < GLOBAL_OBJ_LIST_SIZE) {
        GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
    }
}

__attribute__((section(".prg_rom_6")))
void port_buildStaticDecor(uint8_t index) {
}

__attribute__((section(".prg_rom_6")))
void port_buildSpriteIfDirty(uint8_t index, enum eOBJType eType)
{
    OBJ_DATA *obj = &GLOBAL_OBJList[index];
    // Player sprite is handled by port_updatePlayerSprite, skip here
    if (index == 0U) {
        obj->flags &= (uint8_t)~OBJ_FLAG_DIRTY;
        return;
    }
    if (eType == OBJ_UNUSED) {
        obj->flags &= (uint8_t)~OBJ_FLAG_DIRTY;
        return;
    }

    // BG-tile-only and no-op object types: only process when dirty.
    // These don't push OAM sprites, so rebuilding every frame just
    // wastes CPU cycles that are needed for vblank nametable updates.
    if (eType == OBJ_COLLAPSE_TILE || eType == OBJ_BREAKABLE_WALL ||
        eType == OBJ_SPRING ||
        eType == OBJ_MONUMENT ||
        eType == OBJ_DECO_TREE || eType == OBJ_DECO_FLOWER ||
        eType == OBJ_SMOKE || eType == OBJ_STRAWBERRY) {
        if ((obj->flags & OBJ_FLAG_DIRTY) == 0U) {
            return;
        }
        if (eType == OBJ_SPRING) {
            port_buildSpring(index);
            return;
        }
        obj->flags &= (uint8_t)~OBJ_FLAG_DIRTY;
        // Dispatch to their (mostly no-op) build functions
        if (eType == OBJ_COLLAPSE_TILE) {
            port_buildCollapseTile(index);
        } else if (eType == OBJ_BREAKABLE_WALL) {
            port_buildBreakableWall(index);
        }
        // SMOKE, DECO_TREE, DECO_FLOWER have empty build functions
        return;
    }

    // Sprite-based objects: always rebuild every frame.
    // OAM slot assignments alternate direction each frame for flicker,
    // so every visible sprite must be re-pushed regardless of dirty flag.
    obj->flags &= (uint8_t)~OBJ_FLAG_DIRTY;

    if (eType == OBJ_DOUBLE_JUMP_ORB) {
        port_buildDoubleDashOrb(index);
    } else if (eType == OBJ_KEY) {
        port_buildKey(index);
    } else if (PORT_IS_PLATMOV(eType)) {
        port_buildPlatMov(index);
    } else if (eType == OBJ_CHEST) {
        port_buildChest(index);
    } else if (eType == OBJ_BALLOON) {
        port_buildBalloon(index);
    } else if (eType == OBJ_STRAWBERRY) {
        port_buildStrawberry(index);
    } else if (eType == OBJ_FLYING_BERRY) {
        port_buildFlyingBerry(index);
    }
}

void port_resetSprites(void) {
    s_oamCursor = OAM_PLAYER_END;
    // Hide all OAM entries
    for (uint16_t i = 0; i < 256; i += 4) {
        OAM_BUF[i] = 240;
    }
    s_nesHairReady = 0u; // the hair starts at the player
    s_nesSquaresTime = 0u;
    s_nesPuffTime = 0u;
    s_inputState = 0;
}

PORT_FUNC_MONUMENT
void port_drawTextPico8N(const unsigned char *text, uint8_t length, uint8_t x, uint8_t y) {
    (void)length;
    (void)x;
    (void)y;
    nes_text_show_letter_banked(*text);
}

PORT_FUNC_MONUMENT
bool port_reservePico8RunN(uint8_t x, uint8_t y, uint8_t length, uint8_t advancePx) {
    (void)x;
    (void)y;
    (void)length;
    (void)advancePx;
    return true;
}

PORT_FUNC_MONUMENT
bool port_clearReservedPico8RunN(uint8_t x, uint8_t y, uint8_t length, uint8_t advancePx) {
    (void)x;
    (void)y;
    (void)length;
    (void)advancePx;
    nes_text_clear_banked();
    return true;
}

void port_drawTextWhiteOnBlack(const unsigned char *text, uint8_t x, uint8_t y) {
    (void)text;
    (void)x;
    (void)y;
}

void port_drawTextBoxBlack(uint8_t x, uint8_t y, uint8_t w, uint8_t h) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
}

void port_roomTitleDemoteSprites(void) {
}

void port_drainFlagOverlayPreRender(void) {
}

void port_drainBg1TextDma(void) {
}

PORT_FUNC_NES6
void port_buildFlag(uint8_t index) {
    GLOBAL_OBJList[index].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
}

#define NES_FLAG_TEXT_Y0 16u
#define NES_FLAG_TEXT_Y1 32u
#define NES_FLAG_TEXT_Y2 48u
#define NES_FLAG_SCORE_ICON_X 108u
#define NES_FLAG_SCORE_ICON_Y 11u
#define NES_FLAG_SCORE_TEXT_X 128u
#define NES_FLAG_TEXT_ADVANCE 8u
#define NES_FLAG_TEXT_OAM_START OAM_PLAYER_END
#define NES_FLAG_TEXT_OAM_END 232u
#define NES_FLAG_SPRITE_OAM_START 232u
#define NES_FLAG_TEXT_SPRITE_TILE_BASE 192u
#define NES_FLAG_TEXT_PROPS 2u
#define NES_FLAG_SPRITE_PROPS 0u
#define NES_FLAG_FRAME_1_BASE 232u
#define NES_FLAG_FRAME_2_BASE 236u
#define NES_FLAG_FRAME_3_BASE 240u

__attribute__((noinline, section(".prg_rom_7")))
static uint8_t nes_flag_text_tile(unsigned char ch, uint8_t row) {
    uint8_t glyph = 0u;
    switch (ch) {
    case '-': glyph = 1u; break;
    case ':': glyph = 2u; break;
    case '0': glyph = 3u; break;
    case '1': glyph = 4u; break;
    case '2': glyph = 5u; break;
    case '3': glyph = 6u; break;
    case '4': glyph = 7u; break;
    case '5': glyph = 8u; break;
    case '6': glyph = 9u; break;
    case '7': glyph = 10u; break;
    case '8': glyph = 11u; break;
    case '9': glyph = 12u; break;
    case 'a': glyph = 13u; break;
    case 'd': glyph = 14u; break;
    case 'e': glyph = 15u; break;
    case 'h': glyph = 16u; break;
    case 's': glyph = 17u; break;
    case 't': glyph = 18u; break;
    case 'x': glyph = 19u; break;
    default: glyph = 0u; break;
    }
    return (uint8_t)(NES_FLAG_TEXT_SPRITE_TILE_BASE + (glyph << 1u) + row);
}

__attribute__((noinline, section(".prg_rom_7")))
static void nes_flag_text_write_line_oam(uint8_t *oam, const unsigned char *text, uint8_t length, uint8_t x, uint8_t y) {
    for (uint8_t i = 0u; i < length; i++) {
        uint8_t charX = (uint8_t)(x + (i * NES_FLAG_TEXT_ADVANCE));
        if ((uint8_t)(*oam + 8u) > NES_FLAG_TEXT_OAM_END) {
            break;
        }
        OAM_BUF[*oam + 0u] = y;
        OAM_BUF[*oam + 1u] = nes_flag_text_tile(text[i], 0u);
        OAM_BUF[*oam + 2u] = NES_FLAG_TEXT_PROPS;
        OAM_BUF[*oam + 3u] = charX;
        *oam = (uint8_t)(*oam + 4u);
        OAM_BUF[*oam + 0u] = (uint8_t)(y + 8u);
        OAM_BUF[*oam + 1u] = nes_flag_text_tile(text[i], 1u);
        OAM_BUF[*oam + 2u] = NES_FLAG_TEXT_PROPS;
        OAM_BUF[*oam + 3u] = charX;
        *oam = (uint8_t)(*oam + 4u);
    }
}

__attribute__((noinline, section(".prg_rom_7")))
static void nes_flag_write_score_icon_oam(uint8_t *oam) {
    if ((uint8_t)(*oam + 16u) > NES_FLAG_TEXT_OAM_END) {
        return;
    }
    OAM_BUF[*oam + 0u] = NES_FLAG_SCORE_ICON_Y;
    OAM_BUF[*oam + 1u] = NES_STRAWBERRY_TILE_TL;
    OAM_BUF[*oam + 2u] = NES_STRAWBERRY_OAM_ATTR;
    OAM_BUF[*oam + 3u] = NES_FLAG_SCORE_ICON_X;
    OAM_BUF[*oam + 4u] = NES_FLAG_SCORE_ICON_Y;
    OAM_BUF[*oam + 5u] = NES_STRAWBERRY_TILE_TR;
    OAM_BUF[*oam + 6u] = NES_STRAWBERRY_OAM_ATTR;
    OAM_BUF[*oam + 7u] = (uint8_t)(NES_FLAG_SCORE_ICON_X + 8u);
    OAM_BUF[*oam + 8u] = (uint8_t)(NES_FLAG_SCORE_ICON_Y + 8u);
    OAM_BUF[*oam + 9u] = NES_STRAWBERRY_TILE_BL;
    OAM_BUF[*oam + 10u] = NES_STRAWBERRY_OAM_ATTR;
    OAM_BUF[*oam + 11u] = NES_FLAG_SCORE_ICON_X;
    OAM_BUF[*oam + 12u] = (uint8_t)(NES_FLAG_SCORE_ICON_Y + 8u);
    OAM_BUF[*oam + 13u] = NES_STRAWBERRY_TILE_BR;
    OAM_BUF[*oam + 14u] = NES_STRAWBERRY_OAM_ATTR;
    OAM_BUF[*oam + 15u] = (uint8_t)(NES_FLAG_SCORE_ICON_X + 8u);
    *oam = (uint8_t)(*oam + 16u);
}

__attribute__((noinline, section(".prg_rom_7")))
static uint8_t nes_flag_append_decimal(unsigned char *line, uint8_t pos, uint16_t value) {
    uint16_t divisor = 10000u;
    uint8_t started = 0u;
    while (divisor != 0u && pos < 16u) {
        uint8_t digit = 0u;
        while (value >= divisor) {
            value = (uint16_t)(value - divisor);
            digit++;
        }
        if (digit != 0u || started != 0u || divisor == 1u) {
            line[pos++] = (unsigned char)('0' + digit);
            started = 1u;
        }
        divisor = (uint16_t)(divisor / 10u);
    }
    line[pos] = '\0';
    return pos;
}

__attribute__((noinline, section(".prg_rom_7")))
static uint8_t nes_flag_append_two_digits(unsigned char *line, uint8_t pos, uint16_t value) {
    uint8_t tens = 0u;
    while (value >= 100u) {
        value = (uint16_t)(value - 100u);
    }
    while (value >= 10u) {
        value = (uint16_t)(value - 10u);
        tens++;
    }
    line[pos++] = (unsigned char)('0' + tens);
    line[pos++] = (unsigned char)('0' + (uint8_t)value);
    line[pos] = '\0';
    return pos;
}

__attribute__((noinline, section(".prg_rom_7")))
static void nes_formatFlagOverlayIfDirty(void) {
    uint16_t totalMinutes;
    uint16_t hours;
    uint16_t minutes;
    uint8_t pos;
    if (!GLOBAL_FlagOverlayDirty) {
        return;
    }

    GLOBAL_FlagOverlayLine0[0] = 'x';
    GLOBAL_FlagOverlayLine0Len = nes_flag_append_decimal(GLOBAL_FlagOverlayLine0, 1u, GLOBAL_FruitCount);

    totalMinutes = GLOBAL_TimerMinutes;
    hours = 0u;
    while (totalMinutes >= 60u) {
        totalMinutes = (uint16_t)(totalMinutes - 60u);
        hours++;
    }
    minutes = totalMinutes;
    pos = nes_flag_append_two_digits(GLOBAL_FlagOverlayLine1, 0u, hours);
    GLOBAL_FlagOverlayLine1[pos++] = ':';
    pos = nes_flag_append_two_digits(GLOBAL_FlagOverlayLine1, pos, minutes);
    GLOBAL_FlagOverlayLine1[pos++] = ':';
    GLOBAL_FlagOverlayLine1Len = nes_flag_append_two_digits(GLOBAL_FlagOverlayLine1, pos, GLOBAL_TimerSeconds);

    GLOBAL_FlagOverlayLine2[0] = 'd';
    GLOBAL_FlagOverlayLine2[1] = 'e';
    GLOBAL_FlagOverlayLine2[2] = 'a';
    GLOBAL_FlagOverlayLine2[3] = 't';
    GLOBAL_FlagOverlayLine2[4] = 'h';
    GLOBAL_FlagOverlayLine2[5] = 's';
    GLOBAL_FlagOverlayLine2[6] = ':';
    GLOBAL_FlagOverlayLine2Len = nes_flag_append_decimal(GLOBAL_FlagOverlayLine2, 7u, GLOBAL_DeathCount);
    GLOBAL_FlagOverlayDirty = false;
}

__attribute__((noinline, section(".prg_rom_7")))
static uint8_t nes_flag_text_center_x(uint8_t length) {
    uint8_t width = (uint8_t)(length * NES_FLAG_TEXT_ADVANCE);
    return (uint8_t)((256u - width) >> 1u);
}

__attribute__((noinline, section(".prg_rom_7")))
static uint8_t nes_flag_sprite_base(uint8_t tile) {
    if (tile == PORT_FLAG_SPRITE_2) {
        return NES_FLAG_FRAME_2_BASE;
    }
    if (tile == PORT_FLAG_SPRITE_3) {
        return NES_FLAG_FRAME_3_BASE;
    }
    return NES_FLAG_FRAME_1_BASE;
}

__attribute__((noinline, section(".prg_rom_7")))
static void nes_drawFlagObjectOam(void) {
    if (s_nesDrawFlag != NULL) {
        OBJ_DATA *obj = s_nesDrawFlag;
        {
            uint8_t scrollY = s_nesRendererActive ? s_nesRendererScrollCurrent : s_scrollY;
            uint8_t baseX = (uint8_t)(obj->pos.x << 1);
            uint8_t baseY = (uint8_t)((int16_t)(obj->pos.y << 1) - (int16_t)scrollY - 33);
            uint8_t tile = nes_flag_sprite_base(obj->oamTile);
            if (baseY <= 231u) {
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 0u] = baseY;
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 1u] = tile;
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 2u] = NES_FLAG_SPRITE_PROPS;
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 3u] = baseX;
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 4u] = baseY;
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 5u] = (uint8_t)(tile + 1u);
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 6u] = NES_FLAG_SPRITE_PROPS;
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 7u] = (uint8_t)(baseX + 8u);
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 8u] = (uint8_t)(baseY + 8u);
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 9u] = (uint8_t)(tile + 2u);
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 10u] = NES_FLAG_SPRITE_PROPS;
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 11u] = baseX;
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 12u] = (uint8_t)(baseY + 8u);
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 13u] = (uint8_t)(tile + 3u);
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 14u] = NES_FLAG_SPRITE_PROPS;
                OAM_BUF[NES_FLAG_SPRITE_OAM_START + 15u] = (uint8_t)(baseX + 8u);
            }
        }
    }
}

__attribute__((noinline, section(".prg_rom_7")))
static void nes_drawFlagTextOam(void) {
    uint8_t oam = NES_FLAG_TEXT_OAM_START;
    nes_drawFlagObjectOam();
    nes_formatFlagOverlayIfDirty();
    if (!GLOBAL_FlagOverlayShow || GLOBAL_ActiveLevel.currentRoomID != 31u) {
        return;
    }
    nes_flag_write_score_icon_oam(&oam);
    nes_flag_text_write_line_oam(&oam, GLOBAL_FlagOverlayLine0, GLOBAL_FlagOverlayLine0Len,
                                 NES_FLAG_SCORE_TEXT_X, NES_FLAG_TEXT_Y0);
    nes_flag_text_write_line_oam(&oam, GLOBAL_FlagOverlayLine1, GLOBAL_FlagOverlayLine1Len,
                                 nes_flag_text_center_x(GLOBAL_FlagOverlayLine1Len), NES_FLAG_TEXT_Y1);
    nes_flag_text_write_line_oam(&oam, GLOBAL_FlagOverlayLine2, GLOBAL_FlagOverlayLine2Len,
                                 nes_flag_text_center_x(GLOBAL_FlagOverlayLine2Len), NES_FLAG_TEXT_Y2);
}

__attribute__((noinline, section(".prg_rom_7")))
void nes_initFlagObjectBanked(void) {
    if (g_nesFlagIndex < GLOBAL_OBJ_LIST_SIZE) {
        flagInit(g_nesFlagIndex);
    }
}

__attribute__((noinline, section(".prg_rom_7")))
static void nes_flag_text_update_banked(void) {
    if (GLOBAL_ActiveLevel.currentRoomID == 31u && GLOBAL_FlagOverlayShow) {
        if (s_nesFlagPanelRowsWritten < NES_FLAG_PANEL_H_TILES) {
            s_nesFlagPanelPending = 1u;
        }
        s_nesRendererScrollTarget = s_nesRendererScrollCurrent;
    }
}

PORT_FUNC_FLAG
void port_renderTextOverlays(void) {
    if (g_nesFlagIndex < GLOBAL_OBJ_LIST_SIZE &&
        GLOBAL_OBJList[g_nesFlagIndex].eType == OBJ_FLAG) {
        flagUpdate(g_nesFlagIndex);
        GLOBAL_OBJList[g_nesFlagIndex].flags &= (uint8_t)~OBJ_FLAG_DIRTY;
    }
    nes_flag_text_update_banked();
} 

#undef NES_FLAG_TEXT_X0
#undef NES_FLAG_TEXT_X1
#undef NES_FLAG_TEXT_X2
#undef NES_FLAG_TEXT_Y0
#undef NES_FLAG_TEXT_Y1
#undef NES_FLAG_TEXT_Y2
#undef NES_FLAG_SCORE_ICON_X
#undef NES_FLAG_SCORE_ICON_Y
#undef NES_FLAG_SCORE_TEXT_X
#undef NES_FLAG_TEXT_ADVANCE
#undef NES_FLAG_TEXT_OAM_START
#undef NES_FLAG_TEXT_OAM_END
#undef NES_FLAG_SPRITE_OAM_START
#undef NES_FLAG_TEXT_SPRITE_TILE_BASE
#undef NES_FLAG_TEXT_PROPS
#undef NES_FLAG_SPRITE_PROPS
#undef NES_FLAG_FRAME_1_BASE
#undef NES_FLAG_FRAME_2_BASE
#undef NES_FLAG_FRAME_3_BASE

static void update_player_hair_color(void) {
    uint8_t hair_color_index = 16u + 3u * 4u + 1u;
    uint8_t hair_color = nes_player_hair_color();
    if (palette_ram[hair_color_index] != hair_color) {
        palette_ram[hair_color_index] = hair_color;
        nes_write_palette_color_direct(hair_color_index, hair_color);
    }
}

__attribute__((noinline)) void port_vblank(void) {
    char prevBank = set_prg_bank(0);
    if (s_nesTitleMode) {
        nes_title_vblank();
        set_bank_state(prevBank);
        return;
    }
    if (s_nesRendererActive) {
        nes_renderer_vblank();
        set_bank_state(prevBank);
        return;
    }
    nes_set_oam_dma_enabled(1u);
    nes_waitFrame();
    nes_poll_input_mapped();
    set_bank_state(prevBank);
}

uint8_t port_getInputs(void) {
    return s_inputState;
}


void port_LoadRoomData(uint16_t roomID) {
    nes_load_room_metadata(roomID);
    nes_renderer_load_room(roomID);
}

// Restore collision from ROM (death/respawn without full level reload)
// Must be in fixed bank — does internal bank switching
__attribute__((noinline)) void port_restoreCollisionFlags(void) {
    nes_load_room_metadata(GLOBAL_ActiveLevel.currentRoomID);
    set_prg_bank(6); // Restore caller's bank (playerInit is in bank 6)
}

PORT_NOINLINE void port_restorePlayerCollisionFlags(void) {
    uint8_t wasBroken = s_nesBreakableBroken;
    uint8_t fruitCollected;
    fruitCollected = nes_current_room_fruit_collected() ? 1u : 0u;
    port_restoreCollisionFlags();
    if (wasBroken) {
        if (fruitCollected) {
            s_nesBreakableBroken = 1u;
            s_nesBreakableClearDirty = NES_BREAKABLE_DIRTY_CLEAR;
            nes_breakable_remove_collected_room_objects();
        } else {
            s_nesBreakableBroken = 0u;
            s_nesBreakableClearDirty = NES_BREAKABLE_DIRTY_RESTORE;
        }
    } else if (fruitCollected && s_nesBreakableTileXY) {
        s_nesBreakableBroken = 1u;
        s_nesBreakableClearDirty = NES_BREAKABLE_DIRTY_CLEAR;
        nes_breakable_remove_collected_room_objects();
    }
    set_prg_bank(6);
}

void port_restoreBreakableWallCollision(uint16_t i0, uint16_t i1, uint16_t i2, uint16_t i3) {
    GLOBAL_ActiveLevel.collisionFlagsArr[i0] &= (uint8_t)~0x01u;
    GLOBAL_ActiveLevel.collisionFlagsArr[i1] &= (uint8_t)~0x01u;
    // Level 17's wall stands on floor tiles that stay solid.
    if (GLOBAL_ActiveLevel.currentRoomID != 17u) {
        GLOBAL_ActiveLevel.collisionFlagsArr[i2] &= (uint8_t)~0x01u;
        GLOBAL_ActiveLevel.collisionFlagsArr[i3] &= (uint8_t)~0x01u;
    }
}

void port_onBreakableWallBroken(uint8_t index) {
    OBJ_DATA *wall = &GLOBAL_OBJList[index];
    uint8_t tile_x = (uint8_t)(wall->pos.x >> 3);
    uint8_t tile_y = (uint8_t)((wall->pos.y + 1) >> 3);
    if (tile_x < 15u && tile_y < 15u) {
        s_nesBreakableTileXY = (uint8_t)(((tile_y << 4) | tile_x) + 1u);
        s_nesBreakableBroken = 1u;
        s_nesBreakableClearDirty = NES_BREAKABLE_DIRTY_CLEAR;
    }
}

void port_onBigChestOpenStart(void) {
}

PORT_FUNC_NES6
void port_trackBigChestObject(uint8_t index) {
    s_nesBigChestIndex = index;
}

PORT_FUNC_NES6
void port_trackDoubleDashOrbObject(uint8_t index) {
    s_nesDoubleDashOrbIndex = index;
}

void port_initSpringObject(uint8_t index) {
    OBJ_DATA *obj;
    if (index >= GLOBAL_OBJ_LIST_SIZE) {
        return;
    }
    obj = &GLOBAL_OBJList[index];
    obj->data.spring.frameCount = 0u;
    obj->data.spring.isDisabled = false;
    obj->data.spring.linkedCollapseTileIndex = -1;
    obj->oamTile = SPRING_SPRITE_1;
    obj->oamProps = 0u;
    obj->extraSpriteBase = PORT_EXTRA_SLOT_UNUSED;
    obj->extraSpriteCount = 0u;
    obj->flags |= OBJ_FLAG_DIRTY;
}

static PORT_NOINLINE __attribute__((section(".prg_rom_6"))) void nes_spring_trigger_linked_collapse(uint8_t linkedIndex) {
    if (linkedIndex != 0xFFu) {
        OBJ_DATA *collapse = &GLOBAL_OBJList[linkedIndex];
        if (collapse->data.collapseTile.state == PORT_COLLAPSE_TILE_STATE_VALUE_IDLE) {
            collapse->data.collapseTile.state = PORT_COLLAPSE_TILE_STATE_VALUE_COLLAPSING;
            collapse->data.collapseTile.frameCount = 15u;
        }
    }
}

__attribute__((section(".prg_rom_6")))
void port_updateSpringObject(uint8_t index) {
    OBJ_DATA *spring;
    uint8_t springX;
    uint8_t springY;
    uint8_t playerX;
    uint8_t playerY;

    spring = &GLOBAL_OBJList[index];
    springX = (uint8_t)spring->pos.x;
    springY = (uint8_t)spring->pos.y;

    playerX = (uint8_t)GLOBAL_PlayerData.objData.pos.x;
    playerY = (uint8_t)GLOBAL_PlayerData.objData.pos.y;
    if (!spring->data.spring.isDisabled &&
        (GLOBAL_PlayerData.spd.y >= 0) &&
        (uint8_t)(playerX + 7u) > springX &&
        (uint8_t)(playerX + 1u) < (uint8_t)(springX + 8u) &&
        (uint8_t)(playerY + 8u) > springY &&
        (uint8_t)(playerY + 3u) < (uint8_t)(springY + 8u)) {
        GLOBAL_PlayerData.objData.pos.y = (int16_t)(springY - 4u);
        GLOBAL_PlayerData.posF.y = 0;
        GLOBAL_PlayerData.spd.x >>= 2;
        GLOBAL_PlayerData.spd.y = NES_SPRING_BOUNCE_SPEED;
        GLOBAL_PlayerData.dashesLeft = GLOBAL_PlayerData.doubleDashUnlocked ? 2u : 1u;
        spring->data.spring.frameCount = 10u;
        spring->oamTile = SPRING_SPRITE_2;
        spring->flags |= OBJ_FLAG_DIRTY;
        port_audioPlaySfx(NES_SPRING_SFX_ID);
        nes_spring_trigger_linked_collapse((uint8_t)spring->data.spring.linkedCollapseTileIndex);
    } else if (spring->data.spring.frameCount != 0u) {
        spring->data.spring.frameCount--;
        if (spring->data.spring.frameCount == 0u) {
            spring->oamTile = SPRING_SPRITE_1;
            spring->flags |= OBJ_FLAG_DIRTY;
        }
    }
}

void port_initSpringSpriteSlots(OBJ_DATA *obj, uint8_t index) {
    (void)index;
    obj->extraSpriteBase = PORT_EXTRA_SLOT_UNUSED;
    obj->extraSpriteCount = 0u;
}

void port_initStrawberrySpriteSlots(OBJ_DATA *obj, uint8_t index) {
    obj->extraSpriteBase = (uint8_t)(4u + (index * 4u));
    obj->extraSpriteCount = 4u;
}

uint8_t port_collapseTileFrame(uint8_t baseTile, uint8_t frameOffset) {
    return (uint8_t)(baseTile + frameOffset);
}

bool port_shouldUpdateObject(enum eOBJType eType, uint16_t frameCount) {
    uint8_t frameSlot = (uint8_t)((frameCount >> 1) & 0x01u);
    if (eType == OBJ_DECO_TREE || eType == OBJ_DECO_FLOWER) {
        return false;
    }
    if (eType == OBJ_SMOKE || eType == OBJ_KEY || eType == OBJ_DOUBLE_JUMP_ORB) {
        return frameSlot == 0u;
    }
    return true;
}

void port_onObjectUpdateSkipped(OBJ_DATA *obj) {
    obj->flags |= OBJ_FLAG_DIRTY;
}

PORT_FUNC_NES6
void port_initRoomRuntimeObjects(void) {
    if (GLOBAL_ActiveLevel.currentRoomID != 7u) {
        s_nesPlatMovFrame = 0u;
    }
}

PORT_FUNC_NES6
void port_restoreRoomRuntimeObjectsForSpriteRebuild(void) {
    uint8_t i;
    for (i = 1u; i < GLOBAL_OBJ_LIST_SIZE; ++i) {
        OBJ_DATA *obj = &GLOBAL_OBJList[i];
        if (obj->eType == OBJ_COLLAPSE_TILE) {
            uint8_t tile_x = (uint8_t)(obj->pos.x >> 3);
            uint8_t tile_y = (uint8_t)((obj->pos.y + 1) >> 3);
            obj->data.collapseTile.state = 0u;
            obj->data.collapseTile.frameCount = 0u;
            obj->oamTile = COLLAPSE_TILE_SPRITE_1;
            obj->flags &= (uint8_t)~OBJ_FLAG_DIRTY;
            if (tile_x < LEVEL_WIDTH && tile_y < LEVEL_HEIGHT) {
                GLOBAL_ActiveLevel.collisionFlagsArr[(uint8_t)(tile_x + (tile_y * LEVEL_WIDTH))] |= 0x01u;
            }
            if (obj->data.collapseTile.linkedSpringIndex > 0 &&
                obj->data.collapseTile.linkedSpringIndex < GLOBAL_OBJ_LIST_SIZE) {
                OBJ_DATA *linkedSpring = &GLOBAL_OBJList[obj->data.collapseTile.linkedSpringIndex];
                linkedSpring->data.spring.isDisabled = false;
                linkedSpring->flags |= OBJ_FLAG_DIRTY;
            }
            port_updateCollapseTileNametable(i);
        }
    }
}

PORT_FUNC_NES6
void port_updateRoomRuntimeObjects(void) {
    if (s_nesBigChestIndex < GLOBAL_OBJ_LIST_SIZE &&
        GLOBAL_OBJList[s_nesBigChestIndex].eType == OBJ_BIG_CHEST) {
        bigChestUpdate(s_nesBigChestIndex);
        if ((GLOBAL_OBJList[s_nesBigChestIndex].flags & OBJ_FLAG_DIRTY) != 0u) {
            port_buildBigChest(s_nesBigChestIndex);
        }
    }
    if (s_nesDoubleDashOrbIndex < GLOBAL_OBJ_LIST_SIZE &&
        GLOBAL_OBJList[s_nesDoubleDashOrbIndex].eType == OBJ_DOUBLE_JUMP_ORB) {
        OBJ_DATA *orb = &GLOBAL_OBJList[s_nesDoubleDashOrbIndex];
#if PORT_DOUBLE_DASH_ORB_SIMPLE_UPDATE
        doubleDashOrbUpdate(s_nesDoubleDashOrbIndex);
#else
        if (port_shouldUpdateObject(OBJ_DOUBLE_JUMP_ORB, GLOBAL_FrameCount)) {
            doubleDashOrbUpdate(s_nesDoubleDashOrbIndex);
        } else {
            port_onObjectUpdateSkipped(orb);
        }
#endif
        if ((orb->flags & OBJ_FLAG_DIRTY) != 0u) {
            port_buildDoubleDashOrb(s_nesDoubleDashOrbIndex);
        }
    }
    nes_schedule_pending_collapse_tile();
}
