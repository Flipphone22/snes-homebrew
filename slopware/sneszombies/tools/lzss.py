"""Small 4 KiB-window LZSS codec for launch-time WRAM overlays."""
from collections import defaultdict,deque

def compress(data):
 out=bytearray();seen=defaultdict(deque);at=0
 while at<len(data):
  flag=len(out);out.append(0)
  for bit in range(8):
   if at>=len(data):break
   best=0;distance=0;key=data[at:at+3]
   if len(key)==3:
    q=seen[key]
    while q and at-q[0]>4096:q.popleft()
    for p in reversed(list(q)[-96:]):
     n=3
     while n<18 and at+n<len(data) and data[p+n]==data[at+n]:n+=1
     if n>best:best=n;distance=at-p
     if n==18:break
   if best>=3:out+=(distance-1|((best-3)<<12)).to_bytes(2,'little');n=best
   else:out[flag]|=1<<bit;out.append(data[at]);n=1
   for p in range(at,at+n):
    if p+3<=len(data):seen[data[p:p+3]].append(p)
   at+=n
 return bytes(out)
def decompress(data,size):
 out=bytearray();at=0
 while len(out)<size:
  flags=data[at];at+=1
  for bit in range(8):
   if len(out)>=size:break
   if flags&(1<<bit):out.append(data[at]);at+=1
   else:
    v=int.from_bytes(data[at:at+2],'little');at+=2;distance=(v&4095)+1;n=(v>>12)+3
    assert distance<=len(out)
    for _ in range(n):out.append(out[-distance])
 assert len(out)==size and at==len(data)
 return bytes(out)
