#include "game.h"
#include <string.h>

Game g;
MiningFeedback mining_feedback;
uint8_t core_animation;
uint8_t game_machine_flags;
Drop drops[MAX_DROPS];
static uint16_t rng;
static uint8_t fuel_tick,jet_tick,drill_tick,rock_tick,shop_lock;
static uint16_t mining_buttons;
// Optional travel stops support the descent; none are required to win.
const uint16_t station_rows[4]={88,232,376,520};
const Ore ores[19]={
 {4,3,1,8,6,176,"PYRITE"},{5,5,1,12,18,176,"CALCITE"},
 {6,6,1,19,34,176,"MALACHITE"},{7,7,1,27,60,232,"HEMATITE"},
 {8,8,3,43,176,336,"AZURITE"},{9,9,3,56,176,336,"GALENA"},
 {10,11,3,72,176,336,"CINNABAR"},{11,10,3,94,200,376,"CHALCOPYRITE"},
 {12,12,3,118,252,410,"RUTILE"},{13,14,5,155,336,496,"KYANITE"},
 {14,15,5,188,336,496,"FLUORITE"},{15,17,5,226,336,496,"BERYL"},
 {21,18,5,275,364,548,"GARNET"},{22,19,5,335,420,590,"SPINEL"},
 {23,21,7,410,496,638,"ZIRCON"},{24,23,7,490,496,638,"OLIVINE"},
 {25,25,7,585,496,638,"MONAZITE"},{26,28,7,760,548,638,"CORUNDUM"},
 {0,0,0,0,0,0,""}
};
const char *const shop_names[SHOP_ITEMS]={"SELL ORE","FUEL","TORCH","LADDER","FUEL TANK +","LAMP +","DRILL +","ELEVATOR","PACK +","POWER DRILL","JET BOOSTER"};
const char *const shop_desc[SHOP_ITEMS]={"SELL ALL CARRIED ORE","REFILL YOUR FUEL TANK","PLACE A LIGHT","CLIMB UP TO 4 TILES","40 MORE FUEL","WIDER LAMP LIGHT","DRILL HARDER ROCK","DIG UP TO 60 TILES DOWN","4 MORE PACK SLOTS","FASTER AND STRONGER","HOLD B - FLIGHT USES FUEL"};
const char *const messages[]={"","PACK FULL - ORE DISCARDED","DRILL LEVEL TOO LOW","TOO TOUGH TO MINE",
 "NOT ENOUGH MONEY","BOUGHT!","ORE SOLD","BUILD IN EMPTY SPACE","OUT OF STOCK",
 "LADDER PLACED","TORCH PLACED","ELEVATOR BUILT","PACK DROPPED BELOW","PACK RECOVERED",
 "OUT OF FUEL - REFILL AT SHOP","STATION READY - UP: RETURN","RETURNED TO SURFACE","GOAL: CORE AT DEPTH 612",
 "UPGRADE MAXED","NO TRAVEL STATIONS READY","FUEL REFILLED","MINERAL COLLECTED","NO ORE TO SELL","BETTER ORE KEPT",
 "LADDER RECOVERED","LADDER STOCK FULL","TORCH RECOVERED","TORCH STOCK FULL",
 "UP: ACTIVATE STATION","STATION ACTIVATED","FIND THE CORE AT DEPTH 612",
 "THE END","ORE KEPT","FUEL TANK FULL","ORE SOLD"};

void game_message(uint8_t id) { g.message_id=id; g.message_timer=90; }
static uint16_t random16(void) { rng^=rng<<7; rng^=rng>>9; rng^=rng<<8; return rng; }
uint8_t tile_at(int16_t x,int16_t y) {
    if(x<0||x>=WORLD_W||y>=WORLD_H) return BEDROCK;
    if(y<0) return AIR;
    return world_read(((uint16_t)y<<4)+(uint16_t)x);
}
void tile_set(int16_t x,int16_t y,uint8_t t) {
    if(x>=0&&x<WORLD_W&&y>=0&&y<WORLD_H) {
        uint16_t index=((uint16_t)y<<4)+(uint16_t)x;
        world_write(index,t);world_write(DAMAGE_BASE+index,0);
        if(g.mine_x==x&&g.mine_y==(uint16_t)y)g.mine_hp=0;
        g.dirty=1;
    }
}
bool tile_solid(uint8_t t) {
    return (t>=2&&t<=15)||(t>=20&&t<=CORE)||t==BEDROCK||
           (t>=TERRAIN_FIRST&&t<=TERRAIN_LAST);
}
uint8_t terrain_kind(uint8_t t) {
    return t>=TERRAIN_FIRST&&t<=TERRAIN_LAST?DIRT+(t&1):t;
}
__attribute__((noinline)) const Ore *ore_info(uint8_t t) {
    // The two contiguous ore-ID ranges follow inventory/table order.
    if(t>=4&&t<=15)return &ores[t-4];
    if(t>=21&&t<=26)return &ores[t-9];
    return &ores[ORE_COUNT];
}
static void spawn_player(void) {
    g.x=SHOP_X*16+2; g.y=SURFACE*16-14; g.vy=0; g.fall_y=g.y;
    g.grounded=1; g.mine_timer=0; g.mine_hp=0; g.dirty=1;
}
static void carve_chambers(void) {
    static const uint16_t rows[8]={64,132,224,288,400,464,552,588};
    uint8_t i,region,shape,size;int16_t cx,cy,x,y;int8_t dx,dy,ax,ay;bool inside,shell;
    for(i=0;i<8;i++) {
        region=i>>1;cx=5+random16()%6;cy=rows[i]+random16()%25-12;
        shape=(region+(random16()&3))&3;size=3+(random16()&1);
        for(dy=-4;dy<=4;dy++)for(dx=-5;dx<=5;dx++) {
            x=cx+dx;y=cy+dy;if(x<1||x>14)continue;ax=dx<0?-dx:dx;ay=dy<0?-dy:dy;
            if(shape==0){inside=dx*dx+dy*dy<=size*size;shell=dx*dx+dy*dy<=(size+1)*(size+1);}
            else if(shape==1){inside=ay<=2&&ax<=size&&!(dx==0&&dy>=0);shell=ay<=3&&ax<=size+1;}
            else if(shape==2){inside=ax+ay<=size+1&&ay<=3;shell=ax+ay<=size+2&&ay<=4;}
            else {inside=(ax<=1&&ay<=3)||(dy==1&&ax<=4);shell=(ax<=2&&ay<=4)||(dy>=0&&dy<=2&&ax<=5);}
            if(inside)tile_set(x,y,TUNNEL);
            // A mineable rock shell keeps loose boulders out of the chamber.
            else if(shell)tile_set(x,y,TERRAIN_FIRST+region*4+1+((ax+ay)&1)*2);
        }
    }
}
static void core_chamber(void) {
    uint8_t x;uint16_t y;
    // A broad vaulted room and a raised, mineable platform. Solid shell
    // replaces loose boulders around the room; the objective stays at 612.
    for(y=608;y<=615;y++)for(x=2;x<=13;x++)
        tile_set(x,y,(y==608||y==615||x==2||x==13||
            (y==609&&(x<5||x>10)))?143:TUNNEL);
    for(y=613;y<=614;y++)for(x=7;x<=9;x++)tile_set(x,y,143);
    tile_set(3,610,TORCH);tile_set(12,610,TORCH);
}
void game_new(uint16_t seed) {
    uint16_t y; uint8_t x,i,t,r,available[18],count,region;
    uint8_t ore_x,ore_tile;
    uint8_t cave_left=0,cave_gap=8,cave_len=0,cave_width=1,cave_mode=0;
    int8_t cave_x=7,rock_x=7,delta;uint8_t rock_left=0,rock_width=3;
    memset(&g,0,sizeof(g)); memset(drops,0,sizeof(drops));mining_buttons=0;shop_lock=0;game_machine_flags=0;
    memset(&mining_feedback,0,sizeof(mining_feedback));core_animation=0;
    rng=seed?seed:0xa731; g.seed=rng;
    g.pick=g.lamp=g.tank=1; g.fuel=g.max_fuel=STARTING_FUEL;
    g.slots=8; g.stock[0]=3; g.stock[1]=2;
#if ORE_VALUE_MULTIPLIER == 50
    g.money=1000000UL;
#else
    g.money=24;
#endif
    g.facing=1; g.sound=255; g.state=TITLE; fuel_tick=jet_tick=drill_tick=rock_tick=0;
    for(y=0;y<WORLD_H;y++) {
        region=y>SEAM_3_ROW?3:y>SEAM_2_ROW?2:y>SEAM_1_ROW?1:0;
        count=0;
        for(i=0;i<18;i++)if(y>ores[i].min_depth&&y<ores[i].max_depth)available[count++]=i;
        // Coherent rock ribs and lenses, instead of independent cell noise.
        r=(uint8_t)random16();
        if(!rock_left){rock_left=8+(r&15);rock_width=2+((r>>4)&3);rock_x=2+random16()%11;}
        rock_left--;
        if((r&3)==0)rock_x+=(r&4)?1:-1;
        if(rock_x<1)rock_x=1;if(rock_x>13)rock_x=13;
        // Small deposits selected independently per row keep rewards spread
        // through the descent, as before the clustered-vein experiment.
        ore_x=2+random16()%12;
        ore_tile=count?ores[available[random16()%count]].id:DIRT;
        // Irregular stretches of solid ground alternate with shafts, broad
        // galleries, bulging pockets and split passages around stone pillars.
        if(!cave_left) {
            if(cave_gap)cave_gap--;
            else {
                cave_mode=(region+(r>>6))&3;cave_x=4+random16()%8;
                cave_width=cave_mode==0?1:3+((r>>4)&1);
                cave_len=cave_mode==1?3:6+(r&7);cave_left=cave_len;
                cave_gap=5+((r>>2)&15);
            }
        }
        if(cave_left&&(r&7)==0)cave_x+=(r&8)?1:-1;
        if(cave_x<3)cave_x=3;if(cave_x>12)cave_x=12;
        for(x=0;x<WORLD_W;x++) {
            r=(uint8_t)random16();delta=(int8_t)x-rock_x;
            t=delta>=0&&delta<rock_width?STONE:DIRT;
            if(r>252&&y>24)t=BOULDER;
            delta=(int8_t)x-cave_x;if(delta<0)delta=-delta;
            if(y>20&&x>0&&x<15&&cave_left&&
               delta<=cave_width-(cave_mode==2&&(cave_left==1||cave_left==cave_len))&&
               !(cave_mode==3&&x==cave_x&&cave_left>1&&cave_left<cave_len))t=TUNNEL;
            if(count&&(x==ore_x||x==ore_x+1))t=ore_tile;
            if(y<SURFACE) t=AIR;
            if(y==SEAM_1_ROW) t=SEAM_1;
            if(y==SEAM_2_ROW) t=SEAM_2;
            if(y==SEAM_3_ROW) t=SEAM_3;
            if(y==WORLD_H-1) t=BEDROCK;
            if(y>13&&(t==DIRT||t==STONE))
                t=TERRAIN_FIRST+region*4+(t==STONE)+((r>>6)&1)*2;
            world_write((y<<4)+x,t);
            world_write(DAMAGE_BASE+(y<<4)+x,0);
        }
        if(cave_left)cave_left--;
    }
    carve_chambers();
    // Keep the entrance safe. Travel alcoves have a stable floor and ceiling.
    for(y=7;y<14;y++) { tile_set(7,y,DIRT); tile_set(8,y,DIRT); }
    tile_set(2,5,STATION);
    tile_set(2,6,BEDROCK);
    for(x=10;x<15;x++)tile_set(x,6,BEDROCK);
    for(i=0;i<4;i++) {
        tile_set(0,station_rows[i],STATION); tile_set(1,station_rows[i],TUNNEL);
        tile_set(0,station_rows[i]-1,TUNNEL); tile_set(1,station_rows[i]-1,TUNNEL);
        tile_set(0,station_rows[i]+1,BEDROCK);tile_set(1,station_rows[i]+1,BEDROCK);
        tile_set(0,station_rows[i]-2,BEDROCK);tile_set(1,station_rows[i]-2,BEDROCK);
    }
    core_chamber();tile_set(CORE_X,CORE_ROW,CORE);
    spawn_player();g.x=8*16+2;g.state=PLAY;game_message(17);
}
uint32_t pack_value(void) {
    uint8_t i; uint32_t value=0;
    for(i=0;i<g.count;i++) value+=ore_info(g.items[i])->value;
    return value*ORE_VALUE_MULTIPLIER;
}
uint32_t pack_sale_value(void) { return pack_value(); }
bool game_activate_station(uint8_t station) {
    static const uint16_t grants[STATION_COUNT]={120,420,900,1800};
    if(station>=STATION_COUNT||g.state!=PLAY||game_station_nearby()!=station)return false;
    if(g.stations&(1<<station))return true;
    g.stations|=1<<station;g.return_station=station;
    g.money+=grants[station];g.fuel=g.max_fuel;
    game_message(15);g.sound=7;g.dirty=1;return true;
}
bool game_at_shop(void) {
    // The player must reach the visible hut at ground level, not an unrelated
    // rectangle extending toward the middle of the screen or above the roof.
    return g.x+12>SHOP_X*16&&g.x<(SHOP_X+SHOP_W)*16&&
           g.y>=(SURFACE-1)*16&&g.y+14<=SURFACE*16;
}
int8_t game_station_nearby(void) {
    uint8_t i;
    // Use the same reach for the prompt and interaction: both alcove cells,
    // on the station's floor. The surface terminal is a separate interaction.
    if(g.x<0||g.x>=32)return -1;
    for(i=0;i<STATION_COUNT;i++)
        if((uint16_t)((g.y+7)>>4)==station_rows[i]&&tile_at(0,station_rows[i])==STATION)return (int8_t)i;
    return -1;
}
bool shop_at_limit(uint8_t n) {
    switch(n) {
      case 1:return g.fuel>=g.max_fuel;
      case 2:return g.stock[1]>=99;case 3:return g.stock[0]>=99;
      case 4:return g.tank>=9;case 5:return g.lamp>=6;case 6:return g.pick>=9;
      case 7:return g.stock[2]>=99;case 8:return g.slots>=MAX_PACK;
      case 9:return g.drill!=0;case SHOP_JET_BOOSTER:return g.jet_booster!=0;
      default:return n>=SHOP_ITEMS;
    }
}
uint32_t shop_cost(uint8_t n) {
    switch(n) {
      case 1:return 9;case 2:return 7;case 3:return 18;
      case 4:return 90+(uint16_t)g.tank*85;case 5:return 110+(uint16_t)g.lamp*95;
      case 6:{static const uint16_t costs[10]={0,64,180,360,650,1100,1700,2500,3600,0};return costs[g.pick<10?g.pick:9];}
      case 7:return 280;
      case 8:return 120+(uint16_t)(g.slots-8)*45;case 9:return 2400;
      case SHOP_JET_BOOSTER:return 3800;
      default:return 0;
    }
}
bool shop_buy(uint8_t n) {
    uint32_t cost;bool sold;
    if(n>=SHOP_ITEMS) return false;
    if(n==0) {
        sold=g.count!=0;g.money+=pack_sale_value();g.count=0;
        game_message(sold?6:22);g.sound=sold?2:6;return sold;
    }
    if(shop_at_limit(n)) {
        game_message(n==1?33:18);g.sound=6;return false;
    }
    cost=shop_cost(n);
    if(g.money<cost){game_message(4);g.sound=6;return false;}
    g.money-=cost;
    switch(n) {
      case 1:g.fuel=g.max_fuel;break;
      case 2:g.stock[1]++;break;case 3:g.stock[0]++;break;
      case 4:g.tank++;g.max_fuel+=40;g.fuel+=40;break;
      case 5:g.lamp++;g.dirty=1;break;case 6:g.pick++;break;
      case 7:g.stock[2]++;break;case 8:g.slots+=4;break;case 9:g.drill=1;break;
      case SHOP_JET_BOOSTER:g.jet_booster=1;break;
    }
    game_message(n==1?20:5);g.sound=2;return true;
}
bool game_mining_target(int16_t *x,int16_t *y) {
    if(g.state!=PLAY||!(mining_buttons&KEY_Y))return false;
    *x=(g.x+6)>>4;*y=(g.y+7)>>4;
    if(mining_buttons&KEY_DOWN)*y=(g.y+14)>>4;
    // A standing 14-pixel collider leaves a gap at the top of its 16-pixel
    // cell. Aim above that cell, rather than at the pixel inside the gap.
    else if(mining_buttons&KEY_UP)*y=(g.y>>4)-1;
    else if(mining_buttons&KEY_LEFT)*x=(g.x-1)>>4;
    else if(mining_buttons&KEY_RIGHT)*x=(g.x+12)>>4;
    else if(tile_at(*x,*y)!=LADDER&&tile_at(*x,*y)!=TORCH)*x=g.facing?(g.x+12)>>4:(g.x-1)>>4;
    return *x>=0&&*x<WORLD_W&&*y>=0&&*y<WORLD_H;
}
static bool recover_ladder(int16_t x,int16_t y) {
    uint8_t info,i,length=1;int16_t top=y,row;
    if(g.stock[0]>=99){game_message(25);g.sound=6;return false;}
    info=world_read(DAMAGE_BASE+((uint16_t)y<<4)+(uint16_t)x)&0x8f;
    // Ladder cells use the otherwise unused damage byte to retain placement
    // length and offset. Recover a single purchase, even where ladders touch.
    // Unmarked ladders from older worlds are recovered one cell at a time.
    if(info&0x80){top=y-(info&3);length=((info>>2)&3)+1;}
    for(i=0;i<length;i++) {
        row=top+i;
        if(tile_at(x,row)==LADDER&&
           (world_read(DAMAGE_BASE+((uint16_t)row<<4)+(uint16_t)x)&0x8f)==
           ((info&0x80)?((info&0xfc)|i):info))
            tile_set(x,row,row<SURFACE?AIR:TUNNEL);
    }
    g.stock[0]++;g.mine_hp=0;g.sound=2;game_message(24);return true;
}
static void drill_fuel(void) {
    // Retain partial usage across targets, release, menus and refills.
    if(++drill_tick>=DRILL_HITS_PER_FUEL){drill_tick=0;g.fuel--;}
}
bool game_mine(int16_t x,int16_t y) {
    uint8_t t,hp,req,damage,i,slot;uint16_t damage_index; const Ore *o;
    if(g.mine_timer) return false;
    t=terrain_kind(tile_at(x,y)); if(!tile_solid(t)&&t!=LADDER&&t!=TORCH) return false;
    g.mine_timer=g.drill?3:8;
    mining_feedback.x=(uint8_t)x;mining_feedback.y=(uint16_t)y;
    mining_feedback.kind=FX_BLOCKED;mining_feedback.timer=8;
    g.mine_hp=0;
    if(t==LADDER&&g.stock[0]>=99){game_message(25);g.sound=6;return false;}
    if(t==TORCH&&g.stock[1]>=99){game_message(27);g.sound=6;return false;}
    if(t==BEDROCK||t==BOULDER){game_message(3);g.sound=6;return false;}
    o=ore_info(t);hp=o->hardness;req=o->required;
    if(t==DIRT||t==LADDER||t==TORCH) hp=3;
    if(t==STONE) hp=4;
    if(t==SEAM_1){hp=13;req=3;}
    if(t==SEAM_2){hp=22;req=5;}
    if(t==SEAM_3){hp=31;req=7;}
    if(t==CORE){
        if(!g.fuel){game_message(14);g.sound=6;return false;}
        drill_fuel();tile_set(x,y,TUNNEL);g.core_recovered=1;g.state=WIN;core_animation=CORE_ANIMATION_TICKS;
        mining_feedback.timer=0;game_machine_flags=0;game_message(31);g.sound=7;return true;
    }
    if(g.pick<req){game_message(2);g.sound=6;return false;}
    if(!g.fuel){game_message(14);g.sound=6;return false;}
    // One unit per three productive hits. Empty aim, cooldowns and blocked
    // rock are free. Stronger drills still use fewer hits per block.
    drill_fuel();
    damage_index=DAMAGE_BASE+((uint16_t)y<<4)+(uint16_t)x;
    g.mine_hp=world_read(damage_index);
    if(t==LADDER)g.mine_hp=(g.mine_hp>>4)&3;
    if(!g.mine_hp)g.mine_hp=hp;
    g.mine_max=hp;
    g.mine_x=(uint8_t)x;g.mine_y=(uint16_t)y;damage=g.pick+(g.drill?2:0);
    g.flash=4;g.dirty=1;
    mining_feedback.kind=FX_HIT;mining_feedback.timer=8;
    if(g.mine_hp>damage){
        g.mine_hp-=damage;
        world_write(damage_index,t==LADDER?
                    (0x80|(world_read(damage_index)&15)|(g.mine_hp<<4)):g.mine_hp);
        g.sound=g.drill?14:0;return false;
    }
    mining_feedback.kind=FX_BREAK;mining_feedback.timer=12;
    if(t==LADDER)return recover_ladder(x,y);
    if(t==TORCH) {
        tile_set(x,y,y<SURFACE?AIR:TUNNEL);
        g.stock[1]++;g.mine_hp=0;g.sound=2;game_message(26);return true;
    }
    g.mine_hp=0;tile_set(x,y,TUNNEL);g.sound=1;
    if(o->value) {
        if(g.count<g.slots) {slot=g.count++;game_message(21);}
        else {
            slot=255;
            for(i=0;i<g.count;i++)if(slot==255||ore_info(g.items[i])->value<ore_info(g.items[slot])->value)slot=i;
            if(slot==255){game_message(1);return true;}
            if(o->value<=ore_info(g.items[slot])->value){game_message(1);return true;}
            game_message(23);
        }
        g.items[slot]=t;g.last_ore=t;g.sound=4;
    }
    return true;
}
bool game_build(uint8_t n) {
    int16_t x=(g.x+6)>>4,y=(g.y+7)>>4,end;uint8_t i,t;
    if(n>2)return false;
    if(!g.stock[n]){game_message(8);g.sound=6;return false;}
    t=tile_at(x,y);
    if(t!=TUNNEL&&t!=AIR){game_message(7);g.sound=6;return false;}
    if(n==0) {
        for(i=0;i<4&&y-i>=0;i++) {
            t=tile_at(x,y-i);if(t!=TUNNEL&&t!=AIR)break;
            tile_set(x,y-i,LADDER);
        }
        // Mark all sections of this placement; tile_set clears the metadata
        // when a section is removed or excavated by an elevator.
        for(t=0;t<i;t++)world_write(DAMAGE_BASE+((uint16_t)(y-i+1+t)<<4)+(uint16_t)x,
                                  0x80|((i-1)<<2)|t);
    } else if(n==1) tile_set(x,y,TORCH);
    else {
        tile_set(x,y,LIFT_TOP);end=y;
        for(i=1;i<60&&y+i<WORLD_H-1;i++) {
            t=tile_at(x,y+i);
            if(t==SEAM_1||t==SEAM_2||t==SEAM_3||t==STATION||t==CORE||t==BEDROCK)break;
            tile_set(x,y+i,LIFT);end=y+i;
        }
        if(end>y)tile_set(x,end,LIFT_END);
    }
    g.stock[n]--;game_message(9+n);g.sound=2;return true;
}
void game_die(void) {
    uint8_t i,slot=0;
    if(g.state!=PLAY)return;
    if(g.count) {
        for(i=0;i<MAX_DROPS;i++)if(!drops[i].count){slot=i;break;}
        drops[slot].x=g.x;drops[slot].y=g.y;drops[slot].count=g.count;
        memcpy(drops[slot].items,g.items,g.count);g.count=0;
    }
    g.state=DEAD;g.dead_timer=45;g.sound=5;game_message(12);
}
void game_retreat(void) {
    // Rescue keeps money and equipment. Ore remains recoverable at the rescue site.
    g.state=PLAY;game_die();g.dead_timer=1;
}
static bool collision(int16_t x,int16_t y) {
    if(x<0||x>244||y<0)return true;
    return tile_solid(tile_at(x>>4,y>>4))||tile_solid(tile_at((x+11)>>4,y>>4))||
           tile_solid(tile_at(x>>4,(y+13)>>4))||tile_solid(tile_at((x+11)>>4,(y+13)>>4));
}
static void collect_drops(void) {
    uint8_t i;
    for(i=0;i<MAX_DROPS;i++) {
        Drop *d=&drops[i];
        if(d->count&&g.x>d->x-16&&g.x<d->x+16&&g.y>d->y-20&&g.y<d->y+20&&g.count<g.slots) {
            while(d->count&&g.count<g.slots)g.items[g.count++]=d->items[--d->count];
            g.sound=2;game_message(13);
        }
    }
}
static void rocks(void) {
    int16_t x,y,cy=(g.y+7)>>4,top=cy-9,bottom=cy+10;
    if(top<SURFACE)top=SURFACE;if(bottom>WORLD_H-2)bottom=WORLD_H-2;
    // Bottom-to-top sweep: each unsupported boulder falls exactly one cell.
    for(y=bottom;y>=top;y--)for(x=0;x<WORLD_W;x++) {
        if(tile_at(x,y)==BOULDER) {
            uint8_t t=tile_at(x,y+1);
            if(t==AIR||t==TUNNEL||t==TORCH) {
                tile_set(x,y,TUNNEL);tile_set(x,y+1,BOULDER);
                if(g.x+11>=x*16&&g.x<x*16+16&&g.y+13>=(y+1)*16&&g.y<(y+2)*16)game_die();
            }
        }
    }
}
void game_tick(uint16_t held,uint16_t pressed) {
    int16_t dx=0,dy,tx,ty;uint16_t fuel_before;uint8_t t,i;int8_t station;bool climb,lift;
    g.ticks++;g.sound=255;game_machine_flags=0;
    mining_buttons=held;
    if(!(held&KEY_UP))shop_lock=0;
    if(g.message_timer)g.message_timer--;
    if(g.flash)g.flash--;
    if(g.state==PLAY&&mining_feedback.timer)mining_feedback.timer--;
    if(g.state==TITLE){if(pressed&(KEY_START|KEY_A|KEY_B))game_new(g.ticks^0x5d19);return;}
    if(g.state==HELP){if(pressed&(KEY_START|KEY_B|KEY_A))g.state=PAUSE;return;}
    if(g.state==WIN){
        if(core_animation){
            core_animation--;
            if(pressed&KEY_START)core_animation=0;
            if(!core_animation)g.dirty=1;
        } else if(pressed&KEY_START){g.state=TITLE;g.dirty=1;}
        return;
    }
    if(g.state==DEAD){if(!--g.dead_timer){spawn_player();g.state=PLAY;if(g.fuel<25)g.fuel=25;}return;}
    if(g.state==SHOP) {
        if(pressed&KEY_UP)g.shop_item=(g.shop_item+SHOP_ITEMS-1)%SHOP_ITEMS;
        if(pressed&KEY_DOWN)g.shop_item=(g.shop_item+1)%SHOP_ITEMS;
        if(pressed&KEY_A)shop_buy(g.shop_item);
        if(pressed&(KEY_B|KEY_START)){g.state=PLAY;g.dirty=1;}return;
    }
    if(g.state==BUILD) {
        if(pressed&(KEY_LEFT|KEY_UP|KEY_L))g.selected=(g.selected+2)%3;
        if(pressed&(KEY_RIGHT|KEY_DOWN|KEY_R))g.selected=(g.selected+1)%3;
        if(pressed&KEY_A){if(game_build(g.selected))g.state=PLAY;}
        if(pressed&(KEY_B|KEY_X)){g.state=PLAY;g.dirty=1;}return;
    }
    if(g.state==PAUSE) {
        if(pressed&KEY_UP)g.pause_item=(g.pause_item+2)%3;
        if(pressed&KEY_DOWN)g.pause_item=(g.pause_item+1)%3;
        if(pressed&KEY_A){if(g.pause_item==0)g.state=PLAY;else if(g.pause_item==1)game_retreat();else g.state=HELP;}
        if(pressed&(KEY_START|KEY_B))g.state=PLAY;g.dirty=1;return;
    }
    if(pressed&KEY_START){g.state=PAUSE;g.pause_item=0;return;}
    if(pressed&KEY_X){g.state=BUILD;return;}
    fuel_before=g.fuel;
    if(pressed&KEY_L)g.selected=(g.selected+2)%3;
    if(pressed&KEY_R)g.selected=(g.selected+1)%3;
    if(pressed&KEY_A)game_build(g.selected);
    if(g.mine_timer)g.mine_timer--;
    tx=(g.x+6)>>4;ty=(g.y+7)>>4;t=tile_at(tx,ty);
    if((held&KEY_UP)&&!(held&KEY_Y)&&!shop_lock&&game_at_shop()) {
        g.state=SHOP;g.shop_item=0;g.sound=3;shop_lock=1;return;
    }
    if((pressed&KEY_UP)&&!(held&KEY_Y)) {
        station=game_station_nearby();
        if(station>=0) {
            i=(uint8_t)station;
            if(!(g.stations&(1<<i))){game_activate_station(i);return;}
            g.return_station=i;spawn_player();g.x=2*16+2;
            game_message(16);g.sound=7;return;
        }
        if(t==STATION) {
            if(ty<SURFACE) {
                if(g.stations){i=g.return_station;g.x=2;g.y=station_rows[i]*16;g.vy=0;g.fall_y=g.y;game_message(15);g.sound=7;g.dirty=1;}
                else game_message(19);
            }
            return;
        }
    }
    if(held&KEY_LEFT){dx=-2;g.facing=0;}
    if(held&KEY_RIGHT){dx=2;g.facing=1;}
    if(held&KEY_Y) {
        if(game_mining_target(&tx,&ty)) {
            if(g.drill&&g.fuel&&tile_solid(tile_at(tx,ty)))game_machine_flags|=1;
            game_mine(tx,ty);
            if(g.state==WIN)return;
        }
    }
    while(dx){int16_t step=dx>0?1:-1;if(!collision(g.x+step,g.y))g.x+=step;dx-=step;}
    tx=(g.x+6)>>4;ty=(g.y+7)>>4;t=tile_at(tx,ty);
    lift=t>=LIFT_TOP&&t<=LIFT_END;climb=t==LADDER||lift;
    if(climb) {
        g.vy=0;g.fall_y=g.y;g.grounded=1;
        if(!(held&KEY_Y)) {
            if(held&KEY_UP)g.vy=lift?-96:-32;
            if(held&KEY_DOWN)g.vy=lift?96:32;
        }
    } else if(g.vy<64)g.vy+=6;
    // Integer movement gives this launch speed a 44-pixel rise (formerly 27).
    if(g.jet_booster&&g.fuel&&(held&KEY_B)) {
        g.vy=-48;g.grounded=0;game_machine_flags|=2;
        if(++jet_tick>=JET_FUEL_TICKS){jet_tick=0;g.fuel--;}
        if(pressed&KEY_B)g.sound=11;
    } else if((pressed&KEY_B)&&g.grounded){g.vy=-96;g.grounded=0;g.sound=11;}
    else if(g.jet_booster&&!g.fuel&&(pressed&KEY_B))game_message(14);
    dy=g.vy/16;
    if(dy)g.grounded=0;
    while(dy) {
        int16_t step=dy>0?1:-1;
        if(collision(g.x,g.y+step)) {
            if(step>0){g.grounded=1;g.fall_y=g.y;}
            g.vy=0;break;
        }
        g.y+=step;dy-=step;
    }
    if(g.vy<=0||climb)g.fall_y=g.y;
    if((uint16_t)(g.y>>4)>g.depth)g.depth=g.y>>4;
    if(g.state!=PLAY)return;
    collect_drops();
    if(++rock_tick>=6){rock_tick=0;rocks();}
    if(g.y>=SURFACE*16&&++fuel_tick>=LAMP_FUEL_TICKS){fuel_tick=0;if(g.fuel)g.fuel--;}
    if(fuel_before&&!g.fuel){game_message(14);g.dirty=1;}
}
