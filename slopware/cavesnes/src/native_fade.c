/* GBA's cell-animation wipe, sized to the SNES viewport. Derive the cell
 * phase from its activation time instead of allocating two WRAM grids.
 * Each visible step waits for the existing BG3/OAM transaction to commit. */
#ifdef CS_NATIVE65816
#include "native_fade.h"
#include "native_dialogue.h"
#include "native_inventory.h"
#include "native_sprite_data.h"
#include "snes_video.h"
#include "snes_regs_xc.h"
#include "vdp.h"
#include <string.h>
extern uint8_t paused;
extern uint16_t scr_txt_font_map[1024];
extern volatile uint8_t scr_txt_dirty;
uint8_t cs_fade_mode,cs_fade_direction,cs_fade_count,cs_fade_held;
uint8_t cs_fade_pending,cs_fade_advanced;
uint16_t cs_fade_commits;
static const uint16_t fade_palette[4]={0,0x1000,0,0};
static void queue(void) {
    cs_fade_pending=1;
    cs_dialog_layout_wait();cs_dialog_wipe_changed();scr_txt_dirty=1;
}
void cs_fade_init(void) {
    cs_fade_mode=cs_fade_direction=cs_fade_count=cs_fade_held=0;
    cs_fade_pending=cs_fade_advanced=0;cs_fade_commits=0;
    dmaCopyVram(cs_fade_tiles,CS_VRAM_FADE_CONSOLE_WORD,1024);
    dmaCopyVram(cs_fade_tiles,CS_VRAM_FADE_DIALOG_WORD,1024);
    cs_fade_inventory_palette(0);
}
/* Loading a save has no FAI script. Match the GBA retry path's explicit
 * overlay clear, using the normal atomic text-map handoff. */
void cs_fade_cancel(void) {
    cs_fade_mode=cs_fade_direction=cs_fade_count=cs_fade_held=0;
    cs_fade_pending=cs_fade_advanced=0;
    /* No FAI will replace the old opaque cells after a saved-game load. */
    if(!cs_dialog_active)consoleClear();
    queue();
}
void cs_fade_begin(uint8_t mode,uint8_t direction) {
    cs_fade_mode=mode;cs_fade_direction=direction<=4?direction:0;
    cs_fade_count=0;cs_fade_held=0;cs_fade_pending=0;
    /* GBA presents an initial covered frame for FAI; FAO first presents
     * the result of proc_fade(), never the empty count-zero map. */
    if(mode==1)queue();else cs_fade_update();
}
void cs_fade_update(void) {
    cs_fade_advanced=0;
    if(!cs_fade_mode||cs_fade_pending||paused||cs_inventory_active)return;
    ++cs_fade_count;
    if(cs_fade_count>CS_FADE_WIDTH+16) {
        cs_fade_held=cs_fade_mode==2;cs_fade_mode=0;
        if(!cs_fade_held) {
            if(!cs_dialog_active)consoleClear();
            queue();
        }
        return;
    }
    cs_fade_advanced=1;queue();
}
uint8_t cs_fade_frame(uint8_t x,uint8_t y) {
    uint8_t activation,phase;
    switch(cs_fade_direction) {
    case 0:activation=CS_FADE_WIDTH-1-x;break;
    case 1:activation=CS_FADE_HEIGHT-1-y;break;
    case 2:activation=x;break;
    case 3:activation=y;break;
    default:
        activation=(x<CS_FADE_WIDTH/2?x:CS_FADE_WIDTH-1-x)+
                   (y<CS_FADE_HEIGHT/2?y:CS_FADE_HEIGHT-1-y);
        if(cs_fade_mode==1)activation=CS_FADE_WIDTH-1-activation;
        break;
    }
    phase=cs_fade_count>activation?cs_fade_count-activation:0;
    if(phase>15)phase=15;
    return cs_fade_mode==1?15-phase:phase;
}
uint8_t cs_fade_map_stale=1;
/* The wipe's tables, filled in C; the block loop reads them (C below, or
 * cs_fade_blocks_asm in entity_hotspots.S with these offsets). */
typedef struct {
    uint16_t col[CS_FADE_WIDTH],rows[CS_FADE_HEIGHT],tiles[16],count,win_first,win_last;
    /* Nonzero: the map holds this wipe at count-1 (same mode, direction and
     * window, not held, nothing else written since). A block's phase then
     * changes only when count-activation is 1..15; only those are written. */
    uint16_t band;
} CSFadeBlocks;
_Static_assert(__builtin_offsetof(CSFadeBlocks,band)==98,"fade band flag layout");
_Static_assert(CS_FADE_WIDTH==16&&CS_FADE_HEIGHT==14&&__builtin_offsetof(CSFadeBlocks,rows)==32&&
    __builtin_offsetof(CSFadeBlocks,tiles)==60&&__builtin_offsetof(CSFadeBlocks,count)==92&&
    __builtin_offsetof(CSFadeBlocks,win_first)==94&&__builtin_offsetof(CSFadeBlocks,win_last)==96,"fade block table layout");
_Static_assert((CS_VRAM_FADE_DIALOG_WORD-CS_VRAM_DIALOG_BASE_WORD)/8%4==0&&(CS_VRAM_FADE_DIALOG_WORD-CS_VRAM_DIALOG_BASE_WORD)/8+63<1024&&
    (CS_VRAM_FADE_CONSOLE_WORD-CS_VRAM_FONT_BASE_WORD)/8%4==0&&(CS_VRAM_FADE_CONSOLE_WORD-CS_VRAM_FONT_BASE_WORD)/8+63<1024,
    "wipe characters: four per tile, inside the 10-bit character number");
CSFadeBlocks cs_fade_table;
static uint8_t written_key[6];
static uint16_t *written_map;
/* The block loop in C, for other maps and the build without assembly. */
static void write_blocks(uint16_t *map) {
    uint8_t x,y;
    for(y=0;y<CS_FADE_HEIGHT;y++) {
        uint16_t *cell=&map[(uint16_t)y*64],row=cs_fade_table.rows[y];
        uint8_t step=y>=cs_fade_table.win_first&&y<=cs_fade_table.win_last?CS_FADE_WIDTH-1:1;
        for(x=0;x<CS_FADE_WIDTH;x+=step,cell+=2*step) {
            uint16_t activation=(uint16_t)(cs_fade_table.col[x]+row),phase,tile;
            phase=cs_fade_table.count>activation?cs_fade_table.count-activation:0;
            if(cs_fade_table.band&&(phase==0||phase>15))continue;
            if(phase>15)phase=15;
            tile=cs_fade_table.tiles[phase];
            cell[0]=tile;cell[1]=tile+1;cell[32]=tile+2;cell[33]=tile+3;
        }
    }
}
void cs_fade_prepare_map(uint16_t *map) {
    uint8_t x,y,first=cs_dialog_top?0:20;
    uint16_t base;
    uint8_t key[6];
    if(cs_inventory_active)cs_fade_map_stale=1;
    if((!cs_fade_mode&&!cs_fade_held)||cs_inventory_active)return;
    /* The same step of the same wipe over the same window, with nothing else
     * written to the map since, is already there: prepare runs several times
     * per update while a fade waits for its commit (about 2.6 rewrites an
     * update in Ring 3). */
    key[0]=cs_fade_count;key[1]=cs_fade_mode;key[2]=cs_fade_held;key[3]=cs_fade_direction;
    key[4]=cs_dialog_active;key[5]=cs_dialog_top;
    if(!cs_fade_map_stale&&map==written_map&&!memcmp(key,written_key,sizeof(key)))return;
    cs_fade_table.band=!cs_fade_map_stale&&map==written_map&&!key[2]&&key[0]==(uint8_t)(written_key[0]+1)&&
        !memcmp(key+1,written_key+1,sizeof(key)-1);
    memcpy(written_key,key,sizeof(key));written_map=map;cs_fade_map_stale=cs_text_map_blank=0;
    /* The next step of a wipe differs from the last one only in the count. */
    cs_fade_table.count=cs_fade_count;
    if(cs_fade_table.band) {
        if(map!=scr_txt_font_map||!CS_FADE_BLOCKS())write_blocks(map);
        return;
    }
    base=cs_dialog_active?(CS_VRAM_FADE_DIALOG_WORD-CS_VRAM_DIALOG_BASE_WORD)/8:
                         (CS_VRAM_FADE_CONSOLE_WORD-CS_VRAM_FONT_BASE_WORD)/8;
    /* Block (x,y) fills cells (2x..2x+1, 2y..2y+1) with its wipe tile's four
     * characters. The dialogue window (columns 2..29, rows first..first+7,
     * first even) is whole blocks: x 1..14 of the block rows inside it. This
     * rewrote every cell with its own multiply and window test (a fade update
     * cost about 900k clocks). */
    /* cs_fade_frame's activation is a column part plus a row part in every
     * direction (the diamond turned inside out for FAI); one table each per
     * call instead of a call and a switch per block. */
    /* FAI's diamond inverts the activation: 15-(col+row) = (15-col)+(-row)
     * modulo 2^16, so it folds into the tables. tiles[p] is the first
     * character of the block whose count-activation, clamped to 0..15, is p
     * (cs_fade_frame's phase, reversed for FAI; all 15 while held). */
    uint8_t invert=cs_fade_direction>3&&cs_fade_mode==1,p;
    for(x=0;x<CS_FADE_WIDTH;x++) {
        uint16_t c=cs_fade_direction==0?CS_FADE_WIDTH-1-x:cs_fade_direction==2?x:
            cs_fade_direction>3?(x<CS_FADE_WIDTH/2?x:CS_FADE_WIDTH-1-x):0;
        cs_fade_table.col[x]=invert?(uint16_t)(CS_FADE_WIDTH-1-c):c;
    }
    for(y=0;y<CS_FADE_HEIGHT;y++) {
        uint16_t r=cs_fade_direction==1?CS_FADE_HEIGHT-1-y:cs_fade_direction==3?y:
            cs_fade_direction>3?(y<CS_FADE_HEIGHT/2?y:CS_FADE_HEIGHT-1-y):0;
        cs_fade_table.rows[y]=invert?(uint16_t)(0u-r):r;
    }
    /* With the attribute: base is a multiple of 4 and base+63 < 1024, so
     * (tile+k)|0x3c00 equals (tile|0x3c00)+k for k 0..3. */
    for(p=0;p<16;p++)cs_fade_table.tiles[p]=(base+(cs_fade_held?15:cs_fade_mode==1?15-p:p)*4)|0x3c00u;
    /* Block rows inside the dialogue window (rows first..first+7, first
     * even): only their two edge blocks. */
    if(cs_dialog_active){cs_fade_table.win_first=first/2;cs_fade_table.win_last=first/2+3;}else{cs_fade_table.win_first=255;cs_fade_table.win_last=0;}
    if(map!=scr_txt_font_map||!CS_FADE_BLOCKS())write_blocks(map);
}
void cs_fade_inventory_palette(uint8_t inventory) {
    /* BG3 palette7 is shared only by the wipe and inventory glyphs. Select
     * its owner at initialization or the existing forced-blank menu handoff;
     * do not add palette work to the live BG3/OAM transaction. */
    LoadCGRam((const unsigned char*)(inventory?cs_inventory_palette:fade_palette),56,8);
}
void cs_fade_committed(void) {
    if(cs_fade_pending&&!cs_inventory_active){cs_fade_pending=0;++cs_fade_commits;}
}
#endif
