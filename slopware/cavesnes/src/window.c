#include "common.h"

#include "audio.h"
//#include "dma.h"
#include "entity.h"
#include "gamemode.h"
#include "hud.h"
#include "joy.h"
#include "kanji.h"
//#include "memory.h"
#include "player.h"
//#include "resources.h"
#include "sheet.h"
#include "system.h"
#include "tables.h"
#include "tsc.h"
#include "vdp.h"
//#include "xgm.h"

#include "window.h"
#include "native_sprite_scene.h"
#include "native_sprite_data.h"
#include "native_present.h"
#include "native_dialogue.h"
#include "native_teleport.h"

#include <stdio.h>
// Window location
#define WINDOW_X1 2
#define WINDOW_X2 29
#define WINDOW_Y1 20
#define WINDOW_Y2 27
// Text area location within window
#define TEXT_X1 (WINDOW_X1 + 1)
#define TEXT_X2 (WINDOW_X2 - 1)
#define TEXT_Y1 (WINDOW_Y1 + 1)
#define TEXT_Y2 (WINDOW_Y2 - 1)
#define TEXT_X1_FACE (WINDOW_X1 + 8)
// On top
#define WINDOW_Y1_TOP 0
#define WINDOW_Y2_TOP 7
#define TEXT_Y1_TOP (WINDOW_Y1_TOP + 1)
#define TEXT_Y2_TOP (WINDOW_Y2_TOP - 1)
// Prompt window location
#define PROMPT_X 22
#define PROMPT_Y 17

#define ITEM_Y_START	(SCREEN_HALF_H + 128)
#define ITEM_Y_END		(SCREEN_HALF_H + 12 + 128)

const uint8_t ITEM_PAL[40] = {
	0, 0, 1, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 1, 0, 0,
	0, 0, 1, 1, 0, 1, 1, 1,
	0, 1, 0, 1, 0, 0, 0, 0,
	1, 0, 0, 1, 0, 1, 1, 1,
};

uint8_t windowOpen = FALSE;
uint16_t showingFace = 0;

uint8_t textMode = TM_NORMAL;

uint8_t windowText[3][36];
uint8_t textRow, textColumn;
uint8_t windowTextTick = 0;
uint8_t spaceCounter = 0, spaceOffset = 0;

static uint8_t promptWait, promptOpen, showingWeapon;
uint8_t promptAnswer = TRUE;
VDPSprite promptSpr[2], handSpr;

uint16_t showingItem = 0;

uint8_t blinkTime = 0;

uint8_t windowOnTop = 0;
int16_t textPixelX;
static uint16_t scroll_debt;
static uint8_t cursorDrawn,faceStep;

static const uint16_t native_faces[FACE_COUNT]={0,
CS_SPR_Face01,CS_SPR_Face02,CS_SPR_Face03,CS_SPR_Face04,CS_SPR_Face05,CS_SPR_Face06,CS_SPR_Face07,CS_SPR_Face08,CS_SPR_Face09,CS_SPR_Face10,CS_SPR_Face11,CS_SPR_Face12,CS_SPR_Face13,CS_SPR_Face14,CS_SPR_Face15,CS_SPR_Face16,CS_SPR_Face17,CS_SPR_Face18,CS_SPR_Face19,CS_SPR_Face20,CS_SPR_Face21,CS_SPR_Face22,CS_SPR_Face23,CS_SPR_Face24,CS_SPR_Face25,CS_SPR_Face26,CS_SPR_Face27,CS_SPR_Face28,CS_SPR_Face29};
static void layout_wait(void) {
#ifdef CS_NATIVE65816
    if(cs_native_sprite_active)cs_dialog_layout_wait();
#endif
}



void window_clear_text();
void window_draw_face();

void window_open(uint8_t mode) {
    uint8_t layout_change=!windowOpen||windowOnTop!=!!mode||(paused&&showingFace);
    mapNameTTL=0;windowOnTop=!!mode;hud_hide();
    if(paused)showingFace=0;
    cs_dialog_open(windowOnTop);cs_dialog_portrait(!!showingFace);window_clear_text();
    if(layout_change)layout_wait();
    if(textMode==TM_MSG)textMode=TM_NORMAL;
    windowOpen=TRUE;
}

uint8_t window_is_open() {
	return windowOpen;
}

void window_clear(void) {window_clear_text();}
void window_clear_text(void) {
    textRow=textColumn=spaceCounter=spaceOffset=0;
    textPixelX=showingFace?56:0;scroll_debt=0;blinkTime=cursorDrawn=0;
    memset(windowText,' ',sizeof(windowText));cs_dialog_clear();
}

void window_close() {
	if(!paused) {
	    vdp_set_window(0, 0);
        hud_force_redraw();
	}
	window_clear_text();
    cs_dialog_close();consoleClear();layout_wait();
	showingItem = 0;
	promptOpen = FALSE;
	windowOpen = FALSE;
    //if(textMode == TM_MSG) textMode = TM_NORMAL;
}

void window_set_face(uint16_t face,uint8_t open) {
    uint8_t had_portrait;
    if(paused)return;
    if(open&&!windowOpen)window_open(windowOnTop);
    if(face>=FACE_COUNT)face=0;
    had_portrait=showingFace>0&&showingFace<FACE_COUNT;
    if(showingFace!=face){showingFace=face;faceStep=0;}
    textPixelX=showingFace?56:0;
    cs_dialog_portrait(!!showingFace);
    if(had_portrait!=!!showingFace)layout_wait();
}

static void draw_char(uint8_t c) {
    window_clear_cursor();
    if(c=='\n') {
        if(textRow<2)++textRow;
        else {
            scroll_debt+=16;
            /* Upstream fast-forward debt fix: never draw beyond the gutter. */
            while(scroll_debt>16){cs_dialog_scroll(16);scroll_debt-=16;}
        }
        textColumn=spaceCounter=spaceOffset=0;textPixelX=showingFace?56:0;
    } else {
        int16_t advance=cs_dialog_glyph(textPixelX,textRow*16+scroll_debt,c);
        if(textPixelX<CS_DIALOG_WIDTH+8)textPixelX+=advance;
        if(textColumn<255)++textColumn;
    }
}

#ifdef CS_NATIVE65816
/* Characters typed while the canvas still belongs to a finished frame. */
#define LATE_CHARS 32
static uint8_t late_chars[LATE_CHARS] __attribute__((section(".mos.far.bss.window")));
static uint8_t late_count;
void window_draw_late_chars(void) {
    uint8_t count=late_count;
    late_count=0;
    for(uint8_t i=0;i<count;i++) draw_char(late_chars[i]);
}
void window_draw_char(uint8_t c) {
    if(cs_present_text && late_count<LATE_CHARS) {late_chars[late_count++]=c;return;}
    if(late_count) window_draw_late_chars();
    draw_char(c);
}
#else
void window_draw_late_chars(void) {}
void window_draw_char(uint8_t c) {draw_char(c);}
#endif

void window_draw_jchar(uint8_t iskanji, uint16_t c) {
	if(!iskanji && c == '\n') {
        //vdp_map_xy(VDP_PLAN_W, WINDOW_ATTR(4), x, y);
        //vdp_map_xy(VDP_PLAN_W, WINDOW_ATTR(4), x, y+1);
		textRow++;
		textColumn = 0;
        cjk_newline();
		if(textRow > 2) {
            uint16_t msgTextX = showingFace ? TEXT_X1_FACE : TEXT_X1;
            uint16_t msgTextY = windowOnTop ? TEXT_Y1_TOP : TEXT_Y1;
            uint16_t msgTextW = showingFace ? 29 : 36;
            cjk_winscroll(msgTextX, msgTextY);
            vdp_map_fill_rect(VDP_PLAN_W, WINDOW_ATTR(4), msgTextX, msgTextY+4, msgTextW, 2, 0);
            textRow = 2;
		}
		return;
	}
	if(iskanji) c += 0x100;
	// Figure out where this char is gonna go
	uint8_t msgTextX = showingFace ? TEXT_X1_FACE : TEXT_X1;
	msgTextX += textColumn + (textColumn >> 1); // * 1.5
	uint8_t msgTextY = (windowOnTop ? TEXT_Y1_TOP : TEXT_Y1) + textRow * 2;
	// And draw it
    cjk_draw(VDP_PLAN_W, c, msgTextX, msgTextY, 2, FALSE);
    textColumn++;
}

void window_scroll_text(void) {
    cs_dialog_scroll(16);textRow=2;textColumn=spaceCounter=spaceOffset=0;
    textPixelX=showingFace?56:0;
}

uint8_t window_get_textmode() {
	return textMode;
}

void window_clear_cursor(void) {
    if(cursorDrawn)cs_dialog_erase(textPixelX,textRow*16,8,12);
    cursorDrawn=0;blinkTime=0;
}

void window_set_textmode(uint8_t mode) {
	textMode = mode;
}

uint8_t window_tick() {
	if(textMode > 0) return TRUE;
	windowTextTick++;
	if(windowTextTick > 2 || (windowTextTick > 1 && ((joystate&btn[cfg_btn_jump]) || (joystate&btn[cfg_btn_shoot])))) {
		windowTextTick = 0;
		return TRUE;
	} else {
		return FALSE;
	}
}

/* Native frames retain the original PNG colors; no fixed-tile uploads. */
static void window_native_frame(uint16_t sprite,uint16_t frame,int16_t x,int16_t y) {
#ifdef CS_NATIVE65816
    const CSNativeSprite *s=&cs_native_sprites[sprite];
    cs_native_sprite_frame(sprite,s->first+frame,x,y,0,0,0);
#else
    (void)sprite;(void)frame;(void)x;(void)y;
#endif
}

void window_prompt_open() {
	promptAnswer = TRUE; // Yes is default
	promptWait = 0;
	promptOpen = TRUE;
	sound_play(SND_MENU_PROMPT, 5);
	// Load hand sprite and move next to yes
	handSpr = (VDPSprite) {
		.size = SPRITE_SIZE(2, 2),
		.attr = TILE_ATTR(PAL0,1,0,0,TILE_PROMPTINDEX)
	};
	int16_t cursor_x = (PROMPT_X << 3) - 9;
	if(!promptAnswer) cursor_x += cfg_language == LANG_JA ? 26 : 34; // "いいえ" starts more left than "No"
	int16_t cursor_y = (PROMPT_Y << 3) + 4;
	sprite_pos(handSpr, cursor_x, cursor_y);
	// Start prompt box 8px below final position (CSE2: slides up 4px/frame for 2 frames)
	int16_t initial_ofs = 8;
	promptSpr[0] = (VDPSprite) {
		.x = tile_to_pixel(PROMPT_X) + 128,
		.y = tile_to_pixel(PROMPT_Y) + 128 + initial_ofs,
		.size = SPRITE_SIZE(4, 3) | (9 << 4),
		.attr = TILE_ATTR(PAL0,1,0,0,TILE_PROMPTINDEX+4)
	};
	promptSpr[1] = (VDPSprite) {
		.x = tile_to_pixel(PROMPT_X) + 32 + 128,
		.y = tile_to_pixel(PROMPT_Y) + 128 + initial_ofs,
		.size = SPRITE_SIZE(4, 3) | (9 << 4),
		.attr = TILE_ATTR(PAL0,1,0,0,TILE_PROMPTINDEX+20)
	};

}

void window_prompt_close() {
	promptOpen = FALSE;
	window_clear();
}

uint8_t window_prompt_answer() {
	return promptAnswer;
}

uint8_t window_prompt_update() {
	if(!promptOpen) return FALSE;
	promptWait++;

	// CSE2: slide prompt box up 4px/frame for first 2 frames
	int16_t y_ofs = 0;
	if (promptWait < 2)
		y_ofs = (2 - promptWait) * 4; // wait=1 → +4, wait=2 → 0
    if(promptWait > 200) promptWait = 200;
	promptSpr[0].y = tile_to_pixel(PROMPT_Y) + 128 + y_ofs;
	promptSpr[1].y = tile_to_pixel(PROMPT_Y) + 128 + y_ofs;

	// Only process input after wait > 16 (CSE2 behavior)
	if (promptWait > 16) {
		if (joy_pressed(btn[cfg_btn_jump])) {
			sound_play(SND_MENU_SELECT, 5);
			window_prompt_close();
			return TRUE;
		} else if (joy_pressed(BUTTON_LEFT) || joy_pressed(BUTTON_RIGHT)) {
			promptAnswer = !promptAnswer;
			sound_play(SND_MENU_MOVE, 5);
			int16_t cursor_x = (PROMPT_X << 3) - 9;
			if (!promptAnswer) cursor_x += cfg_language == LANG_JA ? 26 : 34;
			int16_t cursor_y = (PROMPT_Y << 3) + 4;
			sprite_pos(handSpr, cursor_x, cursor_y);
		}
	}

	/* One atomic group: cursor precedes panel, preserving source OBJ order. */
#ifdef CS_NATIVE65816
    cs_native_sprite_group_begin(3);
    if(promptWait >= 16) window_native_frame(CS_SPR_Pointer,0,handSpr.x-128,handSpr.y-128);
    window_native_frame(cfg_language==LANG_JA?CS_SPR_J_Prompt:CS_SPR_Prompt,0,
                        promptSpr[0].x-128,promptSpr[0].y-128);
    cs_native_sprite_group_end();
#else
    if(promptWait >= 16) vdp_sprite_add(&handSpr);
    vdp_sprites_add(promptSpr,2);
#endif
    return FALSE;
}

void window_draw_face(void) {cs_dialog_portrait(showingFace>0&&showingFace<FACE_COUNT);}

/* Match upstream popup motion and centering; use the complete source image
 * instead of the GBA's padded/repacked hardware sprite halves. */
void window_show_item(uint16_t item) {
    showingItem=0;showingWeapon=FALSE;
    if(!item || item>=sizeof(ITEM_PAL)) return;
    if(item>=(uint16_t)cs_native_sprites[CS_SPR_ItemImage].frames*cs_native_sprites[CS_SPR_ItemImage].animations ||
       item>=(uint16_t)cs_native_sprites[CS_SPR_ItemImageG].frames*cs_native_sprites[CS_SPR_ItemImageG].animations) return;
    showingItem=item;
    handSpr=(VDPSprite){.x=SCREEN_HALF_W-12+128,.y=ITEM_Y_START-16};
}
void window_show_weapon(uint16_t item) {
    showingItem=0;showingWeapon=TRUE;
    if(!item || item>=cs_native_sprites[CS_SPR_ArmsImage].frames) return;
    showingItem=item;
    handSpr=(VDPSprite){.x=SCREEN_HALF_W-8+128,.y=ITEM_Y_START-16};
}
static void window_draw_item(void) {
    if(!showingItem) return;
    if(handSpr.y<ITEM_Y_END-16) ++handSpr.y;
#ifdef CS_NATIVE65816
    cs_native_sprite_group_begin(3);
    window_native_frame(showingWeapon?CS_SPR_ArmsImage:
                        ITEM_PAL[showingItem]?CS_SPR_ItemImageG:CS_SPR_ItemImage,
                        showingItem,handSpr.x-128,handSpr.y-128);
    window_native_frame(CS_SPR_ItemWin,0,SCREEN_HALF_W-24-2,SCREEN_HALF_H+8-16);
    cs_native_sprite_group_end();
#endif
}

uint8_t window_text_due;
void window_update_text(void) {
    window_text_due=0;
    window_draw_late_chars();
    if(scroll_debt){cs_dialog_scroll(2);scroll_debt-=2;}
    if(windowOpen && tscState==TSC_WAITINPUT && textMode==TM_NORMAL) {
        if(++blinkTime==8){cs_dialog_glyph(textPixelX,textRow*16,'_');cursorDrawn=1;}
        else if(blinkTime==16){cs_dialog_erase(textPixelX,textRow*16,8,12);blinkTime=cursorDrawn=0;}
    } else if(cursorDrawn) {
        window_clear_cursor();
    }
    cs_dialog_prepare();
}

void window_update(void) {
#ifdef CS_NATIVE65816
    cs_teleport_draw();
#endif
    window_draw_item();
    if(windowOpen && cs_dialog_active) {
#ifdef CS_NATIVE65816
        cs_native_sprite_group_begin(3);
        window_native_frame(CS_SPR_WindowCorner,0,16,windowOnTop?56:216);
        if(showingFace>0&&showingFace<FACE_COUNT) {
            window_native_frame(native_faces[showingFace],faceStep,24,windowOnTop?8:168);
            window_native_frame(CS_SPR_PortraitBack,0,24,windowOnTop?8:168);
        }
        cs_native_sprite_group_end();
#endif
    }
    if(windowOpen&&showingFace&&faceStep<7)++faceStep;
#ifdef CS_NATIVE65816
    if(cs_native_sprite_active&&cs_native_sprite_phase==CS_SCENE_COLLECT)
        cs_dialog_layout_scene(cs_native_sprite_frames+1);
#endif
#ifdef CS_NATIVE65816
    /* The canvas is still a waiting frame's: game_main does the rest after it. */
    if(cs_present_text) {window_text_due=1;return;}
#endif
    window_update_text();
}
