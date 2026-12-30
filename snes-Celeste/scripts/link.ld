INCLUDE common.ld
INCLUDE prg-rom.ld

/* The sound engine's variables are at the bottom of the hardware stack's page
   (src/assets/famistudio_link.cfg), so all of the RAM's end is for the C stack. */
REGION_ALIAS("c_writeable", ram)
__stack = 0x0800;
