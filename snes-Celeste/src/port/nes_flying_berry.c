// Define __NES__ before including headers to get NES-specific enum values.
#ifndef __NES__
#define __NES__
#endif

#include "port.h"

#include <stdint.h>

#define NES_GLOBAL_FRUIT_COUNT 30u
#define COLLECT_SOUND 13u // numbered as in the PICO-8 game
#define FLY_AWAY_SOUND 14u

extern uint8_t GLOBAL_FruitCount;
extern uint8_t GLOBAL_GotFruitBits[4];
extern OBJ_DATA GLOBAL_OBJList[GLOBAL_OBJ_LIST_SIZE];
extern struct sPlayerData GLOBAL_PlayerData;
extern uint8_t g_nesFlyingBerryCallIndex;

__attribute__((section(".prg_rom_7.text")))
static void nes_collectCurrentRoomFruitBanked(void) {
    uint16_t roomID = GLOBAL_ActiveLevel.currentRoomID;
    uint8_t fruitIndex;
    uint8_t mask;
    if (roomID == 0u || roomID > NES_GLOBAL_FRUIT_COUNT) {
        return;
    }
    fruitIndex = (uint8_t)(roomID - 1u);
    mask = (uint8_t)(1u << (fruitIndex & 7u));
    if ((GLOBAL_GotFruitBits[fruitIndex >> 3] & mask) == 0u) {
        GLOBAL_GotFruitBits[fruitIndex >> 3] |= mask;
        GLOBAL_FruitCount++;
    }
}

__attribute__((noinline, section(".prg_rom_7.text")))
void nes_initFlyingBerryObjectBanked(void) {
    uint8_t index = g_nesFlyingBerryCallIndex;
    OBJ_DATA *berry;
    if (index >= GLOBAL_OBJ_LIST_SIZE) {
        return;
    }
    berry = &GLOBAL_OBJList[index];
    berry->data.flyingBerry.startY = (uint8_t)berry->pos.y;
    berry->data.flyingBerry.frameCount = 0u;
    berry->data.flyingBerry.isCollected = false;
    berry->data.flyingBerry.isFlying = false;
    berry->data.flyingBerry.sfxDelay = 8u;
    berry->data.flyingBerry.speedY = 0;
    berry->data.flyingBerry.remY = 0;
    berry->oamTile = FLYING_BERRY_SPRITE_1;
    berry->oamProps = 0x32u;
    berry->flags |= OBJ_FLAG_DIRTY;
}

__attribute__((noinline, section(".prg_rom_7.text")))
void nes_updateFlyingBerryObjectBanked(void) {
    uint8_t index = g_nesFlyingBerryCallIndex;
    OBJ_DATA *berry;
    uint8_t thisX;
    uint8_t thisY;
    uint8_t phase;

    if (index >= GLOBAL_OBJ_LIST_SIZE) {
        return;
    }
    berry = &GLOBAL_OBJList[index];
    thisX = (uint8_t)berry->pos.x;
    thisY = (uint8_t)berry->pos.y;

    if (berry->data.flyingBerry.isCollected) {
        berry->data.flyingBerry.frameCount++;
        if (berry->data.flyingBerry.frameCount > 30u) {
            berry->eType = OBJ_UNUSED;
        }
        berry->flags |= OBJ_FLAG_DIRTY;
        return;
    }

    if ((uint8_t)GLOBAL_PlayerData.objData.pos.x > (uint8_t)(thisX - 8u) &&
        (uint8_t)GLOBAL_PlayerData.objData.pos.x < (uint8_t)(thisX + 8u) &&
        (uint8_t)GLOBAL_PlayerData.objData.pos.y > thisY &&
        (uint8_t)GLOBAL_PlayerData.objData.pos.y < (uint8_t)(thisY + 8u)) {
        GLOBAL_PlayerData.dashesLeft = GLOBAL_PlayerData.doubleDashUnlocked ? 2u : 1u;
        nes_collectCurrentRoomFruitBanked();
        port_audioPlaySfx(COLLECT_SOUND);
        berry->data.flyingBerry.isCollected = true;
        berry->data.flyingBerry.frameCount = 0u;
        berry->pos.x -= 4;
        berry->pos.y -= 4;
        berry->flags |= OBJ_FLAG_DIRTY;
        return;
    }

    if (berry->data.flyingBerry.isFlying) {
        PORT_FLYING_BERRY_STEP(berry);
        if (berry->pos.y < -16) {
            berry->eType = OBJ_UNUSED;
        }
        if (berry->data.flyingBerry.sfxDelay != 0u) {
            berry->data.flyingBerry.sfxDelay--;
            if (berry->data.flyingBerry.sfxDelay == 0u) {
                port_audioPlaySfx(FLY_AWAY_SOUND);
            }
        }
    } else {
        if (GLOBAL_PlayerData.hasDashed) {
            berry->data.flyingBerry.isFlying = true;
        }
        phase = (uint8_t)((berry->data.flyingBerry.frameCount >> 3u) & 3u);
        if (phase == 1u) {
            berry->pos.y = (int16_t)berry->data.flyingBerry.startY + 1;
        } else if (phase == 3u) {
            berry->pos.y = (int16_t)berry->data.flyingBerry.startY - 1;
        } else {
            berry->pos.y = berry->data.flyingBerry.startY;
        }
        berry->data.flyingBerry.frameCount++;
    }

    berry->flags |= OBJ_FLAG_DIRTY;
}
