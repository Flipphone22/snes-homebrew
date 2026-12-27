"""Native sparse rows: count, then (3-bit channel | 5-bit field mask), values.

Zero fields reconstruct as zero. Global commands stay in source-channel order,
including when their channel has no note or hardware voice assignment.
"""
def encode_rows(rows):
    output=bytearray()
    for row in rows:
        if len(row)>8:raise ValueError('native event channel exceeds three-bit index')
        cells=[(ch,event) for ch,event in enumerate(row) if any(event)]
        output.append(len(cells))
        for ch,event in cells:
            if len(event)!=5:raise ValueError('native event requires five XM fields')
            mask=sum(1<<i for i,value in enumerate(event) if value)
            output.append(ch|(mask<<3))
            output.extend(value for value in event if value)
    return bytes(output)

def decode_rows(data, rows, channels):
    if not 1<=channels<=8:raise ValueError('native channel count')
    pos=0;output=[]
    for _ in range(rows):
        if pos>=len(data):raise ValueError('truncated native row')
        count=data[pos];pos+=1;row=[[0]*5 for _ in range(channels)];seen=set()
        if count>channels:raise ValueError('native event count exceeds channels')
        for _ in range(count):
            if pos>=len(data):raise ValueError('truncated native header')
            tag=data[pos];pos+=1;ch=tag&7;mask=tag>>3
            if ch>=channels or ch in seen or not mask:raise ValueError('invalid native channel/mask')
            seen.add(ch)
            for i in range(5):
                if mask&(1<<i):
                    if pos>=len(data):raise ValueError('truncated native field')
                    row[ch][i]=data[pos];pos+=1
        output.append(row)
    if pos!=len(data):raise ValueError('trailing native pattern bytes')
    return output
