/* Local NES build override.
 *
 * The llvm-mos default aligns .dpcm to 64 bytes even when no DPCM samples are
 * linked. This project currently has an empty .dpcm section, and the forced
 * alignment can push the zero-sized marker past the fixed-bank vector window.
 */
SECTIONS {
  .dpcm : {
       __dpcm_start = .;
       KEEP(*(.dpcm .dpcm.*))
  } >c_readonly
  PROVIDE(__dpcm_offset = (__dpcm_start - 0xc000) >> 6);
}
