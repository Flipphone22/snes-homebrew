# spemu.sh: a private copy of the emulator that tells how low the SA-1's stack gets in I-RAM, and where: ~/sm64sa1/st018sp
set -e; D=~/sm64sa1/mesen-sp; [ -d $D ] || cp -a ~/mesen-st018 $D; cd $D
python3 - <<'P'
f='Core/SNES/Coprocessors/SA1/Sa1Cpu.cpp'; s=open(f).read()
if 'SpLow' not in s:
    s=s.replace('#define SnesCpu Sa1Cpu\n','''#include <map>
#include <vector>
#include <algorithm>
#include <cstdio>
struct SpLow { std::map<unsigned, unsigned> At; unsigned Min = 0x7ff; unsigned char Bytes = 0;
	void See(unsigned sp, unsigned pc) { if(sp >= 0x500 && sp < 0x7c0) { auto i = At.find(pc); if(i == At.end()) At[pc] = sp; else if(sp < i->second) i->second = sp; } if(sp >= 0x500 && sp < Min) Min = sp; }
	~SpLow() { std::vector<std::pair<unsigned, unsigned>> v; for(auto& a : At) v.push_back({ a.second, a.first }); std::sort(v.begin(), v.end()); fprintf(stderr, "SP lowest %03X;", Min); for(size_t i = 0; i < v.size() && i < 14; i++) fprintf(stderr, " %03X@%06X", v[i].first, v[i].second); fprintf(stderr, "\\n"); } };
static SpLow _spLow;
#define SnesCpu Sa1Cpu
''',1)
    s=s.replace('#include "SNES/SnesCpu.Shared.h"','#define TRACK_SP\n#include "SNES/SnesCpu.Shared.h"',1); open(f,'w').write(s)
f='Core/SNES/SnesCpu.Shared.h'; s=open(f).read()
if 'TRACK_SP' not in s:
    s=s.replace('\t\t_state.SP = sp;\n\t}\n}','\t\t_state.SP = sp;\n\t}\n#ifdef TRACK_SP\n\t_spLow.See(_state.SP, _state.K << 16 | _state.PC);\n#endif\n}',1); open(f,'w').write(s)
P
rm -f Core/SNES/Coprocessors/SA1/Sa1Cpu.o; LTO=false make -j8 st018run 2>&1 | tail -3 | cut -c1-200; cp bin/st018run ~/sm64sa1/st018sp; ls -la ~/sm64sa1/st018sp
