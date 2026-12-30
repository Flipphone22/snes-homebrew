/* Script/input behavior from pinned GBA pause.c; native presentation separate. */
#include "common.h"
#include "audio.h"
#include "entity.h"
#include "gamemode.h"
#include "hud.h"
#include "joy.h"
#include "player.h"
#include "sheet.h"
#include "stage.h"
#include "system.h"
#include "tables.h"
#include "tsc.h"
#include "weapon.h"
#include "window.h"
#include "pause.h"
#include "native_inventory.h"
#include "native_dialogue.h"
int8_t selectedItem;
void itemcursor_move(int8_t oldindex,int8_t index) {
    (void)oldindex;(void)index;cs_dialog_map_changed();cs_dialog_layout_wait();
}
void draw_itemmenu(uint8_t resetCursor) {
    cs_inventory_begin_transition();
    if(!cs_inventory_active)cs_inventory_prepare_window();
    cs_inventory_active=1;
    if(resetCursor)selectedItem=-6+currentWeapon;
    window_open(FALSE);
    itemcursor_move(0,selectedItem);
    if(selectedItem<0)tsc_call_event(1000+playerWeapon[selectedItem+6].type);
    else tsc_call_event(5000+playerInventory[selectedItem]);
    tsc_update();
    cs_inventory_draw();window_update();
    cs_inventory_finish_transition();
}
uint8_t update_pause(void) {
    if(joy_pressed(btn[cfg_btn_pause])||joy_pressed(btn[cfg_btn_shoot])||
       (selectedItem<0&&joy_pressed(btn[cfg_btn_jump]))) {
        cs_inventory_begin_transition();
        tscState=TSC_IDLE;
        if(selectedItem<0&&joy_pressed(btn[cfg_btn_jump])&&playerWeapon[selectedItem+6].type) {
            currentWeapon=selectedItem+6;sound_play(SND_SWITCH_WEAPON,5);
            sheets_load_weapon(&playerWeapon[currentWeapon]);
        }
        cs_inventory_active=0;selectedItem=0;paused=FALSE;
        tsc_load_stage(stageID);player_unpause();gameFrozen=FALSE;controlsLocked=FALSE;
        window_close();hud_show();hud_force_redraw();
        player_draw();entities_draw();hud_update();
        window_update();cs_inventory_finish_transition();
        return FALSE;
    } else {
        // Every cursor move and item selection runs a script
        // Weapons are 1000 + ID
        // Items are 5000 + ID
        // Item descriptions are 6000 + ID
        if(tscState) {
            if(selectedItem >= 0) { // Item
                uint8_t overid = playerInventory[selectedItem];
                tsc_update();
                // Item was comsumed, have to adjust the icons
                if(playerInventory[selectedItem] != overid) {
                    draw_itemmenu(FALSE);
                }
            } else { // Weapon
                tsc_update();
            }
        } else if(joy_pressed(btn[cfg_btn_jump])) {
            if (selectedItem >= 0) { // Item
                if (playerInventory[selectedItem] > 0) {
                    tsc_call_event(6000 + playerInventory[selectedItem]);
                }
            }
        }
        if(!tscState && lastRunEvent != 6015 && lastRunEvent != 6018 && lastRunEvent != 6023
           && lastRunEvent != 6026 && lastRunEvent != 6038) {
            if (joy_pressed(BUTTON_LEFT)) {
                int8_t newsel = selectedItem % 6 != 0 ? selectedItem - 1 : selectedItem + 5;
                if (newsel == -1) newsel = -2;
                itemcursor_move(selectedItem, newsel);
                sound_play(SND_MENU_MOVE, 5);
                selectedItem = newsel;
                if (selectedItem >= 0) { // Item
                    tsc_call_event(5000 + playerInventory[selectedItem]);
                } else { // Weapon
                    tsc_call_event(1000 + playerWeapon[selectedItem + 6].type);
                }
            } else if (joy_pressed(BUTTON_UP)) {
                int8_t newsel = selectedItem >= 0 ? selectedItem - 6 : selectedItem + 24;
                if (newsel == -1) newsel = -2;
                itemcursor_move(selectedItem, newsel);
                sound_play(SND_MENU_MOVE, 5);
                selectedItem = newsel;
                if (selectedItem >= 0) { // Item
                    tsc_call_event(5000 + playerInventory[selectedItem]);
                } else { // Weapon
                    tsc_call_event(1000 + playerWeapon[selectedItem + 6].type);
                }
            } else if (joy_pressed(BUTTON_RIGHT)) {
                int8_t newsel = selectedItem % 6 != 5 ? selectedItem + 1 : selectedItem - 5;
                if (newsel == -1) newsel = -6;
                itemcursor_move(selectedItem, newsel);
                sound_play(SND_MENU_MOVE, 5);
                selectedItem = newsel;
                if (selectedItem >= 0) { // Item
                    tsc_call_event(5000 + playerInventory[selectedItem]);
                } else { // Weapon
                    tsc_call_event(1000 + playerWeapon[selectedItem + 6].type);
                }
            } else if (joy_pressed(BUTTON_DOWN)) {
                int8_t newsel = selectedItem < MAX_ITEMS - 6 ? selectedItem + 6 : selectedItem - 24;
                if (newsel == -1) newsel = -2;
                itemcursor_move(selectedItem, newsel);
                sound_play(SND_MENU_MOVE, 5);
                selectedItem = newsel;
                if (selectedItem >= 0) { // Item
                    tsc_call_event(5000 + playerInventory[selectedItem]);
                } else { // Weapon
                    tsc_call_event(1000 + playerWeapon[selectedItem + 6].type);
                }
            }
        }


        cs_inventory_draw();window_update();
    }
    return TRUE;
}
