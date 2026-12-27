// Actual SPC700/S-DSP execution with recorded SNES host port writes.
// Uses the pinned LGPL Game_Music_Emu core; no tracker synthesis in this tool.
#include "Snes_Spc.h"
#include "Spc_Filter.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <cstdint>

struct Event { uint64_t half_cycle; unsigned port,value; };
static void fail(const char* message) { std::fprintf(stderr,"%s\n",message);std::exit(1); }
static void le16(FILE* f,unsigned n) { std::fputc(n&255,f);std::fputc((n>>8)&255,f); }
static void le32(FILE* f,unsigned n) { le16(f,n);le16(f,n>>16); }

int main(int argc,char** argv) {
    if(argc!=5)fail("Usage: spc-host-render input.spc host-ports.csv output.wav seconds");
    const double seconds=std::strtod(argv[4],nullptr);
    if(seconds<=0 || seconds>3600)fail("Invalid capture duration");
    FILE* f=std::fopen(argv[1],"rb");if(!f)fail("Cannot open SPC snapshot");
    std::fseek(f,0,SEEK_END);long size=std::ftell(f);std::rewind(f);
    if(size<Snes_Spc::spc_min_file_size || size>100000)fail("Invalid SPC size");
    std::vector<unsigned char> raw(size);
    if(std::fread(raw.data(),1,size,f)!=(size_t)size)fail("Incomplete SPC read");std::fclose(f);
    f=std::fopen(argv[2],"r");if(!f)fail("Cannot open host port trace");
    char line[256];if(!std::fgets(line,sizeof line,f) || std::strcmp(line,"half_cycle,port,value\n"))fail("Invalid port trace header");
    std::vector<Event> events;
    while(std::fgets(line,sizeof line,f)) {
        unsigned long long time;unsigned port,value;char extra;
        if(std::sscanf(line,"%llu,%u,%u %c",&time,&port,&value,&extra)!=3 || port>3 || value>255)fail("Invalid port trace row");
        if(!events.empty() && time<events.back().half_cycle)fail("Nonmonotonic port trace");
        events.push_back({time,port,value});
    }
    std::fclose(f);if(events.empty())fail("Empty host trace");
    Snes_Spc spc;if(spc.init())fail("SPC initialization failed");
    if(spc.load_spc(raw.data(),(long)raw.size()))fail("SPC snapshot load failed");
    // Find the engine's ready marker at native sample precision. This excludes
    // IPL upload and aligns the trace to the same reusable SPC entry point.
    short boot[2];unsigned boot_frames=0;
    while(spc.read_port(0,3)!=1) {
        if(++boot_frames>5*32000)fail("SPC ready marker timeout");
        if(spc.play(2,boot))fail("SPC error before ready");
    }
    SPC_Filter filter;filter.clear();
    const uint64_t frames=(uint64_t)(seconds*32000+0.5);
    if(events.back().half_cycle/64>frames)fail("Trace extends beyond capture duration");
    std::vector<short> samples((size_t)frames*2);
    uint64_t cursor=0;unsigned commands=0,acknowledged=0,last_token=0;bool pending=false;
    auto check_ack=[&]() {
        if(pending && spc.read_port(0,0)==(int)last_token) { pending=false;++acknowledged; }
    };
    auto play_to=[&](uint64_t target) {
        while(cursor<target) {
            int count=(int)((target-cursor)>2048?2048:(target-cursor))*2;
            short* dest=samples.data()+cursor*2;
            if(spc.play(count,dest))fail("SPC execution failed during host replay");
            filter.run(dest,count);cursor+=count/2;check_ack();
        }
    };
    for(const Event& event:events) {
        // One native stereo frame is 64 Mesen half-cycles. Quantization is
        // bounded below 32 SPC clocks; preserve order of writes in one frame.
        play_to(event.half_cycle/64);
        if(event.port==0) {
            check_ack();if(pending)fail("Host published a command before preceding ACK");
            last_token=event.value;pending=true;++commands;
        }
        spc.write_port(0,event.port,event.value);
    }
    play_to(frames);check_ack();
    if(pending || acknowledged!=commands)fail("Not all recorded commands were acknowledged");
    f=std::fopen(argv[3],"wb");if(!f)fail("Cannot create WAV");
    const unsigned bytes=(unsigned)(frames*4);
    std::fputs("RIFF",f);le32(f,36+bytes);std::fputs("WAVEfmt ",f);le32(f,16);
    le16(f,1);le16(f,2);le32(f,32000);le32(f,128000);le16(f,4);le16(f,16);
    std::fputs("data",f);le32(f,bytes);
    if(std::fwrite(samples.data(),2,samples.size(),f)!=samples.size())fail("Incomplete WAV write");
    if(std::fclose(f))fail("WAV close failed");
    std::printf("{\"frames\":%llu,\"boot_frames\":%u,\"commands\":%u,\"acknowledged\":%u,\"final_token\":%u,\"final_status\":%d}\n",
        (unsigned long long)frames,boot_frames,commands,acknowledged,last_token,spc.read_port(0,1));
    return 0;
}
