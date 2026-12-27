"""Author compact SNES room layouts for the original 18 room concepts."""
from pathlib import Path
from collections import deque
ROOT=Path(__file__).resolve().parents[1]
NAMES=['BIG ONE','BOXY','BUTTONS','MAZE','GLADIATOR','STRIP','TIGHT','COLUMNS','CASTLE','BIG BOXY','RECTY','PATCHY','FOREST BOX','TIGHT TWO','MASSIVE','THIN LINE','FOUR CASTLES','THE STRIPS']
def room(index):
    a=[[0]*32 for _ in range(24)]
    def rect(x,y,w,h,v=1):
        for yy in range(y,y+h):
            for xx in range(x,x+w):a[yy][xx]=v
    def ring(x,y,w,h):
        rect(x,y,w,1);rect(x,y+h-1,w,1);rect(x,y,1,h);rect(x+w-1,y,1,h)
        rect(x+w//2-1,y,2,1,0);rect(x+w//2-1,y+h-1,2,1,0)
        rect(x,y+h//2-1,1,2,0);rect(x+w-1,y+h//2-1,1,2,0)
    if index==0:
        for x in [6,24]:
            for y in [5,17]:rect(x,y,2,2)
    elif index==1:ring(6,4,20,16)
    elif index==2:
        for x in [4,11,20,27]:
            for y in [3,9,18]:rect(x,y,2,2)
    elif index==3:
        for y,gap in [(5,3),(9,26),(15,3),(19,26)]:rect(2,y,28,1);rect(gap,y,3,1,0)
    elif index==4:
        for x,y in [(4,4),(23,4),(4,16),(23,16)]:rect(x,y,5,4)
        ring(11,7,10,10)
    elif index==5:
        for y in [5,11,17]:rect(4,y,24,2);rect(8,y,3,2,0);rect(22,y,3,2,0)
    elif index==6:
        for x in range(3,29,4):
            for y in range(3,22,4):rect(x,y,2,2)
    elif index==7:
        for x in [5,11,20,26]:
            for y in [4,10,18]:rect(x,y,2,2)
    elif index==8:
        ring(6,4,20,16)
        for x,y in [(5,3),(24,3),(5,18),(24,18)]:rect(x,y,3,3)
    elif index==9:ring(2,2,28,20)
    elif index==10:
        for x in [8,22]:rect(x,3,2,18);rect(x,6,2,3,0);rect(x,15,2,3,0)
    elif index==11:
        for x,y,w,h in [(3,4,4,2),(10,3,3,3),(20,5,4,2),(27,3,2,5),(5,14,3,3),(11,19,5,2),(22,16,4,3),(17,8,3,2)]:rect(x,y,w,h)
    elif index==12:
        for x in range(3,30,3):
            for y in range(3,22,3):rect(x,y,1,1)
    elif index==13:
        for x in range(3,29,5):
            for y in range(3,21,5):rect(x,y,3,3)
    elif index==14:
        for x,y in [(4,4),(25,4),(4,18),(25,18)]:rect(x,y,3,2)
    elif index==15:
        rect(1,1,30,8);rect(1,15,30,8);rect(15,1,2,22,0)
    elif index==16:
        for x in [3,19]:
            for y in [2,15]:ring(x,y,10,8)
    elif index==17:
        for x in [5,11,20,26]:rect(x,2,2,20);rect(x,6,2,3,0);rect(x,16,2,3,0)
    # The spawn area is deliberately clear, and the four gates stay connected.
    rect(13,10,6,5,0)
    rect(0,0,32,1);rect(0,23,32,1);rect(0,0,1,24);rect(31,0,1,24)
    rect(15,0,2,1,0);rect(15,23,2,1,0);rect(0,11,1,2,0);rect(31,11,1,2,0)
    for y in [3,8,16,21]:
        for x in [3,9,21,27]:
            if not a[y][x]:a[y][x]=2
    a[12][15]=5;a[12][17]=6
    return bytes(v for row in a for v in row)
def reachable(data):
    todo=deque([12*32+14]);seen={todo[0]}
    while todo:
        c=todo.popleft();x,y=c%32,c//32
        for xx,yy in [(x-1,y),(x+1,y),(x,y-1),(x,y+1)]:
            n=yy*32+xx
            if 0<=xx<32 and 0<=yy<24 and data[n]!=1 and n not in seen:seen.add(n);todo.append(n)
    return len(seen)==sum(v!=1 for v in data)
def build():
    rooms=[room(i) for i in range(18)]
    for i,r in enumerate(rooms):assert reachable(r),NAMES[i]
    assert len(set(rooms))==18
    (ROOT/'assets/maps.bin').write_bytes(b''.join(rooms))
    lines=['/* Generated SNES layouts; see tools/maps.py. */','#define MAP_ROM_OFFSET 0xa400u','#ifndef SNES','static const uint8_t map_data[MAP_COUNT][CELLS]={']
    for r in rooms:lines.append('{'+','.join(map(str,r))+'},')
    lines.extend(['};','#endif'])
    (ROOT/'assets/maps.h').write_text('\n'.join(lines)+'\n')
    print('Packed 18 distinct connected rooms')
if __name__=='__main__':build()
