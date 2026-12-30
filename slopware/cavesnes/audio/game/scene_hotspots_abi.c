/* Compile with the selected toolchain to retain actual native caller evidence. */
#include <stdint.h>
extern uint8_t cs_scene_part_visible_asm(const void*,const void*,int16_t*,int16_t*);
extern void cs_scene_emit_asm(uint8_t,int16_t,int16_t,uint16_t,uint8_t,uint8_t);
extern uint8_t cs_scene_palette_equal_asm(const uint16_t*,const uint16_t*,uint16_t);
extern void cs_scene_clear_pair_asm(uint8_t*,uint8_t*,uint16_t);
extern uint8_t cs_scene_scanline_add_asm(uint8_t*,uint8_t*,uint16_t,uint16_t,uint8_t);
uint8_t scene_hotspots_abi(void) {
    uint8_t result=cs_scene_part_visible_asm((const void*)0x7e2000,(const void*)0xc18000,
        (int16_t*)0x7e2100,(int16_t*)0x7e2102);
    cs_scene_emit_asm(7,-25,300,0x1aa,0xc6,1);
    cs_scene_clear_pair_asm((uint8_t*)0x7e2300,(uint8_t*)0x7e2400,224);
    result+=cs_scene_scanline_add_asm((uint8_t*)0x7e2300,(uint8_t*)0x7e2400,10,25,2);
    return result+cs_scene_palette_equal_asm((const uint16_t*)0x7e2200,(const uint16_t*)0xc18020,0x4567);
}
