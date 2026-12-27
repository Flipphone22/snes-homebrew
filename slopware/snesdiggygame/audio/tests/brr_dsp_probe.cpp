// Test-only tap immediately after BRR reconstruction in the pinned GME DSP.
#include "Spc_Dsp.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
static std::vector<short> decoded;
void capture_brr_sample(int sample) { decoded.push_back((short)sample); }
int main(int argc,char** argv) {
    if(argc!=5)return 2;
    unsigned char ram[65536]={};
    FILE* input=std::fopen(argv[1],"rb");if(!input)return 3;
    size_t size=std::fread(ram+0x1000,1,0xd000,input);std::fclose(input);
    if(!size || size%9)return 4;
    unsigned loop=0x1000+std::strtoul(argv[2],nullptr,10);
    unsigned frames=std::strtoul(argv[4],nullptr,10);
    ram[0x200]=0;ram[0x201]=0x10;ram[0x202]=loop&255;ram[0x203]=loop>>8;
    Spc_Dsp dsp;dsp.init(ram);dsp.reset();dsp.set_output(nullptr,0);
    dsp.write(Spc_Dsp::r_flg,0x20);dsp.write(Spc_Dsp::r_dir,2);
    dsp.write(Spc_Dsp::v_pitchh,0x10);dsp.write(Spc_Dsp::v_pitchl,0);
    dsp.write(Spc_Dsp::v_srcn,0);dsp.write(Spc_Dsp::v_adsr0,0);
    dsp.write(Spc_Dsp::v_gain,127);dsp.write(Spc_Dsp::r_koff,0);
    dsp.write(Spc_Dsp::r_kon,1);
    dsp.run((frames+64)*32);
    FILE* output=std::fopen(argv[3],"wb");if(!output)return 5;
    std::fwrite(decoded.data(),sizeof(short),decoded.size(),output);
    return std::fclose(output)!=0;
}
