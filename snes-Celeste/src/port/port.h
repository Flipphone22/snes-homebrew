#ifndef PORT_H
#define PORT_H

#include <stdint.h>
#include <stdbool.h>

// Which game this is: Celeste Classic, or with OLD_SITE=1 the mod Celeste Old Site.
#ifndef OLD_SITE
#define OLD_SITE 0
#endif

#include "../fixedPointSNES.h"
#ifdef PORT_USES_COMMON
#include "console_settings.h"
#endif

// Include platform-specific sprite animation enums
#ifdef __NES__
    #include "sprite_animation_enums_nes.h"
#elif defined(PORT_USES_COMMON)
    #include "sprite_animation_enums_pico8.h"
#else
    #include "sprite_animation_enums_snes.h"
#endif

#define PORT_INPUT_RIGHT_MASK    0x01u
#define PORT_INPUT_LEFT_MASK     0x02u
#define PORT_INPUT_DOWN_MASK     0x04u
#define PORT_INPUT_UP_MASK       0x08u
#define PORT_INPUT_START_MASK    0x10u
#define PORT_INPUT_SELECT_MASK   0x20u
#define PORT_INPUT_Y_MASK        0x40u
#define PORT_INPUT_B_MASK        0x80u
#define PORT_INPUT_A_MASK        0x80u
#define PORT_INPUT_X_MASK        0x40u
#define PORT_INPUT_L_MASK        0x20u
#define PORT_INPUT_R_MASK        0x10u

#ifndef CLAMP
#define CLAMP(x, min, max) ((x) < (min) ? (min) : ((x) > (max) ? (max) : (x)))
#endif

struct sOBJ_DATA;
struct sPlayerData;
typedef struct {
    int16_t x;
    int16_t y;
} VEC_I;

typedef struct {
    fixed_t x;
    fixed_t y;
} VEC_F;

typedef struct sOBJ_DATA {
    VEC_I pos;
    uint8_t flags;
    uint8_t oamTile;
    uint8_t oamProps;
    uint8_t extraSpriteBase;
    uint8_t extraSpriteCount;
    enum eOBJType {
        OBJ_UNUSED = 0,
        OBJ_PLAYER,
        OBJ_SMOKE,
        OBJ_DOUBLE_JUMP_ORB,
        //Map placed objects
        OBJ_KEY = 8,
        OBJ_PLATMOV_R = 11,
        OBJ_PLATMOV_L = 12,
        OBJ_SPRING = 18,
        OBJ_CHEST = 20,
        OBJ_BALLOON = 22,
        OBJ_COLLAPSE_TILE = 23,
        OBJ_STRAWBERRY = 26,
        OBJ_FLYING_BERRY = 28,
        OBJ_DECO_TREE = 60,
        OBJ_DECO_FLOWER = 62,
        OBJ_BREAKABLE_WALL = 64,
        OBJ_MONUMENT = 70,
        OBJ_BIG_CHEST = 96,
        OBJ_BIG_CHEST_2 = 97,
        OBJ_FLAG = 118,
#if OLD_SITE
        OBJ_TOKEN = 74,
        OBJ_MIRROR = 86
#endif
    } eType;
    union sOBJData{
        struct sSmokeData{
            uint8_t frameCount;
            uint8_t smokeSpriteState;
            uint8_t speedX;
            uint8_t speedY;
            bool flipX;
            bool flipY;
        } smoke;
        struct sStrawberryData{
            uint8_t startY;
            uint16_t frameCount;
            uint8_t isCollected;    
            uint8_t bgTextX;
            uint8_t bgTextY;
        } strawberry;
        struct sFlyingBerryData{
            uint8_t startY;
            uint8_t frameCount;
            uint8_t isCollected;
            uint8_t bgTextX;
            uint8_t bgTextY;
            uint8_t isFlying;
            uint8_t sfxDelay;
            fixed_t speedY;
            fixed_t remY;
        } flyingBerry;
        struct sSpringData{
            bool isDisabled;
            uint8_t frameCount;
            int8_t linkedCollapseTileIndex;
        } spring;
        struct sCollapseTileData{
            uint8_t state;
            uint8_t frameCount;
            int8_t linkedSpringIndex;
        } collapseTile;
        struct sBalloonData{
            uint8_t state;
            uint8_t frameCount;
            uint16_t yTableIndex;
            uint8_t hideFrameCount;
            int8_t spriteYOffset;
            uint8_t stringTile;
        } balloon;
        struct sPlatMovData{
            uint8_t acc;
            uint8_t hitboxIndex;
            bool isMovingLeft;
            int8_t lastDelta; // per-frame movement for player carry
        } platMov;
        struct sKeyData{
            uint8_t linkedChestIndex;
            bool isFlipped;
            uint8_t spriteValue;
            uint8_t frameCount;
            uint8_t state;
        } key;
        struct sChestData {
            bool keyIsCollected;
            uint8_t frameCount;
            uint8_t state;
        } chest;
        struct sMonumentData {
            uint8_t state;
        } monument;
        struct sBigChestData {
            uint8_t state;
            uint8_t frameCount;
        } bigChest;
        struct sFlagData {
            uint8_t score;
            uint8_t show;
            uint8_t drawn;
            uint8_t lastSeconds;
            uint16_t lastMinutes;
            uint16_t lastDeaths;
        } flag;
        struct sDoubleJumpOrbData {
            int8_t frameCount;
            int16_t speedY;
            int16_t accelAccumulator;
        } doubleJumpOrb;
#if OLD_SITE
        struct sTokenData {
            bool isCollected;
        } token;
#endif
    } data;
    
} OBJ_DATA;

// The player functions are only ever given GLOBAL_PlayerData. SDCC makes much
// smaller and faster code when it can see that, so there "this" is that address.
#ifdef __SDCC
#define PORT_PLAYER_AT_FIXED_ADDRESS
#define PORT_PLAYER_THIS unusedPlayer
#else
#define PORT_PLAYER_THIS this
#endif

#define PORT_IS_PLATMOV(eType) ((uint8_t)((uint8_t)(eType) - (uint8_t)OBJ_PLATMOV_R) <= 1u)

// The parts that follow each other; Old Site keeps only those that are drawn.
#if OLD_SITE && defined(HAIR_DRAWN)
#define PLAYER_HAIR_PARTS HAIR_DRAWN
#else
#define PLAYER_HAIR_PARTS 5
#endif

struct sPlayerData
{
    OBJ_DATA objData;
    VEC_F posF;
    int8_t movingPlatformIndex;

    VEC_F spd;

    enum ePlayerSprite eSriteState;
    uint8_t graceTimer;

    bool doubleDashUnlocked;
    VEC_F dashTarget;
    VEC_F dashAccel;
    uint8_t dashesLeft;
    int8_t dashCounter;
    bool hasDashed;

    bool isFliped;

    // Level-intro hop (ccleste PLAYER_SPAWN). spawnState: 0=rising,
    // 1=falling, 2=landing pause, 0xFF=done (normal play). Player is not
    // controllable while spawnState != 0xFF. Appended at end of sPlayerData
    // so the OBJ_DATA union layout stays untouched for LTO.
    uint8_t spawnState;
    uint8_t spawnDelay;
    int16_t spawnTargetY;

#ifndef __NES__
    // Hair particles trailing the player's head. 5 entries with soft-follow
    // lerp, drawn behind the player sprite each frame. Stored as 8.8 fixed
    // point so the / 1.5 lerp doesn't quantize to 0 on small deltas.
    struct sHairParticle {
        int16_t x;
        int16_t y;
    } hair[PLAYER_HAIR_PARTS];
#endif
};

// The title screen's secret. Off only where there is no space for it (console_settings.h).
#ifndef PORT_ENABLE_DEDICATION
#define PORT_ENABLE_DEDICATION 1
#endif

// The most in any room. Old Site has fewer (python/oldSite.py checks this).
#if OLD_SITE
#define ROOM_PLATFORMS_MAX 6
#define ROOM_OBJECT_DATA_SIZE 33 // 11 objects * 3 bytes
#else
#define ROOM_PLATFORMS_MAX 12
#define ROOM_OBJECT_DATA_SIZE 42 // 13 objects * 3 bytes + 3 padding
#endif

// The score, the time and the deaths at the end of the game: each on a line of its own.
#if OLD_SITE
#define FLAG_OVERLAY_LINE_SIZE 13 // deaths:65535
#else
#define FLAG_OVERLAY_LINE_SIZE 17
#endif

struct sActiveLevelData
{
    uint16_t currentRoomID;
    uint16_t roomSizeX;
    uint16_t roomSizeY;
    bool textChanged;
    bool swapCloudPal;
    bool swapActivePalette;
    bool textFlashActive;
    bool textScrollActive;

#if defined(__NES__) || defined(PORT_COLLISION_FROM_ROM)
    uint8_t _collisionResetPad; // collision restored from ROM by port_restoreCollisionFlags
#else
    uint8_t collisionFlagsReset[256];
#endif
    uint8_t collisionFlagsArr[256];

    uint8_t movingPlatformCount;
    uint8_t movingPlatformDir[ROOM_PLATFORMS_MAX];
    uint8_t movingPlatformHitboxes[ROOM_PLATFORMS_MAX * 4];

    uint8_t shakeFrames;
    uint8_t textScrollOffsetX;
    uint8_t textScrollOffsetY;
    uint8_t scrollPointY;
    uint8_t playerSpawnX;
    uint8_t playerSpawnY;
    uint8_t objectCount;
    uint8_t objectData[ROOM_OBJECT_DATA_SIZE];
    bool isLevelLoadedVRAM;
};

#if OLD_SITE
#define OLD_SITE_BERRIES 11u

struct sBadeline {
    int16_t x;
    int16_t y;
    uint8_t sprite; // the player's sprite, as numbered on the PICO-8
    uint8_t timer;
    bool isFlipped;
    bool isHere;    // in this room
    bool isVisible;
    bool hasHair;
};

extern struct sBadeline GLOBAL_Badeline;
extern uint8_t GLOBAL_TokenFrame;
extern bool GLOBAL_AllTokensCollected;
#endif

#define OBJ_FLAG_DIRTY 0x80u
#define PORT_EXTRA_SLOT_UNUSED 0xFFu

#define PORT_COLLAPSE_TILE_STATE_VALUE_IDLE 0u
#define PORT_COLLAPSE_TILE_STATE_VALUE_COLLAPSING 1u
#define PORT_COLLAPSE_TILE_STATE_VALUE_HIDDEN 2u

// Object list size - must be defined once and used consistently across all files.
// The rooms place at most 13 objects; consoles short of RAM keep fewer spare
// entries for the objects made while playing.
#if defined(__NES__)
#define GLOBAL_OBJ_LIST_SIZE 16
#elif !defined(GLOBAL_OBJ_LIST_SIZE) // set in console_settings.h
#define GLOBAL_OBJ_LIST_SIZE 29
#endif

extern struct sActiveLevelData GLOBAL_ActiveLevel;
extern volatile uint16_t GLOBAL_FrameCount;

// From the game, where PORT_GAMEPLAY_CATCH_UP is on: two or more when the next game tick is due.
uint8_t framesSinceGameplayTick(void);
extern OBJ_DATA GLOBAL_OBJList[GLOBAL_OBJ_LIST_SIZE];
extern struct sPlayerData GLOBAL_PlayerData;

void port_init(void);
void port_beginSpriteBuild(const struct sPlayerData *playerObj);
void port_finishSpriteBuild(void);
void port_updatePlayerSprite(const struct sPlayerData *playerObj);
void port_buildUnused(uint8_t index);
void port_buildSmoke(uint8_t index);
void port_buildBreakableWall(uint8_t index);
void port_buildBalloon(uint8_t index);
void port_buildMonument(uint8_t index);
void port_buildChest(uint8_t index);
void port_buildBigChest(uint8_t index);
void port_buildFlag(uint8_t index);
void port_buildKey(uint8_t index);
void flagInit(uint8_t index);
void flagUpdate(uint8_t index);
void port_buildSpring(uint8_t index);
void port_buildCollapseTile(uint8_t index);
void port_initCollapseTileNametable(uint8_t index);
void port_updateCollapseTileNametable(uint8_t index);
void port_buildStrawberry(uint8_t index);
void port_buildPlatMov(uint8_t index);
void port_updatePlatMovPosition(uint8_t index, OBJ_DATA *obj, int8_t *platDelta);
void port_initFlyingBerryObject(uint8_t index);
void port_updateFlyingBerryObject(uint8_t index);
void port_buildFlyingBerry(uint8_t index);
void port_buildDoubleDashOrb(uint8_t index);
void port_buildStaticDecor(uint8_t index);
void port_buildSpriteIfDirty(uint8_t index, enum eOBJType eType);
void port_resetSprites(void);
void port_loadHairAssets(void);
void port_updatePlayerHair(struct sPlayerData *player);
void port_resetPlayerHair(struct sPlayerData *player);
void port_spawnDeadParticles(int16_t cx, int16_t cy);
void port_tickDeadParticles(void);
void port_spawnLandingPuff(int16_t x, int16_t y); // only the NES
void port_showDedicationScreen(void);
void port_endDedicationScreen(void);
void port_drawDedicationText(void);
void port_applyTitleFlash(int8_t flash);
void port_drawText(const unsigned char *text, uint8_t x, uint8_t y);
void port_drawTextN(const unsigned char *text, uint8_t length, uint8_t x, uint8_t y);
void port_drawChar(uint8_t ch, uint8_t x, uint8_t y);
void port_drawCharWhiteOnBlack(uint8_t ch, uint8_t x, uint8_t y);
void port_clearChars(uint8_t x, uint8_t y, uint8_t count);
void port_renderTextOverlays(void);
void port_drainFlagOverlayPreRender(void);
void port_drainBg1TextDma(void);
void port_drawTextPico8N(const unsigned char *text, uint8_t length, uint8_t x, uint8_t y);
bool port_reservePico8RunN(uint8_t x, uint8_t y, uint8_t length, uint8_t advancePx);
bool port_clearReservedPico8RunN(uint8_t x, uint8_t y, uint8_t length, uint8_t advancePx);
void port_drawTextWhiteOnBlack(const unsigned char *text, uint8_t x, uint8_t y);
void port_drawTextBoxBlack(uint8_t x, uint8_t y, uint8_t w, uint8_t h);
void port_roomTitleDemoteSprites(void);
uint8_t port_getInputs(void);
uint8_t port_getInputLo(void);
void port_vblank(void);
void port_audioInit(void);
void port_audioUpdate(void); // Per-frame audio update hook (target-specific backend)
void port_audioPlayMusic(uint8_t pattern);
void port_audioPlaySfx(uint8_t sfxID);
void port_audioStopAll(void);
void port_setTitleMode(bool enabled);
void port_showTitleScreen(void);
void port_showGameplayScreen(void);
void port_LoadRoomData(uint16_t roomID);
void port_restoreCollisionFlags(void); // Re-derive collision from ROM
void port_restorePlayerCollisionFlags(void);
void port_restoreBreakableWallCollision(uint16_t i0, uint16_t i1, uint16_t i2, uint16_t i3);
void port_onBreakableWallBroken(uint8_t index);
void port_levelAnimAdvance(void); // called at the end of every game tick
void port_syncCameraFromPlayer(const struct sPlayerData *player);
void port_initRoomRuntimeObjects(void);
void port_restoreRoomRuntimeObjectsForSpriteRebuild(void);
void port_updateRoomRuntimeObjects(void);
bool port_gameplayEnabled(void);
bool port_isDisplayEnablePending(void);
void port_idle(void);
void port_onBigChestOpenStart(void);
void port_trackBigChestObject(uint8_t index);
void port_trackDoubleDashOrbObject(uint8_t index);
void port_initBigChestObject(uint8_t index);
void port_updateBigChestObject(uint8_t index);
void port_initMonumentObject(uint8_t index);
void port_updateMonumentObject(uint8_t index);
void port_initFlagObject(uint8_t index);
void port_initSpringObject(uint8_t index);
void port_updateSpringObject(uint8_t index);
void port_initSpringSpriteSlots(OBJ_DATA *obj, uint8_t index);
void port_initStrawberrySpriteSlots(OBJ_DATA *obj, uint8_t index);
uint8_t port_collapseTileFrame(uint8_t baseTile, uint8_t frameOffset);
bool port_shouldUpdateObject(enum eOBJType eType, uint16_t frameCount);
void port_onObjectUpdateSkipped(OBJ_DATA *obj);
void strawberryUpdate(uint8_t index);
void collectCurrentRoomFruit(void);
void bigChestUpdate(uint8_t index);
void doubleDashOrbUpdate(uint8_t index);

#define BANK_MUSIC 5 // the NES sound engine and most of its data

#ifdef __NES__
#include "config_nes.h"
#elif defined(PORT_USES_COMMON)
#include "config_common.h"
#else
#include "config_snes.h"
#endif

#ifdef __NES_UNROM_512__
// PRG-ROM bank switching for UNROM-512 (non-LLVM-MOS compilers)
#include <mapper.h>
#endif

// Macros for function section attributes (bank placement)
#ifdef __NES_UNROM_512__
#define PORT_FUNC_BANK7 __attribute__((section(".prg_rom_7")))
#define PORT_FUNC_BANK6 __attribute__((section(".prg_rom_6")))
#define PORT_FUNC_BANK5 __attribute__((section(".prg_rom_5")))
#define PORT_FUNC_BANK4 __attribute__((section(".prg_rom_4")))
#define PORT_FUNC_BANK3 __attribute__((section(".prg_rom_3")))
#define PORT_FUNC_BANK2 __attribute__((section(".prg_rom_2")))
#define PORT_FUNC_BANK1 __attribute__((section(".prg_rom_1")))
#define PORT_FUNC_BANK0 __attribute__((section(".prg_rom_0")))
#elif defined(__SNES__) && defined(__mos__)
/* SNES banked C code lives in each bank-local $8000-$AFFF window. Default
 * unannotated code is linked into the mirrored fixed $B000-$FFDF window. */
#define PORT_FUNC_BANK7 __attribute__((noinline, section("rom_bank_7")))
#define PORT_FUNC_BANK6 __attribute__((noinline, section("rom_bank_6")))
#define PORT_FUNC_BANK5 __attribute__((noinline, section("rom_bank_5")))
#define PORT_FUNC_BANK4 __attribute__((noinline, section("rom_bank_4")))
#define PORT_FUNC_BANK3 __attribute__((noinline, section("rom_bank_3")))
#define PORT_FUNC_BANK2 __attribute__((noinline, section("rom_bank_2")))
#define PORT_FUNC_BANK1 __attribute__((noinline, section("rom_bank_1")))
#define PORT_FUNC_BANK0 __attribute__((noinline, section("rom_fixed")))
#else
#define PORT_FUNC_BANK7
#define PORT_FUNC_BANK6
#define PORT_FUNC_BANK5
#define PORT_FUNC_BANK4
#define PORT_FUNC_BANK3
#define PORT_FUNC_BANK2
#define PORT_FUNC_BANK1
#define PORT_FUNC_BANK0
#endif


// Macros for data/rodata section attributes (bank placement)
// For const/rodata, we need to use .rodata.prg_rom_X to avoid conflicts with code sections
#ifdef __NES_UNROM_512__
#define PORT_DATA_BANK7 __attribute__((section(".prg_rom_7.rodata")))
#define PORT_DATA_BANK6 __attribute__((section(".prg_rom_6.rodata")))
#define PORT_DATA_BANK5 __attribute__((section(".prg_rom_5.rodata")))
#define PORT_DATA_BANK4 __attribute__((section(".prg_rom_4.rodata")))
#define PORT_DATA_BANK3 __attribute__((section(".prg_rom_3.rodata")))
#define PORT_DATA_BANK2 __attribute__((section(".prg_rom_2.rodata")))
#define PORT_DATA_BANK1 __attribute__((section(".prg_rom_1.rodata")))
#define PORT_DATA_BANK0 __attribute__((section(".prg_rom_0.rodata")))
#elif defined(__SNES__) && defined(__mos__)
#define PORT_DATA_BANK7 __attribute__((used, section("rom_bank_7_rodata")))
#define PORT_DATA_BANK6 __attribute__((used, section("rom_bank_6_rodata")))
#define PORT_DATA_BANK5 __attribute__((used, section("rom_bank_5_rodata")))
#define PORT_DATA_BANK4 __attribute__((used, section("rom_bank_4_rodata")))
#define PORT_DATA_BANK3 __attribute__((used, section("rom_bank_3_rodata")))
#define PORT_DATA_BANK2 __attribute__((used, section("rom_bank_2_rodata")))
#define PORT_DATA_BANK1 __attribute__((used, section("rom_bank_1_rodata")))
#define PORT_DATA_BANK0 __attribute__((used, section("rom_fixed_rodata")))
#else
#define PORT_DATA_BANK7
#define PORT_DATA_BANK6
#define PORT_DATA_BANK5
#define PORT_DATA_BANK4
#define PORT_DATA_BANK3
#define PORT_DATA_BANK2
#define PORT_DATA_BANK1
#define PORT_DATA_BANK0
#endif

// Compiler-conditional attribute macros. llvm-mos / clang understand them;
// real 65816 compilers (vbcc, wdc816cc, etc.) don't, and aggressive
// llvm-style attributes can confuse or break their codegen — so they get
// the empty fallback. Use these instead of bare __attribute__((...)) so
// the source still parses through those toolchains.
#if defined(__VBCC__) || defined(__WDC816CC__) || defined(__CALYPSI__) || defined(__SDCC)
#define PORT_NOINLINE
#define PORT_OPTNONE
#define PORT_DATA_HIGH_BANK1
#else
#define PORT_NOINLINE        __attribute__((noinline))
#define PORT_OPTNONE         __attribute__((optnone))
#define PORT_DATA_HIGH_BANK1 __attribute__((section("rom_data_bank_1")))
#endif

// Wrapper function for bank switching (portable interface)
#ifdef __NES_UNROM_512__
void port_prg_bank_switch(uint8_t bank);
void port_prg_bank_push(uint8_t bank);
void port_prg_bank_pop(void);
#elif defined(__SNES__)
/* SNES LLVM-MOS bank switches are only safe from mirrored fixed code
 * ($B000-$FFDF). Do not call these from PORT_FUNC_BANK1..7 code. */
void port_prg_bank_switch(uint8_t bank);
void port_prg_bank_push(uint8_t bank);
void port_prg_bank_pop(void);
#else
static inline void port_prg_bank_switch(uint8_t bank) { (void)bank; }
static inline void port_prg_bank_push(uint8_t bank) { (void)bank; }
static inline void port_prg_bank_pop(void) { }
#endif

#ifndef PORT_PRG_BANK_DEFAULT
#define PORT_PRG_BANK_DEFAULT 0u
#endif

#define port_prg_bank_enter(bank) port_prg_bank_push((bank))
#define port_prg_bank_leave() port_prg_bank_pop()

#endif /* PORT_H */

