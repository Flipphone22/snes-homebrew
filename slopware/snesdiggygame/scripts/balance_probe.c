/* Portable measurements from the production rules; no replacement economy. */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t world[WORLD_CELLS*2];
uint8_t world_read(uint16_t i){return world[i];}
void world_write(uint16_t i,uint8_t v){world[i]=v;}
static void shaft(unsigned seed,unsigned level,unsigned fuel,unsigned power,unsigned jet) {
    unsigned ticks=0,idle=0,hits=0;int16_t oldy;const char *reason="timeout";
    game_new(seed);g.pick=level;g.fuel=g.max_fuel=fuel;g.drill=power;g.jet_booster=jet;
    while(ticks<9000) {
        oldy=g.y;
        game_tick(KEY_Y|KEY_DOWN,0);ticks++;
        /* Damage flash is set only by productive hits, to four ticks. */
        if(g.flash==4)hits++;
        if(g.state==DEAD){reason="boulder";break;}
        if(!g.fuel){reason="fuel";break;}
        idle=g.y==oldy?idle+1:0;
        if(idle>=240){reason="blocked";break;}
    }
    printf("{\"level\":%u,\"tank\":%u,\"power\":%u,\"ticks\":%u,\"depth\":%u,\"hits\":%u,\"fuel_left\":%u,\"pack\":%u,\"sale\":%lu,\"reason\":\"%s\"}",
           level,fuel,power,ticks,(unsigned)(g.y/16),hits,g.fuel,g.count,(unsigned long)pack_sale_value(),reason);
}
static void jet_ascent(unsigned depth,unsigned fuel) {
    unsigned x,y,ticks=0;game_new(1);
    for(y=0;y<WORLD_H-1;y++)for(x=7;x<=9;x++)tile_set(x,y,TUNNEL);
    g.x=130;g.y=depth*16;g.fall_y=g.y;g.jet_booster=1;g.fuel=g.max_fuel=fuel;
    while(g.y>82&&g.fuel&&ticks<6000){game_tick(KEY_B,0);ticks++;}
    printf("{\"from\":%u,\"tank\":%u,\"arrived\":%s,\"end_depth\":%u,\"fuel_used\":%u,\"ticks\":%u}",depth,fuel,g.y<=82?"true":"false",(unsigned)(g.y/16),fuel-g.fuel,ticks);
}
int main(int argc,char **argv) {
    unsigned seeds=argc>1?atoi(argv[1]):64,s,i,j,hits;
    printf("{\"starting_fuel\":%u,\"drill_hits_per_fuel\":%u,\"ore\":[",STARTING_FUEL,DRILL_HITS_PER_FUEL);
    for(i=0;i<18;i++){const Ore *o=&ores[i];if(i)putchar(',');printf("{\"id\":%u,\"name\":\"%s\",\"hardness\":%u,\"required\":%u,\"value\":%u}",o->id,o->name,o->hardness,o->required,o->value);}
    printf("],\"mining\":[");
    for(i=1;i<=9;i++)for(j=0;j<=1;j++) {
        if(i>1||j)putchar(',');game_new(1);g.pick=i;g.drill=j;
        printf("{\"level\":%u,\"power\":%u,\"cooldown\":%u,\"dirt_hits\":",i,j,j?3:8);
        tile_set(8,20,DIRT);hits=0;
        do{g.mine_timer=0;game_mine(8,20);hits++;}while(tile_at(8,20)==DIRT);
        printf("%u,\"stone_hits\":",hits);tile_set(8,20,STONE);hits=0;
        do{g.mine_timer=0;game_mine(8,20);hits++;}while(tile_at(8,20)==STONE);
        printf("%u}",hits);
    }
    printf("],\"upgrade_costs\":[");
    for(i=1;i<9;i++){game_new(1);g.pick=i;if(i>1)putchar(',');printf("%lu",(unsigned long)shop_cost(6));}
    printf("],\"tank_costs\":[");
    for(i=1;i<9;i++){game_new(1);g.tank=i;if(i>1)putchar(',');printf("%lu",(unsigned long)shop_cost(4));}
    printf("],\"jet_ascent\":[");
    {unsigned depths[]={40,88,232,376,520,612},tanks[]={STARTING_FUEL,200,STARTING_FUEL+320};
    for(i=0;i<6;i++)for(j=0;j<3;j++){if(i||j)putchar(',');jet_ascent(depths[i],tanks[j]);}}
    printf("],\"worlds\":[");
    for(s=1;s<=seeds;s++) {
        unsigned seed=(s*997u)&65535u;if(s>1)putchar(',');game_new(seed);
        printf("{\"seed\":%u,\"map_hex\":\"",seed);
        for(i=0;i<WORLD_CELLS;i++)printf("%02x",world[i]);
        printf("\",\"shafts\":[");
        shaft(seed,1,STARTING_FUEL,0,0);putchar(',');shaft(seed,2,STARTING_FUEL,0,0);putchar(',');
        shaft(seed,3,STARTING_FUEL,0,0);putchar(',');shaft(seed,3,200,0,0);putchar(',');shaft(seed,7,200,1,0);
        printf("]}");
    }
    puts("]}");return 0;
}
