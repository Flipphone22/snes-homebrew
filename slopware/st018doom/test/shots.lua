-- Screenshots at the frames in SHOT_FRAMES, pressing SHOT_KEYS ("frame:button:length,..."), and
-- the ARM's messages. Results go to SHOT_DIR.
local dir = os.getenv("SHOT_DIR")
local label = {}
for line in io.lines(os.getenv("SNES_LBL")) do
	local a, n = line:match("^al (%x+) %.(.+)$")
	if a then label[n] = tonumber(a, 16) end
end
local log = io.open(dir .. "/log.txt", "w")
local shots, keys, last = {}, {}, 0
for f in os.getenv("SHOT_FRAMES"):gmatch("%d+") do shots[tonumber(f)] = true; last = math.max(last, tonumber(f)) end
for f, b, n in (os.getenv("SHOT_KEYS") or ""):gmatch("(%d+):(%w+):(%d+)") do keys[#keys + 1] = {tonumber(f), b, tonumber(n)} end
local mem = emu.memType.snesMemory
local function rd(n, o) return emu.read(label[n] + (o or 0) + (label[n] < 0x2000 and 0x7E0000 or 0x7E0000), mem) end
local function rd16(n) return rd(n) + 256 * rd(n, 1) end
local function text()
	local s = ""
	for i = 0, 119 do local c = rd("logbuf", i); if c == 0 then break end; s = s .. string.char(c) end
	return s
end
local frame, lastlog, lastshown, lastframe = 0, "", 0, 0
emu.addEventCallback(function()
	local input = {}
	for _, k in ipairs(keys) do if frame >= k[1] and frame < k[1] + k[3] then input[k[2]] = true end end
	emu.setInput(input, 0)
end, emu.eventType.inputPolled)
emu.addEventCallback(function()
	frame = frame + 1
	local t = text()
	if t ~= lastlog then log:write(frame, " ", (t:gsub("\n", "")), "\n"); lastlog = t end
	if shots[frame] then
		local f = io.open(string.format("%s/%05d.png", dir, frame), "wb"); f:write(emu.takeScreenshot()); f:close()
		local s = emu.getState()
		log:write(string.format("%d shown=%d fps=%.1f layout=%d fatal=%d pc=%X arm=%s\n", frame, rd16("shown"),
			(rd16("shown") - lastshown) * 60.1 / (frame - lastframe), rd("layout"), rd("fatal"),
			(s["cpu.k"] or 0) * 65536 + (s["cpu.pc"] or 0), tostring(s["st018.r[15]"] or s["cart.st018.cpu.r15"])))
		lastshown, lastframe = rd16("shown"), frame
	end
	log:flush()
	if frame >= last then log:close(); emu.stop(0) end
end, emu.eventType.endFrame)
