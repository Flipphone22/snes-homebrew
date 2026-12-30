#ifndef CS_NATIVE_CORE_DATA_H
#define CS_NATIVE_CORE_DATA_H
#include <stdint.h>
typedef struct {uint32_t rows[4];int8_t xy[8];} CSCorePose;
extern const uint8_t cs_core_pixels[],cs_core_xclass[],cs_core_yclass[],cs_core_ycount[];
extern const uint16_t cs_core_palette[16],cs_core_hurt_palette[16],cs_core_row_templates[],cs_core_row_offsets[],cs_core_phase_base[128];
extern const uint8_t cs_core_row_data[],cs_core_row_banks[];
extern const uint16_t cs_core_map_groups[],cs_core_map_words[];
uint16_t cs_core_map_row(uint32_t index);
void cs_core_decode_row(uint16_t row,uint16_t *out);
extern const CSCorePose cs_core_poses[];
#define CS_CORE_STATIC_TILES 200u
#endif
