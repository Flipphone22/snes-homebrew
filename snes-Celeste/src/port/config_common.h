#ifndef PORT_CONFIG_COMMON_H
#define PORT_CONFIG_COMMON_H

// The puff of smoke where the player lands after hopping into a level.
#ifndef PORT_SPAWN_LANDING_PUFF
#define PORT_SPAWN_LANDING_PUFF(x, y) initObject(OBJ_SMOKE, (x), (y))
#endif

// Settings shared by every console except the SNES and NES.
// These ports use common.c, which redraws every sprite from the object list,
// so the per-object drawing hooks below do nothing.

#include "config_full_game.h"

#define PORT_GAMEPLAY_ENABLE_SPRITE_REFRESH 0
#define PORT_OBJECT_ENABLE_DECOR 0 // trees and flowers are part of the room's map
#define PORT_ROOM_TITLE_OWN_BUFFERS 1 // the flag's text is drawn later, so the room title keeps its own
#define PORT_OBJECTS_DRAWN_BY_PORT 1  // objects only need their update
#define PORT_FAST_PLATFORM_CHECK 1    // the moving-platform check in bytes
#define PORT_GAMEPLAY_CATCH_UP 1      // after a slow game tick the next may come early
#define port_getInputLo() 0u          // the SNES's A, X, L and R, which these consoles do without

// Text is placed in half-tile steps: 4 pixels across, 8 pixels down.
#define PORT_MONUMENT_TEXT_X 16u
#define PORT_MONUMENT_TEXT_LINE_SPACING 8u
#define PORT_MONUMENT_TEXT_CHAR_ADVANCE 4u

#define port_buildUnused(index) (GLOBAL_OBJList[index].flags = 0)
#define port_buildSmoke(index) ((void)0)
#define port_buildBreakableWall(index) ((void)0)
#define port_buildBalloon(index) ((void)0)
#define port_buildMonument(index) ((void)0)
#define port_buildChest(index) ((void)0)
#define port_buildBigChest(index) ((void)0)
#define port_buildFlag(index) ((void)0)
#define port_buildKey(index) ((void)0)
#define port_buildSpring(index) ((void)0)
#define port_buildCollapseTile(index) ((void)0)
#define port_buildStrawberry(index) ((void)0)
#define port_buildPlatMov(index) ((void)0)
#define port_buildFlyingBerry(index) ((void)0)
#define port_buildDoubleDashOrb(index) ((void)0)
#define port_buildStaticDecor(index) ((void)0)
#define port_beginSpriteBuild(player) ((void)0)
#define port_finishSpriteBuild() ((void)0)
#define port_updatePlayerSprite(player) ((void)0)
#define port_resetSprites() ((void)0)
#define port_initSpringSpriteSlots(obj, index) ((void)0)
#define port_initStrawberrySpriteSlots(obj, index) ((void)0)
#define port_initRoomRuntimeObjects() ((void)0)
#define port_restoreRoomRuntimeObjectsForSpriteRebuild() ((void)0)
#define port_updateRoomRuntimeObjects() ((void)0)
#define port_roomTitleDemoteSprites() ((void)0)
#define port_drainFlagOverlayPreRender() ((void)0)
#define port_drainBg1TextDma() ((void)0)
#define port_onBigChestOpenStart() ((void)0)
#define port_shouldUpdateObject(eType, frameCount) (true)
#define port_onObjectUpdateSkipped(obj) ((void)0)
#define port_collapseTileFrame(baseTile, frameOffset) ((uint8_t)((baseTile) + 2u * (frameOffset)))
#define port_initCollapseTileNametable(index) port_updateCollapseTileNametable(index)
#define port_gameplayEnabled() (true)
#define port_idle() ((void)0)
#define port_isDisplayEnablePending() (false)

// The game logic is not banked on these consoles, so bank calls are plain calls.
#define PORT_FUNC_NES6_SNES1
#define PORT_FUNC_NES6_SNES2
#define PORT_FUNC_NES6_SNES3
#define PORT_FUNC_NES6_SNES4
#define PORT_FUNC_STRAWBERRY_UPDATE
#define PORT_FUNC_COLLECT_FRUIT
#define PORT_FUNC_MONUMENT
#define PORT_FUNC_FLAG
#define PORT_FUNC_NES6

#define PORT_DATA_NES6_SNES0
#define PORT_DATA_STRAWBERRY_UPDATE

#define PORT_CALL_DIRECT(call) do { call; } while (0)
#define PORT_CALL_PLAYER_BANK(call) PORT_CALL_DIRECT(call)
#define PORT_CALL_OBJECT_BANK2(call) PORT_CALL_DIRECT(call)
#define PORT_CALL_OBJECT_BANK3(call) PORT_CALL_DIRECT(call)
#define PORT_CALL_OBJECT_BANK4(call) PORT_CALL_DIRECT(call)
#define PORT_CALL_BANK4(call) PORT_CALL_DIRECT(call)
#define PORT_CALL_BANK5(call) PORT_CALL_DIRECT(call)
#define PORT_CALL_BANK7(call) PORT_CALL_DIRECT(call)
#define PORT_CALL_PLAYER_HAIR(call) PORT_CALL_DIRECT(call)
#define PORT_CALL_TEXT_OVERLAYS(call) PORT_CALL_DIRECT(call)
#define PORT_CALL_ROOM_RUNTIME_OBJECTS() ((void)0)
#define PORT_ENTER_OBJECT_BANKS() ((void)0)
#define PORT_LEAVE_OBJECT_BANKS() ((void)0)

#define PORT_INIT_FLAG_OBJECT(index) flagInit(index)
#define PORT_UPDATE_FLAG_OBJECT(index) flagUpdate(index)
#define PORT_COLLECT_CURRENT_ROOM_FRUIT() collectCurrentRoomFruit()
#define PORT_UPDATE_PLAYER_HAIR_ON_LOAD(player) port_updatePlayerHair(player)
#define PORT_RESET_PLAYER_HAIR_ON_INIT(player) port_resetPlayerHair(player)

#endif // PORT_CONFIG_COMMON_H
