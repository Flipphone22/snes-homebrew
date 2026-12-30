/* Supplemental native equivalence checks; playable validation is separate. */
#include <stdint.h>
#include <string.h>
#include "native_sprite_data.h"
typedef struct {uint16_t sprite,frame,tile;int16_t x,y;uint8_t flip,width,height,palette;} DrawJob;
typedef struct {uint16_t block,tile;int16_t x,y;uint8_t properties,large,job;} ScenePart;
_Static_assert(sizeof(ScenePart)==11,"native scene stride");
static ScenePart parts[128];
extern void cs_scene_emit_parts_asm(const ScenePart*,uint16_t,uint16_t);
extern uint8_t cs_scene_part_visible_asm(const DrawJob*,const CSNativePart*,int16_t*,int16_t*);
extern void cs_scene_emit_asm(uint8_t,int16_t,int16_t,uint16_t,uint8_t,uint8_t);
extern uint8_t cs_scene_palette_equal_asm(const uint16_t*,const uint16_t*,uint16_t);
extern void cs_scene_clear_pair_asm(uint8_t*,uint8_t*,uint16_t);
extern uint8_t cs_scene_scanline_add_asm(uint8_t*,uint8_t*,uint16_t,uint16_t,uint8_t);
extern void cs_scene_copy_words_asm(void*,const void*,uint16_t);
extern uint8_t cs_scene_equal_words_asm(const void*,const void*,uint16_t);
static uint8_t objects[226],tiles[226],want_objects[226],want_tiles[226];
uint8_t cs_native_sprite_oam[544];
static uint8_t expected[544];
volatile uint16_t cs_scene_probe_done,cs_scene_probe_failure,cs_scene_probe_cases;
static const int16_t positions[]={-32768,-257,-256,-17,-16,-8,-1,0,1,222,223,224,254,255,256,32767};
static uint8_t reference(const DrawJob *job,const CSNativePart *part,int16_t *x,int16_t *y){
    uint8_t size=(part->flags&4)?8:16;
    if(part->x>=job->width||part->y>=job->height)return 0;
    *x=job->x+((job->flip&1)?job->width-part->x-size:part->x);
    *y=job->y+((job->flip&2)?job->height-part->y-size:part->y);
    return (uint16_t)((uint16_t)*x+size-1)<(uint16_t)(255+size) && (uint16_t)((uint16_t)*y+size-1)<(uint16_t)(223+size);
}
int main(void){
    unsigned i,j,k;uint16_t a[16],b[16];DrawJob job={0};CSNativePart part={0};
    cs_scene_probe_done=cs_scene_probe_failure=cs_scene_probe_cases=0;
    for(i=0;i<16;i++)for(j=0;j<16;j++)for(k=0;k<16;k++){
        int16_t x=1234,y=2345,ex=x,ey=y;uint8_t got,want;
        job.x=positions[i];job.y=positions[j];job.flip=k&3;job.width=(k&4)?8:48;job.height=(k&8)?16:40;
        part.x=(i%4)*8;part.y=(j%4)*8;part.flags=(k&4)?4:0;
        want=reference(&job,&part,&ex,&ey);got=cs_scene_part_visible_asm(&job,&part,&x,&y);
        if(got!=want||x!=ex||y!=ey){cs_scene_probe_failure=1;goto done;}++cs_scene_probe_cases;
    }
    memset(expected,0,sizeof(expected));memset(cs_native_sprite_oam,0,sizeof(cs_native_sprite_oam));
    for(i=0;i<128;i++)for(j=0;j<16;j++){
        uint16_t tile=(i*13+j*31)&511,offset=i*4;uint8_t properties=(i+j)*2,large=j&1;int16_t x=positions[j],y=positions[15-j];
        expected[offset]=(uint8_t)x;expected[offset+1]=(uint8_t)y;expected[offset+2]=(uint8_t)tile;
        expected[offset+3]=properties|((tile>>8)&1);
        expected[512+(i>>2)]|=((x<0?1:0)|(large?2:0))<<((i&3)*2);
        cs_scene_emit_asm(i,x,y,tile,properties,large);
        if(memcmp(expected,cs_native_sprite_oam,sizeof(expected))){cs_scene_probe_failure=2;goto done;}++cs_scene_probe_cases;
    }
    /* Empty/single/full/partial suffixes, including every packed high-OAM
     * alignment and retained bytes before/after the range. */
    for(i=0;i<128;i++)for(j=0;j<4;j++){
        uint16_t count=j==0?0:j==1?1:j==2?128-i:(128-i)/2;
        for(k=0;k<128;k++){
            parts[k].block=0xabcd;parts[k].tile=(k*31+i*13)&511;
            parts[k].x=positions[(k+i+j)&15];parts[k].y=positions[(k+i+j+7)&15];
            parts[k].properties=k*3+i;parts[k].large=(k+j)&1;parts[k].job=255-k;
        }
        memset(expected,j*73,sizeof(expected));memcpy(cs_native_sprite_oam,expected,sizeof(expected));
        for(k=i;k<i+count;k++){
            uint16_t offset=k*4;ScenePart *part=&parts[k];
            expected[offset]=(uint8_t)part->x;expected[offset+1]=(uint8_t)part->y;
            expected[offset+2]=(uint8_t)part->tile;expected[offset+3]=part->properties|((part->tile>>8)&1);
            expected[512+(k>>2)]|=((part->x<0?1:0)|(part->large?2:0))<<((k&3)*2);
        }
        cs_scene_emit_parts_asm(parts+i,i,count);
        if(memcmp(expected,cs_native_sprite_oam,sizeof(expected))){cs_scene_probe_failure=6;goto done;}++cs_scene_probe_cases;
    }
    for(i=0;i<16;i++)a[i]=b[i]=i*1753;
    for(i=0;i<16;i++)for(j=0;j<15;j++){
        uint16_t mask=(uint16_t)1<<j;uint8_t want;
        b[i]^=0x4000;want=i==j+1?0:1;
        if(cs_scene_palette_equal_asm(a,b,mask)!=want){cs_scene_probe_failure=3;goto done;}
        b[i]^=0x4000;++cs_scene_probe_cases;
    }
    for(i=0;i<3;i++){
        unsigned size=i==0?0:i==1?28:224;
        memset(objects,0xa5,sizeof(objects));memset(tiles,0x5a,sizeof(tiles));
        memcpy(want_objects,objects,sizeof(objects));memcpy(want_tiles,tiles,sizeof(tiles));
        memset(want_objects+1,0,size);memset(want_tiles+1,0,size);
        cs_scene_clear_pair_asm(objects+1,tiles+1,size);
        if(memcmp(objects,want_objects,sizeof(objects))||memcmp(tiles,want_tiles,sizeof(tiles))){cs_scene_probe_failure=4;goto done;}++cs_scene_probe_cases;
    }
    for(i=0;i<224;i++)for(j=0;j<4;j++){
        unsigned end=i+j*5;uint8_t want=1,got,width=1+(j&1);
        if(end>224)end=224;
        memset(objects,30+(j&1),sizeof(objects));memset(tiles,32+(j>>1),sizeof(tiles));
        memcpy(want_objects,objects,sizeof(objects));memcpy(want_tiles,tiles,sizeof(tiles));
        for(k=i;k<end;k++){
            if(++want_objects[k]>32){want=0;break;}
            want_tiles[k]+=width;if(want_tiles[k]>34){want=0;break;}
        }
        got=cs_scene_scanline_add_asm(objects,tiles,i,end,width);
        if(got!=want||memcmp(objects,want_objects,sizeof(objects))||memcmp(tiles,want_tiles,sizeof(tiles))){cs_scene_probe_failure=5;goto done;}++cs_scene_probe_cases;
    }
    for(i=0;i<=224;i+=2)for(j=0;j<4;j++){
        uint8_t src=j&1,dst=j>>1;
        for(k=0;k<226;k++){objects[k]=want_objects[k]=0xa5;tiles[k]=want_tiles[k]=(k*17+j)&255;}
        for(k=0;k<i;k++)want_objects[dst+k]=tiles[src+k];
        cs_scene_copy_words_asm(objects+dst,tiles+src,i);
        if(memcmp(objects,want_objects,226)||memcmp(tiles,want_tiles,226)){cs_scene_probe_failure=7;goto done;}++cs_scene_probe_cases;
        if(!cs_scene_equal_words_asm(objects+dst,tiles+src,i)){cs_scene_probe_failure=8;goto done;}++cs_scene_probe_cases;
        if(i){
            tiles[src]^=1;
            if(cs_scene_equal_words_asm(objects+dst,tiles+src,i)){cs_scene_probe_failure=9;goto done;}++cs_scene_probe_cases;
            tiles[src]^=1;tiles[src+i-1]^=128;
            if(cs_scene_equal_words_asm(objects+dst,tiles+src,i)){cs_scene_probe_failure=10;goto done;}++cs_scene_probe_cases;
        }
    }
    /* Probe-only scratch WRAM, outside this small program's near globals.
     * Deliberately straddle $7E:FFFF with an unaligned source/destination. */
    for(i=0;i<2;i++)for(j=2;j<=32;j*=4){
        volatile uint8_t *src=(volatile uint8_t *)(uint32_t)(i?0x7f0201UL:0x7effffUL);
        volatile uint8_t *dst=(volatile uint8_t *)(uint32_t)(i?0x7effffUL:0x7f0201UL);
        for(k=0;k<j;k++){src[k]=(k*17+13)&255;dst[k]=0xa5;}
        cs_scene_copy_words_asm((void*)dst,(const void*)src,j);
        for(k=0;k<j;k++)if(src[k]!=dst[k]){cs_scene_probe_failure=11;goto done;}
        if(!cs_scene_equal_words_asm((const void*)src,(const void*)dst,j)){cs_scene_probe_failure=12;goto done;}
        dst[j-1]^=128;
        if(cs_scene_equal_words_asm((const void*)src,(const void*)dst,j)){cs_scene_probe_failure=13;goto done;}
        ++cs_scene_probe_cases;
    }
done:
    cs_scene_probe_done=1;for(;;){}
}
