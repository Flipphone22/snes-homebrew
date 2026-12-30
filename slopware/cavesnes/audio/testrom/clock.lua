-- Observe the emulator's scheduler; never change clocks or cycle state.
-- Runners disable host audio: its resampler can hang at negative adjustments.
-- The emulated SPC and DSP remain enabled.
local adjustment=tonumber(os.getenv('CS_AUDIO_CLOCK_ADJUSTMENT') or '0')
assert(adjustment>=-999 and adjustment<=999)
local rate=32000+adjustment
local frames=0
local function fail(message)
  local f=assert(io.open(assert(os.getenv('CS_AUDIO_CLOCK_ERROR')),'w'));f:write(message);f:close()
  emu.stop(1);error(message)
end
emu.addEventCallback(function()
  frames=frames+1
  local s=emu.getState()
  local ratio=rate*64/s.clockRate
  if type(s['spc.clockRatio'])~='number' or math.abs(s['spc.clockRatio']-ratio)>1e-10 then
    fail('Observed SPC clock differs from selected clock')
  end
  if frames%60==0 then
    local f=assert(io.open(assert(os.getenv('CS_AUDIO_CLOCK_REPORT')),'w'))
    f:write(string.format('{"dsp_rate":%d,"ratio":%.16f,"observed_ratio":%.16f,"frames_verified":%d,"control":"native emulator setting; read-only verification; host audio disabled"}\n',rate,ratio,s['spc.clockRatio'],frames));f:close()
  end
end,emu.eventType.endFrame)
