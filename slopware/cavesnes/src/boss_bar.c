/* GBA BSL/BOA health binding and source art, on bounded native OBJ groups.
 * No world-map, font, palette or fixed VRAM slot is overwritten. */
#include "common.h"
#include "entity.h"
#include "ai.h"
#include "boss_bar.h"
#include "tsc.h"
#include "native_sprite_scene.h"
#include "native_sprite_data.h"

Entity *bossBarEntity;
uint16_t bossMaxHealth,bossHealth;
uint8_t showingBossHealth;
static uint8_t fill;

void tsc_hide_boss_health(void) {
    bossBarEntity=NULL;showingBossHealth=FALSE;
}
void tsc_show_boss_health(void) {
    if(!bossBarEntity||!bossMaxHealth||!bossBarEntity->health||bossBarEntity->state==STATE_DELETE) {
        tsc_hide_boss_health();return;
    }
    /* Force a fresh scale even if a new boss starts with the same health. */
    bossHealth=bossBarEntity->health;
    fill=bossHealth>=bossMaxHealth?64:((uint32_t)bossHealth*64)/bossMaxHealth;
    showingBossHealth=TRUE;
}
void tsc_update_boss_health(void) {
    uint8_t i;
    if(!showingBossHealth)return;
    if(!bossBarEntity||!bossMaxHealth||!bossBarEntity->health||bossBarEntity->state==STATE_DELETE) {
        tsc_hide_boss_health();return;
    }
    if(bossHealth!=bossBarEntity->health) {
        bossHealth=bossBarEntity->health;
        /* The inherited max>>3 segment division truncates nonmultiples of8,
         * divides by zero below8, and hp<<3 can wrap with 16-bit int. */
        fill=bossHealth>=bossMaxHealth?64:((uint32_t)bossHealth*64)/bossMaxHealth;
    }
#ifdef CS_NATIVE65816
    /* GBA right margin6, source strip96x8. The fixed native viewport is224
     * lines in both regions; match the source's twelve-pixel bottom inset. */
    const int16_t x=SCREEN_WIDTH-6-96,y=SCREEN_HEIGHT-12;
    cs_native_sprite_group_begin(3);
    for(i=0;i<4;i++)cs_native_sprite_frame(CS_SPR_BossLabel,cs_native_sprites[CS_SPR_BossLabel].first+i,x+i*8,y,0,0,0);
    for(i=0;i<8;i++) {
        uint8_t n=fill>i*8?fill-i*8:0;
        if(n>=8)n=7;
        cs_native_sprite_frame(CS_SPR_BossFill,cs_native_sprites[CS_SPR_BossFill].first+n,x+32+i*8,y,0,0,0);
    }
    cs_native_sprite_group_end();
#else
    (void)i;
#endif
}
