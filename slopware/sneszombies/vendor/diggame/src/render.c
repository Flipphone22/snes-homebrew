#include "game.h"
#include "port/snes.h"
#include <string.h>
static int16_t last_row=-1;
static int16_t last_player_x;
static uint8_t last_state=255;
enum { OBJ_TARGET=15,OBJ_CRACK=16,OBJ_DEBRIS=19,OBJ_BLOCKED=21,OBJ_CORE=22,OBJ_SPARK=23 };
uint8_t view_tiles[256];
uint16_t view_index;
uint16_t view_regions[16],view_region_offset;
uint16_t ui_panel_at,ui_panel_width,ui_panel_height;
static const char *const build_names[3]={"LADDER","TORCH","ELEVATOR"};

static void text(uint8_t x,uint8_t y,const char *s,uint8_t color) {
    uint16_t at=(uint16_t)y*32+x,attr=0x2000|((uint16_t)(4+color)<<10);
    while(*s&&x++<32)ui_map[at++]=attr|(uint8_t)*s++;
}
static void number(uint8_t x,uint8_t y,uint32_t value,uint8_t width,uint8_t color) {
    static const uint32_t powers[7]={1,10,100,1000,10000,100000,1000000};
    char buf[8];uint8_t i,digit,started=0;uint32_t place;
    if(value>=powers[width-1]*10)value=powers[width-1]*10-1;
    for(i=0;i<width;i++) {
        place=powers[width-i-1];digit=0;
        while(value>=place){value-=place;digit++;}
        if(digit||i==width-1)started=1;
        buf[i]=started?'0'+digit:' ';
    }
    buf[width]=0;text(x,y,buf,color);
}
static __attribute__((noinline)) void panel(uint8_t x,uint8_t y,uint8_t w,uint8_t h) {
    ui_panel_at=(uint16_t)y*64+x*2;ui_panel_width=w;ui_panel_height=h;
    fill_ui_panel();
}
static void decoration(uint8_t at,uint8_t id) {
    // Preserve placed equipment and any real terrain: collision and the
    // picture must describe the same world cell.
    if(view_tiles[at]==AIR)view_tiles[at]=id;
}
static void terrain(void) {
    uint16_t first=camera_y>>4,y;uint8_t x,at=0,region;
    view_index=first<<4;read_view();
    if(g.state==TITLE||(g.state==WIN&&!core_animation)) {
        // Clear title/ending backdrops without altering the generated world.
        memset(view_tiles,0,sizeof(view_tiles));
        draw_view();bg_upload=1;g.dirty=0;return;
    }
    // One lookup selection per row replaces ore/boulder branches per cell.
    // Each row keeps its own region when the viewport crosses a seam.
    for(y=first;y<first+16;y++) {
        region=y>SEAM_3_ROW?3:y>SEAM_2_ROW?2:y>SEAM_1_ROW?1:0;
        view_regions[y-first]=(uint16_t)region*512;at=(uint8_t)((y-first)<<4);
        if(y>=CORE_ROW+1&&y<=CORE_ROW+2) {
            for(x=CORE_X-1;x<=CORE_X+1;x++)
                if(view_tiles[at+x]==143)view_tiles[at+x]=235+(y-CORE_ROW-1)*3+x-CORE_X+1;
        } else if(y==CORE_ROW-2) {
            if(view_tiles[at+3]==TORCH)view_tiles[at+3]=234;
            if(view_tiles[at+12]==TORCH)view_tiles[at+12]=234;
        }
    }
    for(y=first;y<=SURFACE;y++) {
        at=(uint8_t)((y-first)<<4);
        if(y<SURFACE) {
            if(y==SURFACE-2){decoration(at+SHOP_X,64);decoration(at+SHOP_X+1,65);}
            if(y==SURFACE-1){decoration(at+SHOP_X,80);decoration(at+SHOP_X+1,81);}
        } else {
            for(x=0;x<16;x++)if(view_tiles[at+x]==DIRT)view_tiles[at+x]=17;
        }
    }
    draw_view();
    bg_upload=1;g.dirty=0;
}
static void sprite(uint8_t slot,int16_t x,int16_t y,uint8_t frame,uint8_t flip) {
    uint16_t at=slot*4;uint8_t tile=(frame/8)*32+(frame%8)*2;
    if(y<0||y>=224||x<=-16||x>=256)return;
    oam[at]=(uint8_t)x;oam[at+1]=(uint8_t)y;oam[at+2]=tile;oam[at+3]=0x30|(flip?0x40:0);
    // SNES OBJ X is signed 9-bit: retain its high bit for partially visible
    // sprites at the left edge. The other bit selects the 16x16 size.
    oam[512+slot/4]|=(2|(x<0?1:0))<<((slot%4)*2);
}
// Keep HUD formatting out of the large inlined main loop. This SDK's register
// rematerializer can otherwise emit an SPC700 MOV for a constant in the 65816
// code (observed in the 50x build's tool label), corrupting control flow.
static __attribute__((noinline)) void hud(void) {
    uint8_t i;int8_t station=game_station_nearby();
    panel(0,0,32,3);
    text(1,0,"$",1);number(2,0,g.money,7,1);
    text(10,0,"PACK",0);number(14,0,g.count,2,g.count==g.slots?1:0);text(16,0,"/",0);number(17,0,g.slots,2,0);
    text(21,0,"DEPTH",2);number(27,0,g.y/16,4,2);
    text(1,1,"FUEL",0);number(5,1,g.fuel,3,g.fuel<20?3:0);text(8,1,"/",0);number(9,1,g.max_fuel,3,0);
    text(14,1,"DRILL",0);number(19,1,g.pick,1,1);text(23,1,g.drill?"POWER":"STANDARD",1);
    text(1,2,"A:",2);text(3,2,build_names[g.selected],2);number(12,2,g.stock[g.selected],2,1);
    text(16,2,"GOAL: CORE 612",1);
    if(g.message_timer){
        panel(0,26,32,2);
        if(g.message_id==21){text(1,27,"COLLECTED",0);text(11,27,ore_info(g.last_ore)->name,1);}
        else text(1,27,messages[g.message_id],0);
    }
    if(g.state==PLAY&&camera_y==0) {
        text(SHOP_X*2,7,"SHOP",1);
        if(game_at_shop()){panel(0,26,32,2);text(1,27,"UP: ENTER SHOP",1);}
        else if(tile_at((g.x+6)/16,(g.y+7)/16)==STATION) {
            panel(0,26,32,2);text(1,27,g.stations?"UP: RETURN TO STATION":"ACTIVATE A STATION BELOW",1);
        }
    }
    if(g.state==PLAY&&station>=0) {
            i=(uint8_t)station;
            // Normal-play DMA uploads rows 24..27; keep the entire panel there.
            panel(1,24,30,4);
            text(2,24,(g.stations&(1<<i))?"UP: RETURN TO SURFACE":"UP: ACTIVATE TRAVEL STATION",1);
            text(3,26,(g.stations&(1<<i))?"SURFACE TERMINAL RETURNS HERE":"FIRST VISIT: FUEL AND CREDITS",0);
        }
    if(g.mine_hp&&g.mine_timer&&station<0) {
        panel(6,24,20,1);text(7,24,"MINING",0);number(15,24,g.mine_max-g.mine_hp,2,1);
        text(17,24,"/",0);number(18,24,g.mine_max,2,0);
    }
}
static void centered(uint8_t y,const char *s,uint8_t color) {
    text((32-strlen(s))/2,y,s,color);
}
static __attribute__((noinline)) void title_screen(void) {
    panel(0,0,32,28);
    centered(10,"SNES DIGGY GAME",1);
    centered(16,"PRESS START",0);
#if ORE_VALUE_MULTIPLIER == 50
    centered(25,"50X ORE TEST",2);
#endif
}
// Keep menu formatting separate for the same 65816 register-allocation reason
// as the HUD above; the shop combines several 32-bit amounts and nested calls.
static __attribute__((noinline)) void menus(void) {
    uint8_t i,first;
    if(g.state==TITLE) {
        title_screen();
        return;
    }
    if(g.state==SHOP) {
        panel(1,4,30,21);text(10,5,"SURFACE SHOP",1);
        text(3,7,"CASH $",0);number(10,7,g.money,7,1);
        first=g.shop_item>3?g.shop_item-3:0;if(first>SHOP_ITEMS-5)first=SHOP_ITEMS-5;
        for(i=0;i<5;i++) {
            uint8_t n=first+i,y=10+i*2,c=n==g.shop_item?1:0;
            text(2,y,n==g.shop_item?">":" ",c);text(4,y,shop_names[n],c);
            if(!n&&!g.count)text(23,y,"EMPTY",c);
            else if(shop_at_limit(n))text(23,y,n==1?"FULL":(n==9||n==SHOP_JET_BOOSTER)?"OWNED":"MAX",c);
            else {
                uint32_t amount=n?shop_cost(n):pack_sale_value();
                number(21,y,amount,7,n&&amount>g.money?3:c);
            }
        }
        text(3,21,shop_desc[g.shop_item],2);text(3,23,"A:BUY / SELL    B:LEAVE",0);
    } else if(g.state==BUILD) {
        panel(2,7,28,14);text(7,8,"BUILD EQUIPMENT",1);
        for(i=0;i<3;i++){text(4,11+i*2,i==g.selected?">":" ",1);text(6,11+i*2,build_names[i],i==g.selected?1:0);number(22,11+i*2,g.stock[i],2,0);}
        text(4,19,"A:PLACE  B:CANCEL",2);
    } else if(g.state==PAUSE) {
        panel(3,7,26,15);text(12,8,"PAUSED",1);
        text(7,11,"RESUME",0);text(7,13,"RETREAT TO SURFACE",0);text(7,15,"CONTROLS",0);
        text(5,11+g.pause_item*2,">",1);text(5,18,"RETREAT DROPS YOUR ORE",2);
        text(5,20,"PICK IT UP LATER",0);
        panel(1,23,30,3);
        text(2,23,"RECOVER THE CORE AT DEPTH 612",1);
        text(2,25,"MINE THE CORE TO WIN",0);
    } else if(g.state==HELP) {
        panel(1,4,30,21);text(11,5,"CONTROLS",1);
        text(3,8,"D-PAD  MOVE / CLIMB",0);text(3,10,g.jet_booster?"HOLD B FLY / RELEASE FALL":"B      JUMP",0);
        text(3,12,"Y+DIR  MINE",0);text(3,14,"X      BUILD MENU",0);
        text(3,16,"L / R  SELECT TOOL",0);text(3,18,"A      PLACE TOOL",0);
        text(3,20,"UP     SHOP / STATION",0);
        text(3,22,"FUEL: DRILL / JET / LAMP",0);text(3,23,"B / START: BACK",2);
    } else if(g.state==DEAD) {
        panel(3,10,26,7);text(8,11,"RESCUE ON THE WAY",1);text(5,14,"YOUR PACK STAYS BELOW",0);
    } else if(g.state==WIN&&!core_animation) {
        panel(2,5,28,18);
        centered(9,"THE END",1);
        centered(13,"THANKS FOR PLAYING",0);
        centered(18,"START: TITLE SCREEN",2);
    }
}
static __attribute__((noinline)) void effects(void) {
    int16_t x,y;uint8_t frame,elapsed;
    if(g.state==WIN&&core_animation) {
        elapsed=CORE_ANIMATION_TICKS-core_animation;
        x=CORE_X*16;y=CORE_ROW*16-camera_y-(elapsed>>1);
        sprite(6,x,y,OBJ_CORE,0);
        sprite(7,x-12-(elapsed>>2),y-8,OBJ_SPARK+((elapsed>>3)&1),0);
        sprite(8,x+12+(elapsed>>2),y+8,OBJ_SPARK+((elapsed>>3)&1),0);
        return;
    }
    if(g.state!=PLAY)return;
    if(game_mining_target(&x,&y)) {
        frame=OBJ_TARGET;
        if(mining_feedback.timer&&mining_feedback.kind==FX_BLOCKED&&
           x==mining_feedback.x&&(uint16_t)y==mining_feedback.y)frame=OBJ_BLOCKED;
        sprite(MAX_DROPS+1,x*16,y*16-camera_y,frame,0);
        if(g.mine_hp&&x==g.mine_x&&(uint16_t)y==g.mine_y) {
            // Fractional progress, without division on the 65816.
            frame=OBJ_CRACK;if(g.mine_hp*3<=g.mine_max*2)frame++;
            if(g.mine_hp*3<=g.mine_max)frame++;
            sprite(6,x*16,y*16-camera_y,frame,0);
        }
    }
    if(mining_feedback.timer&&mining_feedback.kind!=FX_BLOCKED) {
        sprite(7,mining_feedback.x*16,mining_feedback.y*16-camera_y-
               ((12-mining_feedback.timer)>>2),OBJ_DEBRIS+(mining_feedback.timer<=5),0);
    }
}
void render(void) {
    uint8_t i,light_dirty=g.dirty||last_state!=g.state;int16_t target=g.y-112;
    if(target<0)target=0;if(target>WORLD_H*16-224)target=WORLD_H*16-224;
    if(g.state==TITLE||(g.state==WIN&&!core_animation))target=0;
    camera_y=(uint16_t)target;
    if(g.dirty||last_row!=(target>>4)||last_state!=g.state) {
        perf_stage=5;
        terrain();last_row=target>>4;
    }
    lighting_render(light_dirty);
    ui_full_upload=g.state!=PLAY||last_state!=PLAY;
    perf_stage=6;
    // HUD changes much less often than player physics; avoid reformatting the
    // entire panel on every tick on the 8-bit compiler backend.
    ui_upload=g.state!=PLAY||last_state!=g.state||(g.ticks&3)==0||g.sound!=255;
    if(ui_upload) {
        clear_ui();
        if(g.state!=TITLE&&g.state!=WIN)hud();
        menus();
    }
    last_state=g.state;
    perf_stage=7;
    for(i=0;i<9;i++)oam[i*4+1]=240;
    oam[512]=0;oam[513]=0;oam[514]=0;
    if(g.state!=TITLE&&(g.state!=WIN||core_animation)) {
        uint8_t frame=g.drill?7:0;
        if(!g.grounded)frame=g.drill?9:3;
        else if(g.mine_timer) {
            int16_t tx,ty;frame=g.drill?10:4;
            if(game_mining_target(&tx,&ty)) {
                if(ty<(g.y+7)/16)frame=g.drill?11:5;
                else if(ty>(g.y+7)/16)frame=g.drill?12:6;
            }
        }
        else if(g.x!=last_player_x&&(g.ticks&4))frame=g.drill?8:1;
        if(g.state!=DEAD||(g.ticks&2))sprite(0,g.x-2,g.y-camera_y-2,frame,!g.facing);
        for(i=0;i<MAX_DROPS;i++)if(drops[i].count)sprite(1+i,drops[i].x,drops[i].y-camera_y,13,0);
        // A full-bright OBJ marker tracks the same aim calculation as mining,
        // including cooldowns, blocked ore, and camera scrolling.
    }
    effects();
    last_player_x=g.x;
}
