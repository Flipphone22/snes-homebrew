INCLUDE common.ld
INCLUDE prg-rom.ld

/* Keep the C stack below FamiStudio's hardcoded $0780-$07FC RAM window. */
REGION_ALIAS("c_writeable", ram)
__stack = 0x0780;
