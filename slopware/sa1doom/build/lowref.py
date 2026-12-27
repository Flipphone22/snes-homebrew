# lowref.py r_draw.c: the reference engine's R_ProjectSprite leaves out what 108 columns would, not what 54 do
import sys
t=open(sys.argv[1]).read()
def sub(a,b):
    global t
    assert t.count(a)==1,a; t=t.replace(a,b)
sub('if (xr <= (xl + (FRACUNIT >> 2)))','if (xr + FRACUNIT <= xl + 5 * (FRACUNIT >> 3))')
sub('const int16_t x2 = (xr >> FRACBITS);','int16_t x2 = (xr >> FRACBITS); if (x2 < x1) x2 = x1;')
open(sys.argv[1],'w').write(t)
