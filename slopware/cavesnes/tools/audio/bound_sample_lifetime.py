"""Conservative lifetime proof for fixed-pitch samples and explicit row CFGs."""
import math
def bound(module,sample_id):
    sample=module.samples[sample_id-1]
    assert not sample['flags']&16 and not sample['vibrato'][1]
    assert all(e.get('effect',(0,0))[0] not in [1,3,20] for p in module.patterns for r in p for e in r),'variable timing/break needs a wider proof'
    def normalize(order,row):
        for _ in range(module.orders+1):
            if order>=module.orders or module.order_list[order]==255:order,row=0,0
            if module.order_list[order]==254:order,row=order+1,0;continue
            p=module.order_list[order]
            if row>=len(module.patterns[p]):order,row=order+1,0;continue
            return order,row
        raise AssertionError('empty order list')
    maximum=0;instances=0;witness=None
    for entry,p in enumerate(module.order_list):
        if p>=254:continue
        order,row=entry,0;seen={};path=[]
        while (order,row) not in seen:
            seen[order,row]=len(path)
            events=module.patterns[module.order_list[order]][row];path.append(events)
            jumps=[e['effect'][1] for e in events if e.get('effect',(0,0))[0]==2]
            assert len(jumps)<=1
            order,row=normalize(jumps[0],0) if jumps else normalize(order,row+1)
        split=seen[order,row];intro,cycle=path[:split],path[split:]
        focus=len(intro)+2*len(cycle);events_path=intro+cycle*3
        instrument=[1]*64;active={}
        for index,events in enumerate(events_path):
            for event in events:
                ch=event['channel']-1;note=event.get('note',255);cmd,param=event.get('effect',(0,0))
                if ch in active and active[ch][0]==sample_id:
                    assert cmd not in [5,6,7,8,10,12,15,17,18,19,21],'pitch/retrigger/offset effect'
                    assert not 105<=event.get('volume',0)<=127
                if event.get('instrument'):instrument[ch]=event['instrument']
                ins=instrument[ch]
                selected=module.instruments[ins-1]['note_map'][note] if note<120 and 0<ins<=module.instrument_count else None
                retrigger=selected is not None and cmd!=7
                if retrigger or note==254:
                    if ch in active:
                        sid,mapped,start=active.pop(ch)
                        if sid==sample_id and start<focus:
                            rows=index-start+1
                            rate=sample['c5speed']*2**((mapped-60)/12)
                            seconds=rows*module.initial_speed*math.ceil(20000/module.initial_tempo)*128/1024000
                            frames=math.ceil(seconds*rate*1.01)+32
                            if frames>maximum:maximum=frames;witness=dict(entry=entry,start_row=start,end_row=index,note=mapped,guard_rows=1,pitch_guard=1.01)
                            instances+=1
                    if retrigger and selected[1]:
                        active[ch]=(selected[1],selected[0],index)
                        if selected[1]==sample_id:assert cmd in [0,2] and module.instruments[ins-1]['nna']==0
        assert all(sid!=sample_id or start>=focus for sid,note,start in active.values()),'unbounded tail'
    assert instances and maximum
    return ((maximum+15)//16)*16,dict(instances=instances,maximum_frames=maximum,witness=witness,scope='every valid order start, intro and steady CFG loop; one guard row plus 1% pitch guard; pause/stop silence voices')
