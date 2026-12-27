/* Optional cartridge storage; the ROM header never requests SRAM.
 * The established engine calls read at startup before any write. Existing
 * far-memory transports are reused, so the probe and policy remain in C. */
#include <stdint.h>
extern uint8_t save_buffer[32];
void raw_sram_read(void),raw_sram_write(void);
uint8_t optional_sram_available;

void optional_sram_read(void){
 uint8_t a,b,ok;
 raw_sram_read();a=save_buffer[30];b=save_buffer[31];
 save_buffer[30]=0x55;save_buffer[31]=0xaa;raw_sram_write();raw_sram_read();
 ok=save_buffer[30]==0x55&&save_buffer[31]==0xaa;
 if(ok){
  save_buffer[30]=0xaa;save_buffer[31]=0x55;raw_sram_write();raw_sram_read();
  ok=save_buffer[30]==0xaa&&save_buffer[31]==0x55;
 }
 /* Restore the original save, including a pre-existing valid signature. */
 save_buffer[30]=a;save_buffer[31]=b;raw_sram_write();
 optional_sram_available=ok;
 if(ok)raw_sram_read();else{save_buffer[0]=0;save_buffer[1]=0;}
}
void optional_sram_write(void){if(optional_sram_available)raw_sram_write();}
