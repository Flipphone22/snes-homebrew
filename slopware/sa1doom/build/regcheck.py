# adds REGW=file to ~/mesen-t: functions called by jsl on the SA-1 that come back with $56-$5f changed
import os
f=os.path.expanduser('~/mesen-t/Core/SNES/Coprocessors/SA1/Sa1Cpu.cpp'); t=open(f,encoding='utf-8-sig',newline='').read()
if 'RegWatch' in t: raise SystemExit('already there')
nl='\r\n' if '\r\n' in t else '\n'; t=t.replace('\r\n','\n')
w='''//Development aid: REGW=file lists the functions that return with $56-$5f changed: target, return address, register, times, first tic
#include <map>
#include <vector>
#include <tuple>
#include <cstdlib>
#include <cstdio>
#include <cstring>
struct RegWatch
{
	struct Call { uint16_t Sp; uint32_t To, From; uint8_t Regs[10]; };
	const char* File = getenv("REGW"); std::vector<Call> Stack; uint64_t Steps = 0;
	std::map<std::tuple<uint32_t, uint32_t, int>, std::pair<uint64_t, uint64_t>> Bad;
	void Step(uint16_t sp0, uint16_t sp, uint32_t from, uint32_t to, uint8_t* ram)
	{
		Steps++;
		if((uint16_t)(sp0 - sp) == 3) {
			while(!Stack.empty() && Stack.back().Sp <= sp) Stack.pop_back();
			Call c; c.Sp = sp; c.To = to; c.From = from; memcpy(c.Regs, ram + 0x56, 10); Stack.push_back(c);
		} else if((uint16_t)(sp - sp0) == 3) {
			while(!Stack.empty() && Stack.back().Sp < sp0) Stack.pop_back();
			if(!Stack.empty() && Stack.back().Sp == sp0) {
				Call& c = Stack.back();
				for(int i = 0; i < 10; i += 2) if(memcmp(c.Regs + i, ram + 0x56 + i, 2)) {
					auto& b = Bad[std::make_tuple(c.To, c.From, 0x56 + i)];
					if(!b.first++) b.second = Steps;
				}
				Stack.pop_back();
			}
		}
	}
	~RegWatch() { if(File) { FILE* f = fopen(File, "w"); for(auto& b : Bad) fprintf(f, "%x %x %x %llu %llu\\n", std::get<0>(b.first), std::get<1>(b.first), std::get<2>(b.first), (unsigned long long)b.second.first, (unsigned long long)b.second.second); fclose(f); } }
};
static RegWatch _regWatch;

'''
a='void Sa1Cpu::Exec()\n'; assert t.count(a)==1; t=t.replace(a,w+a)
a='		RunOp();\n		CheckForInterrupts();\n'; assert t.count(a)==1
t=t.replace(a,'''		uint16_t sp0 = _state.SP; uint32_t pc0 = (_state.K << 16) | _state.PC;
		RunOp();
		if(_regWatch.File) _regWatch.Step(sp0, _state.SP, pc0, (_state.K << 16) | _state.PC, _sa1->DebugGetInternalRam());
		CheckForInterrupts();
''')
open(f,'w',encoding='utf-8',newline='').write('\ufeff'+t.replace('\n',nl)); print('added')
