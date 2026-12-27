/* Host-only adapter: production mining, inventory, economy and objectives.
 * Movement and elapsed lamp time belong to the documented tile-level model. */
#include "game.h"
uint8_t campaign_world[WORLD_CELLS*2];
uint8_t world_read(uint16_t i){return campaign_world[i];}
void world_write(uint16_t i,uint8_t t){campaign_world[i]=t;}
unsigned campaign_get(unsigned key) {
    switch(key){case 0:return g.money;case 1:return g.fuel;case 2:return g.max_fuel;
    case 3:return g.pick;case 4:return g.count;case 5:return g.slots;
    case 6:return g.stock[0];case 7:return g.stations;case 8:return g.core_recovered;
    case 9:return g.state;case 10:return g.drill;case 11:return LAMP_FUEL_TICKS;
    case 12:return DRILL_HITS_PER_FUEL;case 13:return STARTING_FUEL;
    case 14:return g.jet_booster;case 15:return JET_FUEL_TICKS;
    default:return 0;}
}
void campaign_position(unsigned cell){g.x=(cell%16)*16+2;g.y=(cell/16)*16+2;if(g.state!=WIN)g.state=PLAY;}
void campaign_spend_lamp(unsigned amount){g.fuel=amount<g.fuel?g.fuel-amount:0;}
unsigned campaign_hit(unsigned cell){g.mine_timer=0;return game_mine(cell%16,cell/16);}
unsigned campaign_ladder(void){if(!g.stock[0])return 0;g.stock[0]--;return 1;}
unsigned campaign_ore(unsigned tile,unsigned field){const Ore *o=ore_info(tile);return field==0?o->hardness:field==1?o->required:o->value;}
unsigned campaign_finish(void){return g.state==WIN;}
