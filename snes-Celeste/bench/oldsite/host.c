// The Old Site game as a library for this computer, with a console that draws
// nothing, for compare.py. Build it with bench/oldsite/build.sh.

#include <string.h>

#define main game_main
#include "../../src/mainBankZero.c"
#undef main
#include "../../src/port/common.h"

#define EXPORT __declspec(dllexport)

static uint8_t s_buttons;
static uint16_t s_soundsMade[16];
static uint8_t s_soundCount;
static uint16_t s_musicStarted;
static uint8_t s_objectsMost;

void console_init(void) {}
void console_waitFrame(void) {}
void console_beginSprites(void) {}
void console_endSprites(void) {}
void console_showRoom(bool title) { (void)title; }
void console_updateCell(uint8_t cell) { (void)cell; }
void console_drawChar(uint8_t column, uint8_t row, uint8_t character) { (void)column; (void)row; (void)character; }
void console_setHairColour(uint8_t colour) { (void)colour; }
void console_setTitleFlash(TitleFlash flash) { (void)flash; }
void console_copyRoomData(void *to, const void *from, uint16_t size) { memcpy(to, from, size); }
uint8_t port_getInputs(void) { return s_buttons; }
void port_audioStopAll(void) { s_musicStarted = 0xFFFFu; }
void port_audioPlayMusic(uint8_t pattern) { s_musicStarted = pattern; }
void port_audioUpdate(void) {}
void port_syncCameraFromPlayer(const struct sPlayerData *player) { (void)player; }
void port_audioPlaySfx(uint8_t sound) { if (s_soundCount < 16u) s_soundsMade[s_soundCount++] = sound; }

static uint8_t s_drawnSprites[256][4];
static uint16_t s_drawnCount;
void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    if (s_drawnCount < 256u) {
        uint8_t *drawn = s_drawnSprites[s_drawnCount++];
        drawn[0] = sprite; drawn[1] = x; drawn[2] = y; drawn[3] = flip;
    }
}

EXPORT void start(int room, int doubleDash)
{
    static bool isReady;
    if (!isReady) {
        port_init();
        isReady = true;
    }
    resetRunState();
    GLOBAL_FreezeFrames = 0;
    s_musicTimer = 0;
    s_inTitleScreen = false;
    GLOBAL_DoubleDashUnlocked = doubleDash;
    LoadRoomData((uint16_t)(room + 1));
}

static void countObjects(void)
{
    uint8_t i, count = 0;
    for (i = 1; i < GLOBAL_OBJ_LIST_SIZE; i++) {
        count += GLOBAL_OBJList[i].eType != OBJ_UNUSED;
    }
    if (count > s_objectsMost) s_objectsMost = count;
}

static uint8_t buttonsOfPico8(int buttons)
{
    return ((buttons & 1) ? PORT_INPUT_LEFT_MASK : 0) | ((buttons & 2) ? PORT_INPUT_RIGHT_MASK : 0) |
           ((buttons & 4) ? PORT_INPUT_UP_MASK : 0) | ((buttons & 8) ? PORT_INPUT_DOWN_MASK : 0) |
           ((buttons & 16) ? PORT_INPUT_B_MASK : 0) | ((buttons & 32) ? PORT_INPUT_Y_MASK : 0);
}

EXPORT void tick(int buttons)
{
    s_buttons = buttonsOfPico8(buttons);
    s_soundCount = 0;
    s_musicStarted = 0xFFFEu;
    s_drawnCount = 0;
    runGameplayFrame();
    countObjects();
}

// A tick in which the player is put somewhere, at rest, after her own update.
EXPORT void tickMoved(int buttons, int x, int y)
{
    s_buttons = buttonsOfPico8(buttons);
    GLOBAL_InputState = s_buttons;
    playerUpdate(&GLOBAL_PlayerData);
    GLOBAL_PlayerData.objData.pos.x = (int16_t)x;
    GLOBAL_PlayerData.objData.pos.y = (int16_t)y;
    GLOBAL_PlayerData.spd.x = GLOBAL_PlayerData.spd.y = 0;
    GLOBAL_PlayerData.posF.x = GLOBAL_PlayerData.posF.y = 0;
    updateRoom();
    playerMove();
}

EXPORT void state(int32_t *out)
{
    const struct sPlayerData *p = &GLOBAL_PlayerData;
    uint8_t i, tokens = 0, collected = 0;
    for (i = 1; i < GLOBAL_OBJ_LIST_SIZE; i++) {
        if (GLOBAL_OBJList[i].eType == OBJ_TOKEN) {
            tokens++;
            collected += GLOBAL_OBJList[i].data.token.isCollected;
        }
    }
    *out++ = p->spawnState == PLAYER_SPAWN_DONE;
    *out++ = GLOBAL_ActiveLevel.currentRoomID - 1;
    *out++ = GLOBAL_DeathCount;
    *out++ = p->objData.pos.x;
    *out++ = p->objData.pos.y;
    *out++ = p->spd.x;
    *out++ = p->spd.y;
    *out++ = p->dashesLeft;
    *out++ = s_player.dreaming;
    *out++ = p->dashCounter > 0 ? p->dashCounter : 0; // a fake wall makes it -1
    *out++ = s_player.dashEffectTime;
    *out++ = tokens;
    *out++ = collected;
    *out++ = GLOBAL_Badeline.isVisible;
    *out++ = GLOBAL_Badeline.x;
    *out++ = GLOBAL_Badeline.y;
    *out++ = GLOBAL_Badeline.sprite;
    *out++ = GLOBAL_Badeline.isFlipped;
    *out++ = GLOBAL_Badeline.timer;
    *out++ = GLOBAL_Badeline.hasHair;
    *out++ = s_objectsMost;
    *out++ = s_player.dreamCollisions;
    *out++ = GLOBAL_GotFruitBits[0] | GLOBAL_GotFruitBits[1] << 8 | GLOBAL_GotFruitBits[2] << 16 | GLOBAL_GotFruitBits[3] << 24;
    *out++ = s_musicStarted;
    *out++ = p->posF.x;
    *out++ = p->posF.y;
}

EXPORT int sounds(int32_t *out)
{
    uint8_t i;
    for (i = 0; i < s_soundCount; i++) out[i] = s_soundsMade[i];
    return s_soundCount;
}

EXPORT int drawn(int32_t *out)
{
    uint16_t i;
    for (i = 0; i < s_drawnCount; i++) {
        out[i] = s_drawnSprites[i][0] | s_drawnSprites[i][1] << 8 | s_drawnSprites[i][2] << 16 | s_drawnSprites[i][3] << 24;
    }
    return s_drawnCount;
}

EXPORT const uint8_t *cells(void) { return roomCells; }

// Type, x and y of an object; type 0 for none.
EXPORT void object(int index, int32_t *out)
{
    const OBJ_DATA *o = &GLOBAL_OBJList[index];
    out[0] = o->eType; out[1] = o->pos.x; out[2] = o->pos.y;
    if (o->eType == OBJ_COLLAPSE_TILE) {
        out[3] = o->data.collapseTile.state; out[4] = o->data.collapseTile.frameCount;
    }
}
