#include "port.h"
#include "pico8_sound.h"
#include "../assets/data_banks.h"

#ifdef PICO8_SOUND_TRIMMED
// Each sound: how many notes it has, speed, loop start and loop end, then its
// notes; those after it would be silent, or are never played.
#define SOUND_LENGTH 0u
#define SOUND_SPEED 1u
#define SOUND_LOOP_START 2u
#define SOUND_LOOP_END 3u
#define SOUND_NOTES 4u
#define NOTE_AT(note) (uint8_t)(SOUND_NOTES + ((note) << 1))
#else
#define SOUND_BYTES 68u // 32 notes of 2 bytes, then mode, speed, loop start and loop end
#define SOUND_SPEED 65u
#define SOUND_LOOP_START 66u
#define SOUND_LOOP_END 67u
#define SOUND_NOTES 0u
#define NOTE_AT(note) (uint8_t)((note) << 1)
#endif
#define NOTE_COUNT 32u
#define MUSIC_TRACKS 3u
#define EFFECT_TRACK 3u
#define TRACK_COUNT 4u

#define PATTERN_FLAG 0x80u  // loop start, loop end or stop, on tracks 0, 1 and 2
#define PATTERN_SILENT 0x40u
#define MUSIC_OFF 0xFFu

enum {
    EFFECT_SLIDE = 1,
    EFFECT_VIBRATO = 2,
    EFFECT_DROP = 3,
    EFFECT_FADE_IN = 4,
    EFFECT_FADE_OUT = 5
};

extern const uint8_t FAR_DATA pico8Sounds[];
extern const uint8_t FAR_DATA pico8Music[]; // three sound numbers per pattern
#ifdef PICO8_SOUND_TRIMMED
extern const uint16_t FAR_DATA pico8SoundStarts[];
#endif

typedef struct {
    const uint8_t FAR_DATA *sound; // 0 when the track is silent
    uint8_t note;
    uint8_t ticks;
    uint8_t speed;
    uint8_t loopStart;
    uint8_t loopEnd;
    uint8_t lastPitch;
    uint8_t nextChange; // the voice stays as it is until this many ticks of the note
} Track;

static Track s_tracks[TRACK_COUNT];
static Voice s_voices[TRACK_COUNT]; // what each track is playing
static bool s_voiceChanged[TRACK_COUNT];
static bool s_voicesChanged; // any of them
static const Voice *s_shown[SOUND_VOICE_COUNT + 1u]; // what the hardware plays, noise last
static uint8_t s_pattern = MUSIC_OFF;
static uint16_t s_patternTicks;

// Set by the game, picked up by sound_update, which runs in the interrupt.
static volatile uint8_t s_nextMusic;
static volatile uint8_t s_nextEffect;
static volatile bool s_musicRequested;
static volatile bool s_effectRequested;

void port_audioPlayMusic(uint8_t pattern)
{
    s_nextMusic = pattern;
    s_musicRequested = true;
}

void port_audioPlaySfx(uint8_t sfxID)
{
    s_nextEffect = sfxID;
    s_effectRequested = true;
}

void port_audioStopAll(void)
{
    port_audioPlayMusic(MUSIC_OFF);
}

// The interrupt does the work, so that slow game ticks do not slow the music down.
void port_audioUpdate(void)
{
}

static void startTrack(Track *track, uint8_t number)
{
#ifdef PICO8_SOUND_TRIMMED
    const uint8_t FAR_DATA *sound = &pico8Sounds[pico8SoundStarts[number]];
#else
    const uint8_t FAR_DATA *sound = &pico8Sounds[(uint16_t)number * SOUND_BYTES];
#endif
    track->sound = sound;
    track->note = 0;
    track->ticks = 0;
    track->speed = sound[SOUND_SPEED];
    track->loopStart = sound[SOUND_LOOP_START];
    track->loopEnd = sound[SOUND_LOOP_END];
    track->lastPitch = sound[SOUND_NOTES] & 63u;
    track->nextChange = 0;
}

static void stopTrack(uint8_t i)
{
    s_tracks[i].sound = 0;
    s_voices[i].volume = 0;
    s_voicesChanged = true; // the hardware moves on to another voice
}

static void startPattern(uint8_t pattern)
{
    const uint8_t FAR_DATA *tracks = &pico8Music[(uint8_t)(pattern * MUSIC_TRACKS)];
    uint8_t lengthSpeed = 0;
    uint8_t i;

    s_pattern = pattern;
    for (i = 0; i < MUSIC_TRACKS; i++) {
        Track *track = &s_tracks[i];
        if ((tracks[i] & PATTERN_SILENT) != 0u) {
            stopTrack(i);
            continue;
        }
        startTrack(track, tracks[i] & 63u);
        // The first track that does not loop sets the length of the pattern.
        if (lengthSpeed == 0u && track->loopEnd <= track->loopStart) {
            lengthSpeed = track->speed;
        }
    }
    if (lengthSpeed == 0u) {
        lengthSpeed = s_tracks[0].speed;
    }
    s_patternTicks = (uint16_t)lengthSpeed * NOTE_COUNT;
}

static void stopMusic(void)
{
    uint8_t i;
    s_pattern = MUSIC_OFF;
    for (i = 0; i < MUSIC_TRACKS; i++) {
        stopTrack(i);
    }
}

static void nextPattern(void)
{
    uint8_t pattern = s_pattern;
    const uint8_t FAR_DATA *tracks = &pico8Music[(uint8_t)(pattern * MUSIC_TRACKS)];

    if ((tracks[2] & PATTERN_FLAG) != 0u) {
        stopMusic();
    } else if ((tracks[1] & PATTERN_FLAG) != 0u) {
        while (pattern != 0u && (pico8Music[(uint8_t)(pattern * MUSIC_TRACKS)] & PATTERN_FLAG) == 0u) {
            pattern--;
        }
        startPattern(pattern);
    } else {
        startPattern((uint8_t)(pattern + 1u));
    }
}

// Quarters of a value, 1 to 4. Written out because on the Game Boy the
// compiler's multiply and divide cannot be reached from the interrupt.
static int8_t quartersOf(int8_t value, uint8_t quarters)
{
    switch (quarters) {
        case 1: return value >> 2;
        case 2: return value >> 1;
        case 3: return value - (value >> 2);
        default: return value;
    }
}

static void readVoice(uint8_t i)
{
    Track *track = &s_tracks[i];
    Voice *voice = &s_voices[i];
    const uint8_t FAR_DATA *note = &track->sound[NOTE_AT(track->note)];
#ifdef PICO8_SOUND_TRIMMED
    bool played = track->note < track->sound[SOUND_LENGTH];
    uint8_t low = played ? note[0] : 0u;
    uint8_t high = played ? note[1] : 0u;
#else
    uint8_t low = note[0];
    uint8_t high = note[1];
#endif
    uint8_t effect = (high >> 4) & 7u;
    uint8_t pitch = low & 63u;
    uint8_t volume = (high >> 1) & 7u;
    uint8_t wave = (uint8_t)(low >> 6) | (uint8_t)((high & 1u) << 2);
    uint8_t bend = 0;

    if (effect == EFFECT_VIBRATO) {
        bend = (track->ticks >> 3) & 1u;
        track->nextChange = (track->ticks & 0x78u) + 8u;
    } else if (effect == 0u || effect > EFFECT_FADE_OUT) {
        track->nextChange = track->speed;
    } else {
        static const uint8_t drop[4] = {0, 5, 12, 24};
        uint8_t half = track->speed >> 1;
        uint8_t quarter = 0; // how much of the note has passed, 0 to 3

        track->nextChange = half >> 1;
        if (track->ticks >= half) {
            quarter = 2;
            track->nextChange += half;
        }
        if (track->ticks >= track->nextChange) {
            quarter++;
            track->nextChange = (quarter == 1u) ? half : track->speed;
        }
        switch (effect) {
            case EFFECT_SLIDE:
                pitch = (uint8_t)(track->lastPitch + quartersOf((int8_t)(pitch - track->lastPitch), quarter + 1u));
                break;
            case EFFECT_DROP:
                pitch = (pitch > drop[quarter]) ? (uint8_t)(pitch - drop[quarter]) : 0u;
                break;
            case EFFECT_FADE_IN:
                volume = (uint8_t)quartersOf((int8_t)volume, quarter + 1u);
                break;
            default:
                volume = (uint8_t)quartersOf((int8_t)volume, 4u - quarter);
                break;
        }
    }
    if (track->nextChange > track->speed) {
        track->nextChange = track->speed;
    }
    if (pitch != voice->pitch || volume != voice->volume || wave != voice->wave || bend != voice->bend) {
        voice->pitch = pitch;
        voice->wave = wave;
        voice->volume = volume;
        voice->bend = bend;
        s_voiceChanged[i] = true;
        s_voicesChanged = true;
    }
}

static void nextNote(uint8_t i)
{
    Track *track = &s_tracks[i];
    while (track->ticks >= track->speed) {
        track->ticks -= track->speed;
        track->nextChange = 0;
        track->lastPitch = track->sound[NOTE_AT(track->note)] & 63u;
        track->note++;
        if (track->loopEnd > track->loopStart && track->note >= track->loopEnd && i != EFFECT_TRACK) {
            track->note = track->loopStart;
        } else if (track->note >= NOTE_COUNT) {
            stopTrack(i);
            return;
        }
    }
}

// Give each hardware channel its voice, and send it on if that is different now.
static void showVoices(void)
{
    static const Voice silence = {0, 0, 0, 0};
    static const Voice *wanted[SOUND_VOICE_COUNT + 1u];
    uint8_t i;

    for (i = 0; i <= SOUND_VOICE_COUNT; i++) {
        wanted[i] = &silence;
    }
    // The sound effect comes last, so it wins the voice it shares with the music.
    for (i = 0; i < TRACK_COUNT; i++) {
        const Voice *voice = &s_voices[i];
        uint8_t channel = (i == EFFECT_TRACK) ? SOUND_EFFECT_VOICE : i;
        if (voice->volume == 0u) {
            continue;
        }
        if (voice->wave == PICO8_WAVE_NOISE) {
            channel = SOUND_VOICE_COUNT;
        }
        wanted[channel] = voice;
        if (s_voiceChanged[i]) {
            s_voiceChanged[i] = false;
            s_shown[channel] = 0;
        }
    }
    for (i = 0; i <= SOUND_VOICE_COUNT; i++) {
        if (wanted[i] != s_shown[i]) {
            s_shown[i] = wanted[i];
            if (i == SOUND_VOICE_COUNT) {
                console_setNoise(wanted[i]);
            } else {
                console_setTone(i, wanted[i]);
            }
        }
    }
}

void sound_update(void)
{
    Track *track = s_tracks;
    uint8_t i;

    if (s_musicRequested) {
        s_musicRequested = false;
        if (s_nextMusic == MUSIC_OFF) {
            stopMusic();
        } else {
            startPattern(s_nextMusic);
        }
    } else if (s_pattern != MUSIC_OFF) {
        if (s_patternTicks > TICKS_PER_FRAME) {
            s_patternTicks -= TICKS_PER_FRAME;
        } else {
            nextPattern();
        }
    }
    if (s_effectRequested) {
        s_effectRequested = false;
        startTrack(&s_tracks[EFFECT_TRACK], s_nextEffect);
    }

    for (i = 0; i < TRACK_COUNT; i++, track++) {
        if (track->sound == 0) {
            continue;
        }
        if (track->ticks >= track->nextChange) {
            if (track->ticks >= track->speed) {
                nextNote(i);
            }
            if (track->sound != 0) {
                readVoice(i);
            }
        }
        track->ticks += TICKS_PER_FRAME;
    }

    if (s_voicesChanged) {
        s_voicesChanged = false;
        showVoices();
    }
}
