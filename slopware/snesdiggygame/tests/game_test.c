#include "game.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static uint8_t world[2*WORLD_CELLS];
static const uint32_t starting_money=ORE_VALUE_MULTIPLIER==50?1000000UL:24UL;
uint8_t world_read(uint16_t i){assert(i<sizeof(world));return world[i];}
void world_write(uint16_t i,uint8_t t){assert(i<sizeof(world));world[i]=t;}
static void tick(uint16_t h,uint16_t p){game_tick(h,p);}
static void dig(int x,int y){unsigned i;for(i=0;i<250&&(tile_solid(tile_at(x,y))||tile_at(x,y)==LADDER||tile_at(x,y)==TORCH);i++){g.mine_timer=0;game_mine(x,y);}}
static uint32_t world_hash(void){uint32_t n=2166136261u;unsigned i;for(i=0;i<WORLD_W*WORLD_H;i++){n^=world[i];n*=16777619u;}return n;}
static unsigned mining_duration(uint8_t tile,uint8_t pick,uint8_t drill) {
    unsigned i,n;
    game_new(19);g.x=132;g.y=322;g.vy=0;g.fall_y=g.y;g.pick=pick;g.drill=drill;
    for(i=0;i<=20;i++)tile_set(8,i,TUNNEL);
    tile_set(8,21,STONE);tile_set(9,20,tile);
    for(n=0;n<100&&tile_at(9,20)==tile;n++)tick(KEY_Y,0);
    assert(tile_at(9,20)==TUNNEL);return n;
}
static void check_ladder_recovery(void) {
    unsigned i;int16_t x,y;
    for(i=1;i<=3;i++)assert(mining_duration(DIRT,i,0)==mining_duration(LADDER,i,0));
    assert(mining_duration(DIRT,1,1)==mining_duration(LADDER,1,1));
    game_new(19);g.x=130;g.y=322;g.vy=0;g.fall_y=g.y;
    for(i=0;i<=20;i++)tile_set(8,i,TUNNEL);tile_set(8,21,STONE);
    g.stock[0]=2;assert(game_build(0));g.y=258;assert(game_build(0));
    g.y=322;g.fall_y=g.y;g.count=g.slots;
    tick(KEY_Y,KEY_Y);assert(game_mining_target(&x,&y)&&x==8&&y==20);
    assert(g.mine_hp==2&&tile_at(8,20)==LADDER&&g.stock[0]==0);
    for(i=0;i<15;i++)tick(KEY_Y,0);assert(tile_at(8,20)==LADDER);
    tick(KEY_Y,0);assert(g.stock[0]==1&&g.count==g.slots);
    for(i=17;i<=20;i++){assert(tile_at(8,i)==TUNNEL);assert(world[DAMAGE_BASE+i*16+8]==0);}
    for(i=13;i<=16;i++)assert(tile_at(8,i)==LADDER);
    g.mine_timer=0;assert(!game_mine(8,20)&&g.stock[0]==1);
    // A partially excavated placement still refunds once and leaves the lift.
    tile_set(8,14,LIFT);dig(8,15);assert(g.stock[0]==2&&tile_at(8,14)==LIFT);
    assert(tile_at(8,13)==TUNNEL&&tile_at(8,15)==TUNNEL&&tile_at(8,16)==TUNNEL);
    // A short surface placement restores sky and observes the stock cap.
    g.y=18;assert(game_build(0));assert(tile_at(8,0)==LADDER&&tile_at(8,1)==LADDER);
    g.stock[0]=99;g.mine_timer=0;assert(!game_mine(8,1)&&tile_at(8,1)==LADDER);
    g.stock[0]=98;dig(8,1);assert(g.stock[0]==99&&tile_at(8,0)==AIR&&tile_at(8,1)==AIR);
    puts("PASS ladder dirt-equivalent timing, own-cell aim, whole-placement refund, adjoining ladders, partial removal and stock cap");
}
static void check_torch_recovery(void) {
    unsigned i;int16_t x,y;
    for(i=1;i<=3;i++)assert(mining_duration(DIRT,i,0)==mining_duration(TORCH,i,0));
    assert(mining_duration(DIRT,1,1)==mining_duration(TORCH,1,1));
    game_new(19);g.x=130;g.y=322;g.vy=0;g.fall_y=g.y;
    for(i=0;i<=20;i++)tile_set(8,i,TUNNEL);tile_set(8,21,BEDROCK);
    g.stock[1]=1;assert(game_build(1));g.count=g.slots;
    tick(KEY_Y,KEY_Y);assert(game_mining_target(&x,&y)&&x==8&&y==20);
    assert(g.mine_hp==2&&tile_at(8,20)==TORCH&&g.stock[1]==0);
    // Switching targets preserves torch damage, just as for dirt and ladders.
    tile_set(9,20,DIRT);g.mine_timer=0;assert(!game_mine(9,20));
    g.mine_timer=0;assert(!game_mine(8,20)&&g.mine_hp==1);
    g.mine_timer=0;assert(game_mine(8,20));
    assert(g.stock[1]==1&&g.count==g.slots&&tile_at(8,20)==TUNNEL&&g.dirty);
    assert(world[DAMAGE_BASE+20*16+8]==0);
    g.mine_timer=0;assert(!game_mine(8,20)&&g.stock[1]==1);
    assert(game_build(1)&&g.stock[1]==0&&tile_at(8,20)==TORCH);
    g.stock[1]=99;g.mine_timer=0;assert(!game_mine(8,20)&&tile_at(8,20)==TORCH);
    assert(g.message_id==27&&world[DAMAGE_BASE+20*16+8]==0);
    g.stock[1]=98;dig(8,20);assert(g.stock[1]==99);
    g.stock[1]=1;g.y=18;assert(game_build(1));dig(8,1);
    assert(g.stock[1]==1&&tile_at(8,1)==AIR);
    puts("PASS torch dirt-equivalent timing, own-cell aim, persistent damage, refund, stock cap and surface recovery");
}
static void check_sale_values(void) {
    unsigned i;uint32_t expected;
    game_new(5);g.slots=g.count=MAX_PACK;
    for(i=0;i<MAX_PACK;i++)g.items[i]=26;
    expected=760UL*MAX_PACK*ORE_VALUE_MULTIPLIER;
    assert(pack_value()==expected);assert(shop_buy(0));
    assert(g.money==starting_money+expected&&g.count==0);
    g.count=MAX_PACK;assert(shop_buy(0));assert(g.money==starting_money+2*expected);
    assert(shop_cost(1)==9&&shop_cost(3)==18&&shop_cost(6)==64&&shop_cost(9)==2400);
    printf("PASS %dx ore payouts, maximum pack total, repeated sales and equipment prices\n",ORE_VALUE_MULTIPLIER);
}
static void check_ore_generation(void) {
    unsigned seed,x,y,i,total=0,linked=0,counts[18]={0};
    for(seed=1;seed<=32;seed++) {
        unsigned found=0;
        game_new((uint16_t)(seed*1973));
        for(y=0;y<WORLD_H;y++)for(x=0;x<WORLD_W;x++) {
            const Ore *o=ore_info(tile_at(x,y));
            if(o->value) {
                assert(y>o->min_depth&&y<o->max_depth);
                counts[o-ores]++;found++;
                if(tile_at(x,y-1)==o->id||tile_at(x,y+1)==o->id)linked++;
            }
        }
        // Catch a return to ore filling most of the mine, or a barren seed.
        assert(found>WORLD_CELLS/20&&found<WORLD_CELLS/5);total+=found;
    }
    for(i=0;i<18;i++)assert(counts[i]>0);
    assert(total>32*WORLD_CELLS/10);
    assert(linked*100/total<25); // Avoid a return to long, concentrated veins.
    printf("PASS ore depth limits, all tiers and sparse generation: %.2f%% across 32 seeds\n",
           100.0*total/(32*WORLD_CELLS));
}

static void check_regions(void) {
    unsigned seed,x,y,t,region,i,hits;unsigned counts[16];
    static const unsigned landmarks[8]={64,132,224,288,400,464,552,588};
    for(seed=1;seed<=16;seed++) {
        game_new(seed*997);memset(counts,0,sizeof(counts));
        for(y=14;y<WORLD_H-1;y++)for(x=0;x<WORLD_W;x++) {
            t=tile_at(x,y);
            if(t>=TERRAIN_FIRST&&t<=TERRAIN_LAST) {
                region=y>SEAM_3_ROW?3:y>SEAM_2_ROW?2:y>SEAM_1_ROW?1:0;
                assert((t-TERRAIN_FIRST)/4==region);counts[t-TERRAIN_FIRST]++;
            }
        }
        for(i=0;i<16;i++)assert(counts[i]>0);
        for(x=0;x<WORLD_W;x++) {
            assert(tile_at(x,SEAM_1_ROW)==SEAM_1);
            assert(tile_at(x,SEAM_2_ROW)==SEAM_2);
            assert(tile_at(x,SEAM_3_ROW)==SEAM_3);
            assert(tile_at(x,WORLD_H-1)==BEDROCK);
        }
        for(i=0;i<4;i++)assert(tile_at(0,station_rows[i])==STATION&&tile_at(1,station_rows[i])==TUNNEL);
        assert(tile_at(CORE_X,CORE_ROW)==CORE);
        for(y=608;y<=615;y++)for(x=2;x<=13;x++) {
            t=tile_at(x,y);assert(t!=BOULDER&&!ore_info(t)->value);
            if(y==608||y==615||x==2||x==13)assert(tile_solid(t)&&terrain_kind(t)==STONE);
        }
        assert(tile_at(3,610)==TORCH&&tile_at(12,610)==TORCH);
        for(y=613;y<=614;y++)for(x=7;x<=9;x++)assert(terrain_kind(tile_at(x,y))==STONE);
        assert(tile_at(8,611)==TUNNEL&&tile_at(6,612)==TUNNEL&&tile_at(10,612)==TUNNEL);
        // Each landmark has at least a seven-wide open ledge, unlike the
        // small incidental pockets. Its generated location varies by seed.
        for(i=0;i<8;i++) {
            unsigned found=0;
            for(y=landmarks[i]-16;y<=landmarks[i]+16;y++) {
                unsigned run=0;
                for(x=1;x<15;x++) {
                    run=tile_at(x,y)==TUNNEL?run+1:0;
                    if(run>=7)found=1;
                }
            }
            assert(found);
        }
    }
    // Every visual variant retains dirt/stone cost and creates ordinary tunnel.
    for(t=TERRAIN_FIRST;t<=TERRAIN_LAST;t++) {
        game_new(9);tile_set(8,20,t);hits=0;
        while(tile_at(8,20)==t){g.mine_timer=0;game_mine(8,20);assert(++hits<=4);}
        assert(hits==3+(t&1)&&tile_at(8,20)==TUNNEL&&g.count==0);
        assert(g.fuel==STARTING_FUEL-1);
        tile_set(8,20,t);g.x=130;g.y=322;g.stock[1]=1;
        assert(tile_solid(t)&&!game_build(1));
    }
    puts("PASS four regional terrains, 16 variants, eight seeded chambers, intact gates/stations/core, unchanged hardness and fuel costs");
}

static void check_core_campaign(void) {
    unsigned i;uint32_t money;int16_t y;
    game_new(207);assert(!g.core_recovered&&!g.stations);
    assert(!game_activate_station(STATION_COUNT));
    assert(!game_activate_station(0)); // Cannot activate remotely.
    g.x=2;g.y=station_rows[0]*16;g.vy=0;g.fall_y=g.y;
    tick(0,0);assert(!g.stations);g.fuel=0;money=g.money;
    tick(KEY_UP,KEY_UP);
    assert(g.stations==1&&g.money==money+120&&g.fuel==g.max_fuel);
    money=g.money;assert(game_activate_station(0)&&g.money==money);
    tick(0,0);tick(KEY_UP,KEY_UP);assert(g.y<SURFACE*16);
    tick(0,0);tick(KEY_UP,KEY_UP);assert(g.y==station_rows[0]*16);
    // Every mineral sells; there is no protected mission cargo.
    g.count=4;g.items[0]=26;g.items[1]=4;g.items[2]=4;g.items[3]=5;
    money=g.money;assert(shop_buy(0)&&g.count==0);
    assert(g.money==money+788UL*ORE_VALUE_MULTIPLIER);
    assert(!shop_buy(0));
    g.count=g.slots;for(i=0;i<g.count;i++)g.items[i]=26;
    tile_set(8,20,6);dig(8,20);assert(g.items[0]==26);
    // Skip every station and recover through the actual mining input path.
    game_new(208);g.count=g.slots;g.drill=g.jet_booster=1;
    g.x=CORE_X*16+2;g.y=(CORE_ROW-1)*16+2;g.vy=0;g.fuel=1;
    tile_set(CORE_X,CORE_ROW-1,TUNNEL);y=g.y;
    tick(KEY_Y|KEY_DOWN|KEY_B,KEY_Y);
    assert(g.core_recovered&&g.state==WIN&&!g.stations&&g.count==g.slots);
    assert(tile_at(CORE_X,CORE_ROW)==TUNNEL&&g.y==y&&!game_machine_flags);
    assert(core_animation==CORE_ANIMATION_TICKS);
    tick(KEY_Y|KEY_DOWN|KEY_B,0);assert(g.state==WIN&&g.y==y);
    for(i=1;i<CORE_ANIMATION_TICKS;i++)tick(KEY_Y|KEY_DOWN|KEY_B,0);
    assert(!core_animation&&g.state==WIN&&g.y==y&&!game_machine_flags);
    tick(KEY_START,KEY_START);assert(g.state==TITLE);
    tick(KEY_START,KEY_START);assert(g.state==PLAY&&!g.core_recovered&&!g.stations);
    puts("PASS optional travel stops, one-time grants, all-ore sales, immediate deep-core victory without stations, full-pack recovery and replay");
}
static void check_mining_feedback(void) {
    unsigned i;uint16_t fuel;
    game_new(55);g.x=130;g.y=322;g.fall_y=g.y;
    tile_set(8,20,TUNNEL);tile_set(8,21,BEDROCK);tile_set(9,20,STONE);
    assert(!game_mine(9,20)&&g.mine_hp==3&&mining_feedback.kind==FX_HIT);
    assert(mining_feedback.x==9&&mining_feedback.y==20&&mining_feedback.timer==8);
    g.mine_timer=0;game_mine(9,20);assert(g.mine_hp==2);
    g.mine_timer=0;game_mine(9,20);assert(g.mine_hp==1);
    g.mine_timer=0;assert(game_mine(9,20)&&mining_feedback.kind==FX_BREAK&&mining_feedback.timer==12);
    for(i=0;i<12;i++)tick(0,0);assert(!mining_feedback.timer);
    tile_set(9,20,26);g.mine_timer=0;fuel=g.fuel;
    assert(!game_mine(9,20)&&mining_feedback.kind==FX_BLOCKED&&!g.mine_hp&&g.fuel==fuel);
    assert(world[DAMAGE_BASE+20*16+9]==0&&g.message_id==2);
    g.state=PAUSE;tick(0,0);assert(mining_feedback.timer==8);
    game_new(55);assert(!mining_feedback.timer&&!core_animation);
    puts("PASS hit/break/blocked mining feedback, damage stages, pause and reset; core chamber and timed victory");
}

static void check_shop_and_station_consistency(void) {
    uint32_t money;unsigned n;
    game_new(211);money=g.money;
    assert(shop_at_limit(1)&&!shop_buy(1)&&g.money==money&&g.message_id==33);
    g.fuel--;assert(!shop_at_limit(1)&&shop_buy(1));
    assert(g.fuel==g.max_fuel&&g.money==money-9);
    g.money=100000;g.tank=9;g.lamp=6;g.pick=9;g.slots=MAX_PACK;
    g.drill=g.jet_booster=1;g.stock[0]=g.stock[1]=g.stock[2]=99;
    for(n=2;n<SHOP_ITEMS;n++) {
        money=g.money;assert(shop_at_limit(n)&&!shop_buy(n)&&g.money==money);
    }
    g.count=3;g.items[0]=4;g.items[1]=4;g.items[2]=26;
    money=g.money;assert(pack_sale_value()==776UL*ORE_VALUE_MULTIPLIER);
    assert(shop_buy(0)&&g.money-money==776UL*ORE_VALUE_MULTIPLIER&&g.message_id==6);
    assert(g.count==0&&pack_sale_value()==0&&!shop_buy(0)&&g.message_id==22);
    g.count=0;assert(!shop_buy(0)&&g.message_id==22);
    // Prompt and action share a floor-level reach across both station cells.
    game_new(212);g.y=station_rows[0]*16;g.vy=0;g.fall_y=g.y;
    g.x=2;assert(game_station_nearby()==0);
    g.x=20;assert(game_station_nearby()==0);
    g.x=32;assert(game_station_nearby()==-1);
    g.x=2;g.y=(station_rows[0]-1)*16;assert(game_station_nearby()==-1);
    g.x=20;g.y=station_rows[0]*16;g.fall_y=g.y;
    g.count=3;g.items[0]=4;g.items[1]=5;g.items[2]=6;
    tick(KEY_UP|KEY_Y,KEY_UP);assert(g.stations==0&&g.count==3);
    tick(0,0);tick(KEY_UP,KEY_UP);assert(g.stations==1&&g.count==3);
    tick(0,0);tick(KEY_UP,KEY_UP);assert(g.y<SURFACE*16);
    puts("PASS full-tank/owned/max purchase protection, displayed sale value, all-ore sale messages and station prompt/action reach");
}

static void check_jet_booster(void) {
    unsigned x,y,i;int16_t start;
    game_new(31);assert(!g.jet_booster);
    for(y=0;y<41;y++)for(x=0;x<16;x++)tile_set(x,y,TUNNEL);
    for(x=0;x<16;x++)tile_set(x,41,BEDROCK);
    g.x=130;g.y=400;g.vy=0;g.grounded=0;g.fuel=0;
    for(i=0;i<20;i++)tick(KEY_B,0);
    assert(g.y>400&&!g.jet_booster); // Holding jump alone does not grant flight.
    g.state=SHOP;g.shop_item=0;g.money=3799;
    tick(KEY_UP,KEY_UP);assert(g.shop_item==SHOP_JET_BOOSTER);
    tick(KEY_DOWN,KEY_DOWN);assert(g.shop_item==0);
    tick(KEY_UP,KEY_UP);tick(KEY_A,KEY_A);
    assert(!g.jet_booster&&g.money==3799&&shop_cost(SHOP_JET_BOOSTER)==3800);
    g.money=4800;tick(KEY_A,KEY_A);assert(g.jet_booster&&g.money==1000);
    tick(KEY_A,KEY_A);assert(g.jet_booster&&g.money==1000&&g.message_id==18);
    tick(KEY_B,KEY_B);assert(g.state==PLAY);
    g.y=400;g.vy=0;g.grounded=0;g.fuel=120;
    for(i=0;i<30;i++)tick(KEY_B|KEY_RIGHT,i?0:KEY_B);
    assert(g.y==310&&g.x==190&&g.fuel==117&&g.state==PLAY);
    start=g.y;for(i=0;i<30;i++)tick(0,0);assert(g.y>start);
    g.x=130;g.y=320;g.vy=0;tile_set(8,18,STONE);
    for(i=0;i<30;i++)tick(KEY_B,0);
    assert(g.y==304&&g.state==PLAY); // Flight still respects ceilings.
    tile_set(8,18,DIRT);g.pick=9;g.mine_timer=0;
    tick(KEY_B|KEY_Y|KEY_UP,KEY_Y);
    assert(tile_at(8,18)==TUNNEL&&g.y<304); // Can mine during flight.
    g.y=2;g.vy=0;for(i=0;i<10;i++)tick(KEY_B,0);assert(g.y==0);
    game_retreat();tick(0,0);assert(g.state==PLAY&&g.jet_booster);
    game_new(31);assert(!g.jet_booster);
    puts("PASS jet shop navigation, price, duplicate rejection, fueled flight, steering, release, ceiling, mining, world top and rescue persistence");
}

static void check_shared_fuel(void) {
    unsigned i,x,y;uint16_t fuel;int16_t start;
    game_new(31);g.fuel=1;tile_set(9,20,DIRT);
    assert(!game_mine(9,20)&&g.fuel==1&&g.mine_hp==2);
    assert(!game_mine(9,20)&&g.fuel==1); // Cooldown is free.
    g.mine_timer=0;assert(!game_mine(9,20)&&g.fuel==1&&g.mine_hp==1);
    g.mine_timer=0;assert(game_mine(9,20)&&g.fuel==0);
    tile_set(9,20,DIRT);g.mine_timer=0;
    assert(!game_mine(9,20)&&g.fuel==0&&world[DAMAGE_BASE+20*16+9]==0&&g.message_id==14);
    g.money=9;assert(shop_buy(1)&&g.fuel==STARTING_FUEL&&g.money==0);
    g.mine_timer=0;assert(!game_mine(9,20)&&g.fuel==STARTING_FUEL);
    fuel=g.fuel;g.mine_timer=0;assert(!game_mine(-1,20)&&g.fuel==fuel);
    g.mine_timer=0;assert(!game_mine(9,SEAM_1_ROW)&&g.fuel==fuel);
    tile_set(9,20,TUNNEL);g.mine_timer=0;assert(!game_mine(9,20)&&g.fuel==fuel);
    g.stations=15;g.fuel=0;g.mine_timer=0;
    assert(!game_mine(CORE_X,CORE_ROW)&&!g.core_recovered);
    g.fuel=1;g.mine_timer=0;assert(game_mine(CORE_X,CORE_ROW)&&g.fuel==1&&g.core_recovered);

    // One partial charge survives target changes and a shop refill.
    game_new(31);g.fuel=10;tile_set(9,20,STONE);tile_set(10,20,STONE);
    assert(!game_mine(9,20)&&g.fuel==10);
    g.mine_timer=0;assert(!game_mine(10,20)&&g.fuel==10);
    g.money=9;assert(shop_buy(1));
    g.mine_timer=0;assert(!game_mine(9,20)&&g.fuel==STARTING_FUEL-1);

    game_new(31);
    for(y=0;y<41;y++)for(x=0;x<16;x++)tile_set(x,y,TUNNEL);
    for(x=0;x<16;x++)tile_set(x,41,BEDROCK);
    g.x=130;g.y=400;g.vy=0;g.grounded=0;g.jet_booster=1;g.fuel=1;
    for(i=0;i<JET_FUEL_TICKS;i++)tick(KEY_B,0);
    assert(g.y==370&&g.fuel==0&&g.message_id==14);
    tick(KEY_B,0);assert(!(game_machine_flags&2)&&g.fuel==0);
    start=g.y;for(i=0;i<30;i++)tick(KEY_B,0);assert(g.y>start&&g.fuel==0);
    g.fuel=2;g.y=400;g.vy=0;
    for(i=0;i<JET_FUEL_TICKS;i++){tick(KEY_B,KEY_B);tick(0,0);}
    assert(g.fuel==1); // Releasing B does not reset fuel accounting.
    g.fuel=0;g.y=41*16-14;g.vy=0;g.grounded=1;start=g.y;
    tick(KEY_B,KEY_B);assert(g.y<start&&!(game_machine_flags&2)&&g.fuel==0);
    g.y=320;g.vy=0;tile_set(8,20,LADDER);tick(KEY_UP,KEY_UP);
    assert(g.y<320&&g.fuel==0);
    g.y=320;tile_set(8,20,TUNNEL);g.stock[1]=1;
    assert(game_build(1)&&g.fuel==0); // Torches remain usable when stranded.
    game_retreat();tick(0,0);assert(g.state==PLAY&&g.fuel==25);

    game_new(31);g.x=130;g.y=322;g.vy=0;g.fall_y=g.y;
    tile_set(8,20,TUNNEL);tile_set(8,21,BEDROCK);
    for(i=0;i<LAMP_FUEL_TICKS;i++)tick(0,0);
    assert(g.fuel==STARTING_FUEL-1);
    g.fuel=1;for(i=0;i<LAMP_FUEL_TICKS;i++)tick(0,0);
    assert(g.fuel==0&&g.message_id==14);
    for(i=0;i<LAMP_FUEL_TICKS;i++)tick(0,0);assert(g.fuel==0);
    puts("PASS shared fuel: three-hit drilling, cooldown/blocked targets, refueling, core extraction, jet depletion/tapping, lamp drain and empty-tank escape actions");
}

int main(void) {
    uint32_t hash,money;unsigned i,j;int16_t x,y,peak;
    for(i=0;i<256;i++) {
        const Ore *expected=&ores[ORE_COUNT];
        for(j=0;j<ORE_COUNT;j++)if(ores[j].id==i)expected=&ores[j];
        assert(ore_info((uint8_t)i)==expected);
    }
    puts("PASS direct ore lookup matches the mineral table for all 256 tile IDs");
    _Static_assert(offsetof(Game,state)==22,"Mesen ABI state offset");
    _Static_assert(offsetof(Game,pick)==25,"Mesen ABI pick offset");
    _Static_assert(offsetof(Game,jet_booster)==84,"Mesen ABI jet offset");
    _Static_assert(offsetof(Game,core_recovered)==85,"Mesen ABI core offset");
    check_core_campaign();
    check_mining_feedback();
    check_shop_and_station_consistency();
    check_jet_booster();
    check_shared_fuel();
    check_ladder_recovery();
    check_torch_recovery();
    check_sale_values();
    check_ore_generation();
    check_regions();
    game_new(1234);hash=world_hash();game_new(1234);assert(hash==world_hash());
    game_new(1235);assert(hash!=world_hash());
    assert(g.slots==8&&g.money==starting_money&&g.fuel==STARTING_FUEL);
    for(i=0;i<16;i++){assert(tile_at(i,SEAM_1_ROW)==SEAM_1);assert(tile_at(i,SEAM_3_ROW)==SEAM_3);assert(tile_at(i,639)==BEDROCK);}
    assert(tile_at(-1,10)==BEDROCK&&tile_at(16,10)==BEDROCK&&tile_at(0,-1)==AIR);
    assert(tile_at(0,station_rows[0])==STATION&&tile_at(CORE_X,CORE_ROW)==CORE);
    puts("PASS seeded generation, width, depth, barriers, travel stations, core recovery");

    tile_set(8,7,4);dig(8,7);assert(tile_at(8,7)==TUNNEL&&g.count==1&&pack_value()==8UL*ORE_VALUE_MULTIPLIER);
    g.count=g.slots;for(i=0;i<g.count;i++)g.items[i]=6;
    g.items[2]=4;g.items[4]=4;tile_set(8,8,5);
    g.mine_timer=0;assert(!game_mine(8,8)&&g.items[2]==4&&tile_at(8,8)==5);
    dig(8,8);assert(tile_at(8,8)==TUNNEL&&g.count==g.slots&&g.items[2]==5&&g.items[4]==4);
    tile_set(8,8,4);money=pack_value();dig(8,8);
    assert(tile_at(8,8)==TUNNEL&&pack_value()==money&&g.count==g.slots);
    g.items[4]=5;tile_set(8,8,4);money=pack_value();dig(8,8);
    assert(tile_at(8,8)==TUNNEL&&pack_value()==money&&g.count==g.slots);
    tile_set(8,8,DIRT);dig(8,8);assert(tile_at(8,8)==TUNNEL&&pack_value()==money);
    puts("PASS full pack mines normally, replaces one cheapest item, discards equal/lower value ore");
    g.count=0;g.pick=1;dig(4,SEAM_1_ROW);assert(tile_at(4,SEAM_1_ROW)==SEAM_1);
    g.pick=3;dig(4,SEAM_1_ROW);assert(tile_at(4,SEAM_1_ROW)==TUNNEL);
    g.pick=4;dig(4,SEAM_2_ROW);assert(tile_at(4,SEAM_2_ROW)==SEAM_2);
    g.pick=5;dig(4,SEAM_2_ROW);assert(tile_at(4,SEAM_2_ROW)==TUNNEL);
    g.pick=6;dig(4,SEAM_3_ROW);assert(tile_at(4,SEAM_3_ROW)==SEAM_3);
    g.pick=7;dig(4,SEAM_3_ROW);assert(tile_at(4,SEAM_3_ROW)==TUNNEL);
    tile_set(5,15,BOULDER);dig(5,15);assert(tile_at(5,15)==BOULDER);
    puts("PASS mining, pack capacity, all pick gates, indestructible boulders");

    game_new(42);g.count=2;g.items[0]=4;g.items[1]=5;assert(shop_buy(0));assert(g.money==starting_money+20UL*ORE_VALUE_MULTIPLIER&&g.count==0);
    g.money=18;
    assert(shop_buy(3)&&g.stock[0]==4&&g.money==0);assert(!shop_buy(3));
    g.money=100000;g.fuel=0;for(i=1;i<10;i++)assert(shop_buy(i));
    assert(g.drill&&g.pick==2&&g.lamp==2&&g.max_fuel==STARTING_FUEL+40&&g.slots==12);
    money=g.money;assert(!shop_buy(9)&&g.money==money);
    g.slots=32;assert(!shop_buy(8));assert(!shop_buy(99));
    puts("PASS all shop actions, insufficient funds, duplicate drill, pack cap");

    g.x=8*16+2;g.y=20*16;for(i=16;i<30;i++)tile_set(8,i,TUNNEL);
    g.stock[0]=1;assert(game_build(0));for(i=17;i<=20;i++)assert(tile_at(8,i)==LADDER);
    assert(g.stock[0]==0&&!game_build(0));g.y=21*16;g.stock[1]=1;assert(game_build(1)&&tile_at(8,21)==TORCH);
    g.y=(SEAM_1_ROW-20)*16;tile_set(8,SEAM_1_ROW-20,TUNNEL);g.stock[2]=1;assert(game_build(2));
    assert(tile_at(8,SEAM_1_ROW-20)==LIFT_TOP&&tile_at(8,SEAM_1_ROW-1)==LIFT_END&&tile_at(8,SEAM_1_ROW)==SEAM_1);
    g.y=110*16;tile_set(8,110,TUNNEL);g.stock[2]=1;assert(game_build(2));
    assert(tile_at(8,169)==LIFT_END&&tile_at(8,170)!=LIFT_END);
    g.y=(CORE_ROW-1)*16;g.x=CORE_X*16;tile_set(CORE_X,CORE_ROW-1,TUNNEL);g.stock[2]=1;assert(game_build(2));assert(tile_at(CORE_X,CORE_ROW)==CORE);
    puts("PASS ladder, torch, elevator depth, barriers and objective protection");

    game_new(9);x=g.x;y=g.y;for(i=0;i<10;i++)tick(KEY_RIGHT,0);assert(g.x>x&&g.y==y);
    x=g.x;for(i=0;i<10;i++)tick(KEY_RIGHT|KEY_Y,0);assert(g.x==x+20&&g.y==y);
    for(i=0;i<10;i++)tick(KEY_LEFT|KEY_Y,0);assert(g.x==x&&g.y==y);
    tick(KEY_B,KEY_B);peak=g.y;
    for(i=0;i<55;i++){tick(0,0);if(g.y<peak)peak=g.y;}
    assert(y-peak==44&&g.y==y&&g.state==PLAY);
    g.x=244;for(i=0;i<10;i++)tick(KEY_RIGHT,0);assert(g.x==244);
    tick(KEY_START,KEY_START);assert(g.state==PAUSE);x=g.x;y=g.y;for(i=0;i<40;i++)tick(KEY_LEFT,0);assert(g.x==x&&g.y==y);
    tick(KEY_B,KEY_B);assert(g.state==PLAY);
    puts("PASS movement, jump, landing, wall collision and paused simulation");

    game_new(9);g.x=130;
    for(i=0;i<60;i++)tick(KEY_RIGHT,0);assert(g.x==244&&g.y==82);
    for(i=0;i<122;i++)tick(KEY_LEFT,0);assert(g.x==0&&g.y==82);
    g.x=160;tick(KEY_UP,KEY_UP);assert(g.state==PLAY&&!game_at_shop());
    g.x=194;g.y=50;g.vy=0;tick(KEY_UP,KEY_UP);assert(g.state==PLAY&&!game_at_shop());
    g.x=130;g.y=82;g.vy=0;g.grounded=1;
    tick(KEY_UP,KEY_UP);
    for(i=0;i<40&&g.state==PLAY;i++)tick(KEY_RIGHT|KEY_UP,0);
    assert(g.state==SHOP&&game_at_shop());
    tick(KEY_B|KEY_UP,KEY_B);assert(g.state==PLAY);
    for(i=0;i<8;i++)tick(KEY_UP,0);assert(g.state==PLAY);
    tick(0,0);tick(KEY_UP,KEY_UP);assert(g.state==SHOP);
    puts("PASS unobstructed surface, visible shop bounds, held-Up approach and exit without reopening");

    // Climbing, fast lift travel, directional digging, and harmless long falls.
    game_new(4);g.x=8*16+2;g.y=20*16;g.fall_y=g.y;
    for(i=10;i<=22;i++)tile_set(8,i,LADDER);
    y=g.y;for(i=0;i<5;i++)tick(KEY_UP,0);assert(g.y==y-10);
    for(i=10;i<=22;i++)tile_set(8,i,LIFT);
    y=g.y;for(i=0;i<5;i++)tick(KEY_DOWN,0);assert(g.y==y+30&&g.state==PLAY);
    g.x=8*16;g.y=20*16;g.fall_y=g.y;g.pick=9;g.facing=1;g.mine_timer=0;
    tile_set(7,20,DIRT);tick(KEY_LEFT|KEY_Y,KEY_Y);assert(tile_at(7,20)==TUNNEL&&g.facing==0);
    game_new(3);g.x=8*16+2;g.y=20*16;g.fall_y=g.y;g.vy=0;
    g.count=1;g.items[0]=5;money=g.money;
    for(i=19;i<32;i++)for(j=7;j<=9;j++)tile_set(j,i,TUNNEL);
    for(j=7;j<=9;j++)tile_set(j,32,STONE);
    for(i=0;i<120;i++)tick(0,0);
    assert(g.state==PLAY&&g.grounded&&g.y==32*16-14&&g.count==1&&g.items[0]==5&&g.money==money);
    for(i=0;i<MAX_DROPS;i++)assert(!drops[i].count);
    puts("PASS ladder ascent, fast elevator, directional mining and long falls without injury or lost ore");

    game_new(9);
    g.x=8*16+2;g.y=20*16;g.fall_y=g.y;g.vy=0;g.count=1;g.items[0]=5;
    for(i=19;i<26;i++)for(j=7;j<=9;j++)tile_set(j,i,TUNNEL);
    tile_set(8,19,BOULDER);
    for(i=0;i<12&&g.state==PLAY;i++)tick(0,0);
    assert(g.state==DEAD&&g.count==0&&drops[0].count==1);
    for(i=0;i<50;i++)tick(0,0);assert(g.state==PLAY&&g.y<SURFACE*16);
    tile_set(8,19,TUNNEL);tile_set(8,20,TUNNEL);g.x=drops[0].x;g.y=drops[0].y;g.fall_y=g.y;
    tick(0,0);assert(g.count==1&&drops[0].count==0);
    puts("PASS falling boulder, rescue and dropped pack recovery");

    game_new(7);g.stations=1;g.x=2;g.y=station_rows[0]*16;g.fall_y=g.y;tick(KEY_UP,KEY_UP);
    assert(g.y<SURFACE*16&&(g.stations&1));tick(0,0);tick(KEY_UP,KEY_UP);assert(g.y==station_rows[0]*16);
    game_retreat();tick(0,0);assert(g.state==PLAY&&g.y<SURFACE*16);
    g.y=20*16;g.x=8*16;g.fall_y=g.y;g.fuel=1;
    for(i=18;i<23;i++)tile_set(8,i,TUNNEL);tile_set(8,21,STONE);
    for(i=0;i<100;i++)tick(0,0);assert(g.fuel==0&&g.state==PLAY);
    puts("PASS portal round trip, retreat, lamp fuel depletion");

    // The reticle shares mining's aim, remains visible during cooldown, and
    // disappears on release, in menus, or when aiming beyond the mine bounds.
    game_new(5);g.mine_timer=200;
    tick(KEY_Y|KEY_DOWN,0);assert(game_mining_target(&x,&y)&&x==8&&y==6);
    g.x=128;tick(KEY_Y|KEY_LEFT,0);assert(game_mining_target(&x,&y)&&x==7&&y==5);
    g.x=132;tick(KEY_Y|KEY_RIGHT,0);assert(game_mining_target(&x,&y)&&x==9&&y==5);
    tick(KEY_Y,0);assert(game_mining_target(&x,&y)&&x==9&&y==5);
    g.y=80;g.vy=0;tick(KEY_Y|KEY_UP,0);assert(game_mining_target(&x,&y)&&x==8&&y==4);
    tick(0,0);assert(!game_mining_target(&x,&y));
    g.x=0;tick(KEY_Y|KEY_LEFT,0);assert(!game_mining_target(&x,&y));
    g.x=244;tick(KEY_Y|KEY_RIGHT,0);assert(!game_mining_target(&x,&y));
    tick(KEY_Y|KEY_START,KEY_START);assert(g.state==PAUSE&&!game_mining_target(&x,&y));
    puts("PASS mining target directions, cooldown, release, menus and world edges");

    // Standing miners have a two-pixel gap above their head. Up must select
    // the overhead cell, not the empty cell containing that gap.
    game_new(6);g.x=130;g.y=322;g.fall_y=g.y;g.vy=0;
    tile_set(8,19,DIRT);tile_set(8,20,TUNNEL);tile_set(8,21,STONE);
    tick(KEY_Y|KEY_UP,KEY_Y|KEY_UP);
    assert(game_mining_target(&x,&y)&&x==8&&y==19);
    for(i=0;i<25;i++)tick(KEY_Y|KEY_UP,0);
    assert(tile_at(8,19)==TUNNEL&&g.y==322&&g.state==PLAY);
    tile_set(8,19,DIRT);tile_set(8,20,LADDER);g.y=326;g.fall_y=g.y;g.vy=0;g.mine_timer=0;
    for(i=0;i<25;i++)tick(KEY_Y|KEY_UP,0);
    assert(tile_at(8,19)==TUNNEL&&g.y==326&&g.state==PLAY);
    g.x=2;g.y=2402;g.fall_y=g.y;g.vy=0;g.mine_timer=0;
    tile_set(0,149,DIRT);tile_set(0,150,STATION);tile_set(0,151,STONE);
    tick(KEY_Y|KEY_UP,KEY_Y|KEY_UP);
    for(i=0;i<25;i++)tick(KEY_Y|KEY_UP,0);
    assert(g.y==2402&&tile_at(0,149)==TUNNEL);
    g.x=194;g.y=82;g.fall_y=g.y;g.vy=0;
    tick(KEY_Y|KEY_UP,KEY_Y|KEY_UP);assert(g.state==PLAY);
    tick(0,0);tick(KEY_UP,KEY_UP);assert(g.state==SHOP);
    puts("PASS upward mining while standing/on ladders and mining priority over shop/portal interaction");

    // Damage survives switching blocks and returning after a rescue.
    game_new(14);tile_set(8,20,STONE);tile_set(9,20,STONE);
    g.mine_timer=0;assert(!game_mine(8,20)&&g.mine_hp==3);
    g.mine_timer=0;assert(!game_mine(9,20)&&g.mine_hp==3);
    g.mine_timer=0;assert(!game_mine(8,20)&&g.mine_hp==2);
    game_retreat();tick(0,0);
    g.mine_timer=0;assert(!game_mine(8,20)&&g.mine_hp==1);
    g.mine_timer=0;assert(game_mine(8,20)&&tile_at(8,20)==TUNNEL);
    tile_set(9,20,DIRT);g.mine_timer=0;assert(!game_mine(9,20)&&g.mine_hp==2);
    puts("PASS per-block damage survives target switches/rescue and clears on replacement");

    // The jumping target takes seven hits: more than one jump can deliver.
    // Hold Y toward a wall; the grounded and airborne swings hit different rows.
    game_new(15);g.x=132;g.y=322;g.vy=0;g.fall_y=g.y;g.grounded=1;
    for(i=0;i<=20;i++)for(j=7;j<=8;j++)tile_set(j,i,TUNNEL);
    for(j=7;j<=9;j++)tile_set(j,21,STONE);
    for(i=18;i<=20;i++)tile_set(9,i,7);
    for(j=0;j<12&&tile_at(9,19)!=TUNNEL;j++) {
        tick(KEY_Y|KEY_B,KEY_B);
        for(i=0;i<40;i++)tick(KEY_Y,0);
    }
    assert(tile_at(9,19)==TUNNEL&&g.count>=1&&g.state==PLAY);
    puts("PASS repeated jump-mining breaks airborne ore across intervening targets");

    game_new(15);g.x=132;g.y=322;g.vy=0;g.fall_y=g.y;g.grounded=1;
    for(i=0;i<=20;i++)for(j=7;j<=9;j++)tile_set(j,i,TUNNEL);
    for(j=7;j<=9;j++)tile_set(j,21,BEDROCK);
    tile_set(9,20,DIRT);tile_set(10,20,BEDROCK);
    tick(KEY_RIGHT|KEY_Y,0);assert(g.x==132&&tile_at(9,20)==DIRT);
    for(i=0;i<30;i++)tick(KEY_RIGHT|KEY_Y,0);
    assert(tile_at(9,20)==TUNNEL&&g.x==148&&g.y==322);
    assert(game_mining_target(&x,&y)&&x==10&&y==20);
    for(i=0;i<8;i++)tick(KEY_LEFT|KEY_Y,0);
    assert(g.x==132&&g.facing==0&&g.state==PLAY);
    puts("PASS walking while digging, solid-wall collision, advancing after break and moving reticle");

    // Simulated complete expedition: mine/sell each ore tier and buy every pick
    // needed to break all strata before reaching the victory tile.
    game_new(11);g.money=0;
    for(i=0;i<18;i++) {
        while(g.pick<ores[i].required) {
            g.money+=shop_cost(6);assert(shop_buy(6));
        }
        g.count=0;tile_set(8,ores[i].min_depth,ores[i].id);dig(8,ores[i].min_depth);
        assert(g.count==1);money=g.money;assert(shop_buy(0));assert(g.money==money+(uint32_t)ores[i].value*ORE_VALUE_MULTIPLIER);
    }
    for(i=0;i<3;i++){unsigned row=i==0?SEAM_1_ROW:i==1?SEAM_2_ROW:SEAM_3_ROW;dig(8,row);assert(tile_at(8,row)==TUNNEL);}
    g.stations=0;g.mine_timer=0;assert(game_mine(CORE_X,CORE_ROW)&&g.core_recovered&&g.state==WIN);
    tick(KEY_START,KEY_START);assert(g.state==WIN&&!core_animation); // Skip animation to ending card.
    tick(KEY_START,KEY_START);assert(g.state==TITLE);
    puts("PASS all 18 ore tiers, progression to core recovery and replay");
    puts("ALL GAME TESTS PASSED");return 0;
}
