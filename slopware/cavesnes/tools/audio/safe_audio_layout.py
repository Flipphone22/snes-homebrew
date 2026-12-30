"""Place raw audio spans outside ExHiROM SRAM shadows, with checked relocations.

The allocator moves complete literals/chunks, never splits an upload across a
hole. Only pointer fields in loader descriptors change; sample/pattern bytes
remain exact. Fixed linker reservations enforce the same ownership at link time.
"""
from bisect import bisect_right
import hashlib
import json
import struct
from pack_harness import Pool


class TrackedPool(Pool):
    def __init__(self):
        super().__init__()
        self.extents = {}

    def add(self, body):
        address = super().add(body)
        self.extents[address] = len(body)
        return address


def rom_offset(address):
    bank, offset = address >> 16, address & 65535
    if 0xc0 <= bank <= 0xff:
        return address-0xc00000
    if 0x40 <= bank <= 0x7d:
        assert bank < 0x70 or offset >= 0x8000, ('SRAM shadows ROM', hex(address))
        return address
    if bank <= 0x3f and offset >= 0x8000:
        return 0x400000+address
    raise AssertionError(('not cartridge ROM', hex(address)))


def windows():
    # Main C ROM ends at F34000; its dedicated KB window stays at F70000.
    spans = [(0x420000, 0x700000), (0xf34000, 0xf70000),
             (0xc00000, 0xc08000), (0xf78000, 0xf80000),
             (0x408000, 0x40f000), (0x3e8000, 0x3f0000),
             (0x3f8000, 0x400000), (0xc0c000, 0xc10000),
             (0x415000, 0x418000), (0x41c000, 0x420000)]
    spans += [(bank*65536+0x8000, (bank+1)*65536) for bank in range(0x70, 0x7e)]
    return spans


def contained_spans(bodies, mutable):
    """Share immutable subspans without adding a runtime decompressor.

    Descriptor addresses are patched after placement. Neither their bytes nor
    their children may alias a raw sample or pattern span.
    """
    roots = []
    aliases = {}
    for key in sorted(bodies, key=lambda k: (-len(bodies[k]), k)):
        if key in mutable:
            continue
        body = bodies[key]
        for parent in roots:
            offset = bodies[parent].find(body)
            if offset >= 0:
                aliases[key] = (parent, offset)
                break
        else:
            roots.append(key)
    return aliases


def relocate(manifest, pool, pages, descriptors, plans, fills, out, *, virtual_sources=False, bonus_pool=None):
    bodies = {}
    old = {}
    extents = dict(pool.extents)
    def intern(body):
        body = bytes(body)
        key = hashlib.sha256(body).hexdigest()
        assert key not in bodies or bodies[key] == body
        bodies[key] = body
        return key
    for address, size in pool.extents.items():
        off = address-pool.base
        old[address] = intern(pool.data[off:off+size])
    main_keys = set(bodies)
    bonus_keys = set()
    if virtual_sources and bonus_pool is not None:
        extents.update(bonus_pool.extents)
        for address,size in bonus_pool.extents.items():
            off=address-bonus_pool.base
            key=intern(bonus_pool.data[off:off+size])
            old[address]=key;bonus_keys.add(key)
    page_keys = {}
    for song in manifest['songs']:
        page = song.get('paging')
        if not page:
            continue
        page_keys[song['name']] = []
        for address, size in zip(page['rom_pages'], page['page_sizes']):
            off = address-0x7d0000
            assert 0 <= off and off+size <= len(pages)
            page_keys[song['name']].append(intern(pages[off:off+size]))
        music = page.get('music_stream')
        if music:
            keys = []
            for i in range(music['chunk_count']):
                off = music['rom_base']-0x7d0000+i*music['half_bytes']
                assert 0 <= off and off+music['half_bytes'] <= len(pages)
                keys.append(intern(pages[off:off+music['half_bytes']]))
            page_keys[song['name']+'_music'] = keys
    mutable = {old[address] for address in descriptors}
    mutable.update(old[plan['pointer']] for plan in plans)
    aliases = contained_spans(bodies, mutable)
    source_map = None
    backing = bodies
    spans = windows()
    compact=manifest.get('compact_layout',{})
    code_capacity=0x4260 if compact else 0x5000 if virtual_sources else 0x4000  # compact: +0x200 burst sender, +0x60 IRQ busy-slot cap, idle slot skip, burst tail wait
    native_end=compact.get('native_rom_end',0xf34000)
    if virtual_sources:
        from audio_source_map import SourceMap
        source_map=SourceMap(bodies,mutable,aliases,bonus_keys-main_keys)
        backing=source_map.backing
        spans=[(0xc08000+code_capacity if lo==0xc0c000 else 0x418000+code_capacity if lo==0x41c000 else lo,hi)
               for lo,hi in spans]
        spans += [(0xf80000,0x1000000)]
    if compact:
        assert virtual_sources and 0xc10000<=native_end<=0xf34000 and not native_end&255
        delta_base=compact['delta_base'];delta_size=compact['delta_reserved_bytes']
        spans=[(native_end if lo==0xf34000 else lo,delta_base if lo==0x420000 else hi)for lo,hi in spans]
        spans.append((delta_base+delta_size,(delta_base&0xff0000)+0x10000))
        target=compact['rom_bytes']
        spans=[(lo,lo+min(hi-lo,target-rom_offset(lo)))for lo,hi in spans if rom_offset(lo)<target]
        assert all(hi>lo for lo,hi in spans)
    regions = [dict(base=lo, capacity=hi-lo, body=bytearray()) for lo, hi in spans]
    placed = {}
    for key in sorted(backing, key=lambda k: (-len(backing[k]), k)):
        if source_map is None and key in aliases:
            continue
        body = backing[key]
        choices = [(r['capacity']-len(r['body']), i) for i, r in enumerate(regions)
                   if r['capacity']-len(r['body']) >= len(body)]
        assert choices, ('safe audio ROM full', len(body), sum(r['capacity']-len(r['body']) for r in regions))
        _, i = min(choices)
        region = regions[i]
        address = region['base']+len(region['body'])
        assert rom_offset(address+len(body)-1)-rom_offset(address) == len(body)-1
        placed[key] = (address, i, len(region['body']))
        region['body'].extend(body)
    if source_map is None:
        for key, (parent, offset) in aliases.items():
            address, index, start = placed[parent]
            placed[key] = (address+offset, index, start+offset)
    else:
        manifest['audio_source_map']=source_map.finish(placed,regions)
        placed.update(source_map.locations)
    starts = sorted(old)
    def move(address, size=1):
        if not virtual_sources and 0xf80000 <= address < 0x1000000:
            # The separately reserved bonus pool has no SRAM holes.
            assert address+size <= 0xffffff
            return address
        i = bisect_right(starts, address)-1
        assert i >= 0
        start = starts[i]
        assert start <= address and address+size <= start+extents[start], (hex(address), size)
        return placed[old[start]][0]+address-start
    patched = {}
    def descriptor(address, count, skip):
        key = old[address]
        data = bytearray(bodies[key])
        assert len(data) == skip+count*8
        for i in range(count):
            at = skip+i*8
            kind = data[at]
            source = int.from_bytes(data[at+1:at+4], 'little')
            size = int.from_bytes(data[at+4:at+6], 'little')
            if kind == 0:
                data[at+1:at+4] = move(source, size).to_bytes(3, 'little')
            else:
                assert kind in (1, 2)
        assert key not in patched or patched[key] == data
        patched[key] = data
        return data
    for i, address in enumerate(descriptors):
        descriptor(address, bodies[old[address]][0], 1)
        descriptors[i] = move(address)
        manifest['songs'][i]['packed_descriptor'] = descriptors[i]
    for song, plan in zip(manifest['songs'], plans):
        body = descriptor(plan['pointer'], plan['count'], 0)
        plan['pointer'] = move(plan['pointer'])
        song['resident_plan'].update(address=plan['pointer'], descriptor_sha256=hashlib.sha256(body).hexdigest())
    for value, address in list(fills.items()):
        fills[value] = move(address, 756)
    for effect in manifest['effects']:
        effect['address'] = move(effect['address'], effect['size'])
    for song in manifest['songs']:
        music = song.get('music_stream')
        if music:
            music['rom_rows'] = [move(p, music['half_bytes']) for p in music['rom_rows']]
        page = song.get('paging')
        if page:
            page['rom_pages'] = [placed[key][0] for key in page_keys[song['name']]]
            music = page.get('music_stream')
            if music:
                music['rom_rows'] = [placed[key][0] for key in page_keys[song['name']+'_music']]
                music.pop('rom_base', None)
    for key, body in patched.items():
        _, i, off = placed[key]
        regions[i]['body'][off:off+len(body)] = body
    def read_physical(address, size):
        for region in regions:
            offset = address-region['base']
            if 0 <= offset and offset+size <= len(region['body']):
                return region['body'][offset:offset+size]
        raise AssertionError(('unallocated relocated read', hex(address), size))
    def read(address,size):
        from audio_source_map import is_virtual
        if source_map is not None and is_virtual(address):
            return source_map.read(address,size,read_physical)
        return read_physical(address,size)
    # Verify every original object, including scatter boundaries and tails.
    for key, expected in bodies.items():
        address, i, off = placed[key]
        assert read(address,len(expected)) == patched.get(key,expected)
        if i>=0:
            assert rom_offset(address+len(expected)-1) == rom_offset(address)+len(expected)-1
    # Replay both loaders independently against the original complete images.
    # Descriptor relocation must preserve target, length, fill and literal data.
    for index, song in enumerate(manifest['songs']):
        image = (out/('image-%d.bin' % (song['bank']-192))).read_bytes()
        for pointer, count, skip in [(descriptors[index], read(descriptors[index], 1)[0], 1)] + (
                [(plans[index]['pointer'], plans[index]['count'], 0)] if plans else []):
            body = read(pointer, skip+count*8)
            for i in range(count):
                at = skip+i*8
                kind = body[at]
                source = int.from_bytes(body[at+1:at+4], 'little')
                size, target = struct.unpack_from('<HH', body, at+4)
                if kind == 0:
                    actual = read(source, size)
                elif kind == 1:
                    actual = bytes([source])*size
                else:
                    assert kind == 2 and size == 2
                    actual = source.to_bytes(2, 'little')
                assert actual == image[target:target+size], ('relocated loader mismatch', song['name'], target)
    result = []
    for i, region in enumerate(regions):
        if not region['body']:
            continue
        name = 'safe%02d' % i
        file = name+'.bin'
        (out/file).write_bytes(region['body'])
        result.append(dict(name=name, file=file, base=region['base'], capacity=region['capacity'],
                           bytes=len(region['body']), rom_offset=rom_offset(region['base'])))
    manifest['safe_audio_layout'] = dict(version=1, regions=result, objects=len(bodies),
        used_bytes=sum(r['bytes'] for r in result),
        capacity_bytes=sum(r['capacity'] for r in regions),
        native_rom_end=native_end, kb_window=0xf70000, kb_capacity=0x8000,
        code_capacity=code_capacity, entries_capacity=0x5000, credits_end=0x408000,
        policy='Whole raw upload spans; excludes SRAM $70-$7D:0000-7FFF and WRAM banks. Byte-exact sample and pattern relocation; no audio decoding in IRQ.')
    manifest['safe_audio_layout']['contained_spans'] = dict(
        objects=len(aliases), saved_bytes=sum(len(bodies[key]) for key in aliases),
        policy='Immutable byte-exact subspans share their parent ROM bytes; patched descriptors never alias.')
    if source_map is not None:
        spec=manifest['audio_source_map']
        (out/'virtual_sources.inc').write_text('\n'.join(
            ['.DEFINE GAME_VIRTUAL_AUDIO 1']+
            ['.DEFINE AUDIO_SOURCE_MAP_'+name+' $%06X'%address
             for name,address in zip(['LOW','HIGH','BANK'],spec['tables'])])+'\n')
    inventory = [dict(source_sha256=key, address=placed[key][0], bytes=len(body),
                      mutable=key in mutable, parent=aliases.get(key),
                      stored_sha256=hashlib.sha256(patched.get(key, body)).hexdigest())
                 for key, body in sorted(bodies.items())]
    (out/'safe-objects.json').write_text(json.dumps(inventory, indent=2)+'\n')
