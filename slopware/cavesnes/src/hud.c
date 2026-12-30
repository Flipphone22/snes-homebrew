/* GBA HUD behavior with native read-only tile routes. Original 4bpp colors
 * are retained; packed GBA tile writes become bounded SNES scene submissions. */
#include "common.h"
#include "native_present.h"
#include "entity.h"
#include "player.h"
#include "system.h"
#include "tables.h"
#include "weapon.h"
#include "hud.h"
#include "vdp.h"
#include "native_sprite_scene.h"
#include "native_sprite_data.h"
#include <string.h>

static uint16_t hudMaxHealth,hudHealth,hudMaxAmmo,hudAmmo,hudEnergy,hudMaxEnergy;
static uint8_t hudWeapon,hudLevel,hudEnergyPixel,hudEnergyTimer,hudEnergyDest;
static uint16_t hudHealthBr;
static uint8_t hudHealthBrTimer,hudHealthBrPixel;
static int8_t hudScrollOffset,hudScrollDir,hudDrawOffset;
static uint8_t hudPendingFirstShow,hudLastWeaponIdx;
static uint8_t swapTimer,swapDir,swapWepNum,swapWeapons[4];
static int16_t swapX;
static uint8_t showing,xpStyle; /* 0=fill, 1=flash, 2=MAX */
static uint8_t health_active;
#ifdef CS_NATIVE65816
typedef struct {
    uint16_t ammo,maxammo,health;
    int16_t swap_x;
    uint8_t weapon,level,energy_pixel,health_back,health_pixel,style,swap_count,swaps[4];
    int8_t offset;
} HudRenderKey;
static HudRenderKey rendered_hud;
static uint8_t rendered_hud_valid;
_Static_assert(sizeof(HudRenderKey)<=24,"HUD render key exceeds its WRAM budget");
static uint8_t hud_render_unchanged(void) {
    return rendered_hud.ammo==hudAmmo && rendered_hud.maxammo==hudMaxAmmo &&
        rendered_hud.health==hudHealth && rendered_hud.swap_x==swapX &&
        rendered_hud.weapon==hudWeapon && rendered_hud.level==hudLevel &&
        rendered_hud.energy_pixel==hudEnergyPixel && rendered_hud.health_back==hudHealthBrPixel &&
        rendered_hud.health_pixel==health_active && rendered_hud.style==xpStyle &&
        rendered_hud.offset==hudDrawOffset && rendered_hud.swap_count==swapWepNum &&
        rendered_hud.swaps[0]==swapWeapons[0] && rendered_hud.swaps[1]==swapWeapons[1] &&
        rendered_hud.swaps[2]==swapWeapons[2] && rendered_hud.swaps[3]==swapWeapons[3];
}
static void remember_rendered_hud(void) {
    rendered_hud.ammo=hudAmmo;rendered_hud.maxammo=hudMaxAmmo;
    rendered_hud.health=hudHealth;rendered_hud.swap_x=swapX;
    rendered_hud.weapon=hudWeapon;rendered_hud.level=hudLevel;
    rendered_hud.energy_pixel=hudEnergyPixel;rendered_hud.health_back=hudHealthBrPixel;
    rendered_hud.health_pixel=health_active;rendered_hud.style=xpStyle;
    rendered_hud.offset=hudDrawOffset;rendered_hud.swap_count=swapWepNum;
    for(uint8_t i=0;i<4;i++)rendered_hud.swaps[i]=swapWeapons[i];
}
/* draw() numbers its parts as the scene numbers the HUD's retained jobs, and
 * records where the parts that show a value are: the ammo count's three
 * digits, the five experience tiles (each health tile is the job before its
 * experience tile) and the two health digits. When only values changed (a
 * shot, the experience bar filling or flashing, a hit), only those jobs are
 * patched instead of comparing every part of the HUD. */
static uint8_t hud_part_count,hud_xp_job[5],hud_ammo_job,hud_health_job;
/* Everything that decides which parts the HUD has and where they are. */
static uint8_t hud_only_values_changed(void) {
    return rendered_hud.maxammo==hudMaxAmmo && rendered_hud.swap_x==swapX &&
        rendered_hud.weapon==hudWeapon && rendered_hud.level==hudLevel &&
        rendered_hud.offset==hudDrawOffset && rendered_hud.swap_count==swapWepNum &&
        rendered_hud.swaps[0]==swapWeapons[0] && rendered_hud.swaps[1]==swapWeapons[1] &&
        rendered_hud.swaps[2]==swapWeapons[2] && rendered_hud.swaps[3]==swapWeapons[3];
}
#endif

static const uint8_t EnergyPixel[4][42] = {
        { 0, 4, 8,12,16,20,24,28,32,36,40 },
        { 0, 2, 4, 6, 8,10,12,14,16,18,20,22,24,26,28,30,32,34,36,38,40 },
        { 0, 1, 3, 4, 6, 7, 9,10,11,12,14,15,17,18,19,20,22,23,25,26,
         27,29,30,31,33,34,36,37,38,39,40 },
        { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,15,16,17,18,19,
         20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40 },
};

static uint8_t fill40(uint16_t value,uint16_t maximum) {
    uint32_t scaled;
    if(!maximum) return 0;
    if(value>=maximum) return 40;
    if(maximum<=40 && maximum%10==0) return EnergyPixel[maximum/10-1][value];
    scaled=(uint32_t)value*40+maximum/2;
    return scaled/maximum;
}
static uint8_t health_fill(uint16_t value) {
    if(value>=hudMaxHealth) return 40;
    return ((uint32_t)value*40)/hudMaxHealth;
}
static Weapon *current(void) {
    return &playerWeapon[currentWeapon<MAX_WEAPONS?currentWeapon:0];
}
static void hud_refresh_health(void) {
    hudMaxHealth=playerMaxHealth?playerMaxHealth:1;
    if(hudHealthBr<player.health) {hudHealthBr=player.health;hudHealthBrTimer=0;}
    if(hudHealthBr>player.health) {
        if(hudHealthBrTimer<255) ++hudHealthBrTimer;
        if(hudHealthBrTimer>30) {
            uint8_t active=health_fill(player.health);
            if(hudHealthBrPixel>active) --hudHealthBrPixel;
            else {hudHealthBr=player.health;hudHealthBrTimer=0;}
        }
    } else hudHealthBrTimer=0;
    hudHealth=player.health;
    health_active=health_fill(hudHealth);
    if(hudHealthBrPixel>40 || hudHealthBrPixel<health_active) hudHealthBrPixel=health_active;
}
static void hud_refresh_energy(uint8_t hard) {
    Weapon *w=current();uint8_t level=w->level;
    uint16_t target,scaleMax,scaleCached,scaleTarget;
    uint8_t shift=0;
    if(level<1) level=1;
    if(level>3) level=3;
    if(hudLevel!=level) {hudLevel=level;hard=TRUE;}
    if(w->type==WEAPON_SPUR) hudMaxEnergy=spur_time[pal_mode||cfg_60fps][level];
    else hudMaxEnergy=w->type<WEAPON_COUNT?weapon_info[w->type].experience[level-1]:10;
    if(hudMaxEnergy<10) hudMaxEnergy=10;
    target=w->energy>hudMaxEnergy?hudMaxEnergy:w->energy;
    if(w->type==WEAPON_SPUR) shift=level==3?2:1;
    scaleMax=hudMaxEnergy>>shift;
    scaleCached=hudEnergy>>shift;
    scaleTarget=target>>shift;
    if(hard) {
        hudEnergy=target;hudEnergyPixel=fill40(scaleTarget,scaleMax);
        hudEnergyDest=hudEnergyPixel;hudEnergyTimer=0;
    } else if(hudEnergyTimer==0) {
        hudEnergyPixel=fill40(scaleCached,scaleMax);
        hudEnergyDest=fill40(w->type==WEAPON_SPUR?scaleCached:scaleTarget,scaleMax);hudEnergyTimer=3;
    } else --hudEnergyTimer;
    if(hudEnergyTimer==0) {
        if(target==hudMaxEnergy) {xpStyle=2;hudEnergy=target;hudEnergyDest=hudEnergyPixel;}
        else {
            xpStyle=0;
            if(hudEnergyPixel>hudEnergyDest) --hudEnergyPixel;
            else if(hudEnergyPixel<hudEnergyDest) ++hudEnergyPixel;
            if(hudEnergyPixel==hudEnergyDest) hudEnergy=target;
            else hudEnergyTimer=3;
        }
    } else xpStyle=hudEnergyTimer==2?1:0;
}
/* Empty inventory slots use raw level0 while the HUD normalizes it to1.
 * Repeating the hard refresh is a no-op only when every energy output
 * already equals that refresh's result. Keep all other refresh behavior. */
static uint8_t hud_empty_energy_unchanged(const Weapon *w) {
    uint16_t maximum=weapon_info[WEAPON_NONE].experience[0];
    if(maximum<10)maximum=10;
    return w->type==WEAPON_NONE&&w->level==0&&w->energy==0&&
        hudLevel==1&&hudMaxEnergy==maximum&&hudEnergy==0&&
        hudEnergyPixel==0&&hudEnergyDest==0&&hudEnergyTimer==0&&xpStyle==0;
}
static void hud_refresh_weapon(void) {
    uint8_t newIdx=currentWeapon<MAX_WEAPONS?currentWeapon:0;
    int16_t diff=(int16_t)newIdx-hudLastWeaponIdx;
    if(hudLastWeaponIdx!=255) {
        if(diff>2) diff-=MAX_WEAPONS;
        else if(diff<-2) diff+=MAX_WEAPONS;
        if(diff>0) {hudScrollDir=1;hudScrollOffset=16;}
        else if(diff<0) {hudScrollDir=-1;hudScrollOffset=-16;}
    }
    hudLastWeaponIdx=newIdx;hudWeapon=current()->type;
}
void hud_refresh_swap(uint8_t force) {
    if(force) swapTimer=0;
    if(force || swapTimer==9) {
        uint8_t idx=currentWeapon<MAX_WEAPONS?currentWeapon:0;
        swapWepNum=0;
        for(uint8_t n=1;n<MAX_WEAPONS;n++) {
            uint8_t type=playerWeapon[(idx+n)%MAX_WEAPONS].type;
            if(type && type<WEAPON_COUNT) swapWeapons[swapWepNum++]=type;
        }
    }
    if(swapTimer) {swapX+=swapDir?-2:2;--swapTimer;}
    else swapX=80;
}
void hud_swap_weapon(uint8_t dir) {swapTimer=9;swapDir=dir;swapX=80+(dir?18:-18);}
void hud_create(void) {
#ifdef CS_NATIVE65816
    rendered_hud_valid=0;
#endif
    hudMaxHealth=hudHealth=hudMaxAmmo=hudAmmo=65535;
    hudWeapon=hudLevel=255;hudEnergy=hudMaxEnergy=10;
    hudEnergyPixel=hudEnergyTimer=hudEnergyDest=0;
    hudHealthBr=hudHealthBrTimer=hudHealthBrPixel=0;
    hudScrollOffset=hudScrollDir=hudDrawOffset=0;hudLastWeaponIdx=255;
    hudPendingFirstShow=1;swapTimer=swapDir=swapWepNum=0;swapX=80;
    showing=FALSE;xpStyle=0;health_active=0;hud_refresh_swap(TRUE);
}
void hud_force_redraw(void) {
#ifdef CS_NATIVE65816
    rendered_hud_valid=0;
#endif
    hud_refresh_health();hud_refresh_weapon();hud_refresh_swap(TRUE);
    hud_refresh_energy(TRUE);hudMaxAmmo=current()->maxammo;hudAmmo=current()->ammo;
}
void hud_force_energy(void) {hudLevel=255;}
void hud_show(void) {
    showing=TRUE;
    if(hudPendingFirstShow) {hudPendingFirstShow=0;hudScrollDir=1;hudScrollOffset=16;}
}
void hud_hide(void) {showing=FALSE;}
#ifdef CS_NATIVE65816
/* While set, draw() compares its parts with the retained HUD jobs
 * (cs_native_sprite_hud_patch) instead of submitting them. */
static uint8_t hud_patching;
#endif
static void part(uint16_t sprite,uint16_t frame,int16_t x,int16_t y) {
#ifdef CS_NATIVE65816
    ++hud_part_count;
    if(hud_patching)cs_native_sprite_hud_patch(sprite,cs_native_sprites[sprite].first+frame,x,y);
    else cs_native_sprite_frame_world(sprite,cs_native_sprites[sprite].first+frame,x,y,0,0,0);
#endif
}
static void digit(uint8_t value,int16_t x,int16_t y) {part(CS_SPR_DamageGlyphs,value,x,y);}
static void ammo(uint16_t value,int16_t x,int16_t y) {
    if(value>999) value=999;
    /* Always three parts. A count crossing 99/100 (the machine gun draining and
     * recharging) used to add or drop the first one, which moved every later
     * HUD job by one place: each was then morphed into its neighbour and the
     * scene rebuilt, 2.5M master clocks and more. Below 100 the first part is
     * a second copy of the tens digit in the tens digit's place: same pixels. */
    if(value>=100) digit(value/100,x+8,y);
    else digit((value/10)%10,x+16,y);
    digit((value/10)%10,x+16,y);digit(value%10,x+24,y);
}
static void health_digits(void) {
    uint16_t health=hudHealth>99?99:hudHealth;
    /* Two parts always, for the same reason as ammo(): below 10 the first
     * is a second copy of the ones digit. */
    if(health>=10)digit(health/10,24,40);else digit(health%10,32,40);
    digit(health%10,32,40);
}
static void draw(void) {
    int16_t x=16+hudDrawOffset;
#ifdef CS_NATIVE65816
    if(!hud_patching)cs_native_sprite_group_begin(3);
    hud_part_count=0;
#endif
    if(hudWeapon<WEAPON_COUNT) part(CS_SPR_ArmsImage,hudWeapon,x,16);
    /* Packed GBA HUD layout: two weapon rows, XP below, fixed health row.
       SNES has the same 224-line visible height in NTSC and PAL here. */
#ifdef CS_NATIVE65816
    hud_ammo_job=hud_part_count;
#endif
    if(hudMaxAmmo) {ammo(hudAmmo,x+32,16);ammo(hudMaxAmmo,x+32,24);}
    else for(uint8_t row=0;row<2;row++) {
        part(CS_SPR_HudSymbols,18,x+48,16+row*8);
        part(CS_SPR_HudSymbols,19,x+56,16+row*8);
    }
    part(CS_SPR_HudSymbols,20,x+32,24);
    part(CS_SPR_HudSymbols,8,x,32);part(CS_SPR_HudSymbols,9,x+8,32);digit(hudLevel,x+16,32);
    for(uint8_t i=0;i<5;i++) {
        uint8_t a=health_active>i*8?health_active-i*8:0;
        uint8_t d=hudHealthBrPixel>i*8?hudHealthBrPixel-i*8:0;
        uint8_t xp=hudEnergyPixel>i*8?hudEnergyPixel-i*8:0;
        if(a>8) a=8;if(d>8)d=8;if(xp>7)xp=7;
        part(CS_SPR_HudHealthTile,a*9+d,40+i*8,40);
#ifdef CS_NATIVE65816
        hud_xp_job[i]=hud_part_count;
#endif
        part(xpStyle==2?CS_SPR_HudMaxTile:xpStyle==1?CS_SPR_HudFlashTile:CS_SPR_HudXpTile,xpStyle?i:xp,x+24+i*8,32);
    }
    /* Submit nonzero digit pixels before their background, matching the GBA
       nibble overlay with SNES OBJ order instead of changing source pixels. */
#ifdef CS_NATIVE65816
    hud_health_job=hud_part_count;
#endif
    health_digits();
    for(uint8_t i=0;i<3;i++)part(CS_SPR_HudSymbols,12+i,16+i*8,40);
    for(uint8_t i=0;i<swapWepNum;i++)part(CS_SPR_ArmsImage,swapWeapons[i],swapX+i*16,16);
#ifdef CS_NATIVE65816
    if(!hud_patching)cs_native_sprite_group_end();
#endif
}
void hud_update(void) {
    uint8_t weaponChange=FALSE;
    Weapon *w=current();
    if(!showing) return;
    hudDrawOffset=hudScrollOffset;
    if(hudScrollDir) {
        if(hudScrollOffset>0) {hudScrollOffset-=2;if(hudScrollOffset<0)hudScrollOffset=0;}
        else {hudScrollOffset+=2;if(hudScrollOffset>0)hudScrollOffset=0;}
        if(!hudScrollOffset) {hudScrollDir=0;hudDrawOffset=0;}
    }
    if(swapTimer) hud_refresh_swap(FALSE);
    if(hudMaxHealth!=playerMaxHealth || hudHealth!=player.health || hudHealthBr>player.health)hud_refresh_health();
    if(!hudScrollDir && hudWeapon!=w->type){hud_refresh_weapon();weaponChange=TRUE;}
    if((hudLevel!=w->level || weaponChange)&&
       (weaponChange||!hud_empty_energy_unchanged(w)))hud_refresh_energy(TRUE);
    if(hudEnergy!=w->energy)hud_refresh_energy(FALSE);
    hudMaxAmmo=w->maxammo;hudAmmo=w->ammo;
    CS_PRESENT_POLL();
#ifdef CS_NATIVE65816
    if(!rendered_hud_valid||!hud_render_unchanged()||!cs_native_sprite_repeat_hud()) {
        uint8_t patched=0;
        /* Only values changed: patch the retained HUD jobs in place. */
        if(rendered_hud_valid&&cs_native_sprite_hud_patch_begin()) {
            hud_patching=1;
#ifdef CS_NATIVE_ASM_HOTSPOTS
            /* The slide moves the parts before the first health tile and the
             * experience tiles, see draw(). */
            if(rendered_hud.offset!=hudDrawOffset) {
                int16_t by=hudDrawOffset-rendered_hud.offset;
                cs_native_sprite_hud_slide(0,hud_xp_job[0]-1,by);
                for(uint8_t i=0;i<5;i++)cs_native_sprite_hud_slide(hud_xp_job[i],1,by);
                rendered_hud.offset=hudDrawOffset;
            }
#endif
            if(hud_only_values_changed()) {
                /* The same calls draw() would make for the jobs that show a
                 * changed value; every other part equals its retained job. */
#ifndef CS_NATIVE_ASM_HOTSPOTS
                int16_t x=16+hudDrawOffset+24;
#endif
                if(rendered_hud.ammo!=hudAmmo&&hudMaxAmmo) {
                    cs_native_sprite_hud_patch_seek(hud_ammo_job);
                    ammo(hudAmmo,16+hudDrawOffset+32,16);
                }
                if(rendered_hud.health_pixel!=health_active||rendered_hud.health_back!=hudHealthBrPixel)
                    for(uint8_t i=0;i<5;i++) {
                        uint8_t a=health_active>i*8?health_active-i*8:0;
                        uint8_t d=hudHealthBrPixel>i*8?hudHealthBrPixel-i*8:0;
                        if(a>8) a=8;if(d>8)d=8;
                        cs_native_sprite_hud_patch_seek(hud_xp_job[i]-1);
                        part(CS_SPR_HudHealthTile,a*9+d,40+i*8,40);
                    }
                if(rendered_hud.health!=hudHealth) {
                    cs_native_sprite_hud_patch_seek(hud_health_job);
                    health_digits();
                }
                if(rendered_hud.energy_pixel!=hudEnergyPixel||rendered_hud.style!=xpStyle) {
                    uint16_t sprite=xpStyle==2?CS_SPR_HudMaxTile:xpStyle==1?CS_SPR_HudFlashTile:CS_SPR_HudXpTile;
                    uint16_t first=cs_native_sprites[sprite].first;
                    uint8_t left=hudEnergyPixel; /* pixels from this tile on */
                    for(uint8_t i=0;i<5;i++,left=left>8?left-8:0) {
                        uint16_t tile=xpStyle?i:left>7?7:left;
#ifdef CS_NATIVE_ASM_HOTSPOTS
                        cs_native_sprite_hud_show(hud_xp_job[i],sprite,first+tile);
#else
                        uint8_t memo=i*2+(xpStyle!=0);
                        /* The tile it shows already, or one it showed before. */
                        if(cs_native_sprite_hud_tile(hud_xp_job[i],sprite,first+tile,memo))continue;
                        cs_native_sprite_hud_patch_seek(hud_xp_job[i]);
                        part(sprite,tile,x+i*8,32);
                        cs_native_sprite_hud_tile_learn(hud_xp_job[i],memo);
#endif
                    }
                }
                cs_native_sprite_hud_patch_seek(255);
            } else draw();
            hud_patching=0;
            patched=cs_native_sprite_hud_patch_end();
        }
        if(patched)remember_rendered_hud();
        else {
            draw();rendered_hud_valid=cs_native_sprite_hud_prefix();
            if(rendered_hud_valid)remember_rendered_hud();
        }
    }
#else
    draw();
#endif
}
