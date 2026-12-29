"""Runs the Old Site cartridge's own Lua program, with the PICO-8's 16.16 numbers
and without drawing, as the reference for compare.py."""
import math
import re

import lupa

LEFT, RIGHT, UP, DOWN, JUMP, DASH = 1, 2, 4, 8, 16, 32


def truncated(match):
    """A number in the program as the PICO-8 keeps it."""
    value = math.floor(float(match.group(0)) * 65536) / 65536
    return repr(value) if value != int(value) else str(int(value))


def to_lua(source):
    """The PICO-8's additions to Lua, in plain Lua."""
    out = []
    for line in source.split("\n"):
        line = re.sub(r"--.*", "", line).replace("!=", "~=")
        line = re.sub(r"(?<![\w.])\d*\.\d+(?!\w)", truncated, line)
        line = re.sub(r"([\w.\[\]]+)\s*\*=\s*(.+)$", r"\1=multiply(\1,\2)", line)
        line = re.sub(r"freeze-=1 return", "freeze=freeze-1 return", line)
        line = re.sub(r"([\w.\[\]]+)\s*([-+])=\s*(.+?)(\s+end)?$", r"\1=\1\2(\3)\4", line)
        line = re.sub(r"if \((\w+)\) (return|\w+=.*)$", r"if \1 then \2 end", line)
        out.append(line)
    return "\n".join(out)


PICO8 = """
function multiply(a,b) return math.floor(a*b*65536)/65536 end
function flr(x) return math.floor(x) end
max=math.max min=math.min abs=math.abs
function sin(x) return math.floor(-math.sin(x*2*math.pi)*65536+0.5)/65536 end
function cos(x) return math.floor(math.cos(x*2*math.pi)*65536+0.5)/65536 end
function rnd(x) return (x or 1)*0.5 end
function add(t,v) t[#t+1]=v return v end
function del(t,v) for i=1,#t do if t[i]==v then table.remove(t,i) return v end end end
function count(t) return #t end
function all(c) if c==nil or #c==0 then return function() end end
 local i,prev=1,nil
 return function() if c[i]==prev then i=i+1 end while i<=#c and c[i]==nil do i=i+1 end prev=c[i] return prev end end
function foreach(t,f) for e in all(t) do f(e) end end
BTN=0 function btn(i) return (BTN>>i)&1==1 end function btnp() return false end
SFX={} function sfx(n) SFX[#SFX+1]=n end function music(n) MUSIC=n end
function fget(t,f) return (tile_flags(t)>>f)&1==1 end
for _,n in ipairs{'spr','pal','palt','map','rectfill','circfill','line','print','camera','clip'} do _G[n]=function() end end
"""

# What compare.py looks at: the player between the move and the update, and the rest at that moment.
NOTE = """
function note(o)
 if o.type~=player then return end
 local b for e in all(objects) do if e.type==badeline then b=e end end
 NOTED={o.x,o.y,o.spd.x,o.spd.y,o.djump,o.dreaming and 1 or 0,o.dash_time,o.dash_effect_time,
  collected_tokens,total_tokens,b and b.timer or 0,b and b.x or 0,b and b.y or 0,b and b.spr or 0,b and (b.flipx==true and 1 or 0) or 0,
  dream_collision}
end
function find_player() for o in all(objects) do if o.type==player then return o end end end
function changes_while_drawing()
 for o in all(objects) do
  if o.type==player and (o.x<-1 or o.x>121) then o.x=max(-1,min(121,o.x)) o.spd.x=0 end
  if o.type==token or o.type==orb or o.type==big_chest then o.type.draw(o) end
 end
end
"""


class Cartridge:
    def __init__(self, path):
        text = open(path, encoding="latin1").read()
        self.data = open(path + ".rom", "rb").read()
        self.lua = lupa.LuaRuntime()
        self.g = g = self.lua.globals()
        g.mget = lambda x, y: self.data[(0x2000 + int(y) * 128 if y < 32 else 0x1000 + (int(y) - 32) * 128) + int(x)]
        g.tile_flags = lambda t: self.data[0x3000 + int(t)]
        code = to_lua(text.split("__lua__\n")[1].split("__gfx__")[0])
        update = "if obj.type.update~=nil then"  # right after the move
        assert code.count(update) == 1
        self.lua.execute(PICO8 + NOTE + code.replace(update, "note(obj) " + update))
        g._init()

    def start(self, room, double_dash):
        g = self.g
        g.room.x, g.room.y = room % 8, room // 8
        g.freeze = g.shake = g.dream_collision = g.frames = g.seconds = g.minutes = g.deaths = g.sfx_timer = 0
        g.will_restart = g.pause_player = False
        g.max_djump = 2 if double_dash else 1
        for i in range(1, len(g.got_fruit) + 1):
            g.got_fruit[i] = False
        g.destroy_dream_blocks()
        g.create_dream_blocks()
        g.load_room(room % 8, room // 8)
        self.lua.execute("for o in all(objects) do if o.type==balloon then o.offset=0 end end")  # else at random

    def frame(self, buttons):
        """Returns True if the game stood still, as after a dash."""
        g = self.g
        g.BTN, g.NOTED, g.MUSIC, g.SFX = buttons, None, None, self.lua.table()
        frozen = g.freeze > 0
        g._update()
        if g.freeze > 0:  # nothing is drawn
            return True
        g.changes_while_drawing()
        return frozen

    def player(self):
        """The player, or None while spawning."""
        return self.g.find_player()

    def room(self):
        return self.g.room.x + self.g.room.y * 8

    def noted(self):
        return list(self.g.NOTED.values()) if self.g.NOTED else None
