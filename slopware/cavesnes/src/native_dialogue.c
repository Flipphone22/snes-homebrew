/* Upstream proportional glyphs on a bounded SNES 2bpp canvas. Two VRAM
 * images keep scrolling/clears atomic while guarded DMA spans several fields.
 * Ordinary C performs all layout, clipping and tile writes. */
#include "native_dialogue.h"
#ifdef CS_NATIVE65816
#include "native_inventory.h"
#include "native_fade.h"
#include "native_sprite_scene.h"
#include "native_present.h"
#include "../audio/game/sfx_cache.h"
/* With the inventory open these loops run for several fields (about thirteen
   in clears and glyphs) and must keep a streamed effect fed. The game is
   paused there; elsewhere (intro and in-game text) the timing is unchanged. */
#define DIALOG_POLL() do{if(cs_inventory_active)cs_sfx_stream_poll();}while(0)
#else
#define DIALOG_POLL()
#endif
/* Before the canvas changes: a finished frame with new text may still wait for
 * its VBlank (native_present.c). Script commands, which change the layout, wait
 * for every frame. */
#ifdef CS_NATIVE65816
#define OWN_CANVAS() do{if(cs_present_text)cs_present_finish();}while(0)
/* The same for what a waiting text map does not depend on. */
#define OWN_LAYOUT() do{if(cs_present_text==CS_PRESENT_CANVAS)cs_present_finish();}while(0)
#else
#define OWN_CANVAS()
#define OWN_LAYOUT()
#endif
#include "snes_video.h"
#include "vdp.h"
#ifdef CS_NATIVE65816
extern u8 pal_mode;
#endif
#include "native_fill.h"
#include <string.h>
#ifdef CS_NATIVE65816
#define CS_DIALOG_RAM __attribute__((section(".mos.far.bss.dialogue")))
#else
#define CS_DIALOG_RAM
#endif
uint8_t cs_dialog_pixels[CS_DIALOG_TILES][16] CS_DIALOG_RAM;
#define pixels cs_dialog_pixels
/* The canvas is stored column by column: 26 columns of eight tiles, of which
 * the window shows six. A group is one column, with a bit for each tile.
 * Scrolling only raises `scrolled`: line y is stored at line y+scrolled of its
 * column and uploads start that many lines further on, so what follows a
 * column never shows. The hidden lines hold a new line of text until it has
 * scrolled in; then everything moves up and scrolled is 0 again. */
#define GROUPS (CS_DIALOG_TILES/8)
#define SHOWN_TILES 0x3fu
#define HIDDEN_LINES 16u
#define PORTRAIT_GROUPS 6u
static uint8_t scrolled;
static uint8_t dirty[2][GROUPS];
/* The groups of each image that can be dirty: from upload_cursor up to
 * upload_end, which is 0 when nothing is. */
static uint8_t upload_cursor[2],upload_end[2];
/* The transfer list is built before VBlank. A run goes over neighbouring
 * groups and a few clean ones: setting up a transfer takes as long as sending
 * forty tiles. */
#define RUN_GROUPS 8             /* 1,024 bytes, as a row of sprite art */
typedef struct {
    const uint8_t *source;
    uint16_t destination,bytes;
    uint8_t group,next;          /* the first group, the one after the last */
    uint8_t keep_first,keep_last;/* bits of those two that stay dirty */
} DialogUpload;
static DialogUpload uploads[GROUPS/2];
static uint8_t upload_count,upload_head,upload_bank,upload_complete;
/* The plan in uploads[] is what plan_uploads would build now: nothing it
 * reads (dirty bits, ranges, the displayed image, upload progress) changed
 * since. The game loop runs prepare several times while a scene waits. */
static uint8_t plan_valid;
static uint8_t displayed,changed,map_ready;
/* A few new tiles (a typed glyph) go into the image on screen, in the VBlank
 * that shows their scene, instead of flipping to the other image: patching
 * says the plan is for that, scene_patch that the prepared scene reserved it. */
#define PATCH_BYTES 256u         /* at most, and as much again for the setup */
static uint8_t patching,scene_patch,flip_needed;
static uint16_t plan_bytes;
/* What map_wanted() said when the map was last set up: the window's place, and
 * whether the wipe or blank tiles are around it. 0: it must be set up again. */
static uint8_t map_filled;
static uint8_t portrait_enabled,layout_pending,image_ready,scene_queued;
static uint16_t requested_scene;
static uint8_t scene_presented;
uint8_t cs_dialog_active,cs_dialog_visible,cs_dialog_top;
uint16_t cs_dialog_commits;
extern uint16_t scr_txt_font_map[1024];
extern volatile uint8_t scr_txt_dirty;

/* Every tile holds the clear pattern (plane 0 clear, plane 1 set) and nothing
 * changed since: set by cs_dialog_clear's walk, cleared by every mark(). Every
 * write to pixels[] marks the tile it changes. */
static uint8_t canvas_blank;
#define BLANK_LINE 0xff00u       /* a tile's line as a word: plane 0, plane 1 */
/* A bit per tile that may hold something: all others are blank. */
static uint8_t inked[GROUPS];
/* The groups from up to end have changed. */
static void mark_range(uint8_t from,uint8_t end) {
    uint8_t image;
    plan_valid=0;
    for(image=0;image<2;image++) {
        if(!upload_end[image]||from<upload_cursor[image])upload_cursor[image]=from;
        if(end>upload_end[image])upload_end[image]=end;
    }
    changed=1;
    if(cs_dialog_active)image_ready=0;
}
static void mark_group(uint8_t group,uint8_t tiles) {
    if(!tiles)return;
    inked[group]|=tiles;canvas_blank=0;
    /* A tile that has scrolled in part shows in the one above, too. */
    if(scrolled)tiles|=tiles>>1;
    tiles&=SHOWN_TILES;
    if(!tiles)return;
    dirty[0][group]|=tiles;dirty[1][group]|=tiles;
    mark_range(group,group+1);
}
static void mark(uint16_t tile) {mark_group((uint8_t)(tile>>3),(uint8_t)(1u<<(tile&7)));}
/* Give every line of the chosen tiles of a group one value. Returns the tiles
 * that were different. */
#ifdef CS_NATIVE_ASM_HOTSPOTS
uint8_t cs_dialog_fill_asm(uint16_t group,uint16_t which,uint16_t line); /* port/native/scene_hotspots.S */
#define fill_tiles cs_dialog_fill_asm
#else
static uint8_t fill_tiles(uint8_t group,uint8_t which,uint16_t line) {
    uint16_t *p=(uint16_t *)pixels[(uint16_t)group*8];uint8_t bit,row,filled=0;
    for(bit=1;bit;bit<<=1) {
        uint16_t differs=0;
        if(!(which&bit)){p+=8;continue;}
        for(row=0;row<8;row++){differs|=*p^line;*p++=line;}
        if(differs)filled|=bit;
    }
    return filled;
}
#endif
/* Pixel (px,y) takes color (plane 0 bit 0, plane 1 bit 1; bit 0x80>>(px&7)
 * of the line's byte pair in column px>>3) unless px is off the canvas or in
 * the portrait's six columns while it shows; a tile is
 * marked when one of its bytes changes. put_bits does this for every pixel
 * of stored line y (0..CS_DIALOG_HEIGHT-1) whose bit is set in bits, bit 7 at
 * column x, one tile byte pair at a time; mark() leaves the same state
 * however often and in whatever order a tile is marked. It replaced a
 * per-pixel put(), one call per lit pixel (about 40 per character typed). */
static void put_bits(int16_t x,uint8_t y,uint8_t bits,uint8_t color) {
    int16_t low=portrait_enabled?48:0,tx;uint8_t shift,b;
    if(x<=low-8||x>=CS_DIALOG_WIDTH)return;
    if(x<low)bits&=(uint8_t)(0xffu>>(low-x));
    if(x>CS_DIALOG_WIDTH-8)bits&=(uint8_t)(0xff00u>>(CS_DIALOG_WIDTH-x));
    if(!bits)return;
    tx=(x+8)/8-1;shift=(uint8_t)((x+8)&7);
    for(b=0;b<2;b++,tx++) {
        uint8_t m=b?(uint8_t)(bits<<(8-shift)):(uint8_t)(bits>>shift),*p,lo,hi;uint16_t tile;
        if(b&&!shift)break;
        if(!m||tx<0||tx>=26)continue;
        tile=(uint16_t)tx*8+(y>>3);p=&pixels[tile][(y&7)*2];
        lo=(color&1)?(uint8_t)(p[0]|m):(uint8_t)(p[0]&~m);
        hi=(color&2)?(uint8_t)(p[1]|m):(uint8_t)(p[1]&~m);
        if(lo!=p[0]||hi!=p[1]){p[0]=lo;p[1]=hi;mark(tile);}
    }
}
/* The portrait's columns. While it shows, they are transparent and nothing
 * draws there. */
static void portrait_fill(uint8_t enabled) {
    uint16_t line=enabled?0:BLANK_LINE;uint8_t group;
    for(group=0;group<PORTRAIT_GROUPS;group++)mark_group(group,fill_tiles(group,255,line));
}
void cs_dialog_portrait(uint8_t enabled) {
    enabled=!!enabled;
    if(portrait_enabled==enabled)return;
    OWN_CANVAS();
    portrait_enabled=enabled;portrait_fill(enabled);
}
void cs_dialog_clear(void) {
    uint8_t group;
    OWN_CANVAS();
    /* A blank canvas stays as it is (opening a box cleared it twice, about
     * 30k instructions each); otherwise only tiles holding something else
     * are rewritten and marked. */
    if(!canvas_blank) {
        for(group=portrait_enabled?PORTRAIT_GROUPS:0;group<GROUPS;group++) {
            if(!(group&1))DIALOG_POLL();
            if(!inked[group])continue;
            mark_group(group,fill_tiles(group,inked[group],BLANK_LINE));
            inked[group]=0;
        }
        canvas_blank=1;
    }
    scrolled=0;
    changed=1;
    if(cs_dialog_active)image_ready=0;
}
void cs_dialog_init(void) {
    memset(inked,255,GROUPS);canvas_blank=portrait_enabled=0;
    /* Both blank images are resident before display is enabled. Opening an
     * empty window must not upload6656 bytes while its first text is typed. */
    cs_dialog_clear();
    dmaCopyVram(pixels,CS_VRAM_DIALOG_A_WORD,CS_VRAM_DIALOG_A_BYTES);
    dmaCopyVram(pixels,CS_VRAM_DIALOG_B0_WORD,CS_VRAM_DIALOG_B0_BYTES);
    dmaCopyVram(pixels[128],CS_VRAM_DIALOG_B1_WORD,CS_VRAM_DIALOG_B1_BYTES);
    memset(dirty,0,sizeof(dirty));
    upload_cursor[0]=upload_cursor[1]=upload_end[0]=upload_end[1]=0;plan_valid=0;
    changed=map_ready=image_ready=map_filled=patching=scene_patch=flip_needed=0;
}
void cs_dialog_open(uint8_t top) {
    OWN_CANVAS();
    cs_dialog_top=!!top;cs_dialog_active=1;map_ready=map_filled=0;cs_dialog_clear();
}
void cs_dialog_close(void) {
    OWN_CANVAS();
    cs_dialog_active=0;scr_txt_dirty=1;map_filled=0;
}
void cs_dialog_layout_wait(void) {
    OWN_LAYOUT();
    layout_pending=1;scene_queued=scene_presented=0;image_ready=!cs_dialog_active;
#ifdef CS_NATIVE65816
    /* A new request supersedes the old scene's cached UI reservation. Drain
       that scene first; window_update binds the replacement in collect(). */
    cs_native_sprite_dialog_bytes=0;
    cs_native_sprite_commit_total=cs_native_sprite_commit_bytes;
#endif
}
void cs_dialog_layout_scene(uint16_t frame) {
    if(layout_pending&&!scene_queued){requested_scene=frame;scene_queued=1;}
}
uint8_t cs_dialog_can_swap(uint16_t frame) {
    if(layout_pending)return !scene_queued||frame!=requested_scene||image_ready;
    return !cs_dialog_active||!changed||!map_ready||image_ready;
}
uint16_t cs_dialog_atomic_bytes(uint16_t frame) {
    scene_patch=patching&&!layout_pending;
    if(scene_patch)return PATCH_BYTES*2;
    if(!layout_pending)return cs_dialog_active&&changed&&map_ready?CS_VRAM_TEXT_UPLOAD_BYTES+CS_VRAM_DIALOG_FRAME_BYTES+24:0;
    if(!scene_queued||frame!=requested_scene)return 0;
    return cs_dialog_active?CS_VRAM_TEXT_UPLOAD_BYTES+CS_VRAM_DIALOG_FRAME_BYTES+24:CS_VRAM_TEXT_UPLOAD_BYTES+8;
}
uint8_t cs_dialog_scene_presented(uint16_t frame) {
    scene_presented=scene_queued&&(uint16_t)(frame-requested_scene)<0x8000u;
    return !layout_pending||scene_presented;
}
void cs_dialog_layout_done(void) {layout_pending=scene_queued=scene_presented=0;}
#define NEXT_COLUMN CS_DIALOG_HEIGHT /* a line is a word */
/* Draws lines of a glyph in color 1, a word at a time in the one or two tile
 * columns it covers, from byte place of the canvas on. Returns 1 when the left
 * column changed, plus 2 when the right one did. */
#ifdef CS_NATIVE_ASM_HOTSPOTS
uint16_t cs_dialog_glyph_asm(uint16_t place,uint16_t shift,const uint8_t *font,uint16_t rows); /* port/native/scene_hotspots.S */
_Static_assert(CS_DIALOG_HEIGHT==64,"glyph assembly: the next column is 128 bytes on");
#define glyph_lines cs_dialog_glyph_asm
#else
static uint8_t glyph_lines(uint16_t place,uint8_t shift,const uint8_t *font,uint8_t rows) {
    uint16_t *p=(uint16_t *)(pixels[0]+place);uint8_t changes=0;
    for(;rows;rows--,p++) {
        uint16_t both=(uint16_t)*font++<<shift,new;
        uint8_t ink=both>>8;
        new=(*p|ink)&~((uint16_t)ink<<8);
        if(new!=*p){*p=new;changes|=1;}
        ink=(uint8_t)both;
        if(ink) {
            new=(p[NEXT_COLUMN]|ink)&~((uint16_t)ink<<8);
            if(new!=p[NEXT_COLUMN]){p[NEXT_COLUMN]=new;changes|=2;}
        }
    }
    return changes;
}
#endif
/* A glyph wholly on the canvas and clear of the portrait: put_bits for its
 * twelve lines, tile by tile. */
static void glyph_inside(uint16_t x,uint16_t y,const uint8_t *font) {
    uint8_t shift=(uint8_t)(8-(x&7)),group=(uint8_t)(x>>3);
    uint8_t bit=(uint8_t)(1u<<(y>>3)),left=0,right=0,rows=12,part=(uint8_t)(8-(y&7));
    uint16_t place=(x&~7u)*16+y*2;
    while(rows) {
        uint8_t changes;
        if(part>rows)part=rows;
        changes=(uint8_t)glyph_lines(place,shift,font,part);
        if(changes&1)left|=bit;
        if(changes&2)right|=bit;
        bit<<=1;place+=(uint16_t)part*2;font+=part;
        rows-=part;part=8;
    }
    mark_group(group,left);
    mark_group((uint8_t)(group+1),right);
}
int16_t cs_dialog_glyph(int16_t x,int16_t y,uint8_t c) {
    uint8_t row,index;
    if(c<32 || c>127) return 4;
    index=c-32;
    OWN_CANVAS();
    y+=scrolled;
    if(x>=(portrait_enabled?48:0)&&x<=CS_DIALOG_WIDTH-8&&y>=0&&y<=CS_DIALOG_HEIGHT-12) {
        glyph_inside((uint16_t)x,(uint16_t)y,&cs_dialog_font[(uint16_t)index*12]);
        DIALOG_POLL();
        return cs_dialog_widths[index];
    }
    for(row=0;row<12;row++) {
        uint8_t bits=cs_dialog_font[(uint16_t)index*12+row];
        /* Wide signed intermediates avoid overflow for hostile positions. */
        int32_t py=(int32_t)y+row;
        if(bits&&py>=0&&py<CS_DIALOG_HEIGHT)put_bits(x,(uint8_t)py,bits,1);
    }
    DIALOG_POLL();
    return cs_dialog_widths[index];
}
/* cs_dialog_erase for up to eight columns wholly on the canvas and clear of the
 * portrait. */
static void erase_inside(uint16_t x,uint16_t y,uint8_t width,uint8_t height) {
    uint16_t both=(uint16_t)(uint8_t)(0xff00u>>width)<<(8-(x&7));
    uint16_t left=both&0xff00u,right=both<<8; /* as plane 1 of a tile's line */
    uint16_t tile=(x&~7u)+(y>>3);uint8_t line=y&7,changes=0;
    uint16_t *p=(uint16_t *)pixels[tile]+line;
    while(height--) {
        uint16_t new=(*p|left)&~(left>>8);
        if(new!=*p){*p=new;changes|=1;}
        if(right) {
            new=(p[NEXT_COLUMN]|right)&~(right>>8);
            if(new!=p[NEXT_COLUMN]){p[NEXT_COLUMN]=new;changes|=2;}
        }
        p++;
        if(++line==8||!height) {
            if(changes&1)mark(tile);
            if(changes&2)mark(tile+8);
            line=changes=0;++tile;
        }
    }
}
void cs_dialog_erase(int16_t x,int16_t y,uint8_t width,uint8_t height) {
    uint16_t row,col;
    OWN_CANVAS();
    y+=scrolled;
    if(height&&width&&width<=8&&x>=(portrait_enabled?48:0)&&x<=CS_DIALOG_WIDTH-8&&y>=0&&y+height<=CS_DIALOG_HEIGHT) {
        erase_inside((uint16_t)x,(uint16_t)y,width,height);
        DIALOG_POLL();
        return;
    }
    for(row=0;row<height;row++) {
        int32_t py=(int32_t)y+row;
        /* Eight columns at a time, as put() would set them one by one. */
        if(py>=0&&py<CS_DIALOG_HEIGHT)for(col=0;col<width;col+=8) {
            int32_t px=(int32_t)x+col;uint8_t n=width-col<8?(uint8_t)(width-col):8;
            if(px>-8&&px<CS_DIALOG_WIDTH)put_bits((int16_t)px,(uint8_t)py,(uint8_t)(0xff00u>>n),2);
        }
        DIALOG_POLL();
    }
}
/* Move the chosen tiles of a column up by the hidden lines, two tiles. */
#ifdef CS_NATIVE_ASM_HOTSPOTS
void cs_dialog_rise_asm(uint16_t group,uint16_t which); /* port/native/scene_hotspots.S */
_Static_assert(HIDDEN_LINES==16&&BLANK_LINE==0xff00u,"dialogue scroll assembly");
#define rise cs_dialog_rise_asm
#else
static void rise(uint8_t group,uint8_t which) {
    uint8_t tile;
    for(tile=0;tile<8;tile++) {
        uint8_t *to=pixels[(uint16_t)group*8+tile];
        if(!(which&(1u<<tile)))continue;
        if(tile<6)memcpy(to,to+32,16);
        else fill_tiles(group,(uint8_t)(1u<<tile),BLANK_LINE);
    }
}
#endif
void cs_dialog_scroll(uint8_t count) {
    uint8_t group,first=GROUPS,last=0,rises;
    OWN_CANVAS();
    if(count>=CS_DIALOG_HEIGHT){cs_dialog_clear();return;}
    if(!count)return;
    scrolled+=count;rises=scrolled/HIDDEN_LINES;scrolled%=HIDDEN_LINES;
    for(group=portrait_enabled?PORTRAIT_GROUPS:0;group<GROUPS;group++) {
        uint8_t n;
        if(!(group&3))DIALOG_POLL();
        if(!inked[group])continue;
        for(n=0;n<rises;n++) {
            uint8_t risen=inked[group]>>2;
            rise(group,inked[group]|risen);inked[group]=risen;
        }
        dirty[0][group]|=SHOWN_TILES;dirty[1][group]|=SHOWN_TILES;
        if(first==GROUPS)first=group;
        last=group;
    }
    if(first<GROUPS)mark_range(first,last+1);
}
static uint16_t address(uint8_t bank,uint16_t tile) {
    if(!bank)return CS_VRAM_DIALOG_A_WORD+tile*8;
    if(tile<128)return CS_VRAM_DIALOG_B0_WORD+tile*8;
    return CS_VRAM_DIALOG_B1_WORD+(tile-128)*8;
}
static void plan_uploads(uint8_t target) {
    const uint8_t *bits=dirty[target];DialogUpload *run=uploads;
    uint16_t group=upload_cursor[target],end=upload_end[target],total=0,limit=CS_DIALOG_VBLANK_BYTES;
    if(plan_valid&&upload_bank==target)return;
#ifdef CS_NATIVE65816
    if(pal_mode)limit=sizeof(pixels); /* its VBlank has room for the whole canvas */
#endif
    plan_valid=1;
    upload_bank=target;upload_count=upload_head=0;upload_complete=1;
    while(group<end) {
        uint16_t next=group,last=group,first=group*8,stop,bit,keep;
        if(!bits[group]){++group;continue;}
        /* Up to three clean groups; image 1 goes on elsewhere from tile 128. */
        while(++next<end&&next<=last+3&&next<group+RUN_GROUPS&&!(target&&next==16))if(bits[next])last=next;
        /* Without the clean tiles at both ends. */
        for(bit=1,keep=0;!(bits[group]&bit);bit<<=1){keep|=bit;++first;}
        run->keep_first=keep;stop=last*8+8;
        for(bit=128,keep=0;!(bits[last]&bit);bit>>=1){keep|=bit;--stop;}
        run->keep_last=keep;
        run->bytes=(stop-first)*16;total+=run->bytes;
        if(total>limit){upload_complete=0;break;}
        run->source=pixels[first]+scrolled*2u;run->destination=address(target,first);
        run->group=group;run->next=group=last+1;
        ++run;++upload_count;
    }
    plan_bytes=total;
}
/* The map cells of the canvas, six rows of 26, for each image. Canvas tile i
 * shows at row i%8, column i/8; image 1 continues at its second segment from
 * tile 128. */
#define CANVAS_CELL(word,i) (uint16_t)((((word)-CS_VRAM_DIALOG_BASE_WORD)/8+(i))|0x2000u|(4u<<10))
#define CELL_A(i) CANVAS_CELL(CS_VRAM_DIALOG_A_WORD,i)
#define CELL_B(i) ((i)<128?CANVAS_CELL(CS_VRAM_DIALOG_B0_WORD,i):CANVAS_CELL(CS_VRAM_DIALOG_B1_WORD,(i)-128))
#define CELLS_13(cell,i) cell((i)),cell((i)+8),cell((i)+16),cell((i)+24),cell((i)+32),cell((i)+40),cell((i)+48),\
    cell((i)+56),cell((i)+64),cell((i)+72),cell((i)+80),cell((i)+88),cell((i)+96)
#define CELL_ROW(cell,row) {CELLS_13(cell,row),CELLS_13(cell,(row)+104)}
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* port/native/scene_hotspots.S: copy a row of cs_dialog_cells to
 * scr_txt_font_map; both places are byte offsets. */
void cs_dialog_row_asm(uint16_t from,uint16_t to);
#define canvas_cells cs_dialog_cells
#else
static
#endif
const uint16_t canvas_cells[2][6][26]={
    {CELL_ROW(CELL_A,0),CELL_ROW(CELL_A,1),CELL_ROW(CELL_A,2),CELL_ROW(CELL_A,3),CELL_ROW(CELL_A,4),CELL_ROW(CELL_A,5)},
    {CELL_ROW(CELL_B,0),CELL_ROW(CELL_B,1),CELL_ROW(CELL_B,2),CELL_ROW(CELL_B,3),CELL_ROW(CELL_B,4),CELL_ROW(CELL_B,5)}
};
void cs_dialog_map_changed(void) {OWN_CANVAS();map_ready=map_filled=0;changed=flip_needed=1;}
/* The wipe took a step: the window and its frame stay as they are. */
void cs_dialog_wipe_changed(void) {OWN_LAYOUT();map_ready=0;changed=flip_needed=1;}
/* What map_filled says when the map around the canvas is right: which window
 * it has, and whether the cells around that are blank or the wipe's. */
#define MAP_WIPED 0x80u
static uint8_t map_wanted(void) {
#ifdef CS_NATIVE65816
    if((cs_fade_mode||cs_fade_held)&&!cs_inventory_active)return (cs_dialog_top+1)|MAP_WIPED;
#endif
    return cs_dialog_top+1;
}
#ifdef CS_NATIVE65816
/* The finished map for each place of the window (bottom, top) and each image of
 * the canvas. Only a wipe and the inventory need another one, which map() makes
 * in scr_txt_font_map. Aligned, so that no transfer meets the end of a bank. */
#define FRAME_CELL(frame) (uint16_t)(((CS_VRAM_DIALOG_FRAME_WORD-CS_VRAM_DIALOG_BASE_WORD)/8+(frame))|\
    0x2000u|(CS_DIALOG_FRAME_PAL(frame)<<10))
#define BLANK_CELL (uint16_t)((CS_VRAM_DIALOG_FRAME_WORD-CS_VRAM_DIALOG_BASE_WORD)/8+9)
#define TWICE(cells) cells,cells
#define BLANKS_4 TWICE(TWICE(BLANK_CELL))
#define BLANK_ROW {TWICE(TWICE(TWICE(BLANKS_4)))}
#define FRAME_CELLS_13(frame) TWICE(TWICE(TWICE(FRAME_CELL(frame)))),TWICE(TWICE(FRAME_CELL(frame))),FRAME_CELL(frame)
#define EDGE_ROW(frame) {TWICE(BLANK_CELL),FRAME_CELL(frame),TWICE(FRAME_CELLS_13((frame)+1)),FRAME_CELL((frame)+2),TWICE(BLANK_CELL)}
#define TEXT_ROW(cell,row) {TWICE(BLANK_CELL),FRAME_CELL(3),CELLS_13(cell,row),CELLS_13(cell,(row)+104),FRAME_CELL(5),TWICE(BLANK_CELL)}
#define WINDOW_ROWS(cell) EDGE_ROW(0),TEXT_ROW(cell,0),TEXT_ROW(cell,1),TEXT_ROW(cell,2),\
    TEXT_ROW(cell,3),TEXT_ROW(cell,4),TEXT_ROW(cell,5),EDGE_ROW(6)
#define BLANK_ROWS_4 TWICE(TWICE(BLANK_ROW))
#define BLANK_ROWS_20 TWICE(TWICE(BLANK_ROWS_4)),BLANK_ROWS_4
static const uint16_t window_maps[2][2][28][32] __attribute__((aligned(8192)))={
    {{BLANK_ROWS_20,WINDOW_ROWS(CELL_A)},{BLANK_ROWS_20,WINDOW_ROWS(CELL_B)}},
    {{WINDOW_ROWS(CELL_A),BLANK_ROWS_20},{WINDOW_ROWS(CELL_B),BLANK_ROWS_20}}
};
_Static_assert(sizeof(window_maps[0][0])==CS_VRAM_TEXT_UPLOAD_BYTES&&sizeof(window_maps)<=8192,"window maps");
#endif
/* The map the next commit sends. */
static const uint16_t *map_source=scr_txt_font_map;
static uint16_t frame_cell(uint8_t frame) {
    return ((CS_VRAM_DIALOG_FRAME_WORD-CS_VRAM_DIALOG_BASE_WORD)/8+frame)|
        (0x2000u+((uint16_t)cs_dialog_frame_pal[frame]<<10));
}
/* The 28 cells of the window's top or bottom row. */
static void frame_row(uint16_t *cell,uint8_t frame) {
    cell[0]=frame_cell(frame);
    fill_words(cell+1,frame_cell(frame+1),26);
    cell[27]=frame_cell(frame+2);
}
static void map(uint8_t bank) {
    uint16_t row,first=cs_dialog_top?0:20;
    uint8_t wanted=map_wanted();
#ifdef CS_NATIVE65816
    if(!(wanted&MAP_WIPED)&&!cs_inventory_active) {
        map_source=window_maps[cs_dialog_top][bank][0];map_filled=wanted;
        return;
    }
    if(map_source!=scr_txt_font_map){map_source=scr_txt_font_map;map_filled=0;}
    cs_text_map_blank=0;
#endif
    /* Tile zero aliases the live stage map under this character base. Use
     * the explicitly uploaded blank tile for every transparent outside cell. */
    if(map_filled!=wanted) {
        /* Everything blank (a wipe writes every cell itself), then the window's frame: row 0 uses frame tiles
         * 0,1,2 (left, middle, right), rows 1..6 3,4,5 and row 7 6,7,8. */
        uint16_t *cell=&scr_txt_font_map[first*32+2],left=frame_cell(3),right=frame_cell(5);
        if(!(wanted&MAP_WIPED))fill_words(scr_txt_font_map,(CS_VRAM_DIALOG_FRAME_WORD-CS_VRAM_DIALOG_BASE_WORD)/8+9,1024);
        frame_row(cell,0);
        for(row=1;row<7;row++){cell+=32;cell[0]=left;cell[27]=right;}
        frame_row(cell+32,6);
    }
    for(row=0;row<6;row++) {
        uint16_t to=(first+1+row)*32+3;
#ifdef CS_NATIVE_ASM_HOTSPOTS
        cs_dialog_row_asm((bank?sizeof(canvas_cells[0]):0)+row*sizeof(canvas_cells[0][0]),to*2);
#else
        memcpy(&scr_txt_font_map[to],canvas_cells[bank][row],sizeof(canvas_cells[bank][row]));
#endif
    }
    if(map_filled==wanted)return;
    map_filled=wanted;
#ifdef CS_NATIVE65816
    cs_fade_map_stale=1; /* the wipe's cells are blank now */
    cs_inventory_map(scr_txt_font_map);
    if(cs_inventory_active)map_filled=0;
#endif
}
/* The map on screen is the finished one, and the new tiles are few. */
static uint8_t plan_patch(void) {
#ifdef CS_NATIVE65816
    if(!cs_native_sprite_active||!cs_dialog_visible||layout_pending||map_ready||flip_needed||
       map_filled!=map_wanted()||cs_inventory_active||cs_fade_mode)return 0;
    /* More than three columns are never that few. */
    if(upload_end[displayed]>upload_cursor[displayed]+3)return 0;
    plan_uploads(displayed);
    if(upload_complete&&plan_bytes<=PATCH_BYTES)return 1;
    plan_valid=0;
#endif
    return 0;
}
void cs_dialog_prepare(void) {
    patching=cs_dialog_active&&changed&&plan_patch();
    if(!patching) {
        if(cs_dialog_active&&changed&&!map_ready){map(displayed^1);map_ready=1;}
        if(cs_dialog_active&&changed&&map_ready)plan_uploads(displayed^1);
    }
    if(cs_dialog_active)image_ready=patching||!upload_end[displayed^1];
#ifdef CS_NATIVE65816
    cs_fade_prepare_map(scr_txt_font_map);
#endif
}
static void upload_run(uint8_t target) {
    const DialogUpload *run=&uploads[upload_head];
    uint8_t group=run->group,last=run->next-1,*tiles=&dirty[target][group];
    dmaCopyVram(run->source,run->destination,run->bytes);
    if(group==last)*tiles&=run->keep_first|run->keep_last;
    else {
        *tiles&=run->keep_first;
        while(++group<last)*++tiles=0;
        *++tiles&=run->keep_last;
    }
    upload_cursor[target]=run->next;++upload_head;plan_valid=0;
}
/* Called only when the complete canvas is ready and its map/frame/palette
 * bytes have been reserved, together with OAM, by the scene uploader. */
void cs_dialog_commit_reserved(void) {
    uint8_t target=displayed^1;
    if(patching) {
        while(upload_head<upload_count)upload_run(displayed);
        upload_end[displayed]=0;
        changed=patching=0;scr_txt_dirty=0;++cs_dialog_commits;
        image_ready=!upload_end[target];
        return;
    }
    /* More text came after the scene had reserved a patch: the next one's. */
    if(scene_patch)return;
    flip_needed=0;
    dmaCopyVram(cs_dialog_frame,CS_VRAM_DIALOG_FRAME_WORD,CS_VRAM_DIALOG_FRAME_BYTES);
    LoadCGRam((const unsigned char*)cs_dialog_palettes,32,24);
    dmaCopyVram(map_source,CS_VRAM_TEXT_MAP_WORD,CS_VRAM_TEXT_UPLOAD_BYTES);
    bgSetGfxPtr(2,CS_VRAM_DIALOG_BASE_WORD);bgSetScroll(2,0,0);
    displayed=target;plan_valid=0;cs_dialog_visible=1;++cs_dialog_commits;scr_txt_dirty=0;changed=0;
    cs_dialog_layout_done();map_ready=0;
    image_ready=!upload_end[displayed^1];
#ifdef CS_NATIVE65816
    cs_fade_committed();
#endif
}
#ifdef CS_NATIVE65816
/* For a frame that is to wait for its VBlank: the time its text needs there,
 * in bytes, or CS_DIALOG_NOT_LATE when it must take the ordinary path. */
uint16_t cs_dialog_late_bytes(void) {
    uint16_t bytes=0;uint8_t target=displayed^1,i;
    if(!cs_dialog_active)return CS_DIALOG_NOT_LATE;
    if(layout_pending||!cs_dialog_visible) {
        /* The window opens or moves with this frame, if with any. */
        if(!layout_pending||!changed||cs_inventory_active||!cs_native_sprite_dialog_bytes)return CS_DIALOG_NOT_LATE;
    }
    if(!changed)return 0;
    /* This frame can start late in a VBlank, so the setup of the transfers
     * counts in full: about 5,000 clocks each, or 640 bytes. */
    if(patching)return PATCH_BYTES*2+1280;
    if(!map_ready)return CS_DIALOG_NOT_LATE;
    if(upload_end[target]) {
        if(!plan_valid||upload_bank!=target||!upload_complete)return CS_DIALOG_NOT_LATE;
        for(i=upload_head;i<upload_count;i++)bytes+=uploads[i].bytes+736;
    }
    return bytes+CS_VRAM_TEXT_UPLOAD_BYTES+CS_VRAM_DIALOG_FRAME_BYTES+24+512;
}
/* In that VBlank, which has the time. */
void cs_dialog_late_commit(void) {
    uint8_t target=displayed^1;
    if(!patching&&upload_end[target]) {
        while(upload_head<upload_count)upload_run(target);
        upload_end[target]=0;
    }
    cs_dialog_commit_reserved();
}
#endif
void cs_dialog_vblank(void) {
    uint8_t target=displayed^1;
    if(!cs_dialog_active||!changed||!map_ready)return;
    if(target!=upload_bank)return;
    while(upload_head<upload_count) {
        if(!snes_video_can_upload(uploads[upload_head].bytes+SCROLL_BYTES))return;
        upload_run(target);
    }
    if(!upload_complete)return;
    upload_end[target]=0;image_ready=1;plan_valid=0;
#ifdef CS_NATIVE65816
    cs_native_sprite_ui_ready=1;
#endif
    /* Native glyph changes, not just layout changes, use the reserved
     * map/OAM handoff. A standalone map flip after OAM can starve on NTSC. */
#ifdef CS_NATIVE65816
    if(cs_native_sprite_active)return;
#endif
    /* Layout changes commit inside the OAM transaction. A second independent
     * time check after OAM can starve forever on the shorter NTSC blank. */
    if(layout_pending)return;
    if(!snes_video_can_upload(CS_VRAM_TEXT_UPLOAD_BYTES+CS_VRAM_DIALOG_FRAME_BYTES+24))return;
    cs_dialog_commit_reserved();
}
