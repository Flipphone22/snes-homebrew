"""Bounds-checked IT inventory. Voice guarantees use all stored patterns, including tails.

An unused logical channel cannot acquire a release tail. A row with no note,
on the other hand, says nothing about whether its previous sample is playing.
"""
from pathlib import Path
import collections
import struct


class ITFile:
    def __init__(self, path):
        self.path = Path(path)
        self.data = self.path.read_bytes()
        if self.data[:4] != b'IMPM':
            raise ValueError('Not an Impulse Tracker module')
        self.orders, self.instrument_count, self.sample_count, self.pattern_count = self.unpack('<4H', 32)
        if self.orders > 256:
            raise ValueError('IT order count exceeds 256')
        self.flags = self.unpack('<H', 44)[0]
        self.tracker = self.unpack('<H', 40)[0]
        self.title = self.read(4, 26).split(b'\0')[0].decode('cp437')
        self.order_list = list(self.read(192, self.orders))
        self.channel_pan = list(self.read(64, 64))
        self.channel_volume = list(self.read(128, 64))
        self.initial_speed=self.read(50,1)[0]
        self.initial_tempo=self.read(51,1)[0]
        table = 192 + self.orders
        self.instruments = [self.instrument(self.unpack('<I', table + 4*i)[0])
                            for i in range(self.instrument_count)]
        table += self.instrument_count * 4
        self.samples = [self.sample(self.unpack('<I', table + 4*i)[0])
                        for i in range(self.sample_count)]
        table += self.sample_count * 4
        self.patterns = [self.pattern(self.unpack('<I', table + 4*i)[0])
                         for i in range(self.pattern_count)]

    def read(self, offset, size):
        if offset < 0 or size < 0 or offset + size > len(self.data):
            raise ValueError(f'Truncated IT structure at {offset:#x}, {size} bytes')
        return self.data[offset:offset+size]

    def unpack(self, fmt, offset):
        return struct.unpack(fmt, self.read(offset, struct.calcsize(fmt)))

    def instrument(self, offset):
        b = self.read(offset, 550)
        if b[:4] != b'IMPI':
            raise ValueError(f'Invalid instrument at {offset:#x}')
        return dict(nna=b[17], dct=b[18], dca=b[19], fadeout=struct.unpack_from('<H', b, 20)[0],
                    pitch_pan_separation=b[22], pitch_pan_center=b[23], global_volume=b[24],
                    pan=b[25], random_volume=b[26], random_pan=b[27],
                    cutoff=b[58], resonance=b[59],
                    note_map=[tuple(b[64+2*i:66+2*i]) for i in range(120)],
                    envelopes=[dict(flags=b[o], count=b[o+1], loop=(b[o+2], b[o+3]),
                                    sustain=(b[o+4], b[o+5])) for o in (304, 386, 468)])

    def sample(self, offset):
        b = self.read(offset, 80)
        if b[:4] != b'IMPS':
            raise ValueError(f'Invalid sample at {offset:#x}')
        return dict(flags=b[18], volume=b[19], global_volume=b[17], convert=b[46],
                    length=struct.unpack_from('<I', b, 48)[0],
                    loop=struct.unpack_from('<2I', b, 52),
                    c5speed=struct.unpack_from('<I', b, 60)[0],
                    sustain=struct.unpack_from('<2I', b, 64), vibrato=list(b[76:80]))

    def pattern(self, offset):
        if not offset:
            return [[] for _ in range(64)]
        length, rows = self.unpack('<2H', offset)
        if not 1 <= rows <= 256:
            raise ValueError(f'Invalid pattern row count {rows}')
        data = self.read(offset+8, length)
        masks = [0]*64
        last = [dict() for _ in range(64)]
        result, row, pos = [], [], 0
        while pos < len(data):
            channel = data[pos]; pos += 1
            if channel == 0:
                result.append(row); row = []
                continue
            channel_index = (channel-1) & 63
            if channel & 128:
                if pos == len(data): raise ValueError('Truncated pattern mask')
                masks[channel_index] = data[pos]; pos += 1
            mask = masks[channel_index]
            event = dict(channel=channel_index+1)
            for bit, name, size in [(1, 'note', 1), (2, 'instrument', 1),
                                    (4, 'volume', 1), (8, 'effect', 2)]:
                if mask & bit:
                    if pos + size > len(data): raise ValueError('Truncated pattern event')
                    value = data[pos] if size == 1 else tuple(data[pos:pos+2])
                    last[channel_index][name] = value
                    pos += size
                if mask & (bit | (bit << 4)):
                    if name not in last[channel_index]:
                        raise ValueError(f'Uninitialized IT pattern reuse: {name}')
                    event[name] = last[channel_index][name]
            row.append(event)
        if row or len(result) != rows:
            raise ValueError(f'Pattern says {rows} rows, encoded {len(result)}')
        return result

    def inventory(self):
        notes, data_channels, commands, specials = set(), set(), collections.Counter(), collections.Counter()
        peak_row_attacks = 0
        for pattern in self.patterns:
            for row in pattern:
                attacks = set()
                for event in row:
                    ch = event['channel']; data_channels.add(ch)
                    if event.get('note', 255) < 120:
                        notes.add(ch); attacks.add(ch)
                    cmd, param = event.get('effect', (0, 0))
                    if cmd:
                        commands[chr(64+cmd)] += 1
                        if cmd == 19: specials[f'{param:02X}'] += 1
                peak_row_attacks = max(peak_row_attacks, len(attacks))
        audible_notes={c for c in notes if not(self.channel_pan[c-1]&128)}
        used_mask = sum(1 << (c-1) for c in audible_notes if c <= 8)
        exceeds = any(c > 8 for c in data_channels)
        # These guarantees apply to direct channel-to-voice mapping only.
        free_mask = (~used_mask) & 255
        timer=(20000//self.initial_tempo) if self.initial_tempo>=80 else None
        return dict(song=self.path.stem, title=self.title, source=str(self.path),
                    mapping='IT channel N -> DSP voice N-1; no automatic voice stealing',
                    data_channels=sorted(data_channels), note_channels=sorted(notes), audible_note_channels=sorted(audible_notes),
                    permanently_free_voices=([i for i in range(8) if free_mask & (1 << i)] if not exceeds else []),
                    permanently_free_count=(8-len(audible_notes) if not exceeds else None),
                    safe_stock_sfx_voices=([i for i in (6, 7) if free_mask & (1 << i)] if not exceeds else []),
                    safe_stock_sfx_count=(sum(bool(free_mask & (1 << i)) for i in (6, 7)) if not exceeds else None),
                    exceeds_eight_channels=exceeds,
                    initial_speed=self.initial_speed,initial_tempo=self.initial_tempo,
                    hardware_tempo=(self.initial_tempo if timer else None),
                    timer_period_floor=timer,timer_period_fractional=True,timer_period_quantum_microseconds=125,
                    peak_row_note_events=peak_row_attacks,
                    commands=dict(commands), special_commands=dict(specials))
