/* Standalone host stress only. DMA writes reserved $7E:4000..BFFF, outside
 * C globals/stacks, from resident cartridge $02:8000. No APU port is touched. */
volatile uint8_t host_load_mode,host_load_busy,host_service_stride=1;
volatile uint16_t host_load_cpu_iterations,host_load_dma_bytes,host_load_checksum;
volatile uint16_t host_load_frames,host_load_dma_count,host_service_calls;
static uint16_t host_last_service_frame;
static void host_load_select(uint8_t mode) {
    if(mode>3)mode=0;
    host_load_mode=mode;debug[10]=mode;
    host_load_cpu_iterations=mode==1?64:mode==2?256:mode==3?768:0;
    host_load_dma_bytes=mode==2?8192:mode==3?32768:0;
    host_service_stride=mode==3?16:mode==2?4:1;
}
static void host_load_run(void) {
    uint16_t i,n;
    if(!host_load_mode)return;
    host_load_busy=1;
    for(i=0;i<host_load_cpu_iterations;i++)host_load_checksum+=i^0x5a5a;
    n=host_load_dma_bytes;
    if(n) {
        R(0x2181)=0;R(0x2182)=0x40;R(0x2183)=0;
        R(0x4310)=0;R(0x4311)=0x80;R(0x4312)=0;R(0x4313)=0x80;R(0x4314)=2;
        R(0x4315)=(uint8_t)n;R(0x4316)=n>>8;R(0x420b)=2;
        ++host_load_dma_count;
    }
    ++host_load_frames;host_load_busy=0;
#ifdef __VBCC__
    /* A long load may cross NMI. Discard its stale flag before the next
     * VBlank wait so subsequent VRAM updates start in a fresh VBlank. */
    (void)R(0x4210);
#endif
}
