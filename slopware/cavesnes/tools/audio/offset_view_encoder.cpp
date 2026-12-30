// Encode shared BRR entry points without changing the PCM loop sequence.
#include "it2spc.h"
#include "gaussian.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <vector>
bool VERBOSE=false,PAGING_INPUT=false;int BANKNUM=0;
int main(int argc,char **argv) {
    if(argc!=3)return 2;
    ITLoader::Module mod(argv[1]);auto usage=ForkAnalyzeUsage(mod);
    std::printf("[");bool first=true;
    for(int i=0;i<mod.SampleCount;++i) {
        auto &sample=*mod.Samples[i];auto &source=sample.Data;
        if(usage.offsets[i].empty() || sample.Stereo || source.BidiLoop)continue;
        int loopLength=source.Loop ? source.LoopEnd-source.LoopStart : 0;
        if(loopLength%16)continue; // resampled loops keep their independent tails
        int stop=source.Loop ? source.LoopEnd : source.Length;
        std::vector<int> entries={0};
        for(int off:usage.offsets[i])if(off*256<stop)entries.push_back(off*256);
        if(source.Loop && entries.back()>source.LoopStart)continue;
        std::vector<s16> pcm;
        for(int n=0;n<stop;++n)pcm.push_back(source.Bits16 ? source.Data16[n] : source.Data8[n]*32767/128);
        int rotation=source.Loop ? (16-source.LoopStart%16)%16 : 0;
        for(int n=0;n<rotation;++n)pcm.push_back(pcm[source.LoopStart+n]);
        while(pcm.size()%16)pcm.push_back(0);
        int loopStart=source.LoopStart+rotation;
        IT2SPC::CompensateGaussian(pcm.data(),pcm.size(),loopStart,loopLength);
        std::vector<u8> encoded(pcm.size()/16*9);int step=0;
        for(;step<100;++step) {
            bool overflow=false;double amplitude=1.0-step*.01;
            for(unsigned part=0;part<entries.size();++part) {
                int begin=entries[part],end=part+1<entries.size() ? entries[part+1] : pcm.size();
                bool last=part+1==entries.size();
                overflow|=IT2SPC::GenerateBRR(pcm.data()+begin,encoded.data()+begin/16*9,
                    end-begin,last && source.Loop ? loopStart-begin : 0,
                    last ? loopLength : 0,4,4,amplitude,IT2SPC::GaussianDomain::TrebleFIR)!=0;
                if(!last)encoded[end/16*9-9]&=~1;
            }
            if(!overflow)break;
        }
        if(step==100)return 3;
        std::string path=std::string(argv[2])+"/sample-"+std::to_string(i+1)+".brr";
        std::ofstream output(path,std::ios::binary);output.write(reinterpret_cast<char*>(encoded.data()),encoded.size());
        if(!first)std::printf(",");first=false;
        std::printf("{\"sample\":%d,\"loop_bytes\":%d,\"rotation_frames\":%d,\"amplitude\":%.2f,\"bytes\":%u,\"entries\":[",i+1,source.Loop?loopStart/16*9:0,rotation,1-step*.01,unsigned(encoded.size()));
        for(unsigned n=0;n<entries.size();++n)std::printf("%s%d",n?",":"",entries[n]);
        std::printf("]}");
    }
    std::printf("]\n");
}
