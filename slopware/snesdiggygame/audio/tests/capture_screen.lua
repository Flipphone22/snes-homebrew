-- Read the emulator's rendered PPU pixels synchronously. The runner disables
-- SNES frame skipping so fast test execution still renders every pixel.
-- The runner only losslessly encodes these unchanged RGB pixels as PNG.
return function(path)
  local size=emu.getScreenSize();local pixels=emu.getScreenBuffer()
  local f=assert(io.open(path..'.ppm','wb'))
  f:write('P6\n'..size.width..' '..size.height..'\n255\n')
  for y=0,size.height-1 do
    local row={}
    for x=0,size.width-1 do
      local p=pixels[y*size.width+x+1]
      row[#row+1]=string.char(math.floor(p/65536)%256,math.floor(p/256)%256,p%256)
    end
    f:write(table.concat(row))
  end
  f:close()
end
