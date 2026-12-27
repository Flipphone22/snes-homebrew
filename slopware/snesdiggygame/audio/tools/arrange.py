"""Editable source-to-slot adaptation with explicit tail-cut audit.

The latest-note policy is intentionally narrow: all shared triggers must name
their instrument, and shared pitch commands must supply their own memory. This
prevents state from a previous owner leaking into a newly assigned source part.
"""
import copy

def is_global(fx,param):
    return fx in (0x0b,0x0d,0x0f,0x10,0x11) or (fx==0x0e and param>>4 in (6,14))

def apply_arrangement(module, arrangement):
    slots=arrangement['slots'];sources=[]
    for slot in slots:
        if isinstance(slot,dict):
            if slot.get('mode') not in ('latest_note','tick_arpeggio'):raise ValueError('unknown arrangement mode')
            if slot['mode']=='tick_arpeggio' and (len(slot['sources'])!=2 or slot.get('ticks_per_note')!=1):
                raise ValueError('tick arpeggio currently requires two sources and one tick per note')
            sources.append(slot['sources'])
        else:sources.append([] if slot is None else [slot])
    assigned=[ch for channels in sources for ch in channels]
    if len(slots)!=6 or len(assigned)!=len(set(assigned)) or any(type(ch)!=int or not 1<=ch<=module['channels'] for ch in assigned):
        raise ValueError('arrangement requires six slots with unique valid source channels')
    for p,rows in enumerate(module['patterns']):
        for r,row in enumerate(rows):
            for ch,event in enumerate(row,1):
                if any(event) and ch not in assigned:
                    raise ValueError(f'pattern {p} row {r} channel {ch}: unmapped event (including globals)')
    adapted=copy.deepcopy(module);adapted['channels']=6
    audit={'decisions':arrangement.get('decisions',[]),'handoffs':[], 'discarded_tail_events':[],
        'source_note_triggers':0,'adapted_note_triggers':0,'note_triggers_by_source':{}}
    if any(isinstance(slot,dict) and slot['mode']=='tick_arpeggio' for slot in slots):
        if any(isinstance(slot,dict) and slot['mode']!='tick_arpeggio' for slot in slots):
            raise ValueError('mixed logical arpeggio and destructive tail merges are unsupported')
        # Retain every source field, including globals on paired channels. The
        # runtime schedules these logical channels onto the authored six slots.
        adapted=copy.deepcopy(module);audit['mode']='eight logical parts, six hardware slots'
        audit['restart_global_volume']=arrangement.get('restart_global_volume')
        for p in module['orders']:
            for row in module['patterns'][p]:
                for ch,event in enumerate(row,1):
                    if 1<=event[0]<=96:
                        audit['source_note_triggers']+=1
                        audit['note_triggers_by_source'][str(ch)]=audit['note_triggers_by_source'].get(str(ch),0)+1
        audit['adapted_note_triggers']=audit['source_note_triggers']
        return adapted,audit
    if all(len(channels)<=1 for channels in sources):
        adapted['patterns']=[[[list(row[channels[0]-1]) if channels else [0]*5 for channels in sources]
            for row in rows] for rows in module['patterns']]
        for p in module['orders']:
            for row in module['patterns'][p]:
                for ch,event in enumerate(row,1):
                    if 1<=event[0]<=96:
                        audit['source_note_triggers']+=1
                        audit['note_triggers_by_source'][str(ch)]=audit['note_triggers_by_source'].get(str(ch),0)+1
        audit['adapted_note_triggers']=audit['source_note_triggers']
        return adapted,audit
    # Each order owns a pattern copy so ownership entering a pattern is explicit.
    # Flow-control globals require a separate retained global stream; fail until
    # that path exists. The confirmed 7basement source has none.
    owners=[None]*6;adapted['orders']=list(range(len(module['orders'])));adapted['patterns']=[]
    last_trigger=[None]*6
    for order,p in enumerate(module['orders']):
        rows=[]
        for r,row in enumerate(module['patterns'][p]):
            target=[[0]*5 for _ in range(6)]
            for ch,event in enumerate(row,1):
                if is_global(event[3],event[4]):
                    raise ValueError(f'order {order} pattern {p} row {r} channel {ch}: global command must be retained; shared arrangement does not support this flow')
                if 1<=event[0]<=96:
                    audit['source_note_triggers']+=1
                    audit['note_triggers_by_source'][str(ch)]=audit['note_triggers_by_source'].get(str(ch),0)+1
            for slot,channels in enumerate(sources):
                if len(channels)<=1:
                    if channels:target[slot]=list(row[channels[0]-1])
                    continue
                notes=[ch for ch in channels if 1<=row[ch-1][0]<=96]
                where=f'order {order} pattern {p} row {r} slot {slot}'
                if len(notes)>1:raise ValueError(where+': simultaneous source notes require an authored voicing')
                if notes:
                    ch=notes[0];event=row[ch-1]
                    if not event[1]:raise ValueError(where+': shared trigger must name its instrument')
                    if owners[slot] is not None and owners[slot]!=ch:
                        audit['handoffs'].append(dict(order=order,pattern=p,row=r,slot=slot,
                            outgoing_source=owners[slot],incoming_source=ch,
                            previous_trigger=last_trigger[slot],change='replace outgoing sustain/tail at this note'))
                    owners[slot]=ch;last_trigger[slot]=[order,r]
                owner=owners[slot]
                for ch in channels:
                    event=row[ch-1]
                    if not any(event):continue
                    n,ins,vol,fx,param=event
                    if ins and not n:raise ValueError(where+': instrument-only event needs source-state resolution')
                    if fx in (3,4) or (fx in (1,2) and not param):
                        raise ValueError(where+': shared effect memory requires source-state resolution')
                    if ch==owner:target[slot]=list(event)
                    else:
                        if owner is None:raise ValueError(where+': local command before first trigger requires source state')
                        audit['discarded_tail_events'].append(dict(order=order,pattern=p,row=r,slot=slot,
                            source=ch,event=event,reason='source tail was replaced by the current slot owner'))
            audit['adapted_note_triggers']+=sum(1<=e[0]<=96 for e in target)
            rows.append(target)
        adapted['patterns'].append(rows)
    if audit['source_note_triggers']!=audit['adapted_note_triggers']:
        raise ValueError('arrangement lost a source note trigger')
    return adapted,audit
