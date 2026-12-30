/* Generated from pinned upstream sheet selection; see convert_sheet_routes.py. */
#include "native_sheet_routes.h"
#include "player.h"
#include "stage.h"
#include "system.h"
#include <string.h>
#undef SHEET_FIND
#define SHEET_FIND(index,sid) do { (index)=cs_native_sheets[sid].sprite ? (sid) : NOSHEET; } while(0)
#define WEP_FIND_SHEET(sid) do { if(cs_native_sheets[sid].sprite) return; } while(0)
void cs_native_sheets_load_weapon(const Weapon *w) {
	if(!w) return;
	(void)0;
	switch(w->type) {
		case WEAPON_POLARSTAR:
		WEP_FIND_SHEET(SHEET_PSTAR);
		{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_PSTAR,w->level == 1 ? CS_SPR_PolarB1 
							 : w->level == 2 ? CS_SPR_PolarB2 
							 : CS_SPR_PolarB3,5,offsets); };
		break;
		case WEAPON_SPUR:
		{	
			uint8_t pstar_sheet = NOSHEET;
			SHEET_FIND(pstar_sheet, SHEET_PSTAR);
			if(pstar_sheet == NOSHEET) {
				{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_PSTAR,CS_SPR_PolarB3,5,offsets); };
			}
		}
		WEP_FIND_SHEET(SHEET_SPUR);
		{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_SPUR,w->level == 1 ? CS_SPR_SpurB1 
							: w->level == 2 ? CS_SPR_SpurB2
							: CS_SPR_SpurB3,5,offsets); };
		(void)0;
		break;
		case WEAPON_SNAKE:
		WEP_FIND_SHEET(SHEET_SNAKE);
		{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_SNAKE,w->level == 1 ? CS_SPR_FirebB1 
							 : w->level == 2 ? CS_SPR_FirebB2 
							 : CS_SPR_FirebB3,4,offsets); };
		break;
		case WEAPON_FIREBALL:
		WEP_FIND_SHEET(SHEET_FBALL);
		{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_FBALL,w->level == 1 ? CS_SPR_FirebB1 
							 : w->level == 2 ? CS_SPR_FirebB2 
							 : CS_SPR_FirebB3,4,offsets); };
		break;
		case WEAPON_MACHINEGUN:
		WEP_FIND_SHEET(SHEET_MGUN);
		{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_MGUN,w->level == 1 ? CS_SPR_MGunB1 
							: w->level == 2 ? CS_SPR_MGunB2 
							: CS_SPR_MGunB3,5,offsets); };
		break;
		case WEAPON_BUBBLER:
		WEP_FIND_SHEET(SHEET_BUBB);
		{ static const uint16_t offsets[6]={0,1,2,3,4,5}; cs_native_route_set(SHEET_BUBB,w->level == 1 ? CS_SPR_BubB1 
							: w->level == 2 ? CS_SPR_BubB2 
							: CS_SPR_BubB3,6,offsets); };
		break;
		case WEAPON_BLADE:
		WEP_FIND_SHEET(SHEET_BLADE);
		{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_BLADE,w->level == 1 ? CS_SPR_BladeB1 
							 : w->level == 2 ? CS_SPR_BladeB2 
							 : CS_SPR_BladeB3k,1,offsets); };
		{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_BLADES,CS_SPR_BladeB3s,2,offsets); };
		break;
		case WEAPON_NEMESIS:
		WEP_FIND_SHEET(SHEET_NEMES);
		{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_NEMES,w->level == 1 ? CS_SPR_NemB1h 
							 : w->level == 2 ? CS_SPR_NemB2h 
							 : CS_SPR_NemB3h,2,offsets); };
		{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_NEMESV,w->level == 1 ? CS_SPR_NemB1v 
				 : w->level == 2 ? CS_SPR_NemB2v 
				 : CS_SPR_NemB3v,2,offsets); };
		break;
		case WEAPON_MISSILE:
		WEP_FIND_SHEET(SHEET_MISSL);
		{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_MISSL,w->level == 1 ? CS_SPR_MisslB1 
							 : w->level == 2 ? CS_SPR_MisslB2 
							 : CS_SPR_MisslB1,2,offsets); };
		break;
		case WEAPON_SUPERMISSILE:
		WEP_FIND_SHEET(SHEET_MISSL);
		{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_MISSL,w->level == 1 ? CS_SPR_MisslB1 
							 : w->level == 2 ? CS_SPR_MisslB2 
							 : CS_SPR_MisslB1,2,offsets); };
		break;
		default: (void)0;
	}
}
void cs_native_sheets_refresh_weapon(const Weapon *w) {
	if(!w) return;
	
	switch(w->type) {
		case WEAPON_POLARSTAR:
		{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_PSTAR,w->level == 1 ? CS_SPR_PolarB1 
							 : w->level == 2 ? CS_SPR_PolarB2 
							 : CS_SPR_PolarB3,5,offsets); };
		break;
		case WEAPON_SPUR:
		{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_SPUR,w->level == 1 ? CS_SPR_SpurB1 
							: w->level == 2 ? CS_SPR_SpurB2
							: CS_SPR_SpurB3,5,offsets); };
		break;
		case WEAPON_SNAKE:
		{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_SNAKE,w->level == 1 ? CS_SPR_FirebB1 
							 : w->level == 2 ? CS_SPR_FirebB2 
							 : CS_SPR_FirebB3,4,offsets); };
		break;
		case WEAPON_FIREBALL:
		{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_FBALL,w->level == 1 ? CS_SPR_FirebB1 
							 : w->level == 2 ? CS_SPR_FirebB2 
							 : CS_SPR_FirebB3,4,offsets); };
		break;
		case WEAPON_MACHINEGUN:
		{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_MGUN,w->level == 1 ? CS_SPR_MGunB1 
							 : w->level == 2 ? CS_SPR_MGunB2 
							 : CS_SPR_MGunB3,5,offsets); };
		break;
		case WEAPON_BUBBLER:
		{ static const uint16_t offsets[6]={0,1,2,3,4,5}; cs_native_route_set(SHEET_BUBB,w->level == 1 ? CS_SPR_BubB1 
							 : w->level == 2 ? CS_SPR_BubB2 
							 : CS_SPR_BubB3,6,offsets); };
		break;
		case WEAPON_BLADE:
		{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_BLADE,w->level == 1 ? CS_SPR_BladeB1 
							 : w->level == 2 ? CS_SPR_BladeB2 
							 : CS_SPR_BladeB3k,1,offsets); };
		{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_BLADES,CS_SPR_BladeB3s,2,offsets); };
		break;
		case WEAPON_NEMESIS:
		{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_NEMES,w->level == 1 ? CS_SPR_NemB1h 
							 : w->level == 2 ? CS_SPR_NemB2h 
							 : CS_SPR_NemB3h,2,offsets); };
		{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_NEMESV,w->level == 1 ? CS_SPR_NemB1v 
				 : w->level == 2 ? CS_SPR_NemB2v 
				 : CS_SPR_NemB3v,2,offsets); };
		break;
		case WEAPON_MISSILE:
		{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_MISSL,w->level == 1 ? CS_SPR_MisslB1 
							 : w->level == 2 ? CS_SPR_MisslB2 
							 : CS_SPR_MisslB1,2,offsets); };
		break;
		case WEAPON_SUPERMISSILE:
		{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_MISSL,w->level == 1 ? CS_SPR_MisslB1 
							 : w->level == 2 ? CS_SPR_MisslB2 
							 : CS_SPR_MisslB1,2,offsets); };
		break;
	}
}
void cs_native_sheets_load_stage(uint16_t sid,uint8_t init_base,uint8_t init_tiloc) {
 (void)init_base;(void)init_tiloc;cs_native_sheets_clear();
{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_HEART,CS_SPR_Heart,4,offsets); };
		{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_MISSILE,CS_SPR_MisslP,4,offsets); };
		{ static const uint16_t offsets[6]={0,1,2,3,4,5}; cs_native_route_set(SHEET_ENERGY,CS_SPR_EnergyS,6,offsets); };
		{ static const uint16_t offsets[6]={0,1,2,3,4,5}; cs_native_route_set(SHEET_ENERGYL,CS_SPR_EnergyL,6,offsets); };
		{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_WSTAR,CS_SPR_WStar,3,offsets); };
	
switch(sid) {
		case 0x22:
		{	{ static const uint16_t offsets[3]={9,10,11}; cs_native_route_set(SHEET_FAN,CS_SPR_Fan,3,offsets); };
		} break;
		case 0x0C: 
		case 0x0D: 
		{	{ static const uint16_t offsets[6]={0,1,2,3,6,9}; cs_native_route_set(SHEET_BAT,CS_SPR_Bat,6,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_CRITTER,CS_SPR_CritHB,3,offsets); };
            { static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_DROP,CS_SPR_Drop2,1,offsets); };
		} break;
		case 0x5A: 
		{	
			if(!player_has_weapon(WEAPON_SPUR) && (playerEquipment & EQUIP_BOOSTER20)) {
				Weapon w = (Weapon) { .type = WEAPON_SPUR, .level = 1 };
				cs_native_sheets_load_weapon(&w);
			} 
			
			
			
			{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_ZZZ,CS_SPR_Zzz,4,offsets); };
		} break;
		case 0x10: 
		{	{ static const uint16_t offsets[5]={0,4,6,8,12}; cs_native_route_set(SHEET_PIGNON,CS_SPR_Pignon,5,offsets); };
			{ static const uint16_t offsets[5]={0,4,6,8,12}; cs_native_route_set(SHEET_PIGNONB,CS_SPR_PignonB,5,offsets); };
		} break;
		case STAGE_ENDING_GRAVEYARD:
		case 0x11: 
		{	{ static const uint16_t offsets[6]={0,1,2,3,4,5}; cs_native_route_set(SHEET_FLOWER,CS_SPR_Flower,6,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_DROP,CS_SPR_Drop,1,offsets); };
		} break;
		case 0x01: 
		{	{ static const uint16_t offsets[10]={0,5,1,6,2,7,3,8,4,9}; cs_native_route_set(SHEET_TELE,CS_SPR_TeleMenu,10,offsets); };
		} break;
		case 0x02: 
		{	{ static const uint16_t offsets[3]={0,3,6}; cs_native_route_set(SHEET_CRITTER,CS_SPR_CritHG,3,offsets); };
			{ static const uint16_t offsets[2]={0,2}; cs_native_route_set(SHEET_BEETLE,CS_SPR_BtlHG,2,offsets); };
			{ static const uint16_t offsets[6]={0,1,3,4,8,9}; cs_native_route_set(SHEET_BEHEM,CS_SPR_Behem,6,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_BASIL,CS_SPR_Basil,3,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_IGORSHOT,CS_SPR_EnergyShot,2,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_BASUSHOT,CS_SPR_BasuShot,2,offsets); };
			{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_FFIELD,CS_SPR_ForceField,4,offsets); };
		} break;
		case 0x05: 
		case 0x17: 
		{	{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_TERM,CS_SPR_Term,4,offsets); };
		} break;
		case 0x06: 
		{	{ static const uint16_t offsets[6]={9,10,11,6,7,8}; cs_native_route_set(SHEET_FAN,CS_SPR_Fan,6,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_MANNAN,CS_SPR_Mannan,3,offsets); };
			{ static const uint16_t offsets[6]={0,3,6,9,10,11}; cs_native_route_set(SHEET_PCRITTER,CS_SPR_CritBig,6,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_FROG,CS_SPR_Frog,3,offsets); };
			{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_JELLY,CS_SPR_Jelly,5,offsets); };
			{ static const uint16_t offsets[6]={2,3,4,1,2,5}; cs_native_route_set(SHEET_BAT,CS_SPR_BlackBat,6,offsets); };
			{ static const uint16_t offsets[6]={0,3,6,9,10,11}; cs_native_route_set(SHEET_CRITTER,CS_SPR_CritHG,6,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_TRAP,CS_SPR_Trap,1,offsets); };
		} break;
        case STAGE_GRASSTOWN_HUT:
        {   { static const uint16_t offsets[6]={0,1,2,3,4,5}; cs_native_route_set(SHEET_RAVIL,CS_SPR_Ravil,6,offsets); };
        } break;
		case 0x07: 
		{	{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_TRAP,CS_SPR_Trap,1,offsets); };
		} break;
		case STAGE_ENDING_POWER_ROOM:
		case 0x19: 
		{	{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_POWERS,CS_SPR_PowerScreen,2,offsets); };
			{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_POWERF,CS_SPR_Wave,4,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_IGORSHOT,CS_SPR_EnergyShot,2,offsets); };
		} break;
		case 0x1C: 
		{	{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_REDSHOT,CS_SPR_FrogShot,3,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_FROG,CS_SPR_Frog,3,offsets); };
			{ static const uint16_t offsets[3]={0,0,2}; cs_native_route_set(SHEET_PUCHI,CS_SPR_FrogSm,3,offsets); };
			{ static const uint16_t offsets[3]={9,10,11}; cs_native_route_set(SHEET_FAN,CS_SPR_Fan,3,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_FROGFEET,CS_SPR_Balfrog2,2,offsets); };
		} break;
		case 0x0A: 
		case 0x25:
		{	{ static const uint16_t offsets[3]={0,1,4}; cs_native_route_set(SHEET_CROW,CS_SPR_Crow,3,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_TRAP,CS_SPR_Trap,1,offsets); };
			{ static const uint16_t offsets[2]={0,2}; cs_native_route_set(SHEET_BEETLE,CS_SPR_BtlHB,2,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_POLISH,CS_SPR_Polish,2,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_BABY,CS_SPR_Baby,2,offsets); };
			{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_OMGSHOT,CS_SPR_OmgShot,4,offsets); };
			{ static const uint16_t offsets[2]={1,2}; cs_native_route_set(SHEET_SKULLH,CS_SPR_Skullhead,2,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_OMGLEG,CS_SPR_OmegaLeg,2,offsets); };
		} break;
		case 0x1D: 
		{	{ static const uint16_t offsets[9]={0,1,2,3,4,5,6,7,8}; cs_native_route_set(SHEET_BARMIMI,CS_SPR_CurlyMimi,9,offsets); };
			{ static const uint16_t offsets[5]={0,4,6,8,16}; cs_native_route_set(SHEET_CURLYB,CS_SPR_CurlyB,5,offsets); };
		} break;
		case 0x23: 
		{	{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_BLOCK,CS_SPR_ToroBlock,2,offsets); };
			{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_FLOWER,CS_SPR_ToroFlower,5,offsets); };
		} break;
		case 0x09: 
		{	{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_TERM,CS_SPR_Term,2,offsets); };
		} 
		case 0x26: 
		case 0x27: 
		{	{ static const uint16_t offsets[6]={0,3,6,9,10,11}; cs_native_route_set(SHEET_CRITTER,CS_SPR_CritterP,6,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_LABSHOT,CS_SPR_LabShot,3,offsets); };
			{ static const uint16_t offsets[10]={0,4,6,8,28,32,36,40,41,44}; cs_native_route_set(SHEET_GAUDI,CS_SPR_Gaudi,10,offsets); };
			if(sid == 0x27) {
				{ static const uint16_t offsets[4]={0,2,1,3}; cs_native_route_set(SHEET_XTREAD,CS_SPR_XTread,4,offsets); };
				{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_XBODY,CS_SPR_XBody,1,offsets); };
				{ static const uint16_t offsets[8]={0,1,2,3,4,5,6,7}; cs_native_route_set(SHEET_XTARGET,CS_SPR_XTarget,8,offsets); };
				{ static const uint16_t offsets[8]={0,1,2,3,4,5,6,7}; cs_native_route_set(SHEET_XFISHY,CS_SPR_XFishy,8,offsets); };
				{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_FFIELD,CS_SPR_ForceField,4,offsets); };
			}
		} break;
		case 0x2A: 
		{	{ static const uint16_t offsets[4]={0,4,6,8}; cs_native_route_set(SHEET_GAUDI,CS_SPR_Gaudi,4,offsets); };
			if(!player_has_weapon(WEAPON_SNAKE)) {
				Weapon w = (Weapon) { .type = WEAPON_SNAKE, .level = 1 };
				cs_native_sheets_load_weapon(&w);
			}
		} break;
		case 0x29: 
		{	{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_DARKBUB,CS_SPR_DarkBub,2,offsets); };
		} break;
		case STAGE_LABYRINTH_S:
		{	{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_BLGMISL,CS_SPR_MisslB2,1,offsets); };
		} break;
		case 0x2D: 
		{	{ static const uint16_t offsets[6]={0,3,6,9,10,11}; cs_native_route_set(SHEET_CRITTER,CS_SPR_CritterP,6,offsets); };
			{ static const uint16_t offsets[7]={0,1,2,3,4,5,6}; cs_native_route_set(SHEET_GAUDI,CS_SPR_GaudiArmor,7,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_FUZZ,CS_SPR_Fuzz,1,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_FUZZC,CS_SPR_FuzzCore,1,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_FIREWSHOT,CS_SPR_FireWShot,3,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_LABSHOT,CS_SPR_LabShot,3,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_GAUDISHOT,CS_SPR_GaudiShot,3,offsets); };
			{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_GAUDIEGG,CS_SPR_GaudiEgg,4,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_TERM,CS_SPR_Term,2,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_BUYOB,CS_SPR_BuyoBase,3,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_BUYO,CS_SPR_Buyo,2,offsets); };
			
			if(!player_has_weapon(WEAPON_MACHINEGUN)) {
				{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_CGUN,CS_SPR_MGun,1,offsets); };
				{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_MGUN,CS_SPR_MGunB3,5,offsets); };
			} else {
				{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_CGUN,CS_SPR_Polar,1,offsets); };
				{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_PSTAR,CS_SPR_PolarB3,2,offsets); };
			}
		} break;
		case 0x2E: 
		{	
		} break;
		case 0x2F: 
		{	{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_TERM,CS_SPR_Term,2,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_CORES1,CS_SPR_CoreShot1,3,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_CORES3,CS_SPR_CoreShot2,3,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_CORES4,CS_SPR_CoreShot4,1,offsets); };
			
			if(!player_has_weapon(WEAPON_MACHINEGUN)) {
				{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_CGUN,CS_SPR_MGun,1,offsets); };
				{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_MGUN,CS_SPR_MGunB3,5,offsets); };
			} else {
				{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_CGUN,CS_SPR_Polar,1,offsets); };
				{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_PSTAR,CS_SPR_PolarB3,2,offsets); };
			}
		} break;
		case 0x30: 
		{	{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_JELLY,CS_SPR_Jelly,5,offsets); };
			{ static const uint16_t offsets[6]={2,3,4,1,2,5}; cs_native_route_set(SHEET_BAT,CS_SPR_BlackBat,6,offsets); };
			{ static const uint16_t offsets[6]={0,3,6,9,10,11}; cs_native_route_set(SHEET_CRITTER,CS_SPR_CritHG,6,offsets); };
		} break;
		case 0x1F: 
		{	{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_IKACHAN,CS_SPR_IkaChan,3,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_IRONHBLK,CS_SPR_IronhBlk,2,offsets); };
			{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_BLOWFISH,CS_SPR_Blowfish,4,offsets); };
		} break;
		case 0x31: 
		{	{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_CRITTER,CS_SPR_CritAqua,3,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_BEETLE,CS_SPR_Btl2,2,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_BASU,CS_SPR_Basu2,3,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_BASUSHOT,CS_SPR_BasuShot,2,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_SMSTAL,CS_SPR_SmStal,2,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_LGSTAL,CS_SPR_LgStal,2,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_FIRE,CS_SPR_DraShot,3,offsets); };
			{ static const uint16_t offsets[3]={9,10,11}; cs_native_route_set(SHEET_FAN,CS_SPR_Fan,3,offsets); };
		} break;
		case 0x33: 
		{	{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_SISHEAD,CS_SPR_SisHead,5,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_FIRE,CS_SPR_DraShot,3,offsets); };
		} break;
		case 0x35: 
		{	{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_NIGHTSHOT,CS_SPR_NightShot,3,offsets); };
			{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_HOPPY,CS_SPR_Hoppy,4,offsets); };
		} break;
		case 0x38: 
		{	{ static const uint16_t offsets[4]={2,3,4,5}; cs_native_route_set(SHEET_BAT,CS_SPR_BlackBat,4,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_MIDO,CS_SPR_Midorin,3,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_GUNFSHOT,CS_SPR_BubRed,2,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_PRESS,CS_SPR_PressH,3,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_STUMPY,CS_SPR_Stumpy,2,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_DROP,CS_SPR_Drop,1,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_TRAP,CS_SPR_Trap,1,offsets); };
		} break;
		case STAGE_LAST_CAVE_1:
		{	{ static const uint16_t offsets[3]={9,10,11}; cs_native_route_set(SHEET_FAN,CS_SPR_Fan,3,offsets); };
		} 
		case STAGE_LAST_CAVE_2:
		{	{ static const uint16_t offsets[6]={2,3,4,0,1,5}; cs_native_route_set(SHEET_BAT,CS_SPR_BatRed,6,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_CRITTER,CS_SPR_CritRed,3,offsets); };
			{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_FFIELD,CS_SPR_ForceField,4,offsets); };
			{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_ACID,CS_SPR_DripRed,4,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_PRESS,CS_SPR_Press,3,offsets); };
		} break;
		case 0x3E: 
		{	{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_IGORSHOT,CS_SPR_EnergyShot,2,offsets); };
            { static const uint16_t offsets[6]={0,1,2,3,4,5}; cs_native_route_set(SHEET_RAVIL,CS_SPR_Ravil,6,offsets); };
		} break;
		case 0x40: 
		{	{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_RING,CS_SPR_MizaRing,4,offsets); };
			{ static const uint16_t offsets[3]={4,5,6}; cs_native_route_set(SHEET_IGORSHOT,CS_SPR_MizaRing,3,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_SHOCK,CS_SPR_MizaShock,2,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_BAT,CS_SPR_MizaBat,3,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_BLOCK,CS_SPR_Block,1,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_BLOCKM,CS_SPR_BlockM,1,offsets); };
		} break;
		case 0x41: 
		{	{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_BAT,CS_SPR_DocBat,3,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_REDDOT,CS_SPR_RedDot,2,offsets); };
			{ static const uint16_t offsets[3]={0,1,8}; cs_native_route_set(SHEET_MIMI,CS_SPR_ShovelMimi,3,offsets); };
			{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_DOCSHOT,CS_SPR_DocShot,4,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_CAGE,CS_SPR_JailBars3,1,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_CRYSTAL,CS_SPR_RedCrystal,2,offsets); };
		} break;
		case 0x44: 
		{
            { static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_IGORSHOT,CS_SPR_EnergyShot,2,offsets); };	{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_BAT,CS_SPR_MizaBat,3,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_CRITTER,CS_SPR_MizaCritter,3,offsets); };
			{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_MUCORE,CS_SPR_MUCoreFront,4,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_MUCORE2,CS_SPR_MUCoreBack,2,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_MUCORE3,CS_SPR_MUCoreBottom,2,offsets); };
			{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_ROCK,CS_SPR_MizaRock,5,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_CORES4,CS_SPR_CoreShot4,1,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_CRYSTAL,CS_SPR_RedCrystal,2,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_REDDOT,CS_SPR_RedDot,2,offsets); };
		} break;
		case 0x45: 
		{	
			if(player_has_weapon(WEAPON_BLADE)) {
				Weapon w = (Weapon) { .type = WEAPON_NEMESIS, .level = 1 };
				cs_native_sheets_load_weapon(&w);
			}
			if(player_has_weapon(WEAPON_NEMESIS)) {
				Weapon w = (Weapon) { .type = WEAPON_BLADE, .level = 1 };
				cs_native_sheets_load_weapon(&w);
			}
		} break;
		case 0x46: 
		{	{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_BLOCK,CS_SPR_Block,1,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_BLOCKM,CS_SPR_BlockM,1,offsets); };
		} break;
		case STAGE_FALLING:
		case STAGE_ENDING_SKY:
		{	{ static const uint16_t offsets[12]={0,1,2,3,4,5,6,7,8,9,10,11}; cs_native_route_set(CS_SHEET_CLOUD1,CS_SPR_Cloud1,12,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(CS_SHEET_CLOUD2,CS_SPR_Cloud2,3,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(CS_SHEET_CLOUD3,CS_SPR_Cloud3,3,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(CS_SHEET_CLOUD4,CS_SPR_Cloud4,1,offsets); };
		} break;
		case STAGE_HELL_B1:
		{	{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_TRAP,CS_SPR_Trap,1,offsets); };
		} break;
		case STAGE_HELL_B2:
		{	
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_BLOCK,CS_SPR_Block,1,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_BLOCKM,CS_SPR_BlockM,1,offsets); };
			{ static const uint16_t offsets[16]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15}; cs_native_route_set(SHEET_BUTE,CS_SPR_Bute,16,offsets); };
			{ static const uint16_t offsets[3]={16,17,18}; cs_native_route_set(SHEET_BUTEDIE,CS_SPR_Bute,3,offsets); };
		} break;
		case STAGE_HELL_B3:
		{	{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_TRAP,CS_SPR_Trap,1,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_PRESS,CS_SPR_Press,3,offsets); };
			{ static const uint16_t offsets[16]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15}; cs_native_route_set(SHEET_BUTE,CS_SPR_Bute,16,offsets); };
			{ static const uint16_t offsets[3]={16,17,18}; cs_native_route_set(SHEET_BUTEDIE,CS_SPR_Bute,3,offsets); };
			{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_BUTEARW,CS_SPR_ButeArw,5,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_ROLLING,CS_SPR_Rolling,3,offsets); };
			{ static const uint16_t offsets[3]={1,2,0}; cs_native_route_set(SHEET_DELEET,CS_SPR_Deleet,3,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_HPLIT,CS_SPR_HeavyPressL,3,offsets); };
			if(player_has_weapon(WEAPON_BLADE)) {
				Weapon w = (Weapon) { .type = WEAPON_NEMESIS, .level = 1 };
				cs_native_sheets_load_weapon(&w);
			}
		} break;
		case STAGE_MA_PIGNON:
		{	
			{ static const uint16_t offsets[12]={0,1,2,3,4,5,6,7,8,9,10,11}; cs_native_route_set(SHEET_MAPI,CS_SPR_MaPignon,12,offsets); };
			{ static const uint16_t offsets[3]={0,1,2}; cs_native_route_set(SHEET_ROCK,CS_SPR_Rock,3,offsets); };
		} break;
		case STAGE_HELL_PASSAGEWAY_2:
		case STAGE_HELL_STATUE:
		case STAGE_HELL_OUTER_PASSAGE:
		{
			if(player_has_weapon(WEAPON_BLADE)) {
				Weapon w = (Weapon) { .type = WEAPON_NEMESIS, .level = 1 };
				cs_native_sheets_load_weapon(&w);
			}
		} break;
		case STAGE_SEAL_CHAMBER:
		{	{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_BONE,CS_SPR_Bone,4,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_DEVIL,CS_SPR_GrnDevil,2,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_PLATF,CS_SPR_BallosPlat,1,offsets); };
			{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_ROT,CS_SPR_BallosRot,2,offsets); };
			{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_TARGET,CS_SPR_Target,1,offsets); };
			if(player_has_weapon(WEAPON_BLADE)) {
				Weapon w = (Weapon) { .type = WEAPON_NEMESIS, .level = 1 };
				cs_native_sheets_load_weapon(&w);
			}
			{ static const uint16_t offsets[6]={0,1,2,3,4,5}; cs_native_route_set(SHEET_BUTE,CS_SPR_ButeRed,6,offsets); };
			{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_BUTEDIE,CS_SPR_ButeRed2,4,offsets); };
			{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_BUTEARW,CS_SPR_ButeArw,5,offsets); };
		} break;
		case STAGE_ENDING_LABYRINTH:
		{
			{ static const uint16_t offsets[4]={0,1,2,3}; cs_native_route_set(SHEET_GAUDI,CS_SPR_GaudiEnd,4,offsets); };
		} break;
		case STAGE_ENDING_LAB: 
		{	{ static const uint16_t offsets[2]={0,1}; cs_native_route_set(SHEET_AHCHOO,cfg_language == LANG_JA ? CS_SPR_AhchooJ : CS_SPR_AhchooE,2,offsets); };
		} break;
	}
	
	uint8_t drop_sheet = NOSHEET;
	SHEET_FIND(drop_sheet, SHEET_DROP);
	if(drop_sheet == NOSHEET) {
		{ static const uint16_t offsets[1]={0}; cs_native_route_set(SHEET_DROP,CS_SPR_Drop,1,offsets); };
	}
	
	for(uint8_t i = 0; i < MAX_WEAPONS; i++) cs_native_sheets_load_weapon(&playerWeapon[i]);
	
	if(sid == 0x1D) {
		uint8_t msheet = NOSHEET;
		SHEET_FIND(msheet, SHEET_MGUN);
		if(msheet == NOSHEET) {
			{ static const uint16_t offsets[5]={0,1,2,3,4}; cs_native_route_set(SHEET_MGUN,CS_SPR_MGunB1,5,offsets); };
		}
	}
	
	
}

const uint16_t cs_native_npc_sprites[409]={
0,0,0,0,0,0,0,0,0,CS_SPR_Balrog,0,0,CS_SPR_Balrog,0,CS_SPR_Key,CS_SPR_Chest,CS_SPR_Save,CS_SPR_Refill,CS_SPR_Door,CS_SPR_Balrog,CS_SPR_Computer,CS_SPR_Chest2,CS_SPR_Tele,CS_SPR_TeleLight,0,CS_SPR_Platform,0,0,0,CS_SPR_Cthu,CS_SPR_Gunsmith,0,CS_SPR_LifeUp,0,CS_SPR_Bed,0,CS_SPR_Balrog,CS_SPR_Sign,CS_SPR_Fire,CS_SPR_SaveSign,CS_SPR_Santa,0,CS_SPR_Sue,CS_SPR_Board,0,0,0,CS_SPR_Sandcroc,0,0,CS_SPR_Bone,0,CS_SPR_Robot,0,0,CS_SPR_Kazuma,0,0,CS_SPR_Basu,CS_SPR_DoorE,CS_SPR_Toroko,CS_SPR_King,CS_SPR_KazuCom,CS_SPR_Toroko,0,0,CS_SPR_Bubble,CS_SPR_Misery,CS_SPR_Balrog,0,CS_SPR_Sparkle,CS_SPR_Fish,CS_SPR_Sprinkler,0,CS_SPR_Jack,CS_SPR_Kanpachi,0,CS_SPR_Sanda,CS_SPR_Pot,CS_SPR_Mahin,CS_SPR_Keeper,0,CS_SPR_Misery,CS_SPR_Igor,0,0,0,0,CS_SPR_Igor,CS_SPR_Igor,0,CS_SPR_Cage,CS_SPR_SueCom,CS_SPR_Chaco,CS_SPR_Kulala,0,0,0,0,0,0,0,0,CS_SPR_ManShot,0,CS_SPR_Hey,CS_SPR_Hey,CS_SPR_Malco,0,CS_SPR_Malco,0,CS_SPR_Quotele,CS_SPR_Quotele,CS_SPR_Booster,CS_SPR_Press,0,CS_SPR_RedFl2,CS_SPR_Curly,0,CS_SPR_Table,0,0,0,0,CS_SPR_Sunstone,0,CS_SPR_Puppy,0,0,0,CS_SPR_Puppy,CS_SPR_Puppy,CS_SPR_Puppy,CS_SPR_Jenka,CS_SPR_Armadl,CS_SPR_Skeleton,CS_SPR_Puppy,CS_SPR_BigDoorFrame,CS_SPR_BigDoor,CS_SPR_Doctor,CS_SPR_ToroBoss,0,0,CS_SPR_Jenka,CS_SPR_Toroko,CS_SPR_King,CS_SPR_Lightning,0,CS_SPR_LabShot,CS_SPR_MazeBlock,CS_SPR_Quote,CS_SPR_Robot,0,0,0,0,CS_SPR_LabShot,CS_SPR_MazeBlock,0,CS_SPR_XCat,CS_SPR_Dark,0,CS_SPR_DarkDie,CS_SPR_DrGero,CS_SPR_Nurse,CS_SPR_Curly,CS_SPR_GaudiMerch,CS_SPR_Booster,CS_SPR_Boulder,CS_SPR_Balrog,0,CS_SPR_FireWhir,0,0,0,0,0,0,0,0,CS_SPR_Curly,0,0,CS_SPR_Bubble,CS_SPR_BigShutter,CS_SPR_Shutter,CS_SPR_CoreLift,CS_SPR_FuzzCore,CS_SPR_Fuzz,0,CS_SPR_Robot3,0,CS_SPR_Buggy,CS_SPR_Buggy2,CS_SPR_Robot,CS_SPR_GrateMouth,0,0,CS_SPR_ManShot,0,CS_SPR_BabyDragon,CS_SPR_BabyDragon,0,0,0,0,CS_SPR_Cloud,CS_SPR_Countdown,0,0,0,CS_SPR_Spikes,CS_SPR_SkyDragon,CS_SPR_NightSpirit,0,CS_SPR_Croc2,CS_SPR_Cat,CS_SPR_Itoh,0,0,CS_SPR_ShovelMimi,CS_SPR_ShovelMimi,CS_SPR_JailBars,CS_SPR_Momo,CS_SPR_Chie,CS_SPR_Megane,CS_SPR_Kanpachi2,CS_SPR_Bucket,CS_SPR_Droll,CS_SPR_RedFl,CS_SPR_RedFl3,CS_SPR_Rocket,CS_SPR_BigBat,0,CS_SPR_RedFl,0,CS_SPR_Gunfish,0,0,CS_SPR_JailBars2,CS_SPR_JailedMimi,0,0,0,0,0,0,CS_SPR_Misery2,0,CS_SPR_Misery2,0,0,0,CS_SPR_EnCap,CS_SPR_Heli,CS_SPR_HeliBlade,CS_SPR_Doctor,0,CS_SPR_MimiSleep,CS_SPR_Curly,0,CS_SPR_Chie,CS_SPR_Chaco2,CS_SPR_DoctorB,0,0,0,CS_SPR_DoctorM,CS_SPR_Igor,0,0,0,0,CS_SPR_DrollShot,CS_SPR_Droll,CS_SPR_Puppy,CS_SPR_DrollRed,CS_SPR_DrollShot,CS_SPR_Littles,0,CS_SPR_Sue,0,0,CS_SPR_MizaMisery,CS_SPR_MizaSue,CS_SPR_UCoreSpinner,CS_SPR_UCoreTrail,CS_SPR_UCoreSmoke,0,0,0,0,0,CS_SPR_UCoreBlast,0,0,0,0,CS_SPR_DoctorIntro,CS_SPR_BubbleIntro,CS_SPR_CrownIntro,0,0,0,0,CS_SPR_BabyPuppy,CS_SPR_BalrogMedic,CS_SPR_Santa,0,0,0,0,0,0,0,0,0,CS_SPR_Mesa,CS_SPR_Mesa,CS_SPR_ToroBlock,CS_SPR_Curly,0,0,0,0,0,CS_SPR_TurnHuman,0,CS_SPR_Transmg,0,0,0,0,0,0,0,0,CS_SPR_Droll3,0,0,CS_SPR_BallosP,CS_SPR_BallosSm,0,0,0,0,0,CS_SPR_Hoppy,CS_SPR_Spikes,0,0,CS_SPR_Statue,0,0,0,CS_SPR_BlgPassngr,CS_SPR_BalrogFly,CS_SPR_PuppyGhost,CS_SPR_MiseryWind,0,0,CS_SPR_Omega,CS_SPR_Balfrog1,0,0,CS_SPR_Ironh,0,0,CS_SPR_HeavyPress,0,CS_SPR_CoreFront,CS_SPR_CoreBack,0,0,CS_SPR_OmgStrut,0,CS_SPR_XDoor,0,CS_SPR_XInts,CS_SPR_SisBody,0,CS_SPR_UCoreFront,CS_SPR_UCoreBack,CS_SPR_UCoreMouth,0,CS_SPR_Ballos,CS_SPR_BallosEye,0,0,0,CS_SPR_Sega,CS_SPR_Sega2,CS_SPR_Balrog,0,CS_SPR_HeliBlade2,CS_SPR_LevelUp,CS_SPR_J_LevelUp,CS_SPR_LevelDown,CS_SPR_J_LevelDown,CS_SPR_Empty,CS_SPR_J_Empty,0,0,0,0,CS_SPR_DoctorBlood,CS_SPR_DocDie,0,0
};
/* 0: no art; else see npc_reach there. */
const uint8_t cs_native_npc_visible[409]={
0,16,32,0,0,16,16,32,16,40,0,16,40,16,16,16,16,16,24,40,32,16,32,16,24,32,16,32,16,24,16,16,16,16,32,32,40,16,16,16,16,0,16,40,32,16,0,48,16,32,16,32,16,0,32,24,16,32,24,24,16,16,24,16,16,16,24,16,40,16,16,16,16,8,16,24,16,48,16,16,32,24,16,40,16,24,16,16,40,40,0,32,24,16,48,16,16,16,16,16,0,16,16,24,32,16,16,24,16,24,16,16,16,16,24,24,32,16,32,24,16,16,16,16,32,0,16,0,0,0,16,16,16,16,32,32,16,32,24,32,32,32,16,16,16,16,192,16,16,32,16,16,0,24,24,24,16,32,16,72,40,16,32,16,16,16,32,16,56,40,16,32,32,24,16,24,32,16,16,24,16,48,48,24,32,32,16,32,16,0,16,0,32,64,16,16,0,16,24,0,40,40,24,16,16,32,40,16,24,16,16,16,40,48,32,48,16,16,32,0,16,16,32,24,16,16,24,16,40,48,48,32,32,16,48,16,24,8,24,64,16,16,16,0,16,16,24,16,16,16,16,32,16,16,128,112,32,16,16,16,16,16,16,32,16,16,16,48,40,16,8,32,0,24,40,16,40,24,8,32,16,0,255,32,32,16,16,16,24,16,16,255,0,40,0,0,0,0,32,48,16,0,0,0,24,16,40,16,16,24,24,24,16,16,24,16,24,32,32,16,16,0,24,24,0,32,24,16,48,0,16,16,255,24,0,16,0,40,16,0,48,32,32,0,0,0,32,16,16,0,24,40,255,255,0,255,255,255,255,0,0,255,255,255,255,255,255,0,255,0,255,255,255,255,255,255,255,255,255,255,255,255,255,255,0,255,255,0,0,0,255,255,255,0,255,255,255,255,255,255,255,255,255,255,255,255,255,255,0
};
const uint8_t cs_native_npc_sheets[409]={
NOSHEET,SHEET_ENERGY,SHEET_BEHEM,NOSHEET,NOSHEET,SHEET_CRITTER,SHEET_BEETLE,SHEET_BASIL,SHEET_BEETLE,NOSHEET,NOSHEET,SHEET_IGORSHOT,NOSHEET,SHEET_FFIELD,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_PCRITTER,NOSHEET,SHEET_BAT,SHEET_TRAP,SHEET_CRITTER,NOSHEET,NOSHEET,SHEET_BAT,NOSHEET,SHEET_IGORSHOT,NOSHEET,SHEET_MANNAN,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_POLISH,SHEET_BABY,NOSHEET,NOSHEET,SHEET_OMGSHOT,SHEET_SKULLH,NOSHEET,SHEET_CROW,NOSHEET,NOSHEET,SHEET_SKULLH,NOSHEET,SHEET_BEETLE,SHEET_CROW,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_CRITTER,SHEET_BAT,NOSHEET,NOSHEET,NOSHEET,SHEET_PIGNON,NOSHEET,NOSHEET,NOSHEET,SHEET_DROP,NOSHEET,NOSHEET,SHEET_FLOWER,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_PIGNONB,NOSHEET,NOSHEET,SHEET_BASUSHOT,SHEET_TERM,SHEET_MISSILE,SHEET_HEART,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_JELLY,SHEET_FAN,SHEET_FAN,SHEET_FAN,SHEET_FAN,NOSHEET,SHEET_POWERS,SHEET_POWERF,NOSHEET,SHEET_FROG,NOSHEET,NOSHEET,NOSHEET,SHEET_REDSHOT,NOSHEET,SHEET_PUCHI,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_RAVIL,NOSHEET,NOSHEET,SHEET_CURLYB,NOSHEET,SHEET_BARMIMI,SHEET_BARMIMI,SHEET_BARMIMI,SHEET_MGUN,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_BLOCK,SHEET_FLOWER,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_CRITTER,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_GAUDI,SHEET_GAUDI,SHEET_GAUDI,NOSHEET,NOSHEET,SHEET_XFISHY,NOSHEET,NOSHEET,SHEET_DARKBUB,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_BLGMISL,NOSHEET,SHEET_FIREWSHOT,SHEET_GAUDI,SHEET_GAUDISHOT,SHEET_GAUDIEGG,SHEET_BUYOB,SHEET_BUYO,SHEET_CORES1,SHEET_CORES3,NOSHEET,SHEET_CGUN,SHEET_CGUN,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_BLOWFISH,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_FIRE,SHEET_CRITTER,SHEET_SMSTAL,SHEET_LGSTAL,NOSHEET,NOSHEET,SHEET_BASU,SHEET_BASUSHOT,SHEET_BEETLE,NOSHEET,NOSHEET,NOSHEET,SHEET_NIGHTSHOT,NOSHEET,NOSHEET,NOSHEET,SHEET_CORES4,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_BAT,NOSHEET,SHEET_MIDO,NOSHEET,SHEET_GUNFSHOT,SHEET_PRESS,NOSHEET,NOSHEET,SHEET_CRITTER,SHEET_BAT,NOSHEET,SHEET_ACID,SHEET_ACID,SHEET_PRESS,NOSHEET,SHEET_IGORSHOT,NOSHEET,SHEET_RING,SHEET_SHOCK,SHEET_RING,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_CRYSTAL,NOSHEET,NOSHEET,SHEET_MIMI,NOSHEET,NOSHEET,NOSHEET,SHEET_DOCSHOT,SHEET_DOCSHOT,SHEET_DOCSHOT,NOSHEET,NOSHEET,SHEET_BAT,SHEET_REDDOT,SHEET_IRONHBLK,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_BLOCK,NOSHEET,NOSHEET,SHEET_MUCORE,NOSHEET,NOSHEET,SHEET_CORES4,SHEET_CORES4,SHEET_CORES4,SHEET_ROCK,SHEET_CRITTER,SHEET_BAT,SHEET_MUCORE,NOSHEET,SHEET_CORES4,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_GAUDI,NOSHEET,NOSHEET,NOSHEET,SHEET_STUMPY,SHEET_BUTE,SHEET_BUTE,SHEET_BUTE,SHEET_BUTEARW,SHEET_MAPI,SHEET_ROCK,SHEET_MAPI,SHEET_BUTEDIE,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_DELEET,SHEET_BUTE,NOSHEET,SHEET_HPLIT,NOSHEET,SHEET_AHCHOO,NOSHEET,NOSHEET,SHEET_ROLLING,SHEET_BONE,NOSHEET,SHEET_TARGET,NOSHEET,SHEET_IKACHAN,NOSHEET,NOSHEET,SHEET_DEVIL,NOSHEET,NOSHEET,NOSHEET,SHEET_ROT,NOSHEET,NOSHEET,NOSHEET,SHEET_PLATF,NOSHEET,NOSHEET,NOSHEET,SHEET_BUTE,NOSHEET,NOSHEET,SHEET_BUTEDIE,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_OMGLEG,NOSHEET,NOSHEET,NOSHEET,SHEET_XTARGET,NOSHEET,NOSHEET,SHEET_SISHEAD,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,NOSHEET,SHEET_MUCORE,NOSHEET
};
