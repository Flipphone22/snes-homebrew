-- Exercise the released ROM through controller input, including refusals.
dofile(assert(os.getenv('CS_AUDIO_CLOCK_HELPER')))
local out=assert(os.getenv('CS_AUDIO_SURVEY_OUT'))
local cfg=dofile(out..'/config.lua')
local frame,index,state,untilFrame=0,1,'boot',240
local button=nil
local current,loadedAt,attempt,beforeWraps,beforeLost,guards
local began,transferStart=nil,nil
local worst=0
local unsafe=0
local f=assert(io.open(out..'/survey.csv','w'))
f:write('song,attempt,position_frames,status,error,wraps,underruns,worst_upload_seconds,guards_intact\n')
local timing=assert(io.open(out..'/timing.csv','w'))
timing:write('frame,song,attempt,master_clock,event\n')
local function read(a) return emu.read(a,emu.memType.snesMemory) end
local function byte(name) return read(cfg.cpu[name]) end
local function word(name) return byte(name)+256*read(cfg.cpu[name]+1) end
local function guard()
  local result={}
  for _,base in ipairs({current.first-16,current.last}) do
    for a=base,base+15 do result[#result+1]=emu.read(a,emu.memType.spcRam) end
  end
  for a=cfg.low_end,cfg.module_base-1 do result[#result+1]=emu.read(a,emu.memType.spcRam) end
  return table.concat(result,',')
end
local function finish(ok,message)
  f:close();timing:close()
  local result=assert(io.open(out..'/result.txt','w'))
  result:write((ok and 'PASS ' or 'FAIL ')..message..' frame='..frame..'\n');result:close()
  if not ok then
    local shot=assert(io.open(out..'/failure.png','wb'));shot:write(emu.takeScreenshot());shot:close()
  end
  emu.stop(ok and 0 or 1)
end
local function record(status,expected)
  local error=byte('error')
  local wraps,lost=word('stream_boundaries')-beforeWraps,word('stream_underruns')-beforeLost
  local intact=guards==guard()
  f:write(string.format('%s,%d,%d,%s,%d,%d,%d,%.9f,%s\n',current.name,attempt,frame-loadedAt,status,error,wraps,lost,worst,tostring(intact)));f:flush()
  if error~=expected or lost~=0 or not intact or (expected==0 and wraps~=cfg.boundaries) then
    finish(false,current.name..' '..status..' error='..error..' wraps='..wraps..' lost='..lost..' guards='..tostring(intact))
    state='done';return false
  end
  return true
end
local function pulse(key,nextState)
  button=key;state='press';untilFrame=frame+12
  cfg.afterPress=nextState
end
local function nextSong()
  index=index+1;state='select';button=nil;untilFrame=frame+8
end
local function inputPolled()
  local input={up=false,down=false,left=false,right=false,a=false,b=false,x=false,y=false,l=false,r=false,start=false,select=false}
  if button then input[button]=true end;emu.setInput(input,0)
end
emu.addEventCallback(inputPolled,emu.eventType.inputPolled)
emu.addMemoryCallback(function(address,value)
  if not current then return end
  local clock=emu.getState().masterClock
  timing:write(string.format('%d,%s,%d,%d,%d\n',frame,current.name,attempt or 0,clock,value))
  if value~=0 then transferStart=clock
  elseif transferStart then
    worst=math.max(worst,(clock-transferStart)/21477272);transferStart=nil
  end
end,emu.callbackType.write,0x1f10,0x1f10)
local function advance()
  frame=frame+1
  if frame%300==0 then
    local progress=assert(io.open(out..'/progress.txt','w'))
    progress:write(string.format('frame=%d state=%s selected=%d loaded=%d active=%d error=%d attempt=%d loadedAt=%d\n',frame,state,byte('song'),byte('loaded_song'),byte('stream_active'),byte('error'),attempt or 0,loadedAt or 0));progress:close()
    local input=assert(io.open(out..'/input.txt','w'))
    for k,v in pairs(emu.getInput(0)) do input:write(tostring(k)..'='..tostring(v)..'\n') end
    input:close()
  end
  if frame>40000 then finish(false,'survey timeout');state='done' end
  if state=='done' or frame<untilFrame then return end
  if state=='press' then button=nil;state=cfg.afterPress;untilFrame=frame+5;return end
  if state=='boot' then state='select' end
  if state=='select' then
    current=cfg.songs[index]
    if not current then finish(true,'all '..#cfg.songs..' songs surveyed; timing-unsafe='..unsafe);state='done';return end
    if byte('song')~=current.index then pulse('down','select');return end
    cfg.loadRequestedAt=frame;pulse('a','loaded');return
  end
  if state=='loaded' then
    if frame>cfg.loadRequestedAt+600 then finish(false,current.name..' load timeout');state='done';return end
    if current.blocked then
      if byte('error')~=2 then finish(false,current.name..' was not refused');state='done';return end
      f:write(current.name..',0,0,blocked,2,0,0,0,true\n');f:flush();nextSong();return
    end
    if byte('loaded_song')~=current.index then return end
    -- LoadSong publishes the index just before its runtime-ready wait; its
    -- previous refusal code is cleared only after that wait completes.
    if byte('error')~=0 or (emu.read(cfg.apu_status,emu.memType.spcRam)&0x20)==0 then return end
    loadedAt=frame;attempt=1;state=cfg.resident and 'selecteffect' or 'waitstream';return
  end
  if state=='selecteffect' then
    if byte('effect')~=cfg.effect_index then pulse('right','selecteffect');return end
    beforeWraps=word('stream_boundaries');beforeLost=word('stream_underruns');guards=guard();worst=0
    cfg.residentStarted=frame;pulse('b','resident');return
  end
  if state=='resident' then
    if frame>cfg.residentStarted+1200 then finish(false,current.name..' resident load timeout');state='done';return end
    if current.expected~=0 then
      if byte('error')~=current.expected then return end
      if record('refused',current.expected) then nextSong() end;return
    end
    if byte('loaded_fx')~=cfg.effect_index then return end
    local source=assert(io.open(cfg.large_file,'rb'));local expected=source:read('*a');source:close()
    local intact=guard()==guards
    for i=1,#expected do
      if emu.read(current.first+i-1,emu.memType.spcRam)~=string.byte(expected,i) then
        finish(false,current.name..' resident byte mismatch at '..(i-1));state='done';return
      end
    end
    if not intact or byte('error')~=0 then finish(false,current.name..' resident guard/error');state='done';return end
    f:write(string.format('%s,1,%d,resident-exact,0,0,0,%.9f,true\n',current.name,frame-loadedAt,worst));f:flush()
    nextSong();return
  end
  if state=='waitstream' then
    if frame<loadedAt+cfg.positions[attempt] then return end
    beforeWraps=word('stream_boundaries');beforeLost=word('stream_underruns')
    guards=guard();worst=0;began=false
    pulse('r','stream');return
  end
  if state=='stream' then
    if current.expected~=0 then
      if record('refused',current.expected) then nextSong() end;return
    end
    if byte('error')==12 then
      local intact=guards==guard()
      f:write(string.format('%s,%d,%d,underrun,12,%d,%d,%.9f,%s\n',current.name,attempt,frame-loadedAt,word('stream_boundaries')-beforeWraps,word('stream_underruns')-beforeLost,worst,tostring(intact)));f:flush()
      if not intact or byte('stream_active')~=0 or word('stream_underruns')-beforeLost~=1 then
        finish(false,current.name..' underrun did not abort safely');state='done';return
      end
      unsafe=unsafe+1;nextSong();return
    end
    if byte('error')~=0 then record('stream-error',0);return end
    if byte('stream_active')~=0 then began=true;return end
    if not began then return end
    if not record('streamed',0) then return end
    attempt=attempt+1
    if attempt>#cfg.positions then nextSong() else state='waitstream' end
  end
end
emu.addEventCallback(function()
  local ok,message=xpcall(advance,debug.traceback)
  if not ok then finish(false,message);state='done' end
end,emu.eventType.endFrame)
