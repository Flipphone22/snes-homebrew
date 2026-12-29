#ifndef PORT_CONFIG_FULL_GAME_H
#define PORT_CONFIG_FULL_GAME_H

// The full game: every feature on, with the original rules.
// Used by every console except the NES.

#define PORT_START_ROOM_ID 1u
#define PORT_GAMEPLAY_ENABLE_PLAYER_INIT 1
#define PORT_GAMEPLAY_ENABLE_OBJECT_INIT 1
#define PORT_GAMEPLAY_ENABLE_ROOM_MUSIC 1
#define PORT_GAMEPLAY_ENABLE_ROOM_TITLE 1
#define PORT_GAMEPLAY_ENABLE_PLAYER_UPDATE 1
#define PORT_GAMEPLAY_ENABLE_OBJECT_UPDATE 1
#define PORT_GAMEPLAY_ENABLE_RUNTIME_OBJECT_UPDATE 0
#define PORT_GAMEPLAY_ENABLE_TEXT_OVERLAYS 1
#define PORT_GAMEPLAY_ENABLE_PLAYER_SPRITE_REFRESH 0
#define PORT_GAMEPLAY_ENABLE_PLAYER_COLLISION_RESTORE 1
#define PORT_GAMEPLAY_ENABLE_INITIAL_PLAYER_SPRITE 1
#define PORT_MONUMENT_TEXT_LINE_LEN 23u
#define PORT_MONUMENT_TEXT_FRAMES_PER_CHAR 2u
#define PORT_SHOULD_INIT_ROOM_OBJECT(eType) (true)
#define PORT_SHOULD_UPDATE_RUNTIME_OBJECT(eType) (false)
#define PORT_OBJECT_ENABLE_SMOKE 1
#define PORT_OBJECT_ENABLE_COLLAPSE_TILE 1
#define PORT_OBJECT_ENABLE_SPRING 1
#define PORT_OBJECT_COMPILE_SPRING_CODE 1
#define PORT_OBJECT_ENABLE_BALLOON 1
#define PORT_OBJECT_ENABLE_PLATMOV 1
#define PORT_OBJECT_ENABLE_KEY_CHEST 1
#define PORT_OBJECT_ENABLE_MONUMENT !OLD_SITE
#define PORT_OBJECT_ENABLE_MONUMENT_INIT PORT_OBJECT_ENABLE_MONUMENT
#define PORT_OBJECT_ENABLE_BIG_CHEST 1
#define PORT_OBJECT_COMPILE_BIG_CHEST_CODE 1
#define PORT_OBJECT_ENABLE_FLAG 1
#define PORT_OBJECT_ENABLE_DOUBLE_DASH_ORB 1
#define PORT_OBJECT_ENABLE_FLYING_BERRY 1
#define PORT_OBJECT_CUSTOM_FLYING_BERRY 0
#define PORT_DOUBLE_DASH_ORB_SIMPLE_UPDATE 0
#define PORT_BALLOON_STRING_FRAME_COUNT 75u
#define PORT_BALLOON_STRING_TILE(frameCount) balloonStringFrames[(frameCount)]
#define PORT_INIT_FLYING_BERRY_OBJECT(index) PORT_CALL_OBJECT_BANK3(flyingBerryInit(index))
#define PORT_UPDATE_FLYING_BERRY_OBJECT(index) PORT_CALL_OBJECT_BANK3(flyingBerryUpdate(index))
#if OLD_SITE
// The cartridge rounds to the nearest pixel, and its 0.65 is a little less: 49, not 50.
// And its platforms do not move in their first update.
#define PORT_PLATMOV_INITIAL_ACC(obj) ((uint8_t)(49 - 65))
#else
#define PORT_PLATMOV_INITIAL_ACC(obj) 0u
#endif
#define PORT_UPDATE_PLATMOV_POSITION(index, obj, platDelta) do { \
    (void)(index); \
    (obj)->data.platMov.acc += 65; \
    if ((obj)->data.platMov.acc >= 100) { \
        (obj)->data.platMov.acc -= 100; \
        if ((obj)->data.platMov.isMovingLeft) { \
            (obj)->pos.x -= 1; \
            (platDelta) = -1; \
        } else { \
            (obj)->pos.x += 1; \
            (platDelta) = 1; \
        } \
    } \
} while (0)
#define PORT_PLATMOV_HITBOX_LEFT(x) ((uint8_t)(x))
#define PORT_PLATMOV_HITBOX_RIGHT(x, left) ((uint8_t)((left) + 16u))
#define PORT_PLATMOV_HITBOX_OVERLAPS_X(pLeft, pRight, platL, platR) \
    ((pRight) > (platL) && (pLeft) < (platR))
#if OLD_SITE
#define PORT_PLATMOV_POST_HITBOX_WRAP(obj) do { \
    if ((obj)->pos.x < -16) { \
        (obj)->pos.x = 128; \
    } else if ((obj)->pos.x > 128) { \
        (obj)->pos.x = -16; \
    } \
} while (0)
#else
#define PORT_PLATMOV_POST_HITBOX_WRAP(obj) do { \
    if ((obj)->pos.x < -16) { \
        (obj)->pos.x += 128; \
    } else if ((obj)->pos.x > 111) { \
        (obj)->pos.x -= 128; \
    } \
} while (0)
#endif
#define PORT_PLAYER_OAM_PROPS(player, dashEffectTime) \
    ((uint8_t)((((dashEffectTime) > 0) ? 0x3Au : 0x38u) | ((player)->isFliped ? 0x40u : 0u)))
#define PORT_BIG_CHEST_OPEN_DELAY 60
#define PORT_BIG_CHEST_PLAYER_TOUCHING(obj) \
    ((GLOBAL_PlayerData.objData.pos.x > (obj)->pos.x - 4) && \
     (GLOBAL_PlayerData.objData.pos.x < (obj)->pos.x + 16) && \
     (GLOBAL_PlayerData.objData.pos.y > (obj)->pos.y) && \
     (GLOBAL_PlayerData.objData.pos.y < (obj)->pos.y + 16))
#define PORT_DOUBLE_DASH_ORB_PLAYER_TOUCHING(obj) \
    ((GLOBAL_PlayerData.objData.pos.x > (obj)->pos.x - 8) && \
     (GLOBAL_PlayerData.objData.pos.x < (obj)->pos.x + 8) && \
     (GLOBAL_PlayerData.objData.pos.y > (obj)->pos.y - 8) && \
     (GLOBAL_PlayerData.objData.pos.y < (obj)->pos.y + 8))
#define PORT_INIT_SPRING_OBJECT(index) PORT_CALL_OBJECT_BANK2(springInit(index))
#define PORT_UPDATE_SPRING_OBJECT(index) PORT_CALL_OBJECT_BANK2(springUpdate(index))
#define PORT_INIT_BIG_CHEST_OBJECT(index) PORT_CALL_OBJECT_BANK4(bigChestInit(index))
#define PORT_UPDATE_BIG_CHEST_OBJECT(index) PORT_CALL_OBJECT_BANK4(bigChestUpdate(index))
#define PORT_FLAG_SPRITE_1 FLAG_SPRITE_1
#define PORT_FLAG_SPRITE_2 FLAG_SPRITE_2
#define PORT_FLAG_SPRITE_3 FLAG_SPRITE_3
#define PORT_FLAG_OAM_PROPS 0x32u
#define PORT_FLAG_POST_INIT(obj, index) do { (void)(obj); (void)(index); } while (0)
#define PORT_INIT_MONUMENT_OBJECT(index) PORT_CALL_OBJECT_BANK4(monumentInit(index))
#define PORT_UPDATE_MONUMENT_OBJECT(index) PORT_CALL_OBJECT_BANK4(monumentUpdate(index))
#define PORT_UPDATE_MONUMENT_OBJECT_LOCAL(index) monumentUpdate(index)
#define PORT_BUILD_MONUMENT_RUNTIME(index) port_buildMonument(index)
#define PORT_BIG_CHEST_POST_INIT(obj, index) do { (void)(obj); (void)(index); } while (0)
#define PORT_DOUBLE_DASH_ORB_POST_INIT(obj, index) do { (void)(obj); (void)(index); } while (0)
#define PORT_COLLAPSE_TILE_MARK_DIRTY(obj) do { (obj)->flags |= OBJ_FLAG_DIRTY; } while (0)
#define PORT_STRAWBERRY_COLLECT_FIRST(obj) do { \
    GLOBAL_ActiveLevel.textFlashActive = true; \
    GLOBAL_ActiveLevel.swapActivePalette = true; \
} while (0)
#define PORT_STRAWBERRY_COLLECT_BEGIN(obj, remainderX, remainderY) do { \
    (obj)->data.strawberry.bgTextX = (uint8_t)(obj)->pos.x; \
    (obj)->data.strawberry.bgTextY = (uint8_t)(obj)->pos.y; \
    GLOBAL_ActiveLevel.textScrollActive = true; \
    GLOBAL_ActiveLevel.textScrollOffsetX = (uint8_t)(8u - (((uint8_t)(remainderX) * 2u) % 8u)); \
    GLOBAL_ActiveLevel.textScrollOffsetY = (uint8_t)(8u - (((uint8_t)(remainderY) * 2u) % 8u)); \
} while (0)
#define PORT_STRAWBERRY_COLLECT_STEP(obj) do { \
    if (((obj)->data.strawberry.frameCount % 4u) == 0u) { \
        if (GLOBAL_ActiveLevel.textScrollActive && GLOBAL_ActiveLevel.textScrollOffsetY < 0xFFu) { \
            GLOBAL_ActiveLevel.textScrollOffsetY += 1; \
        } \
        if ((obj)->data.strawberry.bgTextY > 0u) { \
            (obj)->data.strawberry.bgTextY--; \
        } \
        (obj)->pos.y = (obj)->data.strawberry.bgTextY; \
    } \
} while (0)
#define PORT_STRAWBERRY_COLLECT_FINISH(obj) do { \
    (void)(obj); \
    GLOBAL_ActiveLevel.textFlashActive = false; \
    GLOBAL_ActiveLevel.swapActivePalette = true; \
    GLOBAL_ActiveLevel.textScrollActive = false; \
    GLOBAL_ActiveLevel.textScrollOffsetX = 0; \
    GLOBAL_ActiveLevel.textScrollOffsetY = 0; \
} while (0)
#define PORT_BREAKABLE_WALL_SPAWN_SMOKE(x, y) do { initObject(OBJ_SMOKE, (x), (y)); } while (0)
#define PORT_BIG_CHEST_SPAWN_SMOKE(x, y) do { initObject(OBJ_SMOKE, (x), (y)); } while (0)
#define PORT_BIG_CHEST_OPEN_FINISH(obj) do { \
    GLOBAL_ActiveLevel.swapCloudPal = true; \
    initObject(OBJ_DOUBLE_JUMP_ORB, (obj)->pos.x + 4, (obj)->pos.y + 4); \
} while (0)
#define PORT_FLYING_BERRY_STEP(obj) do { \
    int16_t moveY; \
    (obj)->data.flyingBerry.remY += (obj)->data.flyingBerry.speedY; \
    moveY = (int16_t)(((obj)->data.flyingBerry.remY + 32768) >> 16); \
    (obj)->data.flyingBerry.remY -= INT_TO_FIXED(moveY); \
    (obj)->pos.y += moveY; \
    if ((obj)->data.flyingBerry.speedY > -0x00038000) { \
        (obj)->data.flyingBerry.speedY -= 0x00004000; \
        if ((obj)->data.flyingBerry.speedY < -0x00038000) { \
            (obj)->data.flyingBerry.speedY = -0x00038000; \
        } \
    } \
} while (0)

#endif // PORT_CONFIG_FULL_GAME_H
