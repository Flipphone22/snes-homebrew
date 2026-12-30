"""Makes the NES version's sound data, src/assets/nes_sound_data.s.

The songs and effects drawn by hand in FamiStudio (overrides/nes/music) are used as
they are. Everything they do not cover is converted from the PICO-8 game's own notes,
so that no sound is missing. All of it goes through one FamiStudio project, which
FamiStudio then exports.

    python python/convertNesSound.py path/to/FamiStudio.dll

It needs FamiStudio 4.4.1, the version of the sound engine in src/assets. To replace a
converted sound with a hand-made one, put its file in SONGS or EFFECTS.
"""

import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
CUSTOM = HERE / "overrides" / "nes" / "music"
OUTPUT = HERE.parent / "src" / "assets" / "nes_sound_data.s"

# The songs: the number the game plays them by, a name, and a FamiStudio file or the last
# PICO-8 pattern. All but the start jingle loop. The two groups are in different banks: the
# sound engine's own, and the fixed one, which it can read too.
START_JINGLE = 38
SONGS = {
    "fixed": [
        (40, "title", "Celeste Main Title Theme.fms"),
        (0, "level", "Celeste Level Theme 1.fms"),
    ],
    "engine": [
        (10, "orb", 17),
        (20, "wind", 28),
        (30, "wide_open", 33),
        (START_JINGLE, "start", "Celeste Title Press Start.fms"),
    ],
}

# The effects: the PICO-8 number, a FamiStudio file if there is one, and for how many frames
# small effects (isSmallEffect in src/port/nes.c) may not cut it off.
EFFECTS = [
    (0, "Celeste Death.fms", 24),
    (1, "Celeste Jump.fms", 0),
    (2, None, 0),  # wall jump
    (3, "Celeste Dash.fms", 0),
    (4, "Celeste Spawn-Respawn.fms", 0),
    (5, None, 0),  # landing after a spawn
    (6, None, 0),  # balloon
    (7, None, 0),  # a balloon or a falling block is back
    (8, None, 0),  # spring
    (9, None, 0),  # dash with none left
    (13, None, 40),  # strawberry
    (14, None, 40),  # strawberry flies away
    (15, "Celeste Blocks.fms", 0),
    (16, None, 40),  # breakable wall
    (23, None, 20),  # key
    (35, None, 0),  # a letter of the memorial
    (37, None, 0),  # big chest
    (51, None, 0),  # orb
    (54, None, 0),  # dash is back
    (55, None, 60),  # flag
]

NOTES = 32  # in every PICO-8 sound
NOISE = 6
SLIDE, VIBRATO, FADE_IN, FADE_OUT = 1, 2, 4, 5
DUTY = [2, 1, 1, 2, 1, 2, 2, 0]  # the closest pulse wave for each PICO-8 instrument
SONG_VOLUME = [0, 2, 2, 5, 5, 9, 9, 12]  # few steps, which makes the songs smaller
EFFECT_VOLUME = [0, 3, 5, 7, 9, 11, 13, 15]  # louder, to be heard over the songs
PATTERN_FRAMES = 64  # every PICO-8 pattern in the songs is a multiple of this
BASS_PITCH = 24  # below this a melody goes to the triangle channel
CHANNELS = ["Square1", "Square2", "Triangle", "Noise", "DPCM"]
NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]


def note_name(semitone):
    return f"{NAMES[semitone % 12]}{semitone // 12}"


def tone_name(pitch, triangle):
    # PICO-8's lowest note, at 65 Hz, is FamiStudio's C1, and C2 on the triangle channel,
    # which sounds an octave lower.
    return note_name(pitch + (24 if triangle else 12))


def noise_name(pitch):
    period = max(0, 14 - pitch // 4)
    return note_name(30 - period)  # FamiStudio's noise period is 15 - (note + 1) % 16


class Instruments:
    """The FamiStudio instruments made for PICO-8 notes, shared where they are alike."""

    def __init__(self):
        self.lines = {}

    def get(self, wave, volume, effect, frames, pitch, triangle):
        duty = 0 if triangle or wave == NOISE else DUTY[wave]
        if effect == FADE_OUT and triangle:
            # The triangle has one volume: stop it when the fade is mostly done.
            envelope = [15] * max(1, frames * 3 // 4) + [0]
        elif effect == FADE_OUT:
            envelope = [-(-volume * (frames - i) // frames) for i in range(frames)] + [0]
        elif effect == FADE_IN:
            envelope = [volume * (i + 1) // frames for i in range(frames)]
        else:
            envelope = [volume]
        # Vibrato raises the note slightly, half of the time.
        bend = 0
        if effect == VIBRATO and wave != NOISE:
            period = 1789773 / (16 * 65.406 * 2 ** (pitch / 12)) / (2 if triangle else 1)
            bend = max(1, int(period) >> 7)
        key = (duty, tuple(envelope), bend)
        if key not in self.lines:
            name = f"PICO-8 {len(self.lines)}"
            lines = [f'\tInstrument Name="{name}" Color="90a4ae"',
                     f'\t\tEnvelope Type="Volume" Length="{len(envelope)}" Values="{",".join(map(str, envelope))}"']
            if duty:
                lines.append(f'\t\tEnvelope Type="DutyCycle" Length="1" Values="{duty}"')
            if bend:
                values = [0] * 4 + [-bend] * 4
                lines.append(f'\t\tEnvelope Type="Pitch" Length="8" Loop="0" Values="{",".join(map(str, values))}"')
            self.lines[key] = (name, lines)
        return self.lines[key][0]


def note_line(time, name, frames, instrument, target=None):
    slide = f' SlideTarget="{target}"' if target else ""
    return time, f'Note Time="%d" Value="{name}" Duration="{frames}" Instrument="{instrument}"{slide}'


def convert_sound(sound, start, end, channel, volumes, instruments, out):
    """Adds the notes a PICO-8 sound plays from frame start to frame end to out[channel]."""
    notes, speed = sound["notes"], sound["globals"]["speed"]
    loop_start, loop_end = sound["globals"]["loop_start"], sound["globals"]["loop_end"]
    loops = loop_end > loop_start
    index, tick, last_pitch, last_volume = 0, 0, notes[0]["pitch"], 1
    pending = None  # a steady note, which goes on while the next ones are the same

    def flush():
        if pending:
            place, time, stop, key, make = pending
            out[place].append(make(time, stop - time))

    while start + tick // 2 < end:
        if index >= NOTES:
            break
        note = notes[index]
        time = start + tick // 2  # PICO-8 has two ticks per frame
        stop = min(end, start + (tick + speed) // 2)
        pitch, wave, volume, effect = note["pitch"], note["instrument"], volumes[note["volume"]], note["effect"]
        if volume and stop > time:
            noise = wave == NOISE
            place = "Noise" if noise else channel
            triangle = place == "Triangle"
            if noise and effect in (SLIDE, VIBRATO):
                effect = 0
            if effect == SLIDE and (last_pitch == pitch or not last_volume):
                effect = 0
            instrument = instruments.get(wave, volume, effect, stop - time, pitch, triangle)
            name = noise_name(pitch) if noise else tone_name(pitch, triangle)
            steady = effect in (0, VIBRATO)
            key = (place, name, instrument)
            if steady and pending and pending[3] == key and pending[2] == time:
                pending = (place, pending[1], stop, key, pending[4])
            else:
                flush()
                if effect == SLIDE:
                    make = lambda t, n, a=tone_name(last_pitch, triangle), b=name, i=instrument: note_line(t, a, n, i, b)
                else:
                    make = lambda t, n, a=name, i=instrument: note_line(t, a, n, i)
                pending = (place, time, stop, key if steady else None, make)
        last_pitch, last_volume = pitch, volume
        tick += speed
        index += 1
        if loops and index >= loop_end:
            index = loop_start
    flush()


def pattern_sounds(patterns, number):
    data = bytes.fromhex(patterns[number]["pattern_bytes_hex"])
    return [b & 63 for b in data if not b & 64]


def choose_channels(sounds):
    """Which channel each PICO-8 sound's tones use. The triangle takes drums, else the bass."""
    def tones(sound):
        return [n["pitch"] for n in sound["notes"] if n["volume"] and n["instrument"] != NOISE]

    def is_drums(sound):
        return any(n["volume"] and n["instrument"] == NOISE for n in sound["notes"])

    melodies = [i for i, s in enumerate(sounds) if tones(s)]
    drums = [i for i in melodies if is_drums(sounds[i])]
    mean = {i: sum(tones(sounds[i])) / len(tones(sounds[i])) for i in melodies}
    lowest = min(melodies, key=mean.get, default=None)
    triangle = drums[0] if drums else lowest if melodies and mean[lowest] < BASS_PITCH else None
    # The melody, which is highest, keeps the first pulse: the effects use the second.
    rest = sorted((i for i in melodies if i != triangle), key=mean.get, reverse=True)
    assert len(rest) <= 2, "more melodies than channels"
    channels = {i: c for i, c in zip(rest, CHANNELS)}
    channels[triangle] = "Triangle"
    return [channels.get(i, "Square2") for i in range(len(sounds))]


def pattern_frames(sounds):
    """The first sound that does not loop sets the length, or else the first sound."""
    for sound in sounds:
        if sound["globals"]["loop_end"] <= sound["globals"]["loop_start"]:
            return sound["globals"]["speed"] * NOTES // 2
    return sounds[0]["globals"]["speed"] * NOTES // 2


def song_lines(name, notes, length, pattern, loop):
    """A FamiStudio song, with one pattern per stretch of `pattern` frames."""
    lines = [f'\tSong Name="{name}" Color="4fc3f7" Length="{length}" LoopPoint="{loop}" PatternLength="{pattern}" '
             'BeatLength="4" NoteLength="1" Groove="1" GroovePaddingMode="Middle"']
    for channel in CHANNELS:
        lines.append(f'\t\tChannel Type="{channel}"')
        instances, known = [], {}
        for i in range(length):
            inside = tuple(text % (time - i * pattern) for time, text in notes[channel]
                           if i * pattern <= time < (i + 1) * pattern)
            if not inside:
                continue
            if inside not in known:
                known[inside] = f"Pattern {len(known) + 1}"
                lines.append(f'\t\t\tPattern Name="{known[inside]}" Color="90a4ae"')
                lines += ["\t\t\t\t" + text for text in inside]
            instances.append(f'\t\t\tPatternInstance Time="{i}" Pattern="{known[inside]}"')
        lines += instances
    return lines


def convert_song(name, first, last, sounds, patterns, instruments):
    notes = {channel: [] for channel in CHANNELS}
    start = 0
    for number in range(first, last + 1):
        playing = [sounds[i] for i in pattern_sounds(patterns, number)]
        end = start + pattern_frames(playing)
        for sound, channel in zip(playing, choose_channels(playing)):
            convert_sound(sound, start, end, channel, SONG_VOLUME, instruments, notes)
        start = end
    assert start % PATTERN_FRAMES == 0
    for channel in CHANNELS:
        notes[channel].sort(key=lambda n: n[0])
    return song_lines(name, notes, start // PATTERN_FRAMES, PATTERN_FRAMES, 0)


def convert_effect(name, sound, instruments):
    notes = {channel: [] for channel in CHANNELS}
    audible = max(i for i, n in enumerate(sound["notes"]) if n["volume"]) + 1
    frames = (audible * sound["globals"]["speed"] + 1) // 2
    convert_sound(sound, 0, frames, "Square2", EFFECT_VOLUME, instruments, notes)
    return song_lines(name, notes, -(-frames // 16), 16, -1)


def run_famistudio(famistudio, *arguments):
    result = subprocess.run(["dotnet", str(famistudio), *map(str, arguments)], capture_output=True, text=True)
    if result.returncode or "Error" in result.stdout:
        sys.exit(result.stdout + result.stderr)


def read_custom(famistudio, file, name, loops, folder):
    """The instruments and the song of a FamiStudio file, renamed so that they do not clash."""
    text = folder / f"{name}.txt"
    run_famistudio(famistudio, CUSTOM / file, "famistudio-txt-export", text)
    lines = text.read_text(encoding="utf-8").splitlines()[1:]
    lines = [re.sub(r'(\tInstrument Name|Instrument)="', rf'\1="{name} ', line) for line in lines]
    song = next(i for i, line in enumerate(lines) if line.startswith("\tSong "))
    lines[song] = re.sub(r'Name="[^"]*"', f'Name="{name}"', lines[song])
    if loops:
        lines[song] = re.sub(r'LoopPoint="-?\d+"', 'LoopPoint="0"', lines[song])
    return lines[:song], lines[song:]


def export(famistudio, folder, kind, parts, instruments):
    """Puts the parts in one project and returns FamiStudio's assembly of it."""
    lines = ['Project Version="4.4.1" TempoMode="FamiStudio" Name="Celeste" Author="Unknown"']
    lines += [line for tools, _ in parts for line in tools]
    lines += [line for _, tool in instruments.lines.values() for line in tool]
    lines += [line for _, song in parts for line in song]
    project, assembly = folder / f"{kind}.txt", folder / f"{kind}.s"
    project.write_text("\n".join(lines) + "\n", encoding="utf-8")
    command = "famistudio-asm-export" if kind == "songs" else "famistudio-asm-sfx-export"
    run_famistudio(famistudio, project, command, assembly, "-famistudio-asm-format:ca65")
    return assembly.read_text()


def to_llvm(assembly, prefix, label):
    """From ca65's syntax to the one llvm-mos reads."""
    lines = []
    for line in assembly.splitlines():
        if not line.strip() or re.match(r"\s*(;|\.export|\.global)", line):
            continue
        line = re.sub(r"\.lobyte\((@\w+)\)", r"\1%mos16lo", line)
        line = re.sub(r"\.hibyte\((@\w+)\)", r"\1%mos16hi", line)
        line = re.sub(r"@(\w+)", rf".L{prefix}_\1", line).replace("%", "@")
        lines.append(re.sub(r"^(music_data_\w+|sounds):", f"{label}:", line))
    return "\n".join(lines)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    famistudio = Path(sys.argv[1])
    sounds = sorted(json.loads((HERE / "15133.p8_sfx.json").read_text()), key=lambda s: s["index"])
    patterns = json.loads((HERE / "15133.p8_music.json").read_text())

    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        music = {}
        for group, songs in SONGS.items():
            instruments, parts = Instruments(), []
            for number, name, source in songs:
                if isinstance(source, str):
                    parts.append(read_custom(famistudio, source, name, number != START_JINGLE, folder))
                else:
                    parts.append(([], convert_song(name, number, source, sounds, patterns, instruments)))
            music[group] = export(famistudio, folder, "songs", parts, instruments)

        instruments, effects = Instruments(), []
        for number, source, _ in EFFECTS:
            name = f"effect{number}"
            if source:
                effects.append(read_custom(famistudio, source, name, False, folder))
            else:
                effects.append(([], convert_effect(name, sounds[number], instruments)))
        effect_data = export(famistudio, folder, "effects", effects, instruments)

    songs = [(number, f"nesSongs_{group}", index)
             for group, members in SONGS.items() for index, (number, _, _) in enumerate(members)]
    tables = {
        "nesSongCount": [len(songs)],
        "nesSongPatterns": [number for number, _, _ in songs],
        "nesSongDataLow": [f"{data}@mos16lo" for _, data, _ in songs],
        "nesSongDataHigh": [f"{data}@mos16hi" for _, data, _ in songs],
        "nesSongIndexes": [index for _, _, index in songs],
        "nesEffectCount": [len(EFFECTS)],
        "nesEffectNumbers": [number for number, _, _ in EFFECTS],
        "nesEffectHolds": [hold for _, _, hold in EFFECTS],
    }
    parts = ["; Made by python/convertNesSound.py. Do not edit.",
             '.section .prg_rom_fixed.sound,"a"',
             to_llvm(music["fixed"], "fixed", "nesSongs_fixed"),
             '.section .prg_rom_5.sound,"a"',
             to_llvm(music["engine"], "engine", "nesSongs_engine"),
             ".globl nesEffectData",
             to_llvm(effect_data, "effect", "nesEffectData")]
    for name, values in tables.items():
        parts.append(f".globl {name}\n{name}:\n\t.byte {', '.join(map(str, values))}")
    OUTPUT.write_bytes(("\n".join(parts) + "\n").encode())


if __name__ == "__main__":
    main()
