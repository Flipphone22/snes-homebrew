from collections import Counter
import heapq,struct

def encode_blocks(blocks):
 freq=Counter(b for data in blocks for b in data);heap=[];serial=0
 for b,n in sorted(freq.items()):heapq.heappush(heap,(n,serial,b));serial+=1
 if len(heap)==1:heapq.heappush(heap,(1,serial,(heap[0][2]+1)%256));serial+=1
 while len(heap)>1:
  a=heapq.heappop(heap);b=heapq.heappop(heap);heapq.heappush(heap,(a[0]+b[0],serial,(a[2],b[2])));serial+=1
 root=heap[0][2];nodes=[];codes={}
 def visit(node,code=0,bits=0):
  if isinstance(node,int):codes[node]=(code,bits);return 0x8000|node
  i=len(nodes);nodes.append(None);left=visit(node[0],code<<1,bits+1);right=visit(node[1],(code<<1)|1,bits+1);nodes[i]=(left,right);return i
 assert visit(root)==0
 table=b''.join(struct.pack('<HH',*n)for n in nodes);encoded=[]
 for data in blocks:
  out=bytearray();acc=bits=0
  for b in data:
   value,n=codes[b];acc=(acc<<n)|value;bits+=n
   while bits>=8:bits-=8;out.append((acc>>bits)&255)
  if bits:out.append((acc<<(8-bits))&255)
  encoded.append(bytes(out))
 return table,encoded

def decode(data,size,table):
 out=bytearray();at=0;mask=0;byte=0
 while len(out)<size:
  node=0
  while not node&0x8000:
   if not mask:byte=data[at];at+=1;mask=128
   bit=1 if byte&mask else 0;mask>>=1;node=struct.unpack_from('<H',table,node*4+bit*2)[0]
  out.append(node&255)
 return bytes(out)
