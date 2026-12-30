"""Lossless, directly readable 128-byte source dictionary for game uploads.

Only ROM source lookup changes. There is no audio reencoding, SPC decoder,
additional upload byte, or change to destination addresses. Runtime support and
paired load-time measurements are required before selecting this format.
"""
import hashlib

CHUNK = 128
OVERLAP = False
MAIN_BASE, MAIN_BYTES = 0x800000, 0x400000
BONUS_BASE, BONUS_BYTES = 0x100000, 0x100000
BONUS_INDEX = MAIN_BYTES//CHUNK
TABLE_KEYS = ['virtual_source_low', 'virtual_source_high', 'virtual_source_bank']


def is_virtual(address):
    return (MAIN_BASE <= address < MAIN_BASE+MAIN_BYTES or
            BONUS_BASE <= address < BONUS_BASE+BONUS_BYTES)


def source_index(address):
    if MAIN_BASE <= address < MAIN_BASE+MAIN_BYTES:
        return (address-MAIN_BASE)//CHUNK
    assert BONUS_BASE <= address < BONUS_BASE+BONUS_BYTES
    return BONUS_INDEX+(address-BONUS_BASE)//CHUNK


class SourceMap:
    def __init__(self, bodies, mutable, aliases, bonus_only):
        self.backing = {key:body for key,body in bodies.items() if key in mutable}
        self.locations = {}
        self.references = {}
        cursors = [0, 0]
        roots = sorted((key for key in bodies if key not in mutable and key not in aliases),
                       key=lambda key:(key in bonus_only, -len(bodies[key]), key))
        for key in roots:
            group = int(key in bonus_only)
            base,capacity = ((MAIN_BASE,MAIN_BYTES),(BONUS_BASE,BONUS_BYTES))[group]
            body = bodies[key]
            address = base+cursors[group]
            self.locations[key] = (address,-1,-1)
            assert cursors[group]+len(body) <= capacity, ('virtual source space full', group)
            for offset in range(0,len(body),CHUNK):
                chunk = body[offset:offset+CHUNK]
                # Separate namespace: patched metadata may have identical bytes.
                child = 'raw:'+hashlib.sha256(chunk).hexdigest()
                assert child not in self.backing or self.backing[child] == chunk
                self.backing[child] = chunk
                self.references[source_index(address+offset)] = child
            cursors[group] += ((len(body)+CHUNK-1)//CHUNK)*CHUNK
        for key,(parent,offset) in aliases.items():
            self.locations[key] = (self.locations[parent][0]+offset,-1,-1)
        self.count = max(self.references)+1
        assert self.count <= 65536
        self.raw_blocks={key:body for key,body in self.backing.items()if key.startswith('raw:')}
        self.overlap_locations={}
        if OVERLAP:
            from raw_source_overlap import pack_blocks
            joined,self.overlap_locations=pack_blocks(self.raw_blocks)
            self.backing={key:body for key,body in self.backing.items()if not key.startswith('raw:')}
            self.backing.update(joined)
        for key in TABLE_KEYS:
            self.backing[key] = bytes(self.count)
        self.cursors = cursors

    def finish(self, placed, regions):
        for key,(parent,offset)in self.overlap_locations.items():
            address,region,start=placed[parent]
            placed[key]=(address+offset,region,start+offset)
        self.placed = placed
        tables = [bytearray(self.count) for _ in range(3)]
        for index,key in self.references.items():
            address = placed[key][0]
            for part in range(3):
                tables[part][index] = (address>>(8*part))&255
        for key,body in zip(TABLE_KEYS,tables):
            _,region,offset = placed[key]
            regions[region]['body'][offset:offset+len(body)] = body
        return dict(version=1,format='raw source dictionary128',chunk_bytes=CHUNK,
                    main_base=MAIN_BASE,main_capacity=MAIN_BYTES,
                    bonus_base=BONUS_BASE,bonus_capacity=BONUS_BYTES,
                    bonus_index=BONUS_INDEX,entries=self.count,
                    tables=[placed[key][0] for key in TABLE_KEYS],
                    virtual_bytes=self.cursors,dictionary_objects=len(self.backing)-3,
                    dictionary_bytes=sum(len(body)for key,body in self.backing.items()
                                         if key.startswith(('raw:','joined:'))),
                    raw_overlap_bytes_saved=sum(map(len,self.raw_blocks.values()))-sum(len(body)for key,body in self.backing.items()if key.startswith(('raw:','joined:'))),
                    runtime_status='requires virtual source sender; not playback-qualified')

    def read(self, address, size, read_physical):
        result = bytearray()
        while size:
            index = source_index(address)
            key = self.references[index]
            within = address&(CHUNK-1)
            take = min(size,CHUNK-within)
            assert within+take <= len(self.raw_blocks[key]), ('read beyond source object',hex(address),take)
            result.extend(read_physical(self.placed[key][0]+within,take))
            address += take
            size -= take
        return result


def read_source(manifest, address, size, read_physical):
    """Independent file/debugger reader for already generated source maps."""
    if not is_virtual(address):
        return read_physical(address,size)
    spec = manifest['audio_source_map']
    result = bytearray()
    while size:
        index = source_index(address)
        assert index < spec['entries']
        pointer = sum(read_physical(table+index,1)[0]<<(8*part)
                      for part,table in enumerate(spec['tables']))
        assert pointer
        within = address&(CHUNK-1)
        take = min(size,CHUNK-within)
        result.extend(read_physical(pointer+within,take))
        address += take
        size -= take
    return result
