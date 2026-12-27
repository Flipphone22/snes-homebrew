-- Where the time goes in a level: clocks and calls per command from frame PROF_FROM on.
local dir = os.getenv("SHOT_DIR")
local from, n = tonumber(os.getenv("SHOT_FRAMES")), 240
local label = {}
for line in io.lines(os.getenv("SNES_LBL")) do
	local a, s = line:match("^al (%x+) %.(.+)$")
	if a then label[s] = tonumber(a, 16) end
end
local names = {"fetch","sys","column","flat","fuzz","view","clear","pixel","patch","sprite","screen","restore","palette","frame","sound","song","debug"}
local calls, clocks, cur, since, lens, where, idle = {}, {}, nil, 0, {}, {}, 0
local on, frame, t0, shown0 = false, 0, 0, 0
local dp = emu.memType.snesMemory
local function clock() return emu.getState()["masterClock"] end
local function shown() return emu.read(0x7E0000 + label.shown, dp) + 256 * emu.read(0x7E0000 + label.shown + 1, dp) end
local function start()
	for _, s in ipairs(names) do
		calls[s], clocks[s] = 0, 0
		emu.addMemoryCallback(function()
			if not on then return end
			local t = clock(); idle = idle + t - since; since = t; cur = s; calls[s] = calls[s] + 1
		end, emu.callbackType.exec, label["cmd_" .. s])
	end
	local function done()
		if not on then return end
		if cur then local t = clock(); clocks[cur] = clocks[cur] + t - since; since = t; cur = nil end
	end
	emu.addMemoryCallback(done, emu.callbackType.exec, label.loop)
	local hdr
	emu.addMemoryCallback(function(a, v)
		if cur == "fetch" and hdr then
			hdr[#hdr + 1] = v
			if #hdr == 4 then
				lens[v] = (lens[v] or 0) + 1
				local k = (hdr[1] + hdr[2] * 256 + hdr[3] * 65536) // 256
				where[k] = (where[k] or 0) + 1
				hdr = nil
			end
		end
	end, emu.callbackType.read, 0x803800)
	emu.addMemoryCallback(function() if on then hdr = {} end end, emu.callbackType.exec, label.cmd_fetch)
end
start()
emu.addEventCallback(function()
	frame = frame + 1
	if frame == from then on = true; t0 = clock(); since = t0; shown0 = shown() end
	if frame == from + n then
		local out = io.open(dir .. "/log.txt", "w")
		local total, k = clock() - t0, math.max(1, shown() - shown0)
		out:write(string.format("%d frames, %.1f fps, %d kclk a frame, idle %d%%\n", k, k * 21477270 / total, total // k // 1000, 100 * idle // total))
		for _, s in ipairs(names) do if calls[s] > 0 then
			out:write(string.format("%-8s %7.1f calls %8.1f kclk/frame %7.0f clk each\n", s, calls[s] / k, clocks[s] / k / 1000, clocks[s] / calls[s])) end end
		local t = {}
		for l, c in pairs(lens) do t[#t + 1] = {l, c} end
		table.sort(t, function(a, b) return a[2] > b[2] end)
		out:write("lengths:"); for i = 1, math.min(12, #t) do out:write(string.format(" %d:%.0f", t[i][1], t[i][2] / k)) end
		out:write("\n")
		out:close()
		out = io.open(dir .. "/where.txt", "w")
		for a, c in pairs(where) do out:write(a * 256, " ", c / k, "\n") end
		out:close(); emu.stop(0)
	end
end, emu.eventType.endFrame)
