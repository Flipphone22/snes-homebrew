#ifdef CS_NATIVE65816
#include "native_sprite_scene.h"
#include "native_credits.h"
#endif
#include "common.h"
#include "native_fill.h"
#include <string.h>
#include "snes_limits.h"
#include "snes_video.h"
#include "native_background.h"
#include "native_core.h"
#include "native_current.h"
#include "native_breakable.h"
#include "native_water.h"
#include "native_fade.h"
#include "native_dialogue.h"

//#include "bank_data.h"
#include "camera.h"
//#include "dma.h"
#include "effect.h"
#include "entity.h"
//#include "error.h"
//#include "hud.h"
//#include "joy.h"
//#include "memory.h"
#include "npc.h"
#include "player.h"
//#include "resources.h"
//#include "sheet.h"
//#include "string.h"
#include "system.h"
#include "tables.h"
//#include "tools.h"
#include "tsc.h"
#include "vdp.h"
//#include "xgm.h"

#include "stage.h"

//#include "gba.h"
//#include "gba_video.h"

#include "bank_data.h"

// Could fit under the Oside map (192 tile gap)
#define TILE_MOONINDEX (TILE_TSINDEX + 32*8)
// Another tile gap, fits under both Almond and Cave
#define TILE_WATERINDEX (TILE_TSINDEX + 384)

// Index of background in db/back.c and the effect type
uint8_t stageBackground = 0xFF;

int16_t backScrollTable[32];
//uint8_t *stageBlocks = NULL;
uint16_t stageTable[240];
const uint8_t *stagePXA = NULL;
uint16_t stage_map_generation;

typedef struct {
	uint8_t index;
	uint8_t dir;
} Current;
Current currents[4];
uint8_t currentsCount = 0;
uint8_t currentsTimer = 0;

uint16_t stageWidth, stageHeight = 0;
// A multiplication lookup table for each row of stageBlocks
// Removes all mulu.w and __mulsi3 instructions in entity stage collision
// Copy of level layout data loaded into RAM
// This takes up extra space, but there are times where scripts make modifications to the
// level layout (allowing player to reach some areas) so it is necessary to do this
 uint8_t stagePXM[8];
 uint8_t stageBlocks[STAGE_BLOCK_CAPACITY + 8];
// Which tileset (db/tileset.c) is used by the current stage
 uint8_t stageTileset = 0;
// Prepares to draw off-screen tiles when stage_update() is later called
// Camera calls this each time it scrolls past 1 block length (16 pixels)
 int8_t morphingRow = 0, morphingColumn = 0;

 uint16_t backScrollTimer = 0;
 uint8_t stageBackgroundType = 0;

// Function declarations moved to stage.h - removed static to match header
void stage_draw_background();
static void stage_draw_moonback();

//#include "gba.h"

uint16_t stageID = 0;


// Define your map size (e.g., 64x32 tiles)
#define MAP_WIDTH 32
#define MAP_HEIGHT 32

// Shadow buffers in WRAM (RAM)
// 64 * 32 tiles = 2048 entries * 2 bytes = 4096 bytes per layer
uint16_t map_buffer_bg1[64 * MAP_HEIGHT];
uint16_t map_buffer_bg2[MAP_WIDTH * MAP_HEIGHT];
uint8_t cs_water_rows_valid; /* src/native_water.h */

// Helper to construct SNES tile entry
// Format: vhopppcc cccccccc
#define SNES_TILE_ENTRY(tile, palette, prio, hflip, vflip) \
    ((tile & 0x3FF) | ((palette & 7) << 10) | ((prio & 1) << 13) | ((hflip & 1) << 14) | ((vflip & 1) << 15))
#include "snes_regs_xc.h"
void loadStageBackground(int index) {
    if(index<0||index>=BACKGROUND_COUNT)return;
    if(!cs_background_load(index))return;
}
extern const unsigned char mariogfx[];
extern volatile uint8_t scr_txt_dirty;
uint8_t stage_dark;
void stage_load(uint16_t id) {
    if(id>=STAGE_COUNT) { cs_video_faults |= CS_VIDEO_STAGE; return; }
	iprintf("Loading stage %d\n", id);
	if(snes_display_enabled) vdp_vsync(); // the picture ends whole
	vdp_set_display(FALSE);
	bgSetMainScreen(0x17); // three backgrounds and the sprites
#ifdef CS_NATIVE65816
    if(cs_core_stage_end())stageBackground=255;
    cs_native_sprite_stage();
#endif
    stage_clear_map_buffers();
	//oldstate = 65535;
	// Prevents an issue where a column of the previous map would get drawn over the new one
	//DMA_clearQueue();
	stageID = id;
	// Clear out or deactivate stuff from the old stage
	effects_clear();
	entities_clear();
	if(stageTable) {
		//free(stageTable);
		//stageTable = NULL;
	}
	vdp_sprites_clear();
	//water_entity = NULL;
	//bossEntity = NULL;

	// Load the tileset
	if(stageTileset != stage_info[id].tileset) {
		stageTileset = stage_info[id].tileset;
        disable_ints;
        //z80_request();
		stage_load_tileset();
        //z80_release();
        enable_ints;
	}
	// Load sprite sheets
    disable_ints;
    //z80_request();
#ifdef CS_NATIVE65816
	sheets_load_stage(id, FALSE, TRUE);
#endif
	// Load backgrounds
	if(background_info[stage_info[id].background].type == 4 || stageBackground != stage_info[id].background) {
		stageBackground = stage_info[id].background;
		stageBackgroundType = background_info[stageBackground].type;
        if(stageBackgroundType!=0&&stageBackgroundType!=3&&stageBackgroundType!=1&&stageBackgroundType!=5)cs_background_clear();
		vdp_set_backcolor(0); // Color index 0 for everything except fog
		if(stageBackgroundType == 0 || stageBackgroundType == 3) { // Tiled image
			vdp_set_scrollmode(HSCROLL_PLANE, VSCROLL_PLANE);
			if(background_info[stageBackground].tileset != 0)
			{

				vdp_tiles_load_from_rom((volatile const uint32_t *)(uintptr_t)background_info[stageBackground].tileset, TILE_BACKINDEX, 
						1024);
				loadStageBackground(stageBackground);
			}

			stage_draw_background();
		} else if(stageBackgroundType == 1) { // Moon
			vdp_set_scrollmode(HSCROLL_TILE, VSCROLL_PLANE);
			loadStageBackground(stageBackground);
		} else if(stageBackgroundType == 2) { // Solid Color
			vdp_set_scrollmode(HSCROLL_PLANE, VSCROLL_PLANE);
			vdp_map_clear(VDP_PLAN_B);
		} else if(stageBackgroundType == 4) { // Almond Water
            cs_water_init();
		} else if(stageBackgroundType == 5) { // Fog
			vdp_set_scrollmode(HSCROLL_TILE, VSCROLL_PLANE);
			// Use background color from tileset
			vdp_set_backcolor(32);
			loadStageBackground(stageBackground);
		}
	}
    //z80_release();
    enable_ints;

	// Load stage PXM into RAM
	stage_load_blocks();
	// Move camera to player's new position
	camera_set_position(player.x, player.y - (stageBackgroundType == 3 ? 8<<CSF : 0));
	camera.target = &player; // not an NPC of the previous room
	//camera.x_offset = 0;
	//camera.y_offset = 0;

    disable_ints;
    //z80_request();
	//test_draw_sequential(); // Draw 64x32 foreground PXM area at camera's position
	stage_draw_screen();
	//camera_mark_dma_full_screen();
    //z80_release();
    enable_ints;

	stage_load_entities(); // Create entities defined in the stage's PXE
    if(stageBackgroundType==4&&water_entity){
        cs_water_prepare(sub_to_pixel(water_entity->y)-sub_to_pixel(camera.y)+SCREEN_HALF_H,sub_to_pixel(camera.x));
        cs_water_vblank();
    }
#ifdef CS_NATIVE65816
    cs_core_stage_init(id);
    cs_native_sprite_begin();player_draw();entities_draw();
    cs_native_sprite_prepare();cs_native_sprite_upload();cs_native_sprite_begin();
#endif
	stage_dark = 1; // game_main switches the picture on: stage_show
	// For rooms where the boss is always loaded
	if(stageID == STAGE_WATERWAY_BOSS) {
		bossEntity = entity_create(0, 0, 360 + BOSS_IRONHEAD, 0);
	}
	if(stageID == STAGE_BLACK_SPACE) {
		bossEntity = entity_create(0, 0, 360 + BOSS_UNDEADCORE, 0);
	}
	if(stageID == STAGE_HELL_B3 || stageID == STAGE_HELL_PASSAGEWAY_2) {
		bossEntity = entity_create(0, 0, 360 + BOSS_HEAVYPRESS, 0);
	}

    disable_ints;
    z80_request();
	DMA_flushQueue();
    z80_release();
    enable_ints;

	//if((playerEquipment & EQUIP_CLOCK) || stageID == STAGE_HELL_B1) system_draw_counter();
	tsc_load_stage(id);
	//vdp_set_display(TRUE);
	setPaletteColor(0, cs_background_loaded?cs_background_backdrop:0);
	dmaCopyVram(mariogfx, 0x0000, 32);
}

/* A room's script usually begins by covering the picture for a fade, or by
 * opening a text box. Showing the room before that would flash it, so it stays
 * dark until those first commands have run and the text layer that holds the
 * cover is in video memory. */
#define DARK_UPDATES 12 /* at most */
void stage_show(void) {
	static uint8_t updates;
	if(!stage_dark) return;
	if(++updates < DARK_UPDATES) {
		if(scr_txt_dirty || cs_fade_pending) return;
		if(!cs_fade_mode && !cs_dialog_active && tsc_opening()) return;
	}
	updates = stage_dark = 0;
	if(!(REG_HVBJOY & 0x80)) WaitForVBlank(1); // never in the middle of a picture
	setScreenOn();
}

void stage_load_credits(uint8_t id) {
    if(id>=STAGE_COUNT) { cs_video_faults |= CS_VIDEO_STAGE; return; }
#ifdef CS_NATIVE65816
    if(cs_credits_active){cs_credits_load_stage(id);return;}
#endif
	stageID = id;
	
	entities_clear();
	vdp_sprites_clear();
	if(stageTable) {
		//free(stageTable);
		//stageTable = NULL;
	}

    disable_ints;
    z80_request();
	vdp_set_display(FALSE);
#ifdef CS_NATIVE65816
    cs_native_sprite_stage();
#endif

	stageTileset = stage_info[id].tileset;
	stage_load_tileset();
	sheets_load_stage(id, FALSE, TRUE);
	stage_load_blocks();
	stage_draw_screen_credits();
	stage_load_entities();
	DMA_flushQueue();
	tsc_load_stage(id);
#ifdef CS_NATIVE65816
    cs_native_sprite_begin();entities_draw();cs_native_sprite_prepare();
    cs_native_sprite_upload();cs_native_sprite_begin();
#endif

	vdp_set_display(TRUE);
    z80_release();
    enable_ints;
}

#include "snes_regs_xc.h"

/* decompress_slz into stageBlocks. */
#ifdef CS_NATIVE_ASM_HOTSPOTS
uint8_t cs_unpack_blocks_asm(const uint8_t *in,uint16_t capacity); /* port/native/collide_hotspots.S */
#define unpack_to_blocks(in) cs_unpack_blocks_asm(in,sizeof(stageBlocks))
#else
static uint8_t decompress_slz(const uint8_t *in,uint8_t *out,uint16_t capacity);
#define unpack_to_blocks(in) decompress_slz(in,stageBlocks,sizeof(stageBlocks))
#endif

#ifdef CS_NATIVE_PACKED_STAGE_TILES
/* The tilesets that tools/native/pack_stage_tiles.py leaves unpacked. */
extern const uint8_t cs_tileset_raw[TILESET_COUNT];
#endif
void stage_load_tileset() {
    cs_current_reset();
    uint32_t *buf = (uint32_t*) 0xFF0100;
    uint16_t numtile = tileset_info[stageTileset].size << 2;
    //for(uint16_t i = 0; i < numtile; i += 128) {
     //   uint16_t num = min(numtile - i, 128);
		//GBATODO
        //decompress_uftc(buf, tileset_info[stageTileset].pat, i, num);
        //vdp_tiles_load(tileset_info[stageTileset].pat, TILE_TSINDEX, tileset_info[stageTileset].size*32);
		iprintf("loading tileset %d\n", stageTileset);
		//setScreenOff();
#ifdef CS_NATIVE_PACKED_STAGE_TILES
        /* As on MD, the old map is disposable here. The new map is loaded
           after this function, and bgInitTileSet completes its DMA now. */
        const uint8_t *tiles=(const uint8_t *)tileset_info[stageTileset].pat;
        uint16_t bytes=tileset_info[stageTileset].size*128;
        if(!cs_tileset_raw[stageTileset]) {
            if(bytes>sizeof(stageBlocks)||bytes>CS_VRAM_STAGE_BYTES||!tiles||
               (((uint16_t)tiles[0]<<8)|tiles[1])<bytes||
               !unpack_to_blocks(tiles)) {
                cs_video_faults|=CS_VIDEO_STAGE;return;
            }
            tiles=stageBlocks;
        }
        bgInitTileSet(0,tiles,tileset_info[stageTileset].palette,0,bytes,16*2,BG_16COLORS,CS_VRAM_STAGE_WORD);
#else
		bgInitTileSet(0, tileset_info[stageTileset].pat, tileset_info[stageTileset].palette, 0, (tileset_info[stageTileset].size*128), 16 * 2, BG_16COLORS, CS_VRAM_STAGE_WORD);
#endif
		//setScreenOn();

    //}
	// Inject the breakable block sprite into the tileset
	stagePXA = tileset_info[stageTileset].PXA;
    stage_map_changed();
    cs_breakable_load(stagePXA,tileset_info[stageTileset].size);
    uint16_t i;
	// Search for any "wind" tiles and note their index to animate later
	currentsCount = 0;

	for( i = 0; i < numtile >> 2; i++) {
		if(!(stagePXA[i] & 0x80)) continue;
		currents[currentsCount] = (Current) { .index = i, .dir = stagePXA[i] & 0x3 };
		if(++currentsCount == 4) break;
	}
}




#ifndef CS_NATIVE_ASM_HOTSPOTS
static uint8_t decompress_slz(const uint8_t *in, uint8_t *out, uint16_t capacity) {
   // Retrieve uncompressed size
   uint16_t size = in[0] << 8 | in[1];
   if(size > capacity) return 0;
   uint16_t produced = 0;
   in += 2;
   
   // To store the tokens
   uint8_t num_tokens = 1;
   uint8_t tokens;
   
   // Go through all compressed data until we're done decompressing
   while (size != 0) {
      // Need more tokens?
      num_tokens--;
      if (num_tokens == 0) {
         tokens = *in++;
         num_tokens = 8;
      }
      
      // Compressed string?
      if (tokens & 0x80) {
         // Get distance and length
         uint16_t dist = in[0] << 8 | in[1];
         uint8_t len = dist & 0x0F;
         dist = dist >> 4;
         in += 2;
         
         if((uint16_t)(len + 3) > size || (uint16_t)(dist + 3) > produced) return 0;
         produced += len + 3;
         // Discount string length from size
         size -= len + 3;
         
         // Copy string using Duff's device
         uint8_t *ptr = out - dist - 3;
         switch (len) {
            case 15: *out++ = *ptr++;
            case 14: *out++ = *ptr++;
            case 13: *out++ = *ptr++;
            case 12: *out++ = *ptr++;
            case 11: *out++ = *ptr++;
            case 10: *out++ = *ptr++;
            case  9: *out++ = *ptr++;
            case  8: *out++ = *ptr++;
            case  7: *out++ = *ptr++;
            case  6: *out++ = *ptr++;
            case  5: *out++ = *ptr++;
            case  4: *out++ = *ptr++;
            case  3: *out++ = *ptr++;
            case  2: *out++ = *ptr++;
            case  1: *out++ = *ptr++;
            case  0: *out++ = *ptr++;
                     *out++ = *ptr++;
                     *out++ = *ptr++;
         }
      }
      
      // Uncompressed byte?
      else {
         // Store byte as-is
         *out++ = *in++;
         size--;
         produced++;
      }
      
      // Go for next token
      tokens += tokens;
   }
   return 1;
}
#endif

void stage_load_blocks() {
    iprintf("decompress");
    stage_map_changed();
    
    // 1. Decompress EVERYTHING (Header + Data) directly into stageBlocks
    // Warning: stageBlocks must be large enough to hold the extra 8 header bytes temporarily
    const uint8_t *packed = stage_info[stageID].PXM;
    uint16_t unpacked = (uint16_t)packed[0] << 8 | packed[1];
    if(unpacked < 8 || !unpack_to_blocks(packed)) {
        cs_video_faults |= CS_VIDEO_STAGE;
        stageWidth = stageHeight = 0;
        return;
    }

    // 2. Extract Width and Height from the header (located at stageBlocks[0..7])
    // The previous code implied width at [4-5] and height at [6-7]
    stageWidth = stageBlocks[4] | (stageBlocks[5] << 8);
    stageHeight = stageBlocks[6] | (stageBlocks[7] << 8);

    iprintf("Map Size: %d x %d\n", stageWidth, stageHeight);

    // 3. Shift the actual map data "down" to overwrite the header.
    // The data currently starts at stageBlocks[8]. We want it at stageBlocks[0].
    uint32_t mapSize = (uint32_t)stageWidth * (uint32_t)stageHeight;
    if(stageHeight > sizeof(stageTable)/sizeof(stageTable[0]) ||
       mapSize > sizeof(stageBlocks)-8 || mapSize+8 > unpacked) {
        cs_video_faults |= CS_VIDEO_STAGE;
        stageWidth = stageHeight = 0;
        return;
    }
    memmove(stageBlocks, stageBlocks + 8, (uint16_t)mapSize);

    // 4. Generate the multiplication table for stage rows
    // (Assuming stageTable is already allocated)
    uint16_t blockTotal = 0;
    uint16_t y;
    for(y = 0; y < stageHeight; y++) {
        stageTable[y] = blockTotal;
        blockTotal += stageWidth;
    }
}

void stage_load_entities() {stage_load_entities_from(stage_info[stageID].PXE);}
// Like all of cave story's data files PXEs are little endian
#ifdef CS_NATIVE65816
#define PXE_WORD(at) (*(const uint16_t *)(at)) // as is this CPU, at any address
#else
#define PXE_WORD(at) ((at)[0] + ((at)[1]<<8))
#endif
void stage_load_entities_from(const uint8_t *PXE) {
	// PXE[4] is the number of entities to load. It's word length but never more than 255
	uint16_t i, count = PXE[4];
	const uint8_t *entry = PXE + 8;
	for( i = 0; i < count; i++, entry += 12) {
		uint16_t x, y, id, event, type, flags;
		x     = PXE_WORD(entry);
		y     = PXE_WORD(entry + 2);
		id    = PXE_WORD(entry + 4);
		event = PXE_WORD(entry + 6);
		type  = PXE_WORD(entry + 8);
		flags = PXE_WORD(entry + 10);
		// There are some unused entities that have all these values as 0, as well as
		// entities that should only exist when specific flags are on/off
		// Loading these would be a waste of memory, just skip them
		if(!id && !event && !type && !flags) continue;
		if((flags&NPC_DISABLEONFLAG) && system_get_flag(id)) continue;
		if((flags&NPC_ENABLEONFLAG) && !system_get_flag(id)) continue;
		// Special case to not load save points if SRAM is not found
		if(type == OBJ_SAVE_POINT && system_get_flag(FLAG_DISABLESAVE)) continue;
		// I'll probably need this code block again in the future.
		// When an NPC is assigned the improper number of sprites for their metasprite
		// loading it will crash BlastEm and possibly hardware too. This steps through
		// each entity as it is loaded so the problematic NPC can be found
	#if DEBUG
		if(joy_down(BUTTON_A)) {
			vdp_set_display(TRUE);
			vdp_color(0, 0x444);
			vdp_color(15, 0xEEE);
			char str[40];
			sprintf(str, "Debug Entity # %03hu", i);
			vdp_puts(VDP_PLAN_A, str, 2, 2);
			sprintf(str, "X:%04hu Y:%04hu I:%04hu", x, y, id);
			vdp_puts(VDP_PLAN_A, str, 2, 5);
			sprintf(str, "E:%04hu T:%04hu F:%04hX", event, type, flags);
			vdp_puts(VDP_PLAN_A, str, 2, 7);
			
			while(!joy_pressed(BUTTON_C)) {
				vdp_vsync();
				//xgm_vblank();
				joy_update();
				vdp_hscroll(VDP_PLAN_A, 0);
				vdp_vscroll(VDP_PLAN_A, 0);
			}
			vdp_color(0, 0);
			vdp_set_display(FALSE);
#ifdef CS_NATIVE65816
    cs_native_sprite_stage();
#endif
		}
	#endif
		entity_create_ext(block_to_sub(x) + 0x1000, block_to_sub(y) + 0x1000, type, flags, id, event);
	}
}

// Replaces a block with another (for <CMP, <SMP, and breakable blocks)
void stage_replace_block(int16_t bx, int16_t by, uint8_t index) {
    if((uint16_t)bx >= stageWidth || (uint16_t)by >= stageHeight) return;
	stageBlocks[stageTable[by] + bx] = index;
	stage_map_changed();
	stage_draw_block(bx, by);
}
extern u8 pal_mode; // Defined in game.c
// Stage vblank drawing routine
void stage_update() {
    StageView view;
    stage_view(&view);
    stage_update_view(&view);
}
void stage_view(StageView *view) {
    view->x=sub_to_pixel(camera.x);view->y=sub_to_pixel(camera.y);
    view->has_water=water_entity!=NULL;
    view->water_y=water_entity?sub_to_pixel(water_entity->y):0;
}
void stage_update_view(const StageView *view) {
    int16_t x=view->x,y=view->y;
    //z80_request();
	// Background Scrolling
	// Type 2 is not included here, that's blank backgrounds which are not scrolled
	
	// Safety check: if stageBackgroundType is invalid, default to type 0
	if(stageBackgroundType > 5) {
		stageBackgroundType = 0;
	}
	
    bgSetScroll(0,x-SCREEN_HALF_W,y-SCREEN_HALF_H);
    if(stageBackgroundType==0||stageBackgroundType==3||stageBackgroundType==1||stageBackgroundType==5) {
        cs_background_scroll(stageBackgroundType,x,y);
    }
    if(stageBackgroundType==4){
        if(view->has_water)cs_water_prepare((int32_t)view->water_y-y+SCREEN_HALF_H,x);
        else cs_water_hide();
    }
    if(currentsCount){
        uint8_t t;
        currentsTimer=(currentsTimer+1)&31;t=currentsTimer&3;
        if(t<currentsCount)cs_current_queue(t,currents[t].index,currents[t].dir,currentsTimer,tileset_info[stageTileset].size);
    }
    //z80_release();
}

void stage_setup_palettes() {
	// Stage palette and shared NPC palette
	/*vdp_colors_next(0, PAL_Main, 16);
	if(stageID == STAGE_INTRO) {
		vdp_colors_next(16, PAL_Intro, 16);
	} else {
		vdp_colors_next(16, PAL_Sym, 16);
	}
	if(stageID == STAGE_WATERWAY) {
		vdp_colors_next(32, PAL_RiverAlt, 16); // For Waterway green background
	} else {
		vdp_colors_next(32, tileset_info[stage_info[stageID].tileset].palette, 16);
	}
	vdp_colors_next(48, stage_info[stageID].npcPalette->data, 16);*/
}

#include "snes_regs_xc.h"

// Globals to track previous position
// Initialize to a value that forces a full redraw on the first frame
uint16_t last_x = 0xFFFF;
uint16_t last_y = 0xFFFF;

// Your existing shadow buffers


void stage_draw_tile(uint16_t x, uint16_t y, const uint8_t* pxa) {
    // 1. Get Meta-Block Info (from collision map or stage data)
    // Assuming stage_get_block returns a meta-tile index (0-255)
    uint16_t b = stage_get_block(x >> 1, y >> 1);
    
    // 2. Get Tile Attributes from PXA array
    // pxa[b] holds flags for palette, priority, etc.
    uint16_t ta = pxa[b];
    
    // 3. Calculate Base Tile Index
    // 'b << 2' implies each meta-block consists of 4 hardware tiles (2x2)
    /* Ending uses off-image collision markers 0x40/0x41 in an entirely
       transparent atlas. Keep their PXA collision data, but render the empty
       block instead of sampling tiles left by the previous room. This also
       bounds script-replaced block graphics to the current atlas. */
    uint16_t base_tile = b<tileset_info[stageTileset].size ? b<<2 : 0;
    
    // Calculate the specific quadrant (0, 1, 2, or 3)
    // (x&1) adds 1 for right half, ((y&1)<<1) adds 2 for bottom half
    uint16_t final_tile_index = TILE_TSINDEX + base_tile + (x & 1) + ((y & 1) << 1);

    // 4. Decode Attributes
    // Example interpretation of 'ta' byte:
    // Bit 7: Palette (0 or 1)
    // Bit 6: Priority
    // Adjust masks to match your actual data format
    uint16_t palette = ta==0x43 ? CS_BREAK_PALETTE : 0;
    uint16_t priority = (ta & BLOCK_FOREGROUND) ? 1 : 0;

    // 5. Construct SNES Map Entry
    // Format: vhopppcc cccccccc (v=vflip, h=hflip, o=prio, p=pal, c=char)
    uint16_t tile_entry = SNES_TILE_ENTRY(final_tile_index, palette, priority, 0, 0);

    // 6. Calculate Offset for 64x32 Map Layout
    // SNES 64x32 mode stores two 32x32 screens linearly.
    // Screen A: offsets 0-1023
    // Screen B: offsets 1024-2047
    
    // Mask X to 63 (map width) and Y to 31 (map height)
    uint16_t map_x = x & 63;
    uint16_t map_y = y & 31;
    
    // Base offset within a 32x32 block
    uint16_t offset = (map_y << 5) + (map_x & 31);
    
    // If we are in the right half (x >= 32), add 1024 (0x400)
    if (map_x >= 32) {
        offset += 1024;
    }

    // 7. Write to Shadow Buffer
    // Note: This does not update VRAM instantly. 
    // You must DMA 'map_buffer_bg1' to VRAM during VBlank or use setMapEntry if doing one by one.
    if(map_buffer_bg1[offset]!=tile_entry) {
        map_buffer_bg1[offset] = tile_entry;
        snes_stage_mark_tile(offset);
    }
}



/* A strip visits both hardware halves of each source block consecutively.
 * Read its live map/PXA value once per pair. Keep the original scalar API
 * for edits and arbitrary callers; dirty queue order stays tile-for-tile. */
_Static_assert((TILE_TSINDEX&3)==0,"strip quadrant bits require aligned atlas");
static inline uint16_t stage_strip_base(uint16_t x,uint16_t y,const uint8_t *pxa,uint16_t size) {
    uint16_t b=stage_get_block(x>>1,y>>1),ta=pxa[b];
    uint16_t tile=TILE_TSINDEX+(b<size?b<<2:0);
    return SNES_TILE_ENTRY(tile,ta==0x43?CS_BREAK_PALETTE:0,(ta&BLOCK_FOREGROUND)?1:0,0,0);
}
static inline void stage_strip_store(uint16_t offset,uint16_t entry) {
    if(map_buffer_bg1[offset]!=entry) {
        map_buffer_bg1[offset]=entry;snes_stage_mark_tile(offset);
    }
}
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* port/native/collide_hotspots.S: the camera's strips, 32 tiles down and 64
 * across, with the entries and queue order of the loops below. */
void cs_stage_column_asm(uint16_t x,uint16_t y,const uint8_t *pxa,uint16_t size);
void cs_stage_row_asm(uint16_t x,uint16_t y,const uint8_t *pxa,uint16_t size);
void cs_stage_block_row_asm(uint16_t x,uint16_t y,const uint8_t *pxa,uint16_t size);
_Static_assert(TILE_TSINDEX==0 && CS_BREAK_PALETTE==3 && BLOCK_FOREGROUND==0x40 &&
    SNES_TILE_ENTRY(4,CS_BREAK_PALETTE,1,0,0)==0x2c04 && sizeof(stageTable[0])==2 &&
    sizeof(map_buffer_bg1[0])==2 && sizeof(snes_stage_rows)==64,"stage strip assembly constants");
#endif
#ifdef CS_NATIVE65816
__attribute__((noinline))
#endif
void stage_draw_tile_row(uint16_t x,uint16_t y,uint16_t count,const uint8_t *pxa) {
    uint16_t size=tileset_info[stageTileset].size;
#ifdef CS_NATIVE_ASM_HOTSPOTS
    if(count==64) {cs_stage_row_asm(x,y,pxa,size);return;}
#endif
    while(count) {
        uint16_t base=stage_strip_base(x,y,pxa,size);
        uint16_t offset=((y&31)<<5)+(x&31)+((x&32)?1024:0);
        uint16_t entry=base+(x&1)+((y&1)<<1);
        stage_strip_store(offset,entry);
        if(!(x&1)&&count>=2) {
            stage_strip_store(offset+1,entry+1);x+=2;count-=2;
        } else {++x;--count;}
    }
}
#ifdef CS_NATIVE65816
__attribute__((noinline))
#endif
void stage_draw_tile_column(uint16_t x,uint16_t y,const uint8_t *pxa) {
    uint16_t size=tileset_info[stageTileset].size;
#ifdef CS_NATIVE_ASM_HOTSPOTS
    cs_stage_column_asm(x,y,pxa,size);
#else
    uint8_t count=32;
    while(count) {
        uint16_t base=stage_strip_base(x,y,pxa,size);
        uint16_t offset=((y&31)<<5)+(x&31)+((x&32)?1024:0);
        uint16_t entry=base+(x&1)+((y&1)<<1);
        map_buffer_bg1[offset]=entry;
        if(!(y&1)&&count>=2) {
            map_buffer_bg1[offset+32]=entry+2;y+=2;count-=2;
        } else {++y;--count;}
    }
#endif
    snes_stage_mark_column(x&63);
}

void stage_update_screen(u16 view_x, u16 view_y) {
    const uint8_t *pxa = tileset_info[stageTileset].PXA;

    // Define the view dimensions (assuming 32x32 view area)
    const u16 VIEW_W = 32;
    const u16 VIEW_H = 32;
		u16 y;
		u16 x;
		u16 i;
    // --- CASE 1: First Run / Force Full Redraw ---
    if (last_x == 0xFFFF) {

        for ( y = 0; y < VIEW_H; y++) {
            for ( x = 0; x < VIEW_W; x++) {
                stage_draw_tile(view_x + x, view_y + y, pxa);
            }
        }
    } 
    else {
        // --- CASE 2: Horizontal Movement ---
        
        // Moved RIGHT -> Draw new column on the right edge
        if (view_x > last_x) {
            u16 draw_x = view_x + VIEW_W - 1; // The right-most column
            for ( i = 0; i < VIEW_H; i++) {
                stage_draw_tile(draw_x, view_y + i, pxa);
            }
        }
        // Moved LEFT -> Draw new column on the left edge
        else if (view_x < last_x) {
            u16 draw_x = view_x; // The left-most column
            for ( i = 0; i < VIEW_H; i++) {
                stage_draw_tile(draw_x, view_y + i, pxa);
            }
        }

        // --- CASE 3: Vertical Movement ---
        
        // Moved DOWN -> Draw new row at the bottom
        if (view_y > last_y) {
            u16 draw_y = view_y + VIEW_H - 1; // The bottom-most row
            for ( i = 0; i < VIEW_W; i++) {
                stage_draw_tile(view_x + i, draw_y, pxa);
            }
        }
        // Moved UP -> Draw new row at the top
        else if (view_y < last_y) {
            u16 draw_y = view_y; // The top-most row
            for ( i = 0; i < VIEW_W; i++) {
                stage_draw_tile(view_x + i, draw_y, pxa);
            }
        }
        
        // Handle "Corner" cases for diagonal movement
        // If we moved Right AND Down, the loops above cover the edges, 
        // but the very corner tile might get drawn twice (which is fine) 
        // or missed depending on loop order. The logic above covers it 
        // because the X-loop uses the *new* Y, and Y-loop uses the *new* X.
    }

    // Update history
    last_x = view_x;
    last_y = view_y;

    // --- VRAM Update ---
    // Wait for VBlank before DMA to prevent tearing/glitches
    WaitForVBlank(1);
    
    // Copy the updated shadow buffers to VRAM
    // 0x6000 is your BG1 address, 0x6800 is your BG2 address (check your init!)
    //dmaCopyVram(map_buffer_bg1, 0x6000, 1024 * 2); // 64x32 map size
    //dmaCopyVram(map_buffer_bg2, 0x6800, 1024 * 2); 
    
    // Update Hardware Scroll
    // Multiply by 8 to convert tiles to pixels
    bgSetScroll(0, view_x * 8, view_y * 8);
    /* BG2 keeps its own parallax/auto-scroll position. */
}
void stage_clear_map_buffers() {
    // Define what an "empty" tile looks like for your tileset
    // Usually TILE_TSINDEX is the first tile (often blank/transparent)
    uint16_t empty_entry = SNES_TILE_ENTRY(TILE_TSINDEX, 0, 0, 0, 0);

    fill_words(map_buffer_bg1,empty_entry,2048);
    snes_stage_mark_all();

}

/* Fills map rows y and y+1, y even, with all 64 columns from x on. The screen is
 * off and stage_clear_map_buffers has queued every row for upload. */
static void stage_draw_block_row(uint16_t x, uint16_t y, const uint8_t *pxa) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
	/* Whole blocks; an odd x begins and ends with half of one. */
	cs_stage_block_row_asm(x + (x & 1), y, pxa, tileset_info[stageTileset].size);
	if(x & 1) {
		stage_draw_tile(x, y, pxa);
		stage_draw_tile(x, y + 1, pxa);
	}
#else
	stage_draw_tile_row(x, y, 64, pxa);
	stage_draw_tile_row(x, y + 1, 64, pxa);
#endif
}
void stage_draw_screen() {
    const uint8_t *pxa = tileset_info[stageTileset].PXA;
	//uint16_t maprow[64];
	uint16_t y = sub_to_tile(camera.y) - 16;
	uint16_t i;
	for( i = 32; i--; ) {
		//if(vblank) aftervsync(); // So we don't lag the music
		//vblank = 0;
		
		if(y < (stageHeight + 32) << 1) {
			/* All 64 columns: more than the camera needs, but the quickest. */
			uint16_t x = sub_to_tile(camera.x) - STAGE_AHEAD_X;
			if(!(y&1) && i) {
				stage_draw_block_row(x, y, pxa);
				y++; i--;
			} else stage_draw_tile_row(x, y, 64, pxa);
            //dma_now(DmaVRAM, (uint32_t)maprow, VDP_PLANE_A + ((y & 31) << 7), 64, 2);
		}
		y++;
	}
	stage_upload_map();
}
void stage_draw_screen_credits() {
	uint16_t maprow[20];
	uint16_t y;
	for( y = 0; y < 30; y++) {
		uint16_t x;
		for( x = 20; x < 40; x++) {
			uint16_t b = stage_get_block(x>>1, y>>1);
			uint16_t t = b << 2; //((b&15) << 1) + ((b>>4) << 6);
			maprow[x-20] = TILE_ATTR(PAL2,0,0,0, TILE_TSINDEX + t + (x&1) + ((y&1)<<1));
		}
		//DMA_doDma(DMA_VRAM, (uint32_t)maprow, VDP_PLAN_A + y*0x80 + 40, 20, 2);
	}
}

/* The tiles of a block that are in the map around the camera; the others are
 * drawn when the camera comes near them. */
void stage_draw_block(uint16_t x, uint16_t y) {
	if(x >= stageWidth || y >= stageHeight) return;
	int16_t left = sub_to_tile(camera.x) - STAGE_AHEAD_X, top = sub_to_tile(camera.y) - STAGE_AHEAD_Y;
	for(uint16_t ty = y << 1; ty <= (y << 1) + 1; ty++) {
		if((uint16_t)(ty - top) > STAGE_AHEAD_Y * 2) continue;
		for(uint16_t tx = x << 1; tx <= (x << 1) + 1; tx++) {
			if((uint16_t)(tx - left) <= STAGE_AHEAD_X * 2) stage_draw_tile(tx, ty, stagePXA);
		}
	}
}

// Fills VDP_PLAN_B with a tiled background
int ind = 0;
u8 ind2 = 0;
void stage_draw_background(void) {
    /* The native asset converter supplies the complete repeated 32x32 map.
       It is uploaded with its matching tile image during the forced-blank load. */
}

static void stage_draw_moonback() {
	/*const uint32_t *topTiles, *btmTiles;
	const uint16_t *topMap, *btmMap;
	if(stageBackgroundType == 1) {
		// Moon
		topTiles = (uint32_t*) PAT_MoonTop;
		btmTiles = (uint32_t*) PAT_MoonBtm;
		topMap = (uint16_t*) MAP_MoonTop;
		btmMap = (uint16_t*) MAP_MoonBtm;
	} else {
		// Fog
		topTiles = (uint32_t*) PAT_FogTop;
		btmTiles = (uint32_t*) PAT_FogBtm;
		topMap = (uint16_t*) MAP_FogTop;
		btmMap = (uint16_t*) MAP_FogBtm;
	}
	// Load the top section in the designated background area
	vdp_tiles_load_from_rom(topTiles, TILE_BACKINDEX, 12);
	// Load the clouds under the map, it just fits
	vdp_tiles_load_from_rom(btmTiles, TILE_MOONINDEX, 188);
	uint8_t y;
	for( y = 0; y < 32; y++) backScrollTable[y] = 0;
	vdp_vscroll(VDP_PLAN_B, 0);
	// Top part
	uint16_t index = pal_mode ? 0 : 40;
	uint16_t y;
	for( y = 0; y < (pal_mode ? 11 : 10); y++) {
		DMA_doDma(DMA_VRAM, (uint32_t) &topMap[index], VDP_PLAN_B + (y << 7), 40, 2);
		index += 40;
	}
	
	if(vblank) aftervsync(); // So we don't lag the music
	vblank = 0;
	
	// Bottom part
	index = 0;
	uint16_t y;
	for( y = (pal_mode ? 11 : 10); y < (pal_mode ? 32 : 28); y++) {
		DMA_doDma(DMA_VRAM, (uint32_t) &btmMap[index], VDP_PLAN_B + (y << 7),             32, 2);
		DMA_doDma(DMA_VRAM, (uint32_t) &btmMap[index], VDP_PLAN_B + (y << 7) + (32 << 1), 32, 2);
		index += 32;
	}
	backScrollTimer = 0;*/
}
