"""Function order for the game link: port/native/text-order.txt.

A section may not cross a 64 KiB bank, so the linker pads to the next bank
whenever the next function does not fit. In the compiler's own order that
padding is luck: one build wasted 1.6 KiB over ten bank edges, the next
(700 bytes more code) 24 KiB, because the 17 KiB main() met an edge, and no
longer fit the ROM. This packs the compiled C functions of a linked build
into banks first-fit by decreasing size and lists every bank's functions
largest first, so each edge falls among the smallest functions; a build
whose sizes have drifted since still pads only a few bytes per edge.
Functions not listed (new ones, assembly) follow in the linker's order.
The compiled code is program.o in a build with --tidy-assembly.

    python3 tools/native/pack_text_order.py out/six-mib-<label>-asm-v329/game.map
"""
from pathlib import Path
import re,sys
ROOT=Path(__file__).resolve().parents[2]
def sections(map_path):
    rows=[];inside=False
    for line in Path(map_path).read_text(errors='replace').splitlines():
        m=re.match(r'\s*([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+(\d+)\s+(.*)$',line)
        if not m:continue
        name=m[5].strip()
        if name=='.text':inside=True;start=int(m[1],16);continue
        if inside and re.fullmatch(r'\.[\w.]+',name):break
        s=re.search(r'(?:game\.elf\.lto|program)\.o:\(\.text\.([^)]+)\)$',name) if inside else None
        if s and int(m[3],16):rows.append((int(m[3],16),s[1]))
    return start,rows
def pack(start,rows):
    banks=[[0x10000-(start&0xffff)-0x100,[]]]
    for size,name in sorted(rows,key=lambda r:(-r[0],r[1])):
        for bank in banks:
            if bank[0]>=size:bank[0]-=size;bank[1].append(name);break
        else:banks.append([0x10000-size,[name]])
    return banks
def order(map_path):
    """Function names in link order, and the summary line, for one link map
    (a map is written even when the link fails for size)."""
    start,rows=sections(map_path);banks=pack(start,rows)
    # Small functions on both sides of every bank edge: sizes drift by a few
    # KiB either way between builds (inlining), and largest-first alone padded
    # 3.4 KiB in ts16 where bank 1 had shrunk and bank 2 began with main().
    size=dict((name,n) for n,name in rows);names_out=[]
    for _,names in banks:
        small=[n for n in names if size[n]<256]
        names_out+=small[0::2]+[n for n in names if size[n]>=256]+small[1::2]
    return names_out,'%d functions, %d bytes, %d banks, free at bank ends: %s'%(len(rows),sum(r[0] for r in rows),len(banks),[b[0] for b in banks])
def main():
    names,summary=order(sys.argv[1])
    (ROOT/'port/native/text-order.txt').write_bytes(''.join(name+chr(10) for name in names).encode())
    print(summary)
if __name__=='__main__':main()
