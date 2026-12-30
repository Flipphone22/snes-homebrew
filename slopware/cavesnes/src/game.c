#ifdef CS_NATIVE65816
#include "native_present.h"
#include "native_dialogue.h"
#include "native_sprite_scene.h"
#include "native_fade.h"
#include "native_flash.h"
#include "native_core.h"
#include "native_credits.h"
#endif
#include "common.h"
#include "snes_video.h"
#include "native_background.h"
#include "native_current.h"
#include "native_water.h"
#include "snes_regs_xc.h"

#include "audio.h"
#include "camera.h"
//#include "dma.h"
#include "effect.h"
#include "entity.h"
//#include "error.h"
#include "hud.h"
#include "joy.h"
#include "pause.h"
#include "player.h"
//#include "resources.h"
#include "sheet.h"
#include "stage.h"
//#include "string.h"
#include "system.h"
#include "tables.h"
//#include "tools.h"
#include "tsc.h"
#include "vdp.h"
#include "weapon.h"
#include "window.h"
//#include "xgm.h"
//
#include "gamemode.h"

//#include "gba.h"

// z80_request and z80_release are defined in common.h
uint8_t gamemode = 0;
uint8_t paused = 0;
uint8_t gameFrozen = 0;

// On PAL the screen height is 16 pixels more, so these can't be constants
//uint8_t SCREEN_HALF_H = 0;
uint8_t FPS = 0;

// Initializes or re-initializes the game after "try again"
//void game_reset(uint8_t load);
// Tracks how many times your game loop has finished
u16 frames_drawn = 0; 

// The calculated FPS to display
u16 current_fps = 0; 

// Tracks the last time (in VBlanks) we updated the FPS
u32 next_fps_check = 0; 

// PVSnesLib global variable that ticks every VBlank
void game_reset(uint8_t load) {
    /* The player and script state must reset on retries as well as boot. */
    player_init();
    camera_init();
    tsc_init();
#ifdef CS_NATIVE65816
    if(load)cs_fade_cancel();
#endif
    gameFrozen=FALSE;
    stageBackground=255;
    if(load>=4) system_load_levelselect(load-4);
    else if(load) system_load(sram_file);
    else system_new();
    hud_create();
}
#include "snesmod.h"
#include "audio_data.h"
u8 pal_mode = 1;
// joytype is defined in joy.c, declared in joy.h
#ifdef CS_DEBUG_ROOM_SELECT
u8 stage_no = STAGE_START_POINT;
#endif
u8 music = 0;
u8 old_music = 255;



//#include "res/soundbank.h"

// Extern declarations matching the provided ASM file
extern unsigned char soundbank_Access;
extern unsigned char soundbank_Balcony;
extern unsigned char soundbank_BalrogTheme;
extern unsigned char soundbank_BreakDown;
extern unsigned char soundbank_CaveStory;
extern unsigned char soundbank_Cemetery;
extern unsigned char soundbank_Charge;
extern unsigned char soundbank_EyesofFlame;
extern unsigned char soundbank_Gameover;
extern unsigned char soundbank_Geothermal;
extern unsigned char soundbank_Gestation;
extern unsigned char soundbank_GetHeartTank;
extern unsigned char soundbank_GotItem;
extern unsigned char soundbank_Gravity;
extern unsigned char soundbank_HeroEnd;
extern unsigned char soundbank_Jenka1;
extern unsigned char soundbank_Jenka2;
extern unsigned char soundbank_LabyrinthFight;
extern unsigned char soundbank_LastBattle;
extern unsigned char soundbank_LastCave;
extern unsigned char soundbank_LivingWaterway;
extern unsigned char soundbank_Meltdown2;
extern unsigned char soundbank_MimigaTown;
extern unsigned char soundbank_MischievousRobot;
extern unsigned char soundbank_Moonsong;
extern unsigned char soundbank_OntoGrasstown;
extern unsigned char soundbank_Oppression;
extern unsigned char soundbank_Plant;
extern unsigned char soundbank_Pulse;
extern unsigned char soundbank_Quiet;
extern unsigned char soundbank_Run;
extern unsigned char soundbank_RunningHell;
extern unsigned char soundbank_Safety;
extern unsigned char soundbank_ScorchingBack;
extern unsigned char soundbank_SealChamber;
extern unsigned char soundbank_TheWayBackHome;
extern unsigned char soundbank_Toroko;
extern unsigned char soundbank_Tyrant;
extern unsigned char soundbank_Victory;
extern unsigned char soundbank_White;
extern unsigned char soundbank_Zombie;

inline void play_music_track(uint8_t id) {
    switch (id) {
        case MOD_MISCHIEVOUS_ROBOT:  spcSetBank(&soundbank_MischievousRobot); break;
        case MOD_SAFETY:             spcSetBank(&soundbank_Safety); break;
        case MOD_GAMEOVER:           spcSetBank(&soundbank_Gameover); break;
        case MOD_GRAVITY:            spcSetBank(&soundbank_Gravity); break;
        case MOD_ON_TO_GRASSTOWN:    spcSetBank(&soundbank_OntoGrasstown); break;
        case MOD_MELTDOWN_2:         spcSetBank(&soundbank_Meltdown2); break;
        case MOD_EYES_OF_FLAME:      spcSetBank(&soundbank_EyesofFlame); break;
        case MOD_GESTATIONA:         spcSetBank(&soundbank_Gestation); break;
        case MOD_MIMIGA_TOWN:        spcSetBank(&soundbank_MimigaTown); break;
        case MOD_GOT_ITEM:           spcSetBank(&soundbank_GotItem); break;
        case MOD_BALROG:             spcSetBank(&soundbank_BalrogTheme); break;
        case MOD_CEMETERY:           spcSetBank(&soundbank_Cemetery); break;
        case MOD_PLANT:              spcSetBank(&soundbank_Plant); break;
        case MOD_PULSE:              spcSetBank(&soundbank_Pulse); break;
        case MOD_VICTORY:            spcSetBank(&soundbank_Victory); break;
        case MOD_GET_HEART_TANK:     spcSetBank(&soundbank_GetHeartTank); break;
        case MOD_TYRANT:             spcSetBank(&soundbank_Tyrant); break;
        case MOD_RUN:                spcSetBank(&soundbank_Run); break;
        case MOD_JENKA_1:            spcSetBank(&soundbank_Jenka1); break;
        case MOD_LABYRINTH_FIGHT:    spcSetBank(&soundbank_LabyrinthFight); break;
        case MOD_ACCESS:             spcSetBank(&soundbank_Access); break;
        case MOD_OPPRESSION:         spcSetBank(&soundbank_Oppression); break;
        case MOD_GEOTHERMAL:         spcSetBank(&soundbank_Geothermal); break;
        case MOD_CAVE_STORY:         spcSetBank(&soundbank_CaveStory); break;
        case MOD_MOONSONG:           spcSetBank(&soundbank_Moonsong); break;
        case MOD_HEROS_END:          spcSetBank(&soundbank_HeroEnd); break;
        case MOD_SCORCHING_BACK:     spcSetBank(&soundbank_ScorchingBack); break;
        case MOD_QUIET:              spcSetBank(&soundbank_Quiet); break;
        case MOD_LAST_CAVE:          spcSetBank(&soundbank_LastCave); break;
        case MOD_BALCONY:            spcSetBank(&soundbank_Balcony); break;
        case MOD_CHARGE:             spcSetBank(&soundbank_Charge); break;
        case MOD_LAST_BATTLE:        spcSetBank(&soundbank_LastBattle); break;
        case MOD_THE_WAY_BACK_HOME:  spcSetBank(&soundbank_TheWayBackHome); break;
        case MOD_ZOMBIE:             spcSetBank(&soundbank_Zombie); break;
        case MOD_BREAK_DOWN:         spcSetBank(&soundbank_BreakDown); break;
        case MOD_RUNNING_HELL:       spcSetBank(&soundbank_RunningHell); break;
        case MOD_JENKA_2:            spcSetBank(&soundbank_Jenka2); break;
        case MOD_LIVING_WATERWAY:    spcSetBank(&soundbank_LivingWaterway); break;
        case MOD_SEAL_CHAMBER:       spcSetBank(&soundbank_SealChamber); break;
        case MOD_TOROKOS_THEME:      spcSetBank(&soundbank_Toroko); break;
        case MOD_WHITE:              spcSetBank(&soundbank_White); break;
        
        // The following tracks were in song_info_xm but not in the ASM file:
        // case MOD_PIER_WALK:       spcSetBank(&soundbank_PierWalk); break;
        // case MOD_PEOPLE_OF_THE_ROOT: spcSetBank(&soundbank_PeopleOfTheRoot); break;
        // case MOD_WIND_FORTRESS:   spcSetBank(&soundbank_WindFortress); break;
        
        default: return;
    }

    // Since each soundbank contains exactly one module, 
    // the index within the bank is always 0.
    spcLoad(0);
    spcPlay(0);
    spcSetModuleVolume(100);
}

void play_music_track2(MusicId id) {
	play_music_track(id);
}
void game_main(uint8_t load) {


	joy_init();

	gamemode = GM_GAME;
	
	// Enable NMI (VBlank) interrupts so vdp_vsync() works
	// Bit 7 (0x80) enables NMI interrupts
#ifdef CS_POLLING
    REG_NMITIMEN = 0x01; /* automatic joypad sampling, no interrupts */
#else
	REG_NMITIMEN = 0x81;
#endif

	//vdp_colors(0, PAL_FadeOut, 64);
	//vdp_color(15, 0x000);
	// This is the SGDK font with a blue background for the message window
	if(cfg_language != LANG_JA) {
        disable_ints;
        z80_request();
		//vdp_font_load(TS_MsgFont.tiles);
        z80_release();
        enable_ints;
	}
	effects_init();
	game_reset(load);
	vdp_set_window(0, 0);
	// Load game doesn't run a script that fades in and shows the HUD, so do it manually
	if(load) {
		hud_show();
		stage_setup_palettes();
		//vdp_fade(PAL_FadeOut, NULL, 4, TRUE);
	}
	paused = FALSE;
	while(TRUE) {
#ifdef CS_NATIVE65816
        cs_fade_update();
        cs_flash_update();
#endif
		//PF_BGCOLOR(0x000);

		if(paused) {
            //PF_BGCOLOR(0x0E0);
			paused = update_pause();
		} else {
            if(joy_pressed(btn[cfg_btn_pause])&&!tscState) {
#ifdef CS_NATIVE65816
                cs_present_finish();
#endif
                paused=TRUE;tsc_load_stage(ID_ARMSITEM);draw_itemmenu(TRUE);
            } else if(joy_pressed(btn[cfg_btn_map]) && joytype == JOY_TYPE_PAD6
					&& !tscState && (playerEquipment & EQUIP_MAPSYSTEM)) {
				// Shorthand to open map system
#ifdef CS_NATIVE65816
                cs_present_finish();
#endif
                do_map();
			} else {
				// HUD on top
                //PF_BGCOLOR(0x00E);
#ifdef CS_NATIVE65816
                if(cs_fade_mode!=2)
#endif
				hud_update();
				CS_PRESENT_POLL();
				// Boss health, camera
                //PF_BGCOLOR(0x0EE);
				if(!gameFrozen
#ifdef CS_NATIVE65816
                    &&cs_fade_mode!=2
#endif
                ) {
					if(showingBossHealth) tsc_update_boss_health();
					camera_update();
					//iprintf("\x1b[1;1HX:%08llX Y:%08llX\nSX:%04d SY:%04d", 	(unsigned int32_t)camera.x, (unsigned int32_t)camera.y, (int)camera.x_shifted, (int)camera.y_shifted);
				}
#ifdef CS_NATIVE65816
                CS_PRESENT_POLL();
                if(!tsc_waiting())cs_present_finish();
#endif
				// Run the next set of commands in a script if it is running
                //PF_BGCOLOR(0x0E0);
				uint8_t rtn = tsc_update();
				// Nonzero return values exit the game, or switch to the ending sequence
				if(rtn > 0) {
					if(rtn == 1) { // Return to title screen
                        /* Return to the caller; the inherited reset macro is
                         * empty and would continue past the ESC bytecode. */
                        return;
					} else if(rtn == 2) {
						//vdp_colors(0, PAL_FadeOut, 64);
                        vdp_set_display(FALSE);
						vdp_color(15, 0x000);
						stageBackground = 255; // Force background redraw
						game_reset(TRUE); // Reload save
						hud_show();
						playerIFrames = 0;
						stage_setup_palettes();
						vdp_fade(NULL, NULL, 4, TRUE);
						continue;
					} else if(rtn == 3) {
						//vdp_colors(0, PAL_FadeOut, 64);
                        vdp_set_display(FALSE);
						vdp_color(15, 0x000);
						game_reset(FALSE); // Start from beginning
						continue;
					} else { // End credits
#ifdef CS_NATIVE65816
                        credits_main();return;
#endif
						break;
					}
				}
                //PF_BGCOLOR(0xEE0);
				window_update();
				CS_PRESENT_POLL();
				// Handle controller locking
				uint16_t lockstate = joystate, oldlockstate = oldstate;
				if(controlsLocked) joystate = oldstate = 0;
				// Don't update this stuff if a script is using <PRI
                //PF_BGCOLOR(0xE00);
#ifdef CS_NATIVE65816
                if(cs_fade_mode!=2)
#endif
				effects_update();
                //PF_BGCOLOR(0xE0E);
#ifdef CS_NATIVE65816
                CS_PRESENT_POLL();
#endif
#ifdef CS_NATIVE65816
                if(cs_fade_mode==2) {
                    player_draw();
                    if(cs_fade_advanced)entities_update(TRUE);else entities_draw();
                }else
#endif
				if(!gameFrozen) {
					//GBATODO
					player_update();
#ifdef CS_NATIVE65816
                    CS_PRESENT_POLL();
#endif
					entities_update(TRUE);
					//entities_draw();
				} else {
					player_draw();
					entities_draw();
				}
				// Restore controller locking if it was locked
				joystate = lockstate;
				oldstate = oldlockstate;

				//stage_draw_background();
			}
		}
		//PF_BGCOLOR(0xEEE);
		//system_update();
#ifdef CS_NATIVE65816
        song_fade_update();
#endif
		//ready = TRUE;
		//PF_BGCOLOR(0x000);
#ifdef CS_NATIVE65816
#ifndef CS_NATIVE_ASM_HOTSPOTS /* else prepare itself waits, as late as it can */
        cs_native_sprite_wait_presented(); /* prepare rewrites the waiting frame's buffers */
#endif
        cs_native_sprite_prepare();
        cs_native_sprite_wait_presented(); /* if prepare had nothing to do */
#endif
		spcProcess();

   // REG_CGADD = 0;
   // REG_CGDATA = 0x00;
    //REG_CGDATA = 0x00;
		//consoleClear();

#ifdef CS_NATIVE65816
        /* A late frame waits for its VBlank while the next update runs. */
        uint8_t overlap=cs_present_defer();
        if(!overlap) {
#endif
		stage_map_prepare();
#ifdef CS_NATIVE65816
		if(!cs_present_blank_usable())
#endif
		vdp_vsync();
#ifdef CS_NATIVE65816
        if(cs_core_upload_pending)cs_core_upload();
#endif
        /* Present ready scenes first. Small glyph uploads can then become
         * ready and commit in this same blank, with the usual final guard.
         * Only retry a resident scene: never spend a second OBJ-row budget. */
#ifdef CS_NATIVE65816
		oamUpdate();
		consoleVblank();
        if(cs_native_sprite_phase==CS_SCENE_PENDING&&
           cs_native_sprite_row_head==cs_native_sprite_row_count)oamUpdate();
#else
        consoleVblank();oamUpdate();stage_update();
#endif
		cs_background_vblank();
		cs_water_vblank();
		cs_current_vblank();
#ifdef CS_NATIVE65816
        /* The scroll registers: before the map, which takes the time that is left. */
        if(cs_fade_mode!=2||cs_fade_advanced)stage_update();
#endif
		stage_upload_map();
#ifdef CS_NATIVE65816
        /* Retain the logical GBA tick while a coherent boss frame is staged.
           Audio remains serviced on every physical field of this handoff. */
        while(cs_core_waiting()){
            ++cs_core_waits;cs_core_service();spcProcess();
            stage_map_prepare();
            vdp_vsync();if(cs_core_upload_pending)cs_core_upload();oamUpdate();consoleVblank();
            if(cs_native_sprite_phase==CS_SCENE_PENDING&&cs_native_sprite_row_head==cs_native_sprite_row_count)oamUpdate();
            cs_background_vblank();cs_water_vblank();cs_current_vblank();stage_upload_map();
        }
        cs_present_done();
        }
#endif


		//consoleDrawText(5, 14, "the biggest TEST");

		manual_oam_clear();

	//REG_CGADD = 0; // Palette Index 0
    //REG_CGDATA = 0xff; // Pure Green (5-bit BGR: 00000 01111 00000)
    //REG_CGDATA = 0x00;


		extern u8 id;
		id = 1;
		// Map buffer is updated by stage_draw_screen() when needed, no need to copy every frame
		//camera_execute_dma();

        //dmaCopyVram(map_buffer_bg2, 0x7000, 2048);

    	// 3. Increment our counter because we successfully finished one frame
    	frames_drawn++;

    	// 4. Check if 60 VBlanks (approx 1 second for NTSC) have passed
    	// Use 50 instead of 60 if you are compiling for PAL
    	uint16_t snes_vblank_count = vdp_get_vblank();
    	if (snes_vblank_count >= next_fps_check) {
    	    // Save the result
    	    current_fps = frames_drawn;
	
    	    // Reset the counter
    	    frames_drawn = 0;
	
    	    // Set the next check time to 1 second (60 ticks) in the future
    	    next_fps_check = snes_vblank_count + 60;
	
    	    // Optional: Update text on screen (requires consoleInitText to be set up)
    	    iprintf("FPS: %d \n", current_fps);
    	}

		stage_show();
		joy_update();
		//PF_BGCOLOR(0x00E);

#ifdef CS_DEBUG_ROOM_SELECT
        u16 pad0 = padsCurrent(0);
        if(pad0 & KEY_L) {stage_no--; stage_load(stage_no);}
        if(pad0 & KEY_R) {stage_no++; stage_load(stage_no);}
#endif
		if(music != old_music) {
			old_music = music;
			 play_music_track(music); 
			}
		//aftervsync();
		
	}
}
