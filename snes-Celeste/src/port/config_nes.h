#ifndef PORT_CONFIG_NES_H
#define PORT_CONFIG_NES_H

// NES: which shared features are on, and which bank holds each function.

#include <inttypes.h>
#include <STDIO.H>
#include <STRING.H>
#include <STDARG.h>
#include <limits.h>

#include "../../shared/src/snes_regs_xc.h"
#include "../../shared/src/initsnes.h"

#define PORT_START_ROOM_ID 1u
#define PORT_ROOM_TITLE_OWN_BUFFERS 0
#define PORT_OBJECTS_DRAWN_BY_PORT 0
#define PORT_FAST_PLATFORM_CHECK 0
#define PORT_GAMEPLAY_CATCH_UP 0
#define PORT_GAMEPLAY_ENABLE_PLAYER_INIT 1
#define PORT_GAMEPLAY_ENABLE_OBJECT_INIT 1
#define PORT_GAMEPLAY_ENABLE_ROOM_MUSIC 1
#define PORT_GAMEPLAY_ENABLE_ROOM_TITLE 0
#define PORT_GAMEPLAY_ENABLE_PLAYER_UPDATE 1
#define PORT_GAMEPLAY_ENABLE_OBJECT_UPDATE 0
#define PORT_GAMEPLAY_ENABLE_RUNTIME_OBJECT_UPDATE 1
#define PORT_GAMEPLAY_ENABLE_TEXT_OVERLAYS 1
#define PORT_GAMEPLAY_ENABLE_PLAYER_SPRITE_REFRESH 1
#define PORT_GAMEPLAY_ENABLE_SPRITE_REFRESH 0
#define PORT_GAMEPLAY_ENABLE_PLAYER_COLLISION_RESTORE 1
#define PORT_GAMEPLAY_ENABLE_INITIAL_PLAYER_SPRITE 1
#define PORT_MONUMENT_TEXT_LINE_LEN 23u
#define PORT_MONUMENT_TEXT_X 48u
#define PORT_MONUMENT_TEXT_Y 160u
#define PORT_MONUMENT_TEXT_LINE_SPACING 16u
#define PORT_MONUMENT_TEXT_CHAR_ADVANCE 8u
#define PORT_MONUMENT_TEXT_FRAMES_PER_CHAR 4u
#define PORT_SHOULD_INIT_ROOM_OBJECT(eType) \
    ((eType) == OBJ_BREAKABLE_WALL || (eType) == OBJ_STRAWBERRY || \
     (eType) == OBJ_SPRING || (eType) == OBJ_COLLAPSE_TILE || \
     (eType) == OBJ_KEY || (eType) == OBJ_CHEST || \
     (eType) == OBJ_BALLOON || (eType) == OBJ_BIG_CHEST || \
     (eType) == OBJ_MONUMENT || \
     (eType) == OBJ_FLAG || \
     (eType) == OBJ_DOUBLE_JUMP_ORB || (eType) == OBJ_FLYING_BERRY || \
     PORT_IS_PLATMOV(eType))
#define PORT_SHOULD_UPDATE_RUNTIME_OBJECT(eType) \
    ((eType) == OBJ_BREAKABLE_WALL || (eType) == OBJ_STRAWBERRY || \
     (eType) == OBJ_SPRING || (eType) == OBJ_COLLAPSE_TILE || \
     (eType) == OBJ_KEY || (eType) == OBJ_CHEST || \
     (eType) == OBJ_BALLOON || (eType) == OBJ_MONUMENT || \
     (eType) == OBJ_FLAG || \
     (eType) == OBJ_FLYING_BERRY)
#define PORT_OBJECT_ENABLE_SMOKE 0
#define PORT_OBJECT_ENABLE_DECOR 0
#define PORT_OBJECT_ENABLE_COLLAPSE_TILE 1
#define PORT_OBJECT_ENABLE_SPRING 1
#define PORT_OBJECT_COMPILE_SPRING_CODE 0
#define PORT_OBJECT_ENABLE_BALLOON 1
#define PORT_OBJECT_ENABLE_PLATMOV 1
#define PORT_OBJECT_ENABLE_KEY_CHEST 1
#define PORT_OBJECT_ENABLE_MONUMENT 1
#define PORT_OBJECT_ENABLE_MONUMENT_INIT 1
#define PORT_OBJECT_ENABLE_BIG_CHEST 1
#define PORT_OBJECT_COMPILE_BIG_CHEST_CODE 1
#define PORT_OBJECT_ENABLE_FLAG 1
#define PORT_OBJECT_ENABLE_DOUBLE_DASH_ORB 1
#define PORT_OBJECT_ENABLE_FLYING_BERRY 1
#define PORT_OBJECT_CUSTOM_FLYING_BERRY 1
#define PORT_DOUBLE_DASH_ORB_SIMPLE_UPDATE 1
// The balloons move as in the PICO-8 game: 100 steps for a turn, in which the string goes
// through its three sprites 2 2/3 times. Heights are in pixels of the NES.
#define PORT_BALLOON_TURN_STEPS 100u
#define PORT_BALLOON_STRING_FRAME_COUNT 0u
#define PORT_BALLOON_STRING_TILE(frameCount) \
    ((frameCount) < 13u ? BALLOON_STRING_1 : ((frameCount) < 25u ? BALLOON_STRING_2 : BALLOON_STRING_3))
#define PORT_BALLOON_STRING_STEPS 38u
#define PORT_INIT_FLYING_BERRY_OBJECT(index) port_initFlyingBerryObject(index)
#define PORT_UPDATE_FLYING_BERRY_OBJECT(index) port_updateFlyingBerryObject(index)
#define PORT_PLATMOV_INITIAL_ACC(obj) \
    ((uint8_t)((obj)->pos.x + ((GLOBAL_ActiveLevel.currentRoomID == 7u) ? 4 : 0)))
#define PORT_UPDATE_PLATMOV_POSITION(index, obj, platDelta) \
    port_updatePlatMovPosition((index), (obj), &(platDelta))
#define PORT_PLATMOV_HITBOX_LEFT(x) \
    ((uint8_t)((GLOBAL_ActiveLevel.currentRoomID == 7u) ? (((x) < 0) ? 0 : (x)) : ((x) & 0x7F)))
#define PORT_PLATMOV_HITBOX_RIGHT(x, left) \
    ((uint8_t)((GLOBAL_ActiveLevel.currentRoomID == 7u) ? (((x) > 112) ? 128 : ((x) + 16)) : ((left) + 16u)))
#define PORT_PLATMOV_HITBOX_OVERLAPS_X(pLeft, pRight, platL, platR) \
    ((((uint8_t)(pLeft) < (platR)) && ((uint8_t)(pRight) > (platL))) || \
        (((platR) > 128u) && ((uint8_t)(pLeft) < ((platR) - 128u))))
#define PORT_PLATMOV_POST_HITBOX_WRAP(obj) do { (void)(obj); } while (0)
#define PORT_PLAYER_OAM_PROPS(player, dashEffectTime) \
    ((uint8_t)(0x03u | ((player)->isFliped ? 0x40u : 0u)))
#define PORT_BIG_CHEST_OPEN_DELAY 60
#define PORT_BIG_CHEST_PAUSES_PLAYER 1
#define PORT_BIG_CHEST_PLAYER_TOUCHING(obj) \
    ((uint8_t)((uint8_t)GLOBAL_PlayerData.objData.pos.x - (uint8_t)(obj)->pos.x + 3u) < 19u && \
     (uint8_t)((uint8_t)GLOBAL_PlayerData.objData.pos.y - (uint8_t)(obj)->pos.y - 1u) < 15u)
#define PORT_DOUBLE_DASH_ORB_PLAYER_TOUCHING(obj) \
    ((uint8_t)((uint8_t)GLOBAL_PlayerData.objData.pos.x - (uint8_t)(obj)->pos.x + 7u) < 16u && \
     (uint8_t)((uint8_t)GLOBAL_PlayerData.objData.pos.y - (uint8_t)(obj)->pos.y + 7u) < 16u)
#define PORT_INIT_SPRING_OBJECT(index) port_initSpringObject(index)
#define PORT_UPDATE_SPRING_OBJECT(index) port_updateSpringObject(index)
#define PORT_INIT_BIG_CHEST_OBJECT(index) PORT_CALL_OBJECT_BANK4(bigChestInit(index))
#define PORT_UPDATE_BIG_CHEST_OBJECT(index) PORT_CALL_OBJECT_BANK4(bigChestUpdate(index))
#define PORT_FLAG_SPRITE_1 118u
#define PORT_FLAG_SPRITE_2 119u
#define PORT_FLAG_SPRITE_3 120u
#define PORT_FLAG_OAM_PROPS 0x02u
extern uint8_t g_nesFlagIndex;
#define PORT_FLAG_POST_INIT(obj, index) do { \
    (void)(obj); \
    g_nesFlagIndex = (index); \
} while (0)
#define PORT_FLAG_FORMAT_OVERLAY(score, totalMinutes, seconds, deaths) do { \
    (void)(score); \
    (void)(totalMinutes); \
    (void)(seconds); \
    (void)(deaths); \
    GLOBAL_FlagOverlayDirty = true; \
} while (0)
#define PORT_INIT_MONUMENT_OBJECT(index) port_initMonumentObject(index)
#define PORT_UPDATE_MONUMENT_OBJECT(index) port_updateMonumentObject(index)
#define PORT_UPDATE_MONUMENT_OBJECT_LOCAL(index) port_updateMonumentObject(index)
#define PORT_BUILD_MONUMENT_RUNTIME(index) do { (void)(index); } while (0)
#define PORT_BIG_CHEST_POST_INIT(obj, index) do { (void)(obj); port_trackBigChestObject(index); } while (0)
#define PORT_DOUBLE_DASH_ORB_POST_INIT(obj, index) do { (void)(obj); port_trackDoubleDashOrbObject(index); } while (0)
#define PORT_COLLAPSE_TILE_MARK_DIRTY(obj) do { (void)(obj); } while (0)
#define PORT_STRAWBERRY_COLLECT_FIRST(obj) do { (void)(obj); } while (0)
#define PORT_STRAWBERRY_COLLECT_BEGIN(obj, remainderX, remainderY) do { \
    (void)(obj); \
    (void)(remainderX); \
    (void)(remainderY); \
} while (0)
#define PORT_STRAWBERRY_COLLECT_STEP(obj) do { \
    if (((obj)->data.strawberry.frameCount & 3u) == 0u && (obj)->pos.y > 0) { \
        (obj)->pos.y--; \
    } \
} while (0)
#define PORT_STRAWBERRY_COLLECT_FINISH(obj) do { (void)(obj); } while (0)
#define PORT_SPAWN_LANDING_PUFF(x, y) port_spawnLandingPuff((x), (y))
#define PORT_BREAKABLE_WALL_SPAWN_SMOKE(x, y) do { (void)(x); (void)(y); } while (0)
#define PORT_BIG_CHEST_SPAWN_SMOKE(x, y) do { (void)(x); (void)(y); } while (0)
#define PORT_BIG_CHEST_OPEN_FINISH(obj) do { \
    GLOBAL_ActiveLevel.swapActivePalette = true; \
    initObject(OBJ_DOUBLE_JUMP_ORB, (obj)->pos.x + 4, (obj)->pos.y - 8); \
} while (0)

#define PORT_FUNC_NES6_SNES1 PORT_FUNC_BANK6
#define PORT_FUNC_NES6_SNES2 PORT_FUNC_BANK6
#define PORT_FUNC_NES6_SNES3 PORT_FUNC_BANK6
#define PORT_FUNC_NES6_SNES4 PORT_FUNC_BANK6
#define PORT_FUNC_STRAWBERRY_UPDATE // in the fixed bank: bank 6 is full
#define PORT_FUNC_COLLECT_FRUIT
#define PORT_FUNC_HAIR __attribute__((section(".prg_rom_1.text")))
#define PORT_FUNC_MONUMENT __attribute__((section(".prg_rom_0")))
#define PORT_FUNC_FLAG PORT_FUNC_BANK7
/* NES-only annotation; SNES falls through to the fixed mirror. */
#define PORT_FUNC_NES6       PORT_FUNC_BANK6

#define PORT_DATA_NES6_SNES0 PORT_DATA_BANK6
#define PORT_DATA_STRAWBERRY_UPDATE PORT_DATA_BANK6
#define PORT_CALL_PLAYER_BANK(call) do { port_prg_bank_enter(6); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_OBJECT_BANK2(call) do { call; } while (0)
#define PORT_CALL_OBJECT_BANK3(call) do { call; } while (0)
#define PORT_CALL_OBJECT_BANK4(call) do { call; } while (0)
#define PORT_CALL_FLAG_OBJECT(call) PORT_CALL_BANK7(call)
#define PORT_INIT_FLAG_OBJECT(index) port_initFlagObject(index)
#define PORT_UPDATE_FLAG_OBJECT(index) PORT_CALL_FLAG_OBJECT(flagUpdate(index))
#define PORT_CALL_STRAWBERRY_UPDATE(call) do { call; } while (0)
#define PORT_COLLECT_CURRENT_ROOM_FRUIT() collectCurrentRoomFruit()
#define PORT_CALL_PLAYER_HAIR(call) do { port_prg_bank_enter(1); call; port_prg_bank_leave(); } while (0)
#define PORT_UPDATE_PLAYER_HAIR_ON_LOAD(player) do { (void)(player); } while (0)
#define PORT_RESET_PLAYER_HAIR_ON_INIT(player) do { (void)(player); } while (0)
#define PORT_ENTER_OBJECT_BANKS() port_prg_bank_enter(6)
#define PORT_LEAVE_OBJECT_BANKS() port_prg_bank_leave()
#define PORT_CALL_BANK1(call) do { port_prg_bank_enter(6); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_BANK2(call) do { port_prg_bank_enter(6); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_BANK3(call) do { port_prg_bank_enter(6); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_BANK4(call) do { port_prg_bank_enter(6); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_BANK5(call) do { port_prg_bank_enter(5); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_BANK7(call) do { port_prg_bank_enter(7); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_TEXT_OVERLAYS(call) banked_call(7, port_renderTextOverlays)
#define PORT_CALL_ROOM_RUNTIME_OBJECTS() port_updateRoomRuntimeObjects()

#endif // PORT_CONFIG_NES_H
