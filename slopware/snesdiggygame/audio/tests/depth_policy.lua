-- Check actual DSP sample identity as well as the authored envelope curves.
return function(case,spc,sr,dsp)
  local policy={checks=0}
  function policy.expected(s,progress,lo,hi)
    local lower=math.max(0,math.min(64,case.lower_end[s+1]-progress))
    local upper=math.max(0,math.min(64,progress-case.upper_start[s+1]))
    assert(lower==0 or upper==0,'two curves claim one physical voice')
    if lower>0 then return lower,lo end
    if upper>0 then return upper,hi end
    return 0,nil -- Either silent owner is safe until the next audible leg.
  end
  function policy.check()
    if sr(spc.depth_state)~=2 then return end
    assert(sr(spc.context_song+sr(spc.depth_lower))==3-math.min(case.from,case.to),'wrong lower source context')
    assert(sr(spc.context_song+sr(spc.depth_upper))==3-math.max(case.from,case.to),'wrong upper source context')
    local tonal={false,false}
    for s=0,5 do
      if spc.native_needed_dirty and sr(spc.native_needed_dirty)==0 then
        local needed=(sr(spc.slot_gain+s)>0 or sr(spc.slot_goal+s)>0) and 1 or 0
        for _,tableAddress in ipairs({spc.slot_source_a,spc.slot_source_b})do
          local v=sr(tableAddress+s)
          if v~=255 then assert(sr(spc.native_needed+v)==needed,'silent/active part render mask mismatch')end
        end
      end
      if (dsp(s,0)~=0 or dsp(s,1)~=0) and dsp(s,8)~=0 then
        local c=sr(spc.slot_context+s);assert(c<2,'invalid audible context')
        local role=case.tonal[dsp(s,4)]
        assert(role~=nil,'audible music sample has no role annotation')
        if role then tonal[c+1]=true end
      end
    end
    assert(not(tonal[1] and tonal[2]),'unapproved tonal overlap on actual DSP voices')
    policy.checks=policy.checks+1
  end
  return policy
end
