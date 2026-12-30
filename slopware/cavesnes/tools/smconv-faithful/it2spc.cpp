#include "it2spc.h"
#include "faithful.h"
#include "optimization.h"
#include <algorithm>
#include <cstdlib>
#include <unordered_map>
#include "itloader.h"
#include "math.h"

#include <ctype.h>

#include "spc_program.h"

#define ERRORRED(STRING) "\x1B[31m" STRING "\033[0m"
#define ERRORPINK(STRING) "\x1B[35m" STRING "\033[0m"
#define ERRORBRIGHT(STRING) "\x1B[97m" STRING "\033[0m"

u8 CurrentInstrument = 0;
int patch_byte = FORK_STANDALONE_PATCH;
u8 max_instruments = 64; // changing these values breaks
u8 max_length = 200;     // everything even if the values
u8 max_patterns = 64;    // of MOD_SEQU, MOD_PTABLE_L, etc,
u8 max_samples = 64;     // in the sound driver are changed...
u16 header_size = 630;
u16 driver_base = 0x400;
u16 module_base = FORK_MODULE_BASE;
u16 sample_table_offset = 0x200;
u16 spc_ram_size = 0;
u16 totalsizem1 = 0;
u32 totalitsize = 0;
u32 totabanksize = 0;

bool ChkSfx;

// unsigned char* spc_program = (unsigned char*)spc_sm_program;
int spc_program_size = sizeof(spc_program);

extern bool VERBOSE;
extern int BANKNUM;
extern bool PAGING_INPUT;

enum
{
    SPC_RAM_SIZE = 58000,
    MODULE_BASE = FORK_MODULE_BASE
};

namespace IT2SPC
{

    /***********************************************************************************************
     *
     * Bank
     *
     ***********************************************************************************************/

    Bank::Bank(const ITLoader::Bank &bank, bool HIROM, bool CHKSFX)
    {

        HiROM = HIROM;
        ChkSfx = CHKSFX;

        for (int i = 0, n = bank.modules.size(); i < n; i++)
        {
            AddModule(*(bank.modules[i]));
        }

        for (int i = 0, n = bank.sounds.size(); i < n; i++)
        {
            AddSource(*(bank.sounds[i]));
        }

        if (VERBOSE)
        {
            printf("-----------------------------------------------------------------------\n");
            printf("  Total Modules Size: [%6i bytes]\n", totabanksize);
            printf("       Total IT Size: [%6i bytes]\n", totalitsize);
            fflush(stdout);
        }
    }

    void Bank::AddSource(const ITLoader::SampleData &src)
    {
        Sources.push_back(new Source(src));
    }

    void Bank::AddModule(const ITLoader::Module &mod)
    {

        ForkValidate(mod);
        const ForkUsage usage=ForkAnalyzeUsage(mod);
        int size = IO::FileSize(mod.Filename.c_str());

        if (VERBOSE)
        {
            printf("-----------------------------------------------------------------------\n");
            printf("Adding module, Filename: <%s>\n", mod.Filename.c_str());
            printf("             Title: <%s>\n", mod.Title);
            printf("             IT Size: [%5i bytes]\n", size);
            fflush(stdout);
        }
        totalitsize += size;

        std::vector<u16> source_list;
        std::vector<u8> directory;

        for (int i = 0; i < mod.SampleCount; i++)
        {
            //		ConversionInput::SampleData *cisd = 0;
            //		for( u32 j = 0; j < cinput.samples.size(); j++ ) {
            //			if( cinput.samples[j]->index == (i+1) ) {
            //				cisd = cinput.samples[j];
            //				break;
            //			}
            //		}
            ITLoader::SampleData input=mod.Samples[i]->Data;
            s16 silence[16]={};
            if(!usage.samples[i]) {
                std::printf("Sample %d: unreachable sample body replaced by shared silence\n",i+1);
                input.Bits16=true;input.Length=16;input.Loop=false;input.Sustain=false;
                input.BidiLoop=false;input.LoopStart=0;input.LoopEnd=16;input.Data16=silence;
            }
            Source *s = new Source(input);

            int index = AddSource(s);
            bool exists = false;

            for (u32 j = 0; j < source_list.size(); j++)
            {
                if (source_list[j] == index)
                {
                    directory.push_back(j);
                    exists = true;
                    break;
                }
            }

            if (!exists)
            {
                directory.push_back(source_list.size());
                source_list.push_back(index);
            }
        }
        std::vector<u8> right_directories(mod.SampleCount,255);
        for(int i=0;i<mod.SampleCount;++i)if(mod.Samples[i]->Stereo && usage.samples[i]) {
            if(!usage.offsets[i].empty())ForkFatal("stereo sample offsets need paired offset directories");
            ITLoader::SampleData right=mod.Samples[i]->Data;
            if(right.Bits16)right.Data16=const_cast<s16 *>(mod.Samples[i]->Right16.data());
            else right.Data8=const_cast<s8 *>(mod.Samples[i]->Right8.data());
            int index=AddSource(new Source(right)),local=-1;
            if(index==source_list[directory[i]]) {
                // Identical encoded planes retain stereo gain/pan on one
                // physical voice. Per-sample metadata distinguishes this
                // from an ordinary mono sample.
                right_directories[i]=254;
                continue;
            }
            for(unsigned j=0;j<source_list.size();++j)if(source_list[j]==index)local=j;
            if(local<0) {local=source_list.size();source_list.push_back(index);}
            if(local>=64)ForkFatal("stereo planes exceed the DSP source directory");
            right_directories[i]=local;
        }
        std::vector<std::vector<Sample::Offset> > aliases(mod.SampleCount);
        for(int i=0;i<mod.SampleCount;++i)
            if(usage.offsets[i].size()>61) ForkFatal("sample offset table exceeds the SPC indexed-address range");
        for(int i=0;i<mod.SampleCount;++i) for(int offset:usage.offsets[i]) {
            const ITLoader::SampleData &original=mod.Samples[i]->Data;
            int skip=offset*256;
            if(skip>=original.Length) { aliases[i].push_back({(u8)offset,255,0}); continue; }
            if(original.BidiLoop) ForkFatal("sample offset with a ping-pong loop needs explicit phase handling");
            ITLoader::SampleData tail=original;
            std::vector<s16> pcm16; std::vector<s8> pcm8;
            int stop=original.Loop ? original.LoopEnd : original.Length;
            if(skip>=stop) { aliases[i].push_back({(u8)offset,255,0}); continue; }
            int append=(original.Loop && skip>original.LoopStart) ? original.LoopEnd-original.LoopStart : 0;
            tail.Length=stop-skip+append;
            if(original.Bits16) {
                pcm16.assign(original.Data16+skip,original.Data16+stop);
                if(append) pcm16.insert(pcm16.end(),original.Data16+original.LoopStart,original.Data16+stop);
                tail.Data16=pcm16.data();
            } else {
                pcm8.assign(original.Data8+skip,original.Data8+stop);
                if(append) pcm8.insert(pcm8.end(),original.Data8+original.LoopStart,original.Data8+stop);
                tail.Data8=pcm8.data();
            }
            tail.LoopStart=append ? stop-skip : std::max(0,original.LoopStart-skip);
            tail.LoopEnd=tail.Length;
            Source *encoded=new Source(tail);
            double tuning=encoded->GetTuningFactor()/Sources[source_list[directory[i]]]->GetTuningFactor();
            int global=AddSource(encoded), local=-1;
            for(unsigned j=0;j<source_list.size();++j) if(source_list[j]==global) local=j;
            if(local<0) { local=source_list.size(); source_list.push_back(global); }
            if(local>=64) ForkFatal("offset aliases exceed the 64-source DSP directory");
            aliases[i].push_back({(u8)offset,(u8)local,(s16)std::floor(std::log(tuning)/std::log(2.0)*768+0.5)});
        }
        Modules.push_back(new Module(mod, source_list, directory, Sources, aliases,right_directories,usage));
    }

    int Bank::AddSource(Source *s)
    {
        for (u32 i = 0; i < Sources.size(); i++)
        {
            if (Sources[i]->Compare(*s))
            {
                delete s;
                return i;
            }
        }
        Sources.push_back(s);
        return Sources.size() - 1;
    }

    Bank::~Bank()
    {
        for (u32 i = 0; i < Modules.size(); i++)
        {
            delete Modules[i];
        }

        for (u32 i = 0; i < Sources.size(); i++)
        {
            delete Sources[i];
        }
    }

    /***********************************************************************************************
     *
     * Module
     *
     ***********************************************************************************************/

    void ValidateID(std::string &id)
    {
        for (u32 i = 0; i < id.size(); i++)
        {
            char c = id[i];
            if ((c >= 1 && c <= 47) ||
                (c >= 58 && c <= 64) ||
                (c >= 91 && c <= 96) ||
                (c >= 123))
            {
                id[i] = '_';
            }
        }
    }

    std::string Path2ID(const char *prefix, const std::string &source)
    {
        std::string s;
        s = source;

        for (u32 i = 0; i < s.size(); i++)
        {
            s[i] = toupper(s[i]);
            if (s[i] == '\\')
                s[i] = '/';
        }

        u32 a = s.find_last_of('/');
        if (a != std::string::npos)
        {
            s = s.substr(a + 1);
        }

        a = s.find_first_of('.');
        if (a != std::string::npos)
        {
            s = s.substr(0, a);
        }

        std::string res = prefix;
        res += s;

        ValidateID(res);

        return res;
    }

    Module::Module(
        const ITLoader::Module &mod,
        const std::vector<u16> &source_list,
        const std::vector<u8> &directory,
        const std::vector<Source *> &sources,
        const std::vector<std::vector<Sample::Offset> > &aliases,
        const std::vector<u8> &right_directories, const ForkUsage &usage)
    {
        id = Path2ID("MOD_", mod.Filename);
        //		id = cinput.id;

        InitialVolume = mod.GlobalVolume;
        InitialTempo = mod.InitialTempo;
        InitialSpeed = mod.InitialSpeed;
        MixingVolume=mod.MixingVolume;
        FormatVersion=std::find(right_directories.begin(),right_directories.end(),254)!=right_directories.end()?0x34:0x33;
        MutedMask=0;
        for(int c=0;c<8;++c) if(mod.ChannelPan[c]&128) MutedMask|=1<<c;
        unsigned note_mask=0;
        for(const ForkEvent &e:ForkEvents(mod)) if(e.channel<8 && e.note>=0 && e.note<120 && !(MutedMask&(1<<e.channel))) note_mask|=1<<e.channel;
        FreeVoiceMask=(u8)~note_mask;
        CompanionMask=0;
        std::fill(Companions,Companions+8,255);
        for(int c=0;c<8;++c) {
            bool stereo=false;
            for(int sample:usage.channel_samples[c])stereo|=mod.Samples[sample]->Stereo && right_directories[sample]!=254;
            if(!stereo)continue;
            int companion=-1;
            for(int v=0;v<8;++v)if(FreeVoiceMask&(1<<v)) {companion=v;break;}
            if(companion<0)ForkFatal("stereo playback exceeds eight physical voices; requires premixing or streaming");
            Companions[c]=companion;CompanionMask|=1<<companion;FreeVoiceMask&=~(1<<companion);
            std::printf("Stereo voice: logical %d uses DSP voices %d and %d\n",c+1,c,companion);
        }
        std::printf("Physical voice survey: free mask 0x%02X; companion mask 0x%02X\n",FreeVoiceMask,CompanionMask);

        SourceList = source_list;

        for (int i = 0; i < 8; i++)
            InitialChannelVolume[i] = mod.ChannelVolume[i];

        for (int i = 0; i < 8; i++)
            InitialChannelPanning[i] = mod.ChannelPan[i]&127;

        ParseSMOptions(mod);
        for(int c=0;c<8;++c)if(Companions[c]!=255 && (EchoEnable&(1<<c)))EchoEnable|=1<<Companions[c];

        //		EchoVolumeL = cinput.EVL;
        //		EchoVolumeR = cinput.EVR;
        //		EchoDelay = cinput.EDL;
        //		EchoFeedback = cinput.EFB;

        //		for( int i = 0; i < 8; i++ ) {
        //			EchoFIR[i] =  cinput.COEF[i];
        //		}

        //		EchoEnable = cinput.EON;

        for (int i = 0; i < max_length; i++)
            Sequence[i] = i < mod.Length ? mod.Orders[i] : 255;

        //printf("mod.PatternCount %d\n",mod.PatternCount);fflush(stdout);
        for (int i = 0; i < mod.PatternCount; i++)
        {
            //printf("Patterns.push_back 2 %d %08x\n",i,*(mod.Patterns[i]));fflush(stdout);
            Patterns.push_back(new Pattern(*(mod.Patterns[i])));
        }
        Pattern::PackShared(Patterns);

        for (int i = 0; i < mod.InstrumentCount; i++)
        {
            Instruments.push_back(new Instrument(*(mod.Instruments[i])));
        }

        for (int i = 0; i < mod.SampleCount; i++)
        {
            Samples.push_back(
                new Sample(
                    *(mod.Samples[i]),
                    directory[i],
                    sources[source_list[directory[i]]]->GetTuningFactor(),right_directories[i]));
            Samples.back()->Offsets=aliases[i];
        }

        unsigned pattern_bytes=0, instrument_bytes=0, sample_bytes=0, source_bytes=0;
        for(Pattern *p:Patterns) pattern_bytes+=p->GetExportSize();
        for(Instrument *p:Instruments) instrument_bytes+=p->GetExportSize();
        for(Sample *p:Samples) sample_bytes+=10+p->Offsets.size()*4;
        for(unsigned index:source_list) source_bytes+=(sources[index]->GetDataLength()+1)&~1u;
        unsigned echo_bytes=std::max(256u,unsigned(EchoDelay)*2048u);
        totalsize=((630+pattern_bytes+instrument_bytes+sample_bytes+1)&~1u)+source_bytes;
        int free_bytes=0xff00-FORK_MODULE_BASE-echo_bytes-int(totalsize);
        std::printf("SPC budget: module=%u sources=%u echo=%u stream=0 free=%d bytes\n",
                    totalsize-source_bytes,source_bytes,echo_bytes,free_bytes);
        if(free_bytes<0) {
            if(!PAGING_INPUT || FORK_MODULE_BASE+totalsize>0xffc0)
                ForkFatal("module, samples and echo overlap; bank not emitted");
            std::printf("UNPLAYABLE PAGING INPUT: echo overlaps %d bytes; adapt and rebudget before execution\n",-free_bytes);
        }
        totabanksize+=totalsize;
    }

    static int SearchForSNESMODtag(const char *message)
    {

        const char *test = "[[SNESMOD]]";
        int matches = 0;

        for (int i = 0; message[i]; i++)
        {
            if (message[i] == test[matches])
                matches++;
            else
                matches = 0;
            if (matches == 11)
                return i - 10;
        }
        return -1;
    }

    static int SeekNextLine(const char *text, int offset)
    {
        while (text[offset] != 0 &&
               text[offset] != '\n' &&
               text[offset] != '\r')

            offset++;

        while (text[offset] == '\n' || text[offset] == '\r')
            offset++;

        return offset;
    }

    static bool is_whitespace(char c)
    {
        return c == ' ' || c == '\t';
    }

    static bool not_term(char c)
    {
        return c != 0 && c != '\r' && c != '\n';
    }

    static int minmax(int value, int min, int max)
    {
        value = value < min ? min : value;
        return value > max ? max : value;
    }

    void Module::ParseSMOption(const char *text)
    {
        std::vector<std::string> args;
        if (!text)
            return;
        if (!text[0])
            return;

        int offs = 0;

        // skip whitespace
        while (is_whitespace(text[offs]))
        {
            offs++;
        }

        while (not_term(text[offs]))
        { //!= 0 && text[offs] != '\r' && text[offs] != '\n' ) {
            int len;
            for (len = 0; not_term(text[offs + len]); len++)
            {
                if (is_whitespace(text[offs + len]))
                {
                    break;
                }
            }
            if (len == 0)
            {
                offs++;
            }
            else
            {
                args.push_back("");
                args[args.size() - 1].assign(text + offs, len);
                offs += len;
            }

            // skip whitespace
            while (is_whitespace(text[offs]))
            {
                offs++;
            }
        }

        if (args.empty())
        {
            // no args?
            return;
        }

        // args is filled with arguments
        // determine command type

        for (u32 i = 0; i < args[0].size(); i++)
        {
            if (args[0].at(i) >= 'A' && args[0].at(i) <= 'Z')
            {
                args[0].at(i) += 'a' - 'A';
            }
        }

#define TESTCMD(cmd) if (args[0] == cmd)

        TESTCMD("edl")
        {
            if (args.size() < 2)
            {
                return;
            }
            EchoDelay = minmax(atoi(args[1].c_str()), 0, 15);
        }
        else TESTCMD("efb")
        {
            if (args.size() < 2)
            {
                return;
            }
            EchoFeedback = minmax(atoi(args[1].c_str()), -128, 127);
        }
        else TESTCMD("evol")
        {
            if (args.size() < 2)
            {
                return;
            }
            else if (args.size() < 3)
            {
                EchoVolumeL = minmax(atoi(args[1].c_str()), -128, 127);
                EchoVolumeR = EchoVolumeL;
            }
            else
            {
                EchoVolumeL = minmax(atoi(args[1].c_str()), -128, 127);
                EchoVolumeR = minmax(atoi(args[2].c_str()), -128, 127);
            }
        }
        else TESTCMD("efir")
        {
            for (u32 i = 0; i < 8; i++)
            {
                if (args.size() <= (1 + i))
                {
                    return;
                }
                EchoFIR[i] = minmax(atoi(args[1 + i].c_str()), -128, 127);
            }
        }
        else TESTCMD("eon")
        {
            for (u32 i = 1; i < args.size(); i++)
            {
                int c = atoi(args[i].c_str());
                if (c >= 1 && c <= 8)
                {
                    EchoEnable |= (1 << (c - 1));
                }
            }
        }
    }

    void Module::ParseSMOptions(const ITLoader::Module &mod)
    {
        EchoVolumeL = 0;
        EchoVolumeR = 0;
        EchoDelay = 0;
        EchoFeedback = 0;
        EchoFIR[0] = 127;
        for (int i = 1; i < 8; i++)
            EchoFIR[i] = 0;

        EchoEnable = 0;

        if (mod.Message)
        {
            int offset = SearchForSNESMODtag(mod.Message);
            if (offset != -1)
            {

                offset = SeekNextLine(mod.Message, offset);
                while (mod.Message[offset] != 0)
                {
                    ParseSMOption(mod.Message + offset);
                    offset = SeekNextLine(mod.Message, offset);
                }
            }
        }
    }

    Module::~Module()
    {
        for (u32 i = 0; i < Patterns.size(); i++)
            delete Patterns[i];

        for (u32 i = 0; i < Instruments.size(); i++)
            delete Instruments[i];

        for (u32 i = 0; i < Samples.size(); i++)
            delete Samples[i];
    }

    /***********************************************************************************************
     *
     * Pattern
     *
     ***********************************************************************************************/

    Pattern::Pattern(ITLoader::Pattern &source)
    {
        Rows = (u8)(source.Rows - 1);

        int row;
        u8 *read = source.Data;

        if (source.DataLength != 0)
        {

            std::vector<u8> row_buffer[8];

            u8 spc_hints;
            u8 data_bits;
            u8 p_maskvar[8] = {};
            int previous[8][4]={};
            bool initialized[8][4]={};

            spc_hints = 0;
            data_bits = 0;

            for (row = 0; row < source.Rows;)
            {
                u8 chvar = *read++;

                if (chvar == 0)
                {
                    Data.push_back(data_bits);

                    for(int c=0;c<8;++c) {
                        for(u8 b:row_buffer[c]) Data.push_back(b);
                        row_buffer[c].clear();
                    }

                    data_bits = 0;
                    spc_hints = 0;
                    row++;
                    continue;
                }

                int channel = (chvar - 1) & 63;
                data_bits |= 1 << channel;
                if (channel>7) {
                    printf ("%s: " ERRORRED("error") ": More than 8 channels. Found channel %i\n", ERRORBRIGHT("smconv"),channel+1);
                    ForkFatal("channel outside DSP voice range");
                }

                u8 maskvar;
                if (chvar & 128)
                {
                    maskvar = *read++; 
                    maskvar = ((maskvar >> 4) | (maskvar << 4)) & 0xFF;
                    maskvar |= maskvar >> 4;
                    p_maskvar[channel] = maskvar;
                }
                else
                {
                    maskvar = p_maskvar[channel];
                }

                unsigned mask_at=row_buffer[channel].size();
                row_buffer[channel].push_back(maskvar);

                if (maskvar & 16) 
                { // note
                    int value=*read++;
                    if(initialized[channel][0] && previous[channel][0]==value)maskvar&=~16;
                    else row_buffer[channel].push_back(value);
                    previous[channel][0]=value;initialized[channel][0]=true;
                }
                if (maskvar & 32)
                { // instr
                    int value=*read++;
                    if(initialized[channel][1] && previous[channel][1]==value)maskvar&=~32;
                    else row_buffer[channel].push_back(value);
                    previous[channel][1]=value;initialized[channel][1]=true;
                }
                if (maskvar & 64)
                { // vcmd
                    int value=*read++;
                    if(initialized[channel][2] && previous[channel][2]==value)maskvar&=~64;
                    else row_buffer[channel].push_back(value);
                    previous[channel][2]=value;initialized[channel][2]=true;
                }

                u8 cmd, param;
                if (maskvar & 128)
                { // cmd+param
                    cmd=*read++;param=*read++;
                    int value=cmd+256*param;
                    if(initialized[channel][3] && previous[channel][3]==value)maskvar&=~128;
                    else {row_buffer[channel].push_back(cmd);row_buffer[channel].push_back(param);}
                    previous[channel][3]=value;initialized[channel][3]=true;
                }
                row_buffer[channel][mask_at]=maskvar;

                if ((maskvar & 1))
                {
                    spc_hints |= 1 << channel;
                    if (maskvar & 128)
                    {
                        if ((cmd == 7) || (cmd == 19 && (param & 0xF0) == 0xD0))
                        {
                            // glissando or note delay:
                            // cancel hint
                            spc_hints &= ~(1 << channel);
                        }
                    }
                }
            }
        }
        else
        {
            // empty pattern
            for (int i = 0; i < source.Rows; i++)
            {
                Data.push_back(0);
            }
        }
    }

    Pattern::~Pattern()
    {
    }

    // References point only into literal bytes already stored in the module.
    // No history ring, recursive references or playback-order dependency.
    void Pattern::PackShared(std::vector<Pattern *> &patterns)
    {
        struct Location { unsigned pattern, offset, available; };
        std::unordered_map<unsigned,std::vector<Location> > dictionary;
        unsigned raw_bytes=0,packed_bytes=0;
        auto key=[](const std::vector<u8> &data,unsigned at) {
            return unsigned(data[at]) | (unsigned(data[at+1])<<8) |
                   (unsigned(data[at+2])<<16) | (unsigned(data[at+3])<<24);
        };
        for(unsigned pi=0;pi<patterns.size();++pi) {
            Pattern &p=*patterns[pi];
            p.Packed.clear();p.References.clear();
            unsigned at=0,literal_start=0,literal_length=0;
            auto flush=[&]() {
                if(!literal_length)return;
                p.Packed.push_back(literal_length-1);
                unsigned offset=p.Packed.size();
                p.Packed.insert(p.Packed.end(),p.Data.begin()+literal_start,p.Data.begin()+literal_start+literal_length);
                for(unsigned i=0;i+4<=literal_length;++i)
                    dictionary[key(p.Packed,offset+i)].push_back({pi,offset+i,literal_length-i});
                literal_length=0;
            };
            while(at<p.Data.size()) {
                unsigned best=0;Location location={0,0,0};
                if(at+4<=p.Data.size()) {
                    auto found=dictionary.find(key(p.Data,at));
                    if(found!=dictionary.end())for(const Location &candidate:found->second) {
                        unsigned count=0,limit=std::min(131u,std::min(candidate.available,unsigned(p.Data.size()-at)));
                        const auto &source=patterns[candidate.pattern]->Packed;
                        while(count<limit && p.Data[at+count]==source[candidate.offset+count])++count;
                        if(count>best) {best=count;location=candidate;}
                    }
                }
                if(best>=6) {
                    flush();p.Packed.push_back(0x80|(best-4));
                    p.References.push_back({unsigned(p.Packed.size()),location.pattern,location.offset});
                    p.Packed.push_back(0);p.Packed.push_back(0);at+=best;
                } else {
                    if(!literal_length)literal_start=at;
                    ++literal_length;++at;
                    if(literal_length==128)flush();
                }
            }
            flush();raw_bytes+=p.Data.size();packed_bytes+=p.Packed.size();
        }
        std::printf("Pattern dictionary: raw=%u packed=%u bytes; no history buffer\n",raw_bytes,packed_bytes);
    }

    /***********************************************************************************************
     *
     * Instrument
     *
     ***********************************************************************************************/

    Instrument::Instrument(const ITLoader::Instrument &source)
    {
        Fadeout = std::min(65535u,unsigned(source.Fadeout)*32u);
        SampleIndex = source.Notemap[60].Sample - 1;
        GlobalVolume = source.GlobalVolume;
        SetPan = source.DefaultPan;

        // Run-length encode the complete instrument keyboard map, including holes
        // and transposition. No assumption that every key uses middle-C's sample.
        int first=0;
        while(first<120) {
            int delta=int(source.Notemap[first].Note)-first;
            int sample=source.Notemap[first].Sample;
            int last=first;
            while(last+1<120 && int(source.Notemap[last+1].Note)-(last+1)==delta && source.Notemap[last+1].Sample==sample) ++last;
            Keymap.push_back(last); Keymap.push_back((u8)delta); Keymap.push_back(sample ? sample-1 : 255);
            first=last+1;
        }
        const ITLoader::Envelope &e=*source.VolumeEnvelope;
        EnvelopeLength=e.Enabled ? e.Length*8 : 0;
        EnvelopeData=nullptr;
        if(EnvelopeLength) {
            EnvelopeSustain=e.Sustain ? e.SustainStart*8 : 255;
            EnvelopeLoopStart=e.Loop ? e.LoopStart*8 : 255;
            EnvelopeLoopEnd=e.Loop ? e.LoopEnd*8 : 255;
            EnvelopeData=new EnvelopeNode[e.Length];
            for(int i=0;i<e.Length;++i) {
                EnvelopeNode &node=EnvelopeData[i];
                node.y=e.Nodes[i].y;node.duration=0;node.delta=0;node.remainder=0;node.direction=0;
                if(i+1<e.Length) {
                    int duration=int(e.Nodes[i+1].x)-int(e.Nodes[i].x);
                    if(duration<1 || duration>65535) ForkFatal("volume envelope nodes must have increasing 16-bit ticks");
                    int change=int(e.Nodes[i+1].y)-int(e.Nodes[i].y);
                    unsigned magnitude=std::abs(change)*256u;
                    node.duration=duration;node.direction=change<0;
                    node.delta=(magnitude/duration)*(change<0 ? -1 : 1);
                    node.remainder=magnitude%duration;
                }
            }
        }
    }

    Instrument::~Instrument()
    {
        if (EnvelopeData)
            delete[] EnvelopeData;
    }

    /***********************************************************************************************
     *
     * Sample
     *
     ***********************************************************************************************/

    Sample::Sample(const ITLoader::Sample &source, int directory, double tuning, int right)
    {
        DefaultVolume = source.DefaultVolume;
        GlobalVolume = source.GlobalVolume;
        SetPan = source.DefaultPanning ^ 128;

        double a = ((double)source.Data.C5Speed * tuning);
        PitchBase = (int)floor(log(a / 8363.0) / log(2.0) * 768.0 + 0.5);

        DirectoryIndex = directory;
        RightDirectory=right;
        C5Base=(u16)(s16)floor(log((double)source.Data.C5Speed/8363.0)/log(2.0)*768.0+0.5);
    }

    /***********************************************************************************************
     *
     * Source
     *
     ***********************************************************************************************/

    bool Source::Compare(const Source &test) const
    {
        if(TuningFactor!=test.TuningFactor) return false;
        if (Length != test.Length)
            return false;
        if (Loop != test.Loop)
            return false;
        for (int i = 0; i < Length; i++)
        {
            if (Data[i] != test.Data[i])
            {
                return false;
            }
        }
        return true;
    }

    /***********************************************************************************************
     *
     * Export
     *
     ***********************************************************************************************/

    void Bank::MakeSPC(const char *spcfile) const
    {
        std::string nstr;

        IO::File file(spcfile, IO::MODE_WRITE);

        //		for( u32 i = 0; i < Modules.size(); i++ ) {
        //			nstr = output;
        //			char tnumber[64];
        //			sprintf( tnumber, "%i", i );
        //			nstr += tnumber;
        //			nstr += ".spc";
        // open file
        //	IO::File file( nstr.c_str(), IO::MODE_WRITE );

        file.WriteAscii("SNES-SPC700 Sound File Data v0.30");
        file.Write8(26); // 26,26
        file.Write8(26);
        file.Write8(26); // header contins id666 tag
        file.Write8(30); // version minor

        // SPC700 registers
        file.Write16(driver_base);
        file.Write8(0);    // A
        file.Write8(0);    // X
        file.Write8(0);    // Y
        file.Write8(0);    // PSW
        file.Write8(0xEF); // SP
        file.Write16(0);   // reserved

        // ID666 tag
        file.WriteAsciiF("<INSERT SONG TITLE>", 32);
        file.WriteAsciiF("<INSERT GAME TITLE>", 32);
        file.WriteAsciiF("NAME OF DUMPER", 16);
        file.WriteAsciiF("comments...", 32);
        file.WriteAsciiF("", 11);
        file.WriteAsciiF("180", 3);
        file.WriteAsciiF("5000", 5);
        file.WriteAsciiF("<INSERT SONG ARTIST>", 32);
        file.Write8(0);
        file.Write8('0');
        file.ZeroFill(45); // reserved

        //-------------------------------------------------------
        // SPC memory
        //-------------------------------------------------------

        // zero fill up to program block
        file.ZeroFill(driver_base);

        int SampleTableOffset = file.Tell() - sample_table_offset;

        // write spc program
        for (int i = 0; i < spc_program_size; i++)
        {
            if (i == patch_byte || i == patch_byte + 1) // PATCH
                file.Write8(0);
            else
                file.Write8(spc_program[i]);
        }

        // zero fill up to module base
        file.ZeroFill((module_base - driver_base - spc_program_size));

        int StartOfModule = file.Tell();

        Modules[0]->Export(file, false);

        u16 source_table[2 * max_samples] = {};

        //!!TODO export sample list and create sample table!
        for (u32 i = 0; i < Modules[0]->SourceList.size(); i++)
        {
            source_table[i * 2 + 0] = file.Tell() - StartOfModule + MODULE_BASE;
            source_table[i * 2 + 1] = source_table[i * 2] + Sources[Modules[0]->SourceList[i]]->GetLoopPoint();
            Sources[Modules[0]->SourceList[i]]->Export(file, true);
        }

        int EndOfData = file.Tell();
        file.Seek(SampleTableOffset);
        for (int i = 0; i < 128; i++)
            file.Write16(source_table[i]);

        file.Seek(EndOfData);

        file.ZeroFill(65792 - EndOfData);
        // file.ZeroFill( 65536 - (EndOfData - StartOfModule-MODULE_BASE) );

        // DSP registers
        for (int i = 0; i < 128; i++)
            file.Write8(0);

        // unused/ipl rom
        for (int i = 0; i < 128; i++)
            file.Write8(0);

        // file.WriteAsciiF
        file.Close();
    }

    void Bank::Export(const char *output) const
    {
        std::string bin_output = output;
        bin_output += ".bnk";
        IO::File file(bin_output.c_str(), IO::MODE_WRITE);

        file.Write16(Sources.size());
        file.Write16(Modules.size());

        // reserve space for tables
        for (u32 i = 0; i < 3 * 128; i++)
            file.Write8(0xAA);

        for (u32 i = 0; i < Sources.size() * 3; i++)
        {
            file.Write8(0xAA);
        }

        std::vector<u32> module_ptr;
        std::vector<u32> source_ptr;

        for (u32 i = 0; i < Modules.size(); i++)
        {
            module_ptr.push_back(file.Tell());
            Modules[i]->Export(file, true);
        }

        for (u32 i = 0; i < Sources.size(); i++)
        {
            source_ptr.push_back(file.Tell());
            Sources[i]->Export(file, false);
        }

        // export module pointers
        file.Seek(4);
        for (u32 i = 0; i < 128; i++)
        {
            int addr, bank;
            if (i < Modules.size())
            {
                if (HiROM)
                { // 64k banks
                    addr = module_ptr[i] & 65535;
                    bank = module_ptr[i] >> 16;
                }
                else
                { // 32k banks
                    addr = 0x8000 + (module_ptr[i] & 32767);
                    bank = module_ptr[i] >> 15;
                }
            }
            else
            {
                bank = addr = 0;
            }
            file.Write16(addr);
            file.Write8(bank);
        }

        // export source pointers
        for (u32 i = 0; i < Sources.size(); i++)
        {
            int addr, bank;
            if (HiROM)
            { // 64k banks
                addr = source_ptr[i] & 65535;
                bank = source_ptr[i] >> 16;
            }
            else
            { // 32k banks
                addr = 0x8000 + (source_ptr[i] & 32767);
                bank = source_ptr[i] >> 15;
            }
            file.Write16(addr);
            file.Write8(bank);
        }

        file.Close();

        std::string asm_out = output;
        asm_out += ".asm";
        ExportASM(bin_output.c_str(), asm_out.c_str());

        std::string inc_out = output;
        inc_out += ".h";
        ExportINC(inc_out.c_str());
    }

    void Bank::ExportINC(const char *output) const
    {
        FILE *f = fopen(output, "w");

        fprintf(f,
                "// snesmod soundbank definitions\n\n"
                "#ifndef __SOUNDBANK_DEFINITIONS__\n"
                "#define __SOUNDBANK_DEFINITIONS__\n\n");
        //".import __SOUNDBANK__\n\n");

        for (u32 i = 0; i < Modules.size(); i++)
        {
            if (!Modules[i]->id.empty())
            {
                fprintf(f, "#define %-32s	%i\n", Modules[i]->id.c_str(), i);
                fprintf(f, "#define %-32s	%i\n", std::string(Modules[i]->id + "_SIZE").c_str(), Modules[i]->totalsize);
            }
        }
        fprintf(f, "\n");

        for (u32 i = 0; i < Sources.size(); i++)
        {
            if (!Sources[i]->id.empty())
            {
                fprintf(f, "#define %-32s	%i\n", Sources[i]->id.c_str(), i);
            }
        }
        fprintf(f, "\n#endif // __SOUNDBANK_DEFINITIONS__\n");
        fclose(f);
    }

    void Bank::ExportASM(const char *inputfile, const char *outputfile) const
    {
        FILE *f = fopen(outputfile, "w");

        int size = IO::FileSize(inputfile);

        fprintf(f,
                ";************************************************\n"
                "; snesmod soundbank data                        *\n"
                "; total size: %10i bytes                  *\n"
                ";************************************************\n"
                "\n"
                ".include \"hdr.asm\"\n"
                "\n",
                size);

        int banksize;
        
        if (HiROM)
            banksize = 65536;
        else
            banksize = 32768;

        if (size <= banksize)
        {
            fprintf(f,
                    ".BANK %i\n"
                    ".SECTION \"SOUNDBANK\" ; need dedicated bank(s)\n\n"
                    "SOUNDBANK__:\n",
                    BANKNUM);

            std::string foo = inputfile;

            for (u32 i = 0; i < foo.size(); i++)
            {
                if (foo[i] == '\\')
                    foo[i] = '/';
            }

            // commented by RetroAntho (20210123) : it avoid to use specific directory to generate sources
            // unsigned int ffo = foo.find_last_of( '/' );
            // if( ffo != std::string::npos )
            // foo = foo.substr( ffo + 1 );

            fprintf(f, ".incbin \"%s\"\n", foo.c_str());

            fprintf(f, ".ENDS\n");
        }
        else
        {
            u32 lastbank = size / banksize;
            for (u32 j = 0; j <= lastbank; j++)
            {
                fprintf(f,
                        ".BANK %i\n"
                        ".SECTION \"SOUNDBANK%i\" ; need dedicated bank(s)\n\n"
                        "SOUNDBANK__%i:\n",
                        BANKNUM + j, j, j);

                std::string foo = inputfile;

                for (u32 i = 0; i < foo.size(); i++)
                {
                    if (foo[i] == '\\')
                        foo[i] = '/';
                }

                // commented by RetroAntho (20210123) : it avoid to use specific directory to generate sources
                // unsigned  int ffo = foo.find_last_of( '/' );
                // if( ffo != std::string::npos )
                // foo = foo.substr( ffo + 1 );

                if (HiROM) {
                    if (j == 0)
                        fprintf(f, ".incbin \"%s\" read $10000\n", foo.c_str());
                    else if (j == lastbank)
                        fprintf(f, ".incbin \"%s\" skip $%x\n", foo.c_str(), j * 0x10000);
                    else
                        fprintf(f, ".incbin \"%s\" skip $%x read $10000\n", foo.c_str(), j * 0x10000);
                }
                else {
                    if (j == 0)
                        fprintf(f, ".incbin \"%s\" read $8000\n", foo.c_str());
                    else if (j == lastbank)
                        fprintf(f, ".incbin \"%s\" skip $%x\n", foo.c_str(), j * 0x8000);
                    else
                        fprintf(f, ".incbin \"%s\" skip $%x read $8000\n", foo.c_str(), j * 0x8000);
                }

                fprintf(f, ".ENDS\n\n");
            }
        }

        /*
                IO::File fin( inputfile, IO::MODE_READ );

                const int blocklen = 32;

                int block_idx=0;
                int read=0;
                while( read < size ) {
                    fprintf( f, "\t.byte " );
                    for( block_idx = 0; block_idx < blocklen; block_idx++ ) {
                        bool last = read+block_idx == size-1;
                        fprintf( f, "$%02x%s", fin.Read8(), (block_idx == blocklen-1 || last) ? "" : ", " );
                        if( last ) break;
                    }
                    fprintf( f, "\n" );
                    read += blocklen;
                }

                fclose(f) ;
                */
    }

    void Source::Export(IO::File &file, bool spc_direct) const
    {

        if (!spc_direct)
        {
            file.Write16(Length);
            file.Write16(Loop);
        }

        for (int i = 0; i < Length; i++)
        {
            file.Write8(Data[i]);
        }

        if (!spc_direct)
        {
            if (Length & 1)
                file.Write8(0); // align by 2
        }
    }

    void Module::Export(IO::File &file, bool write_header) const
    {

        int HeaderStart = file.Tell();

        if (write_header)
        {

            file.Write16(0xaaaa); // reserve for module size
            file.Write16(SourceList.size());

            for (u32 i = 0; i < SourceList.size(); i++)
            {
                file.Write16(SourceList[i]);
            }
        }

        int ModuleStart = file.Tell();

        file.Write8(InitialVolume);
        file.Write8(InitialTempo);
        file.Write8(InitialSpeed);

        for (int i = 0; i < 8; i++)
            file.Write8(InitialChannelVolume[i]);

        for (int i = 0; i < 8; i++)
            file.Write8(InitialChannelPanning[i]);

        file.Write8(EchoVolumeL);
        file.Write8(EchoVolumeR);
        file.Write8(EchoDelay);
        file.Write8(EchoFeedback);

        for (int i = 0; i < 8; i++)
            file.Write8(EchoFIR[i]);

        file.Write8(EchoEnable);

        for (int i = 0; i < max_length; i++)
            file.Write8(Sequence[i]);

        std::vector<u16> pattern_ptr;
        std::vector<u16> instrument_ptr;
        std::vector<u16> sample_ptr;

        u32 start_of_tables = file.Tell();

        // reserve space for pointers
        for (int i = 0; i < (max_patterns + max_instruments + max_samples); i++)
        {
            file.Write16(0xBAAA);
        }

        file.Write8(MixingVolume);
        file.Write8(0x43); file.Write8(FormatVersion);
        file.Write8(MutedMask); file.Write8(FreeVoiceMask);
        file.Write8(CompanionMask);
        for(u8 companion:Companions)file.Write8(companion);
        unsigned pattern_cursor=file.Tell()-ModuleStart;
        for(Pattern *pattern:Patterns) {
            pattern_ptr.push_back(pattern_cursor);
            pattern_cursor+=pattern->GetExportSize();
        }
        for (u32 i = 0; i < Patterns.size(); i++)
        {
            u32 ptr = file.Tell() - ModuleStart;

            if (ptr > SPC_RAM_SIZE)
                ForkFatal("module pointer exceeds the SPC address space");

            Patterns[i]->Export(file,pattern_ptr);
        }

        for (u32 i = 0; i < Instruments.size(); i++)
        {
            u32 ptr = file.Tell() - ModuleStart;

            if (ptr > SPC_RAM_SIZE)
                ForkFatal("module pointer exceeds the SPC address space");

            instrument_ptr.push_back((u16)ptr);
            Instruments[i]->Export(file);
        }

        for (u32 i = 0; i < Samples.size(); i++)
        {
            u32 ptr = file.Tell() - ModuleStart;

            if (ptr > SPC_RAM_SIZE)
                ForkFatal("module pointer exceeds the SPC address space");

            sample_ptr.push_back((u16)ptr);
            Samples[i]->Export(file);
        }

        u32 end_of_mod = file.Tell();

        if (write_header)
        {
            file.Seek(HeaderStart);
            file.Write16((end_of_mod - ModuleStart + 1) >> 1);
        }

        file.Seek(start_of_tables);

        for (u32 i = 0; i < max_patterns; i++)
            file.Write8(i < Patterns.size() ? ((pattern_ptr[i] + MODULE_BASE) & 0xFF) : 0xFF);
        for (u32 i = 0; i < max_patterns; i++)
            file.Write8(i < Patterns.size() ? ((pattern_ptr[i] + MODULE_BASE) >> 8) : 0xFF);

        for (u32 i = 0; i < max_instruments; i++)
            file.Write8(i < Instruments.size() ? ((instrument_ptr[i] + MODULE_BASE) & 0xFF) : 0xFF);
        for (u32 i = 0; i < max_instruments; i++)
            file.Write8(i < Instruments.size() ? ((instrument_ptr[i] + MODULE_BASE) >> 8) : 0xFF);

        for (u32 i = 0; i < max_samples; i++)
            file.Write8(i < Samples.size() ? ((sample_ptr[i] + MODULE_BASE) & 0xFF) : 0xFF);
        for (u32 i = 0; i < max_samples; i++)
            file.Write8(i < Samples.size() ? ((sample_ptr[i] + MODULE_BASE) >> 8) : 0xFF);

        file.Seek(end_of_mod);

        if (write_header)
        {
            if (file.Tell() & 1)
                file.Write8(0); // align by 2
        }
    }

    void Pattern::Export(IO::File &file, const std::vector<u16> &addresses) const
    {
        file.Write8(Rows);
        auto data=Packed;
        for(const Reference &r:References) {
            unsigned address=MODULE_BASE+addresses[r.pattern]+1+r.offset;
            if(address>65535)ForkFatal("pattern dictionary reference outside SPC RAM");
            data[r.at]=address&255;data[r.at+1]=address>>8;
        }
        for (u32 i = 0; i < data.size(); i++)
        {
            file.Write8(data[i]);
        }
    }

    void Instrument::Export(IO::File &file) const
    {
        file.Write16(Fadeout);
        file.Write8(SampleIndex);
        file.Write8(GlobalVolume);
        file.Write8(SetPan);
        file.Write16(8+(EnvelopeLength ? 3+EnvelopeLength : 0));
        file.Write8(EnvelopeLength);
        if (EnvelopeLength)
        {
            file.Write8(EnvelopeSustain);
            file.Write8(EnvelopeLoopStart);
            file.Write8(EnvelopeLoopEnd);
            for (int i = 0; i < EnvelopeLength / 8; i++)
            {
                file.Write8(EnvelopeData[i].y);
                file.Write16(EnvelopeData[i].duration);
                file.Write16(EnvelopeData[i].delta);
                file.Write16(EnvelopeData[i].remainder);
                file.Write8(EnvelopeData[i].direction);
            }
        }
        for(u8 b:Keymap) file.Write8(b);
    }

    void Sample::Export(IO::File &file) const
    {
        file.Write8(DefaultVolume);
        file.Write8(GlobalVolume);
        file.Write16(PitchBase);
        file.Write8(DirectoryIndex);
        file.Write8(SetPan);
        file.Write16(C5Base);
        file.Write8(RightDirectory);
        file.Write8(Offsets.size());
        for(const Offset &o:Offsets) { file.Write8(o.offset); file.Write8(o.directory); file.Write16(o.adjustment); }
    }
}
