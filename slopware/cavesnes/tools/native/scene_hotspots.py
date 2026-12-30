"""Optional assembly overlay; the source C renderer remains the default."""
from pathlib import Path
import hashlib,json

ROOT=Path(__file__).resolve().parents[2]

def overlay(source,out):
    body=source.read_text()
    declarations='''extern void cs_scene_clear_pair_asm(uint8_t*,uint8_t*,uint16_t);
extern uint8_t cs_scene_scanline_add_asm(uint8_t*,uint8_t*,uint16_t,uint16_t,uint8_t);
extern void cs_scene_copy_words_asm(void*,const void*,uint16_t);
extern uint8_t cs_scene_equal_words_asm(const void*,const void*,uint16_t);
_Static_assert(sizeof(hardware_colors)%2==0 && sizeof(bands_objects)%2==0 && sizeof(bands_tiles)%2==0 && sizeof(palette_masks)%2==0,"word copy lengths");
extern uint8_t cs_scene_collect_group_asm(uint8_t start,uint8_t count,uint8_t priority);
extern void cs_scene_add_bands_asm(uint8_t first,uint8_t end);
extern uint16_t cs_scene_large_count_asm(uint8_t first,uint8_t end);
extern void cs_scene_set_palettes_asm(uint8_t first,uint8_t end);
extern void cs_scene_pin_scene_asm(void);
extern uint8_t cs_scene_assign_palette_asm(uint16_t sprite);
extern uint8_t cs_scene_assign_group_asm(uint8_t start,uint8_t count);
extern uint16_t cs_scene_next_group_asm(uint16_t g,uint16_t priority);
extern uint16_t cs_scene_next_request_asm(uint16_t p);
_Static_assert(sizeof(DrawGroup)==3 && __builtin_offsetof(DrawGroup,priority)==2 && sizeof(group_count)==1 &&
    sizeof(groups)/sizeof(groups[0])==128 && sizeof(scene)/sizeof(scene[0])==128,"group/request scan assembly layout");
_Static_assert(sizeof(palette_masks)==12 && sizeof(palette_owner)==6 && sizeof(palette_preferred[0])==1 && sizeof(cs_native_sprite_colors[0])==32 &&
    sizeof(cs_native_palettes[0])==32 && sizeof(cs_native_used_colors[0])==2 && sizeof(CSNativeSprite)==8 &&
    __builtin_offsetof(CSNativeSprite,palette)==6 && sizeof(cs_native_sprite_palette_failures)==2,"palette assignment assembly layout");
_Static_assert(CS_OBJ_MASKED==0x8000u && CS_OBJ_NO_TILE==0xffffu && __builtin_offsetof(ScenePart,tile)==2 && CS_NATIVE_BLOCK_COUNT<0x8000u,"pin pass assembly layout");
_Static_assert(__builtin_offsetof(DrawJob,palette)==13 && __builtin_offsetof(ScenePart,large)==9 && __builtin_offsetof(ScenePart,job)==10 && __builtin_offsetof(ScenePart,properties)==8,"scene sum/palette assembly layout");
_Static_assert(sizeof(trial_first)==1 && sizeof(trial_last)==1 && sizeof(trial_objects)==28 && sizeof(trial_tiles)==28 && sizeof(trial_objects[0])==1,"band accounting assembly layout");
_Static_assert(FIXED==0x80u && WATER_COVERED==0x40u && CS_OBJ_NO_TILE==0xffffu && sizeof(scene_count)==1 &&
    sizeof(water_foreground)==1 && sizeof(cached_first[0])==1 && sizeof(cached_count[0])==1 && sizeof(cs_scene_scratch)>=20 &&
    sizeof(DrawJob)==14 && __builtin_offsetof(DrawJob,frame)==2 && __builtin_offsetof(DrawJob,tile)==4 &&
    __builtin_offsetof(DrawJob,x)==6 && __builtin_offsetof(DrawJob,y)==8 && __builtin_offsetof(DrawJob,flip)==10 &&
    __builtin_offsetof(DrawJob,width)==11 && __builtin_offsetof(DrawJob,height)==12 &&
    sizeof(ScenePart)==11 && __builtin_offsetof(ScenePart,block)==0 && __builtin_offsetof(ScenePart,tile)==2 &&
    __builtin_offsetof(ScenePart,x)==4 && __builtin_offsetof(ScenePart,y)==6 && __builtin_offsetof(ScenePart,properties)==8 &&
    __builtin_offsetof(ScenePart,large)==9 && __builtin_offsetof(ScenePart,job)==10 &&
    sizeof(CSNativeFrame)==4 && __builtin_offsetof(CSNativeFrame,first)==0 && __builtin_offsetof(CSNativeFrame,count)==2 &&
    sizeof(CSNativePart)==6 && __builtin_offsetof(CSNativePart,block)==0 && __builtin_offsetof(CSNativePart,x)==2 &&
    __builtin_offsetof(CSNativePart,y)==3 && __builtin_offsetof(CSNativePart,flags)==4,"collect_group assembly layout");
'''
    anchor='static uint8_t visible(int16_t x,int16_t y,uint8_t size) {'
    assert body.count(anchor)==1
    body=body.replace(anchor,declarations+anchor)
    assert body.count('memcpy(')==14
    body=body.replace('memcpy(','cs_scene_copy_words_asm(')
    old='memcmp(hardware_colors,cs_native_sprite_colors,sizeof(hardware_colors))!=0'
    assert body.count(old)==1
    body=body.replace(old,'!cs_scene_equal_words_asm(hardware_colors,cs_native_sprite_colors,sizeof(hardware_colors))')
    for left,right in [('exact_objects','exact_tiles'),('trial_objects','trial_tiles')]:
        old=f'memset({left},0,sizeof({left}));memset({right},0,sizeof({right}));'
        assert body.count(old)==(4 if left=='trial_objects' else 1)
        body=body.replace(old,f'cs_scene_clear_pair_asm({left},{right},sizeof({left}));')
    # Preserve the complete C implementations in the source checkout. Only
    # this explicitly selected build substitutes these three primitives.
    start=body.index('static uint8_t part_visible(')
    end=body.index('\nstatic void add_band(',start)
    body=body[:start]+'''extern uint8_t cs_scene_part_visible_asm(const DrawJob*,const CSNativePart*,int16_t*,int16_t*);
#define part_visible cs_scene_part_visible_asm
_Static_assert(sizeof(DrawJob)==14,"DrawJob assembly stride");
_Static_assert(__builtin_offsetof(DrawJob,x)==6 && __builtin_offsetof(DrawJob,y)==8 && __builtin_offsetof(DrawJob,flip)==10 && __builtin_offsetof(DrawJob,width)==11 && __builtin_offsetof(DrawJob,height)==12,"DrawJob assembly offsets");
_Static_assert(sizeof(CSNativePart)==6 && __builtin_offsetof(CSNativePart,x)==2 && __builtin_offsetof(CSNativePart,y)==3 && __builtin_offsetof(CSNativePart,flags)==4,"Part assembly offsets");
'''+body[end:]
    start=body.index('static void emit(');end=body.index('\nvoid cs_native_sprite_begin(',start)
    body=body[:start]+'''extern void cs_scene_emit_parts_asm(const ScenePart*,uint16_t,uint16_t);
_Static_assert(sizeof(ScenePart)==11,"ScenePart assembly stride");
_Static_assert(__builtin_offsetof(ScenePart,tile)==2 && __builtin_offsetof(ScenePart,x)==4 && __builtin_offsetof(ScenePart,y)==6 && __builtin_offsetof(ScenePart,properties)==8 && __builtin_offsetof(ScenePart,large)==9,"ScenePart assembly offsets");
'''+body[end:]
    old='for(p=emit_first;p<scene_count;p++) emit(p,scene[p].x,scene[p].y,scene[p].tile,scene[p].properties,scene[p].large);'
    assert body.count(old)==1
    body=body.replace(old,'if(emit_first<scene_count)cs_scene_emit_parts_asm(scene+emit_first,emit_first,(uint16_t)(scene_count-emit_first));')
    start=body.index('static uint8_t compatible(');end=body.index('\nstatic uint8_t assign_palette(',start)
    body=body[:start]+'''extern uint8_t cs_scene_palette_equal_asm(const uint16_t*,const uint16_t*,uint16_t);
static uint8_t compatible(uint8_t slot,uint8_t palette,uint16_t mask) {
    if(palette_owner[slot]==palette)return 1;
    return cs_scene_palette_equal_asm(cs_native_sprite_colors[slot],cs_native_palettes[palette],(mask&palette_masks[slot])>>1);
}
'''+body[end:]
    # The rebuild's part collection (collect_group + append_part, about 9,000
    # clocks per part in C) when no crossfade, flash or Core plan applies;
    # those keep the C, which also stays the default build's only path.
    old='fits=collect_group(g,priority);POLL_SOUND();'
    assert body.count(old)==1
    body=body.replace(old,'fits=(!cs_cross_enabled&&!cs_native_sprite_flash&&!cs_core_mode)?'
                      'cs_scene_collect_group_asm(group->start,group->count,(uint8_t)priority):collect_group(g,priority);POLL_SOUND();')
    # The rebuild's palette loop over a group's jobs when no flash, crossfade or
    # Core plan applies (about 1,500 clocks of C per job around the assembly
    # palette search, Jenka's ending maze); the C loop stays for the rest.
    old='for(j=group->start;j<(uint16_t)group->start+group->count;j++) if(!(jobs[j].flip&FIXED)) {'
    assert body.count(old)==1
    body=body.replace(old,'if(!cs_native_sprite_flash&&!cs_cross_enabled&&!cs_core_mode){'
                      'if(cs_scene_assign_group_asm(group->start,group->count)==255){palette_failed=1;cs_native_sprite_phase=CS_SCENE_BLOCKED;return;}'
                      '}else '+old)
    # The rebuild's group scan (every group, once per priority) and the
    # request pass's part scan: the next matching index from assembly; the
    # loop bodies and their continue/return paths are unchanged.
    for old,new in [('for(priority=3;priority>=0;priority--) for(g=0;g<group_count;g++) {',
                     'for(priority=3;priority>=0;priority--) for(g=cs_scene_next_group_asm(0,(uint16_t)priority);g<group_count;'
                     'g=cs_scene_next_group_asm(g+1,(uint16_t)priority)) {'),
                    ('for(p=0;p<scene_count;p++) if(scene[p].block!=CS_OBJ_NO_TILE&&scene[p].tile==CS_OBJ_NO_TILE) {',
                     'for(p=cs_scene_next_request_asm(0);p<scene_count;p=cs_scene_next_request_asm(p+1)) {')]:
        assert body.count(old)==1,old
        body=body.replace(old,new)
    # The rebuild's band accounting (add_band per part, through far pointers in C).
    for old,new in [('for(p=0;p<first;p++)add_band(scene[p].y,scene[p].large?16:8);','cs_scene_add_bands_asm(0,first);'),
                    ('for(p=first;p<scene_count;p++)add_band(scene[p].y,scene[p].large?16:8);','cs_scene_add_bands_asm(first,scene_count);'),
                    ('for(p=0;p<scene_count;p++)add_band(scene[p].y,scene[p].large?16:8);','cs_scene_add_bands_asm(0,scene_count);'),
                    ('for(p=0;p<scene_count;p++)admitted_tiles+=scene[p].large;','admitted_tiles+=cs_scene_large_count_asm(0,scene_count);'),
                    ('for(p=first;p<scene_count;p++)group_tiles+=scene[p].large;','group_tiles+=cs_scene_large_count_asm(first,scene_count);'),
                    ('for(p=0;p<scene_count;p++)hud_prefix_tiles+=scene[p].large;','hud_prefix_tiles+=cs_scene_large_count_asm(0,scene_count);'),
                    ('for(p=0;p<scene_count;p++)scene_tile_total+=scene[p].large;','scene_tile_total+=cs_scene_large_count_asm(0,scene_count);'),
                    ('for(p=first;p<scene_count;p++) scene[p].properties|=jobs[scene[p].job].palette<<1;','cs_scene_set_palettes_asm(first,scene_count);'),
                    ('for(p=0;p<scene_count;p++) if(scene[p].block<CS_OBJ_MASKED) scene[p].tile=cs_obj_cache_pin(scene[p].block);','cs_scene_pin_scene_asm();'),
                    ('jobs[j].palette=assign_palette(jobs[j].sprite);','jobs[j].palette=cs_scene_assign_palette_asm(jobs[j].sprite);')]:
        assert body.count(old)==1,old
        body=body.replace(old,new)
    out.write_text(body)
    return dict(source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),overlay_sha256=hashlib.sha256(out.read_bytes()).hexdigest(),
        assembly_sha256=hashlib.sha256((ROOT/'port/native/scene_hotspots.S').read_bytes()).hexdigest(),
        replacements=['part_visible','bulk scene OAM emission','compatible color comparison','paired scanline clears','fixed even graphics copies and palette equality','rebuild part collection (no crossfade, flash or Core)','rebuild band accounting'],flag='--asm-hotspots',
        scope='Renderer geometry/OAM/palette primitives only; original C remains the default.')


def cache_overlay(source,out):
    body=source.read_text()
    assert body.count('memcpy(')==8
    # The one dynamic-sized fixed-art loader remains on the ordinary C path.
    dynamic='memcpy(cs_obj_pixels+offset,source,bytes);'
    assert body.count(dynamic)==1
    body=body.replace(dynamic,'CS_KEEP_DYNAMIC_COPY;')
    body=body.replace('memcpy(','cs_scene_copy_words_asm(')
    body=body.replace('CS_KEEP_DYNAMIC_COPY;',dynamic)
    body='#include <stdint.h>\nextern void cs_scene_copy_words_asm(void*,const void*,uint16_t);\n'+body
    body+='\n_Static_assert(sizeof(gpu)%2==0,"residency bitmap word copy");\n'
    out.write_text(body)
    return dict(source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
                overlay_sha256=hashlib.sha256(out.read_bytes()).hexdigest(),
                replacements=['seven fixed32/64-byte OBJ copies and residency commit'])
