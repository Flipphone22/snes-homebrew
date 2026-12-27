local d=os.getenv("SHOT_DIR"); local f=0; local c={}
emu.addEventCallback(function() f=f+1
 local s=emu.getState()
 if f==1 then local k={}; for n in pairs(s) do if n:match("^cpu%.") or n:match("^spc%.[a-z]+$") or n:match("[sS]t018") then k[#k+1]=n end end; c[1]=table.concat(k," ") end
 if f%15==0 or f>125 then c[#c+1]=string.format("%d pc=%X:%X a=%X x=%X y=%X spc=%X spca=%X x=%X y=%X", f, s["cpu.k"] or 0, s["cpu.pc"] or 0, s["cpu.a"] or 0, s["cpu.x"] or 0, s["cpu.y"] or 0, s["spc.pc"] or 0, s["spc.a"] or 0, s["spc.x"] or 0, s["spc.y"] or 0) end
 if f==140 then local o=io.open(d.."/log.txt","w"); o:write(table.concat(c,"\n"),"\n"); o:close(); emu.stop(0) end end, emu.eventType.endFrame)
