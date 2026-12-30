#include <stdint.h>
#include "snes_regs_xc.h"
#include "data_converted_part1.h"
#include "data_converted_part2.h"
#include "vdp.h"

#include "initsnes.h"
#include "audio.h"
#include "pv_compat.h"

#include "common.h"
#include "system.h"
#include "snes_video.h"
#include "native_player_data.h"
#ifdef CS_NATIVE65816
#include "native_sprite_scene.h"
#include "native_inventory.h"
#include "native_fade.h"
#include "native_flash.h"
#include "native_dialogue.h"
#include "native_frontend.h"
#include "audio_game.h"
#endif

#include "snesmod.h"


#ifndef CS_NATIVE65816
__section("header") const struct cart_header {
 char title[21];
 char mode;
 char chipset;
 char ROM_size;
 char RAM_size;
 char country;
 char dev_id;
 char version;
 int checksum_compl;
 int checksum;
} __header_hirom_ntsc = {"CAVE STORY SAMPLE", 
0x31, //FASTROM - HIROM
0, 
12, 
7, 
0, 
0, 
0, 
0, 
0};
#endif

volatile uint8_t ready = 0;
volatile uint8_t vblank = 0;

void aftervsync() {

}

//---------------------------------------------------------------------------------
int main(void)
{
    initSNES(FASTROM);

    // Initialize sound engine (take some time)
#ifdef CS_NATIVE65816
    sound_registers_init();
#endif
    spcBoot();
    system_checkdata();


    // Initialize text console with our font
    consoleSetTextMapPtr(CS_VRAM_TEXT_MAP_WORD);
    consoleSetTextGfxPtr(CS_VRAM_FONT_WORD);
    consoleInitText(CS_FONT_PALETTE, 8, &snesfont, &snespal);
    consoleClear();

    //consoleDrawText(5, 14, "Effect: tada            ");
    // Set give soundbank
  //  spcSetBank(&SOUNDBANK__);
    // allocate around 10K of sound ram (39 256-byte blocks)
    spcAllocateSoundRegion(39);
    // Load music
  //  spcLoad(MOD_WANPAK2);
    // Load sample
    //spcSetSoundEntry(15, 8, 6, &walksndend - &walksnd, &walksnd, &walksnd);
    //spcSetSoundEntry(15, 8, 6, &jumpsndend - &jumpsnd, &jumpsnd, &Jump);




    //bgSetDisable(2);

    // Now Put in 16 color mode and disable Bgs except current
    setMode(BG_MODE1, 0);

        // Init background
    bgSetGfxPtr(1, CS_VRAM_BACK_WORD);
    bgSetMapPtr(0, CS_VRAM_STAGE_MAP_WORD, SC_64x32);
    bgSetGfxPtr(0, CS_VRAM_STAGE_WORD);
    //bgInitTileSet(0, &UFTC_Cave, tileset_info[3].palette, 0, (tileset_info[stageTileset].size*32), 16 * 2, BG_16COLORS, 0x2000);
    bgSetMapPtr(1, CS_VRAM_BACK_MAP_WORD, SC_32x32);


    /*
    // Draw a wonderful text :P
    // Put some text
    //consoleDrawText(6, 16, "MARIOx00  WORLD TIME");
    //consoleDrawText(6, 17, " 00000 ox00 1-1  000");

    // Wait for nothing :P
    setScreenOn();


   // consoleMesenBreakpoint();

    //stage_load(13);
    // Init sprite engine (0x0000 for large, 0x1000 for small)
   // oamInitDynamicSprite(0x0000, 0x1000, 0, 0, OBJ_SIZE8_L16);

    // Object engine activate
    //objInitEngine();

    // Init function for state machine
   // objInitFunctions(0, &marioinit, &marioupdate, NULL);

    uint16_t frame = 0;

    // Initialize camera
    short x = 0; 
    short y = 0;

    // Force initialization of the graphics on the first frame
    stage_update_screen(x, y); 

    setScreenOn();

    char stage_no = 13;

    joy_init();*/


    dmaCopyVram(mariogfx, 0x0000, 32*8);
    LoadCGRam(mariopal,256,32);
    dmaCopyVram(cs_quote_tiles,CS_QUOTE_FIRST_TILE*16,CS_QUOTE_TILE_BYTES);
    LoadCGRam(cs_quote_palette,256+CS_QUOTE_PALETTE*32,32);
    manual_oam_clear();
    manual_oam_upload();
#ifdef CS_NATIVE65816
    cs_inventory_init();
    cs_fade_init();
    cs_flash_init();
    cs_dialog_init();
    cs_native_sprite_init();
#endif

#ifdef CS_NATIVE65816
    system_load_config();
    cs_audio_irq_enable();
#endif
    while(1) {
        system_clear_skip_flags();
#ifdef CS_NATIVE65816
        game_main(cs_frontend_main());
#else
        game_main(0);
#endif
    }
    return 0;
}

// Cross-compiler interrupt handlers, must be present
void snesXC_cop(void) {
}

void snesXC_brk(void) {
}

void snesXC_abort(void) {
}

void snesXC_nmi(void) {
    // Set vblank flag so WaitForVBlank() can proceed
    vdp_set_vblank_flag();
}
