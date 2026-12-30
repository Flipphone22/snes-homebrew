// NES level preview flush wrapper. Uses generated banked frame routines.
#include <stdint.h>
#include <mapper.h>

extern uint8_t s_delta_active;

typedef void (*flush_fn_t)(void);

#define LP_PREVIEW_DISPATCH_BANK_A 0u
#define LP_PREVIEW_DISPATCH_BANK_B 1u
#define LP_PALETTE_CHANGE_BANK 7u

extern const uint16_t lp_level_frame_offsets[];
extern const uint8_t lp_level_frame_counts[];
extern const uint8_t lp_frame_banks_a[];
extern const uint8_t lp_frame_banks_b[];
extern const flush_fn_t lp_flush_table_a[];
extern const flush_fn_t lp_flush_table_b[];
extern const uint8_t lp_palette_level;
extern const uint8_t lp_palette_step_starts[];
extern const uint8_t lp_palette_addresses[];
extern const uint8_t lp_palette_values[];

#define PPU_ADDR (*(volatile uint8_t *)0x2006)
#define PPU_DATA (*(volatile uint8_t *)0x2007)

uint8_t s_animFlushBank;
flush_fn_t s_animFlushFn;
static uint8_t s_animStep;

// Changes the palettes of the parts of the background that something in other colours, such
// as a cloud, has moved into or out of.
__attribute__((noinline, section(".prg_rom_7.text")))
static void lp_write_palette_changes(void) {
    uint8_t end = lp_palette_step_starts[(uint8_t)(s_animStep + 1u)];
    for (uint8_t i = lp_palette_step_starts[s_animStep]; i != end; i++) {
        PPU_ADDR = 0x2Bu;
        PPU_ADDR = lp_palette_addresses[i];
        PPU_DATA = lp_palette_values[i];
    }
}

void nes_level_preview_prepare_delta(uint8_t level, uint8_t variant, uint8_t anim_frame) {
    uint16_t frame_index;
    uint8_t dispatch_bank;

    set_prg_bank(LP_PREVIEW_DISPATCH_BANK_A);
    if (anim_frame >= lp_level_frame_counts[level]) {
        set_prg_bank(0);
        s_delta_active = 0u;
        return;
    }

    frame_index = (uint16_t)(lp_level_frame_offsets[level] + anim_frame);
    dispatch_bank = ((variant & 1u) == 0u) ? LP_PREVIEW_DISPATCH_BANK_A : LP_PREVIEW_DISPATCH_BANK_B;
    set_prg_bank(dispatch_bank);
    if ((variant & 1u) == 0u) {
        s_animFlushBank = lp_frame_banks_a[frame_index];
        s_animFlushFn = lp_flush_table_a[frame_index];
    } else {
        s_animFlushBank = lp_frame_banks_b[frame_index];
        s_animFlushFn = lp_flush_table_b[frame_index];
    }
    set_prg_bank(0);
    s_animStep = anim_frame;
    s_delta_active = 1u;
}

void nes_level_preview_flush_ppu_writes(uint8_t level, uint8_t variant) {
    (void)variant;

    if (!s_delta_active) {
        return;
    }

    set_prg_bank(s_animFlushBank);
    s_animFlushFn();
    if (level == lp_palette_level) {
        set_prg_bank(LP_PALETTE_CHANGE_BANK);
        lp_write_palette_changes();
    }
    set_prg_bank(0);
    s_delta_active = 0u;
}
