"""Join immutable raw source blocks at exact overlaps; no runtime decoder."""
from collections import defaultdict, deque


def pack_blocks(blocks, maximum=32768):
    keys=sorted(blocks)
    bodies=[blocks[key] for key in keys]
    count=len(keys)
    parent=list(range(count)); head=list(range(count)); tail=list(range(count))
    sizes=list(map(len,bodies)); following={}; overlap={}
    def root(i):
        while parent[i]!=i:
            parent[i]=parent[parent[i]];i=parent[i]
        return i
    for length in range(max(map(len,bodies),default=1)-1,0,-1):
        prefixes=defaultdict(deque)
        for i,body in enumerate(bodies):
            if head[root(i)]==i and len(body)>length:
                prefixes[body[:length]].append(i)
        for i,body in enumerate(bodies):
            a=root(i)
            if tail[a]!=i or len(body)<=length:continue
            candidates=prefixes.get(body[-length:])
            if not candidates:continue
            for _ in range(len(candidates)):
                j=candidates.popleft();b=root(j)
                if head[b]!=j:continue
                if a==b or sizes[a]+sizes[b]-length>maximum:
                    candidates.append(j);continue
                following[i]=j;overlap[j]=length
                parent[b]=a;tail[a]=tail[b];sizes[a]+=sizes[b]-length
                break
    result={};locations={}
    for i in range(count):
        if head[root(i)]!=i:continue
        name='joined:'+keys[i];body=bytearray(bodies[i]);locations[keys[i]]=(name,0)
        at=i
        while at in following:
            at=following[at];n=overlap[at]
            locations[keys[at]]=(name,len(body)-n);body.extend(bodies[at][n:])
        result[name]=bytes(body)
    for key,(name,offset) in locations.items():
        assert result[name][offset:offset+len(blocks[key])]==blocks[key]
    assert len(locations)==count
    return result,locations
