// Offline, fixed-pitch percussion bus preparation. The playback/quality
// qualification is separate; encoding alone never marks a song playable.
#include "it2spc.h"
#include "gaussian.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <vector>
bool VERBOSE=false,PAGING_INPUT=false;int BANKNUM=0;
int main(int argc,char**argv) {
    if(argc!=6 && argc!=7)return 2;
    unsigned frames=std::stoul(argv[3]),rows=std::stoul(argv[4]);
    unsigned loop=std::stoul(argv[5]);
    if(!frames || frames%16 || !rows)return 2;
    std::ifstream input(argv[1],std::ios::binary);
    std::vector<float> pcm(size_t(frames)*rows);
    if(!input.read(reinterpret_cast<char*>(pcm.data()),pcm.size()*sizeof(float)))return 3;
    if(loop>=rows)return 2;
    // Continue into the known steady loop rather than imposing zero after
    // the final rendered cycle. The inverse FIR's future context must wrap.
    for(unsigned i=0;i<frames;++i)pcm.push_back(pcm[size_t(loop)*frames+i]);
    // Invert the dominant-diagonal Gaussian FIR at DSP pitch $1000.
    // Include future rows and two steady loops before cutting stream data,
    // so no artificial zero boundary is inserted between encoded rows.
    constexpr double low=370,diagonal=1305,high=374;
    constexpr double gain=(127.0/128)*(127.0/128)*(80.0/128);
    std::vector<double> x(pcm.size());double c[64],previous=0;
    for(unsigned i=0;i<64;++i){c[i]=high/(diagonal-low*previous);previous=c[i];}
    for(size_t i=0;i<x.size();++i) {
        double cp=i ? c[std::min(size_t(63),i-1)] : 0;
        x[i]=(double(pcm[i])*32768*2048/gain-(i ? low*x[i-1] : 0))/(diagonal-low*cp);
    }
    for(size_t i=x.size()-1;i>0;--i)x[i-1]-=c[std::min(size_t(63),i-1)]*x[i];
    double peak=0;for(double v:x)peak=std::max(peak,std::abs(v));
    unsigned constrained=0;double fitError=0,fitSignal=0;
    if(peak>32767.0) {
        if(argc!=7 || std::string(argv[6])!="--bounded-fit") {
            std::fprintf(stderr,"Gaussian compensation would clip: %.3f\n",peak);return 4;
        }
        // Solve the representable-waveform least-squares problem locally.
        // This changes the inverse-filter fit, not the tracker render or its
        // gain. Report the fit error separately from subsequent BRR loss.
        std::vector<std::pair<size_t,size_t>> regions;
        for(size_t i=0;i<x.size();++i)if(x[i]>32767 || x[i]<-32768) {
            size_t a=i>64 ? i-64:0,b=std::min(x.size(),i+65);
            if(!regions.empty() && a<=regions.back().second)regions.back().second=b;
            else regions.emplace_back(a,b);
            x[i]=std::max(-32768.0,std::min(32767.0,x[i]));++constrained;
        }
        auto error=[&](size_t i) {
            return ((i ? low*x[i-1]:0)+diagonal*x[i]+(i+1<x.size() ? high*x[i+1]:0))/2048-pcm[i]*32768/gain;
        };
        for(unsigned sweep=0;sweep<128;++sweep)for(auto region:regions) {
            for(size_t k=region.first;k<region.second;++k) {
                size_t i=sweep&1 ? region.first+region.second-1-k:k;
                double gradient=diagonal*error(i)+(i ? high*error(i-1):0)+(i+1<x.size() ? low*error(i+1):0);
                double curvature=diagonal*diagonal+(i ? high*high:0)+(i+1<x.size() ? low*low:0);
                x[i]=std::max(-32768.0,std::min(32767.0,x[i]-gradient*2048/curvature));
            }
        }
        for(size_t i=0;i<x.size();++i) {
            double e=error(i)*gain;fitError+=e*e;
            double y=pcm[i]*32768;fitSignal+=y*y;
        }
    }
    std::ofstream output(argv[2],std::ios::binary);
    std::vector<s16> row(frames);std::vector<u8> brr(frames/16*9);
    for(unsigned r=0;r<rows;++r) {
        for(unsigned i=0;i<frames;++i)row[i]=std::lround(x[size_t(r)*frames+i]);
        if(IT2SPC::GenerateBRR(row.data(),brr.data(),frames,0,0,4,4,1,IT2SPC::GaussianDomain::FixedPitchInverse))return 5;
        // Every row is an independent BRR predictor entry, but interpolation
        // history remains continuous in the streaming DSP voice.
        if((brr[0]&12)!=0)return 6;
        for(unsigned i=0;i<brr.size();i+=9)brr[i]&=~3;
        brr[brr.size()-9]|=3;
        output.write(reinterpret_cast<char*>(brr.data()),brr.size());
    }
    std::printf("{\"rows\":%u,\"row_brr_bytes\":%u,\"unbounded_inverse_peak\":%.6f,\"source_clip_samples\":0,\"constrained_fit_frames\":%u,\"fit_snr_db\":%.6f}\n",rows,unsigned(brr.size()),peak,constrained,fitError ? 10*std::log10(fitSignal/fitError):999.0);
    return output ? 0:7;
}
