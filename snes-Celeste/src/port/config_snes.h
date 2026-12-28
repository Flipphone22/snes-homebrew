#ifndef PORT_CONFIG_SNES_H
#define PORT_CONFIG_SNES_H

// SNES: the full game, plus which bank holds each function.

#include <inttypes.h>
#include <STDIO.H>
#include <STRING.H>
#include <STDARG.h>
#include <limits.h>

#include "../../shared/src/snes_regs_xc.h"
#include "../../shared/src/initsnes.h"

#include "config_full_game.h"

#define PORT_GAMEPLAY_ENABLE_SPRITE_REFRESH 1
#define PORT_OBJECT_ENABLE_DECOR 1
#define PORT_ROOM_TITLE_OWN_BUFFERS 0
#define PORT_OBJECTS_DRAWN_BY_PORT 0
#define PORT_FAST_PLATFORM_CHECK 0
#define PORT_GAMEPLAY_CATCH_UP 0
#define PORT_MONUMENT_TEXT_X 8u
#define PORT_MONUMENT_TEXT_Y 80u
#define PORT_MONUMENT_TEXT_LINE_SPACING 8u
#define PORT_MONUMENT_TEXT_CHAR_ADVANCE 5u

#define PORT_FUNC_NES6_SNES1 PORT_FUNC_BANK1
#define PORT_FUNC_NES6_SNES2 PORT_FUNC_BANK2
#define PORT_FUNC_NES6_SNES3 PORT_FUNC_BANK3
#define PORT_FUNC_NES6_SNES4 PORT_FUNC_BANK4
#define PORT_FUNC_STRAWBERRY_UPDATE PORT_FUNC_BANK3
#define PORT_FUNC_COLLECT_FRUIT
#define PORT_FUNC_HAIR PORT_FUNC_BANK1
#define PORT_FUNC_MONUMENT PORT_FUNC_BANK4
#define PORT_FUNC_FLAG PORT_FUNC_BANK4
#define PORT_FUNC_NES6

#define PORT_DATA_NES6_SNES0 PORT_DATA_BANK0
#define PORT_DATA_STRAWBERRY_UPDATE PORT_DATA_BANK3
#define PORT_CALL_PLAYER_BANK(call) do { port_prg_bank_enter(1); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_OBJECT_BANK2(call) do { port_prg_bank_enter(2); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_OBJECT_BANK3(call) do { port_prg_bank_enter(3); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_OBJECT_BANK4(call) do { port_prg_bank_enter(4); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_FLAG_OBJECT(call) PORT_CALL_OBJECT_BANK4(call)
#define PORT_INIT_FLAG_OBJECT(index) PORT_CALL_FLAG_OBJECT(flagInit(index))
#define PORT_UPDATE_FLAG_OBJECT(index) flagUpdate(index)
#define PORT_CALL_STRAWBERRY_UPDATE(call) PORT_CALL_OBJECT_BANK3(call)
#define PORT_COLLECT_CURRENT_ROOM_FRUIT() collectCurrentRoomFruit()
#define PORT_CALL_PLAYER_HAIR(call) PORT_CALL_BANK1(call)
#define PORT_UPDATE_PLAYER_HAIR_ON_LOAD(player) PORT_CALL_PLAYER_HAIR(port_updatePlayerHair(player))
#define PORT_RESET_PLAYER_HAIR_ON_INIT(player) PORT_CALL_PLAYER_HAIR(port_resetPlayerHair(player))
#define PORT_ENTER_OBJECT_BANKS() do { } while (0)
#define PORT_LEAVE_OBJECT_BANKS() do { } while (0)
#define PORT_CALL_BANK1(call) do { port_prg_bank_enter(1); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_BANK2(call) do { port_prg_bank_enter(2); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_BANK3(call) do { port_prg_bank_enter(3); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_BANK4(call) do { port_prg_bank_enter(4); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_BANK5(call) do { port_prg_bank_enter(5); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_BANK7(call) do { port_prg_bank_enter(7); call; port_prg_bank_leave(); } while (0)
#define PORT_CALL_TEXT_OVERLAYS(call) do { call; } while (0)
#define PORT_CALL_ROOM_RUNTIME_OBJECTS() port_updateRoomRuntimeObjects()

#endif // PORT_CONFIG_SNES_H
