/* Original expanding cross, with foreground-only geometry and OBJ masking. */
#include "native_cross.h"
#ifdef CS_NATIVE65816
#include "common.h"
#include "camera.h"
#endif
CSCrossRect cs_cross_rect;
uint8_t cs_cross_enabled,cs_cross_phase;
int32_t cs_cross_width,cs_cross_acceleration,cs_cross_extent;
static int32_t origin_x,origin_y;
static uint8_t vertical;
void cs_cross_start(int32_t x,int32_t y) {
    origin_x=x;origin_y=y;cs_cross_phase=0;
    cs_cross_width=cs_cross_acceleration=cs_cross_extent=0;vertical=1;
}
uint8_t cs_cross_step(void) {
    vertical=!cs_cross_phase;
    if(!cs_cross_phase) {
        cs_cross_acceleration+=512;cs_cross_width+=cs_cross_acceleration;
        cs_cross_extent=cs_cross_width;
        if(cs_cross_width>256L*512*4) {
            cs_cross_phase=1;cs_cross_acceleration=0;cs_cross_width=224L*512;
        }
    } else {
        cs_cross_width-=cs_cross_width/8;cs_cross_extent=cs_cross_width;
        if(cs_cross_width/256==0)return 0;
    }
    return 1;
}
static int16_t clip(int32_t x,int16_t limit) {return x<0?0:x>limit?limit:(int16_t)x;}
void cs_cross_prepare_at(int32_t camera_left,int32_t camera_top) {
    int32_t x=origin_x-camera_left,y=origin_y-camera_top;
    cs_cross_rect.left=vertical?clip((x-cs_cross_extent)/512,256):0;
    cs_cross_rect.right=vertical?clip((x+cs_cross_extent)/512,256):0;
    cs_cross_rect.top=clip((y-cs_cross_extent)/512,224);
    cs_cross_rect.bottom=clip((y+cs_cross_extent)/512,224);
}
#ifdef CS_NATIVE65816
void cs_cross_prepare_frame(void) {
    cs_cross_prepare_at(camera.x-128L*512,camera.y-112L*512);
}
#endif
uint8_t cs_cross_cover(int16_t x,int16_t y,uint8_t size) {
    int16_t right=x+size,bottom=y+size;
    uint8_t v,h;
    if(!cs_cross_enabled)return 0;
    if(x<0)x=0;
    if(y<0)y=0;
    if(right>256)right=256;
    if(bottom>224)bottom=224;
    v=cs_cross_rect.left<cs_cross_rect.right&&x<cs_cross_rect.right&&right>cs_cross_rect.left;
    h=cs_cross_rect.top<cs_cross_rect.bottom&&y<cs_cross_rect.bottom&&bottom>cs_cross_rect.top;
    if((v&&x>=cs_cross_rect.left&&right<=cs_cross_rect.right)||
       (h&&y>=cs_cross_rect.top&&bottom<=cs_cross_rect.bottom))return 2;
    return v||h;
}
void cs_cross_mask(uint8_t *pixels,int16_t x,int16_t y,uint8_t size,uint8_t flip) {
    uint8_t row,col,plane;
    for(row=0;row<size;row++) {
        int16_t sy=y+((flip&2)?size-1-row:row),left,right;
        if(sy>=cs_cross_rect.top&&sy<cs_cross_rect.bottom){left=0;right=size;}
        else {
            left=cs_cross_rect.left-x;right=cs_cross_rect.right-x;
            if(left<0)left=0;
            if(right>size)right=size;
            if(right<=left)continue;
        }
        if(flip&1){int16_t old=left;left=size-right;right=size-old;}
        for(col=0;col<size;col+=8) {
            int16_t a=left-col,b=right-col;uint8_t mask;
            uint16_t offset=(uint16_t)(row>>3)*512+(uint16_t)(col>>3)*32+(row&7)*2;
            if(a<0)a=0;
            if(b>8)b=8;
            if(b<=a)continue;
            mask=(uint8_t)((255u>>a)&(255u<<(8-b)));
            for(plane=0;plane<4;plane++)pixels[offset+(plane>>1)*16+(plane&1)]&=(uint8_t)~mask;
        }
    }
}
void cs_cross_table(uint8_t *table) {
    uint16_t y=0;uint8_t at=0;
    while(y<224) {
        uint16_t end;uint8_t left,right,count;
        if(y<cs_cross_rect.top)end=cs_cross_rect.top;
        else if(y<cs_cross_rect.bottom)end=cs_cross_rect.bottom;
        else end=224;
        if(end-y>127)end=y+127;
        count=(uint8_t)(end-y);
        if(y>=cs_cross_rect.top&&y<cs_cross_rect.bottom){left=0;right=255;}
        else if(cs_cross_rect.left<cs_cross_rect.right){left=(uint8_t)cs_cross_rect.left;right=(uint8_t)(cs_cross_rect.right-1);}
        else {left=1;right=0;}
        table[at++]=count;table[at++]=left;table[at++]=right;y=end;
    }
    table[at]=0;
}
