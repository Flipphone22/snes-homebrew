/* On the PC: the original's sequence player (seqplayer.c, playback.c, effects.c, data.c of the decomp) without its synthesis: what it plays, 240 times a second.
 * notelog ROM song SEQ VARIATION SECONDS OUT | notelog ROM sfx CHANNEL SOUND SECONDS OUT
 * OUT: struct Rec for each note that sounds in each update; at the end of an update a Rec with note 255: when it is, the tempo, where the sequence is. */
#include <ultra64.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"
#include "data.h"
#include "seqplayer.h"
#include "playback.h"
#include "synthesis.h"
#include "effects.h"
#include "load.h"
#include "heap.h"

#define CTL 5748512
#define TBL 5846368
static u8 *rom;
static u32 be32(const u8 *p) { return (u32) p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static u16 be16(const u8 *p) { return p[0] << 8 | p[1]; }

struct Note *gNotes; static struct Note notes[32];
struct SequencePlayer gSequencePlayers[SEQUENCE_PLAYERS];
struct SequenceChannel gSequenceChannels[SEQUENCE_CHANNELS];
struct SequenceChannelLayer gSequenceLayers[SEQUENCE_LAYERS];
struct SequenceChannel gSequenceChannelNone;
struct AudioListItem gLayerFreeList;
struct NotePool gNoteFreeLists;
s8 gAudioUpdatesPerFrame = 4;
s32 gMaxSimultaneousNotes = 20, gAiFrequency = 32006, gMaxAudioCmds, gSamplesPerFrameTarget;
s16 gTempoInternalToExternal, gVolume = 0x7fff;
s8 gSoundMode;
struct CtlEntry *gCtlEntries; static struct CtlEntry entries[64];
u8 *gAlBankSets;
u8 gBankLoadStatus[0x40], gSeqLoadStatus[0x100];
struct SoundMultiPool gBankLoadedPool, gSeqLoadedPool;
struct SoundAllocPool gNotesAndBuffersPool;
s32 gAudioErrorFlags; ALSeqFile *gAlTbl;
void patch_audio_bank(struct AudioBank *m, u8 *o, u32 a, u32 b) {}
s32 osRecvMesg(OSMesgQueue *q, OSMesg *m, s32 f) { return 0; }
void osWritebackDCache(void *a, size_t n) {}
void osCreateMesgQueue(OSMesgQueue *q, OSMesg *m, s32 n) {}
void *soundAlloc(struct SoundAllocPool *p, u32 n) { return calloc(1, n + 64); }
void *get_bank_or_seq(struct SoundMultiPool *a, s32 b, s32 id) { return (void *) 1; }
void audio_dma_partial_copy_async(uintptr_t *d, u8 **v, ssize_t *r, OSMesgQueue *q, OSIoMesg *m) {}

static float vels[32], pans[32]; static int revs[32], fresh[32];
void note_init_volume(struct Note *n) { n->targetVolLeft = n->targetVolRight = 0; }
void note_set_frequency(struct Note *n, f32 f) { n->frequency = f; }
void note_enable(struct Note *n) { n->enabled = 1; n->needsInit = 1; n->restart = 0; n->finished = 0; fresh[n - gNotes] = 1; }
void note_disable(struct Note *n) { n->needsInit = 0; n->priority = 0; n->parentLayer = n->prevParentLayer = NO_LAYER; n->enabled = 0; n->finished = 0; }
void note_set_vel_pan_reverb(struct Note *n, f32 v, f32 p, u8 r) { int i = n - gNotes; vels[i] = v; pans[i] = p; revs[i] = r; }

static void *copy(const u8 *p, int n) { u8 *o = calloc(1, n + 16); memcpy(o, p, n); return o; }
static struct AdsrEnvelope *envelope(const u8 *p) { struct AdsrEnvelope *e = calloc(64, sizeof *e); int i; for (i = 0; i < 60; i++) { s16 d = be16(p + 4 * i); memcpy(&e[i], p + 4 * i, 4); if (d <= 0 && d != -2) break; } return e; }  /* the player turns the bytes round itself */
static void sound(struct AudioBankSound *s, const u8 *at, const u8 *bank, u32 tbl) {
    static struct AudioBankSample *seen[1 << 16]; u32 o = be32(at), t = be32(at + 4); struct AudioBankSample *a;
    memcpy(&s->tuning, &t, 4); s->sample = NULL;
    if (!o) return;
    a = calloc(1, sizeof *a); a->sampleAddr = (u8 *) (uintptr_t) (be32(bank + o + 4) + tbl);    /* where it is in the tbl; tools/sound/samples.py names them so */
    s->sample = a; (void) seen;
}
static struct Instrument arena[2000]; static int used; /* the player looks whether they are in its pool */
static void banks(void) {
    const u8 *c = rom + CTL, *t = rom + TBL; int n = be16(c + 2), i, j;
    gCtlEntries = entries;
    for (i = 0; i < n; i++) {
        const u8 *h = c + be32(c + 4 + 8 * i), *b = h + 16; u32 base = be32(t + 4 + 8 * i); int ni = be32(h), nd = be32(h + 4);
        entries[i].numInstruments = ni; entries[i].numDrums = nd;
        entries[i].instruments = calloc(ni + 1, sizeof(void *)); entries[i].drums = calloc(nd + 1, sizeof(void *));
        for (j = 0; j < ni; j++) { u32 o = be32(b + 4 + 4 * j); struct Instrument *q; if (!o) continue;
            q = &arena[used++]; entries[i].instruments[j] = q; q->loaded = 1; q->normalRangeLo = b[o + 1]; q->normalRangeHi = b[o + 2]; q->releaseRate = b[o + 3]; q->envelope = envelope(b + be32(b + o + 4));
            sound(&q->lowNotesSound, b + o + 8, b, base); sound(&q->normalNotesSound, b + o + 16, b, base); sound(&q->highNotesSound, b + o + 24, b, base); }
        for (j = 0; j < nd; j++) { u32 o = be32(b + be32(b) + 4 * j); struct Drum *d; if (!o) continue;
            d = calloc(1, sizeof *d); entries[i].drums[j] = d; d->releaseRate = b[o]; d->pan = b[o + 1]; d->loaded = 1; sound(&d->sound, b + o + 4, b, base); d->envelope = envelope(b + be32(b + o + 12)); }
    }
    gBankLoadedPool.persistent.pool.start = (u8 *) arena; gBankLoadedPool.persistent.pool.size = sizeof arena;
}

static int jump_to = -1; void jumped(int to) { jump_to = to; }   /* called by the player: tools/sound/log.sh puts it there */
struct Rec { u32 t; u8 note, fresh, chan, layer; u32 sample; float freq, vel, pan, tuning; s16 adsr; u8 reverb, state, inst, bank; u16 release, sustain; u32 env; };
int main(int argc, char **argv) {
    FILE *f = fopen(argv[1], "rb"), *o; int sfx = !strcmp(argv[2], "sfx"), a = atoi(argv[3]), b = atoi(argv[4]), n = atof(argv[5]) * 240, i, j, k, tick = 0, idle = 0, seq = sfx ? 0 : a, ever = 0; const u8 *s, *seqs; struct SequencePlayer *p = &gSequencePlayers[sfx ? 2 : 0];
    rom = malloc(1 << 23); fread(rom, 1, 1 << 23, f); fclose(f);
    if (!(o = fopen(argv[6], "wb"))) return 1;
    banks();
    seqs = rom + 0x7B0860;
    for (; be16(seqs) != 3 || be16(seqs + 2) != 35; ) return printf("no sequences there\n"), 1;
    s = seqs + be32(seqs + 4 + 8 * seq);
    gAlBankSets = rom + 0x7CC620; /* big-endian: only sequence 0 and A switch banks; below */
    {   u8 *q = malloc(256); memcpy(q, gAlBankSets, 256); for (i = 0; i < 35; i++) { u16 v = be16(q + 2 * i); memcpy(q + 2 * i, &v, 2); } gAlBankSets = q; }
    memset(gBankLoadStatus, 2, sizeof gBankLoadStatus); memset(gSeqLoadStatus, 2, sizeof gSeqLoadStatus);
    gNotes = notes; gTempoInternalToExternal = (u32) (4 * 2880000.0f / gTatumsPerBeat / 16.713f);
    init_sequence_players(); init_note_free_list(); note_init_all();
    init_sequence_player(sfx ? 2 : 0);
    p->seqId = seq; { int at = ((u16 *) gAlBankSets)[seq], c = gAlBankSets[at]; p->defaultBank[0] = gAlBankSets[at + c]; if (getenv("V")) printf("bank %d of %d\n", p->defaultBank[0], c); }
    p->scriptState.depth = 0; p->delay = 0; p->enabled = TRUE; p->seqData = copy(s, be32(seqs + 8 + 8 * seq)); p->scriptState.pc = p->seqData; p->seqVariation = sfx ? 0 : b;
    for (i = 0; i < n; i++) {
        struct Rec r; int acc = p->tempoAcc, any = 0;
        if (sfx && i == 24) { struct SequenceChannel *c = p->channels[a]; c->soundScriptIO[4] = b; c->soundScriptIO[0] = 1; c->soundScriptIO[5] = 0; c->volumeScale = 1; c->freqScale = 1; }
        process_sequences(0);
        if (p->tempoAcc < acc + p->tempo) tick++;
        for (j = 0; j < gMaxSimultaneousNotes; j++) if (notes[j].enabled) {
            struct Note *q = &notes[j]; struct SequenceChannelLayer *l = q->parentLayer;
            memset(&r, 0, sizeof r); r.t = i; r.note = j; r.fresh = fresh[j]; fresh[j] = 0; r.chan = r.layer = 255;
            if (l != NO_LAYER) { for (k = 0; k < 16; k++) if (p->channels[k] == l->seqChannel) r.chan = k; for (k = 0; k < 4; k++) if (l->seqChannel && l->seqChannel->layers[k] == l) r.layer = k;
                r.release = l->adsr.releaseRate ? l->adsr.releaseRate : l->seqChannel->adsr.releaseRate; r.sustain = l->seqChannel->adsr.sustain; }
            r.sample = q->sound && q->sound->sample ? (u32) (uintptr_t) q->sound->sample->sampleAddr : 0x80000000 | q->sampleCount << 8 | q->instOrWave; r.tuning = q->sound ? q->sound->tuning : 1;
            r.inst = q->instOrWave; r.bank = q->bankId; r.freq = q->frequency; r.adsr = q->adsrVolScale; r.vel = l != NO_LAYER ? l->noteVelocity : q->attributes.velocity; r.pan = pans[j]; r.reverb = revs[j]; r.state = q->adsr.state; r.env = (u32) (uintptr_t) q->adsr.envelope;
            fwrite(&r, sizeof r, 1, o); any = 1;
        }
        memset(&r, 0, sizeof r); r.t = i; r.note = 255; r.sample = p->scriptState.pc - p->seqData; r.freq = p->tempo; r.vel = p->fadeVolume * p->volume; r.env = tick; r.chan = p->scriptState.depth; r.fresh = jump_to >= 0; r.bank = 0; if (jump_to >= 0) { r.sample = jump_to; jump_to = -1; }
        fwrite(&r, sizeof r, 1, o);
        idle = any ? 0 : idle + 1; ever |= any;
        if (!p->enabled || sfx && i > 60 && idle > (ever ? 60 : 1200)) break;   /* birds wait before they begin */
    }
    fclose(o);
    return 0;
}
