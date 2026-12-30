// Test-only adapter to the separately pinned Game_Music_Emu SPC core.
// No emulator code is shipped in the ROM or converter.
#include "Snes_Spc.h"
#include <fstream>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <string>
int main(int argc,char **argv) {
    if(argc!=4 && argc!=5 && argc!=6) return 2;
    std::ifstream file(argv[1],std::ios::binary);
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(file)),{});
    Snes_Spc spc;
    const char *error=spc.init();
    if(!error) error=spc.load_spc(data.data(),data.size());
    if(error) { std::fprintf(stderr,"%s\n",error); return 3; }
    std::vector<short> pcm(2048);
    std::ofstream audio(std::string(argv[2])+".pcm",std::ios::binary);
    bool profile=argc>=5 && std::string(argv[4])=="--profile";
    std::vector<unsigned> pc_counts(65536);
    unsigned random=0x48151;
    int tick_address=argc==6 ? std::strtoul(argv[5],nullptr,0) : argc==5 && !profile ? std::strtoul(argv[4],nullptr,0) : -1;
    std::ofstream ticks;
    if(tick_address>=0) {
        if(tick_address>65534)return 2;
        ticks.open(std::string(argv[2])+".ticks.csv");
        ticks<<"samples,ticks\n";
    }
    int blocks=std::atoi(argv[3]);
    for(int i=0;i<blocks;++i) {
        if(profile) {
            unsigned done=0;
            while(done<pcm.size()/2) {
                random=random*1664525u+1013904223u;
                unsigned frames=1+(random>>27);
                if(frames>pcm.size()/2-done)frames=pcm.size()/2-done;
                error=spc.play(frames*2,pcm.data()+done*2);
                if(error)break;
                if(i>=32)++pc_counts[spc.smp_regs().pc];
                done+=frames;
            }
        } else error=spc.play(pcm.size(),pcm.data());
        if(error) { std::fprintf(stderr,"%s PC=%04x SP=%02x\n",error,spc.smp_regs().pc,spc.smp_regs().sp); return 4; }
        audio.write(reinterpret_cast<const char *>(pcm.data()),pcm.size()*sizeof(short));
        if(tick_address>=0) {
            const unsigned char *ram=spc.smp_ram();
            ticks<<(i+1)*(pcm.size()/2)<<","<<(ram[tick_address]+256*ram[tick_address+1])<<"\n";
        }
    }
    std::ofstream out(argv[2],std::ios::binary);
    out.write(reinterpret_cast<const char *>(spc.smp_ram()),65536);
    if(profile) {
        std::ofstream counts(std::string(argv[2])+".pc.csv");counts<<"pc,samples\n";
        for(unsigned pc=0;pc<65536;++pc)if(pc_counts[pc])counts<<pc<<","<<pc_counts[pc]<<"\n";
    }
    // Read DSP registers through an SPC program after saving the unmodified
    // audio/RAM result. No private emulator state or dependency edits needed.
    auto ram=spc.smp_ram();unsigned cursor=0x8000;
    for(unsigned reg=0;reg<128;++reg) {
        const unsigned char code[]={0x8f,(unsigned char)reg,0xf2,0xe4,0xf3,
                                    0xc5,(unsigned char)reg,0x90};
        for(auto byte:code)ram[cursor++]=byte;
    }
    ram[cursor++]=0x2f;ram[cursor++]=0xfe;spc.smp_regs().pc=0x8000;
    if(spc.play(pcm.size(),pcm.data()))return 6;
    std::ofstream saved(std::string(argv[2])+".dsp",std::ios::binary);
    saved.write(reinterpret_cast<const char *>(ram+0x9000),128);
    return out ? 0:5;
}
