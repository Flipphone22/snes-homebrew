/* Plays an .spc with blargg's snes_spc: play IN.spc OUT.wav SECONDS [SCRIPT]. The script's lines, for what the console would say:
   TIME p PORT1 PORT2 PORT3   a command (the token goes with it, and its answer is waited for)
   TIME w FILE ADDRESS        a file to there, as the console sends it
   TIME d FILE                the chip's memory and then its 128 sound registers */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#define private public
#include "../../ref/snes_spc/snes_spc/SNES_SPC.h"
#undef private
static SNES_SPC spc; static std::vector<short> out; static int token; static double waited;
static short buf[4096];
static int now; /* clocks in this frame */
static void run(int samples) { spc.set_output(buf, 4096); spc.end_frame(samples * 32 - 0); int n = spc.sample_count(); out.insert(out.end(), buf, buf + n); }
static int say(int c, int a, int b) {
    int t = token = (token + 1) & 255, k; spc.write_port(0, 1, c); spc.write_port(0, 2, a); spc.write_port(0, 3, b); spc.write_port(0, 0, t);
    for (k = 0; k < 64000; k++) { run(1); if (spc.read_port(0, 0) == t) return k; }
    printf("no answer to %d %d %d\n", c, a, b); return -1;
}
int main(int c, char **v) {
    std::vector<unsigned char> f(66048 + 64); FILE *h = fopen(v[1], "rb"); if (!h) return 1; fread(f.data(), 1, 66048, h); fclose(h);
    spc.init(); spc.init_rom((const uint8_t *) &f[0x10180 - 0]); spc.load_spc(f.data(), 66048); int seconds = atoi(v[3]);
    h = c > 4 ? fopen(v[4], "r") : 0; char line[400]; bool more = h && fgets(line, 400, h);
    while ((int) out.size() < seconds * 64000) {
        while (more && atof(line) * 64000 <= out.size()) {
            double t; char what, name[300]; int a, b, d;
            sscanf(line, "%lf %c", &t, &what);
            if (what == 'p') { sscanf(line, "%lf %c %i %i %i", &t, &what, &a, &b, &d); int k = say(a, b, d); if (k > 32) printf("%.2f: command %d answered after %.1f ms\n", t, a, k / 32.); }
            if (what == 'd') { sscanf(line, "%lf %c %299s", &t, &what, name); FILE *o = fopen(name, "wb"); fwrite(spc.m.ram.ram, 1, 65536, o); for (a = 0; a < 128; a++) fputc(spc.dsp.read(a), o); fclose(o);
                printf("%.2f: pc %04X sp %02X a %02X x %02X y %02X\n", t, spc.m.cpu_regs.pc, spc.m.cpu_regs.sp, spc.m.cpu_regs.a, spc.m.cpu_regs.x, spc.m.cpu_regs.y); }
            if (what == 'w') {
                sscanf(line, "%lf %c %299s %i", &t, &what, name, &a); FILE *o = fopen(name, "rb"); std::vector<unsigned char> x; int q; while (o && (q = fgetc(o)) != EOF) x.push_back(q); if (o) fclose(o);
                while (x.size() % 3) x.push_back(0);
                size_t from = out.size(); say(3, a & 255, a >> 8);
                for (size_t i = 0; i < x.size();) { int n = (x.size() - i) / 3; if (n > 85) n = 85; say(4, n, 0); while (n--) { say(x[i], x[i + 1], x[i + 2]); i += 3; } }
                printf("%.2f: %zu bytes in %.0f ms (as slow as this program's sample steps)\n", t, x.size(), (out.size() - from) / 64.);
            }
            more = fgets(line, 400, h) != 0;
        }
        run(16);
    }
    out.resize(seconds * 64000); h = fopen(v[2], "wb"); unsigned n = out.size() * 2, w[11] = { 0x46464952, 36 + n, 0x45564157, 0x20746D66, 16, 0x20001, 32000, 128000, 0x100004, 0x61746164, n }; fwrite(w, 4, 11, h); fwrite(out.data(), 2, out.size(), h); fclose(h);
}
