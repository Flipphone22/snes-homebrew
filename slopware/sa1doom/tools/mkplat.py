s=open('../st018doom/arm/platform.c').read()
def cut(a,b,new=''):
    global s
    i=s.index(a); j=s.index(b,i); s=s[:i]+new+s[j:]
def sub(a,b,n=1):
    global s
    assert s.count(a)==n,(a,s.count(a)); s=s.replace(a,b)
sub("// femto-doom's platform on the ST018: turns the engine's calls into commands for the SNES.","// femto-doom's platform on the SA-1: draws the 3D view into BW-RAM and queues the rest for the SNES.")
cut('#define IO  ','static void put(','''// The WAD, straight in the ROM
#define WAD       ((const uint8_t*)0xC10000)
#define OFFSET(p) ((uint32_t)((const uint8_t*)(p) - WAD))

#define ZONE_SIZE 20480
static uint8_t zone[ZONE_SIZE] __attribute__((section(".mos.dbr.noinit.zone"), aligned(4)));

// Two pictures of the 3D view, by columns of 64 bytes, the top first
#define VIEW(n) ((uint8_t*)(0x410000 + (n) * 0x2000))
uint8_t* view_at;

''')
cut('static void put(','//\n// System\n//','''static void queue(uint8_t cmd, uint8_t a, uint8_t b, uint8_t c, uint8_t d, uint8_t e)
{
	uint8_t at = Q_WRITE;
	while ((uint8_t)(at + 8) == (uint8_t)Q_READ)
		;
	volatile uint8_t* q = QUEUE + at;
	q[0] = cmd;
	q[1] = a;
	q[2] = b;
	q[3] = c;
	q[4] = d;
	q[5] = e;
	Q_WRITE = (uint8_t)(at + 8);
}


''')
sub('	return (uint8_t*)zone;','	return zone;')
cut('void W_Fetch(','static uint32_t pad;')
cut('static uint32_t pad;','static int32_t start_tics;','''// The SNES may be writing it just now.
static uint16_t shared(volatile uint16_t* p)
{
	uint16_t v = *p;
	for (;;)
	{
		uint16_t w = *p;
		if (w == v)
			return v;
		v = w;
	}
}


static int32_t tics;

static void poll_system(void)
{
	tics += (uint16_t)(shared(&TICS) - (uint16_t)tics);
}


''')
sub('static uint32_t held;','static uint16_t held;')
cut('	poll_system();\n	uint32_t now = 0;','	uint32_t changed','''	uint16_t pad = shared(&PAD);
	uint16_t now = 0;
	for (int8_t i = 0; i < 12; i++)
		if (pad & (16 << i))
			now |= 1 << keys[i];

''')
sub('	uint32_t changed = now ^ held;','	uint16_t changed = now ^ held;'); sub('for (int k = 0; changed;','for (int8_t k = 0; changed;')
cut('static void send_text','void I_Quit(void)','''void I_Log(const char* text)
{
	while (*text)
		DEBUG_PORT(0) = *text++;
}


// I_Fatal is in crt0.S.
void fatal_report(const char* message)
{
	I_Log("FATAL ");
	I_Log(message);
	I_Log("\\n");
	queue(CMD_FATAL, 0, 0, 0, 0, 0);
}


''')
sub('	send3(CMD_SOUND, offset, offset >> 8, volume);','	queue(CMD_SOUND, offset, offset >> 8, volume, 0, 0);')
sub('	const uint8_t m[3] = {CMD_SONG, n, looping};\n	tx_burst(m, 3);','	queue(CMD_SONG, n, looping, 0, 0, 0);')
sub("static boolean viewing; // the view's CMD_VIEW is out","static boolean  viewing;    // this frame has a view\nstatic uint16_t views;      // finished ones")
sub('	const uint8_t m[2] = {CMD_PALETTE, g * 14 + (offset - palettes[g]) / 768};\n	tx_burst(m, 2);','	queue(CMD_PALETTE, g * 14 + (offset - palettes[g]) / 768, 0, 0, 0, 0);')
sub('	put(CMD_FRAME);\n	viewing = false;','''	queue(CMD_FRAME, (uint32_t)view_at >> 8, 0, 0, 0, 0);
	if (viewing)
		views++;
	viewing = false;
	DEBUG_PORT(3) = 0;''')
cut('static void view(void)','void V_DrawLine(','''static void view(void)
{
	if (viewing)
		return;
	viewing = true;
	queue(CMD_VIEW, 0, 0, 0, 0, 0);
	// The one before the last has this buffer.
	while ((uint16_t)(views - shared(&VIEWS_SHOWN)) >= 2)
		;
	view_at = VIEW(views & 1);
}


// draw.S
void sa1_column(uint16_t frac, uint16_t step, uint16_t count, const uint8_t* source, const uint8_t* colormap, uint16_t to, uint16_t block);
void sa1_flat(uint16_t color, uint16_t count, uint16_t to, uint16_t block);

#define WINDOW(x, y) (uint16_t)(0x6000 + ((x) << 6) + (y))
#define BLOCK        (uint16_t)(8 + (views & 1))


void sa1_view(void)
{
	view();
	SEGLOOP.block = BLOCK;
}


void R_DrawColumnWall(const draw_column_vars_t* v)
{
	int16_t count = v->yh - v->yl + 1;
	if (count <= 0)
		return;
	view();
	const uint16_t step = v->fracstep;
	uint16_t frac = (uint16_t)(v->texturemid >> 7) + (uint16_t)((uint16_t)(v->yh - CENTER_Y) * step);
	sa1_column(frac, -step, count, v->source, v->colormap, WINDOW(v->x, v->yh), BLOCK);
}


void R_DrawColumnSprite(const draw_column_vars_t* v)
{
	R_DrawColumnWall(v);
}


void R_DrawFuzzColumn(const draw_column_vars_t* v)
{
	int16_t yl = v->yl < 1 ? 1 : v->yl;
	int16_t yh = v->yh > VIEW_WINDOW_HEIGHT - 2 ? VIEW_WINDOW_HEIGHT - 2 : v->yh;
	int16_t count = yh - yl + 1;
	if (count <= 0)
		return;
	view();
	static uint16_t noise = 0x5eed;
	uint8_t* to = view_at + (v->x << 6) + yl;
	do
	{
		if (noise & 0x80)
			*to = fullcolormap[6 * 256 + *to];
		to++;
		noise = noise * 5 + 0x3619;
		noise ^= noise >> 7;
	} while (--count);
}


void R_DrawColumnFlat(uint8_t color, const draw_column_vars_t* v)
{
	int16_t count = v->yh - v->yl + 1;
	if (count <= 0)
		return;
	view();
	sa1_flat(color | color << 8, count, WINDOW(v->x, v->yh), BLOCK);
}


void V_ClearViewWindow(void)
{
	view();
	memset(view_at, 0, VIEW_WINDOW_WIDTH * 64);
}


''')
sub('			send3(CMD_PIXEL, x, y, color);','			view_at[(x << 6) + y] = color;')
sub('	int dx  =','	int16_t dx  ='); sub('	int dy  =','	int16_t dy  ='); sub('	int err =','	int16_t err ='); sub('	int x = x0','	int16_t x = x0'); sub('		int e2','		int16_t e2')
sub('(uint32_t)x < VIEW_WINDOW_WIDTH && (uint32_t)y <','(uint16_t)x < VIEW_WINDOW_WIDTH && (uint16_t)y <')
sub('	W_Fetch(patch, &p, sizeof(p));','	memcpy(&p, patch, sizeof(p));')
sub('	send3(sprite ? CMD_SPRITE : CMD_PATCH, p.id, x, y);','	queue(sprite ? CMD_SPRITE : CMD_PATCH, p.id, x, y, 0, 0);')
sub('	const uint8_t m[2] = {CMD_SCREEN, n};\n	tx_burst(m, 2);','	queue(CMD_SCREEN, n, 0, 0, 0, 0);')
sub('	const uint8_t m[6] = {CMD_RESTORE, screen_of(OFFSET(pixels)), x, y, w, h};\n	tx_burst(m, 6);','	queue(CMD_RESTORE, screen_of(OFFSET(pixels)), x, y, w, h);')
cut('	const uint32_t* s = __bss_end;','	int32_t r[10]','')
sub(', 0xE0004000 - (uint32_t)s};',', 0};')
sub('	put(CMD_DEBUG);\n	put(sizeof(r));\n	tx_burst((const uint8_t*)r, sizeof(r));','''	for (uint8_t i = 0; i < sizeof(r); i++)
		DEBUG_PORT(1) = ((const uint8_t*)r)[i];
	DEBUG_PORT(2) = 0;''')
_h='void I_FinishUpdate(void)\n{\n'
_v={k:v for k,v in globals().items() if isinstance(v,str) and _h in v and k!='_h'}
assert len(_v)==1,list(_v)
_k=list(_v)[0]
globals()[_k]=_v[_k].replace(_h,"""// Tests: a checksum of every view to the log
static void view_sum(void)
{
#if defined VIEW_SUM
	uint16_t sum = 0;
	for (uint8_t x = 0; x < 80; x++)
	{
		const uint16_t* p = (const uint16_t*)(view_at + ((uint16_t)x << 6));
		for (uint8_t y = 0; y < 29; y++)
			sum = (sum << 1 | sum >> 15) + *p++;
	}
	static const char digits[] = "0123456789abcdef";
	DEBUG_PORT(0) = 'V';
	DEBUG_PORT(0) = digits[sum >> 12];
	DEBUG_PORT(0) = digits[sum >> 8 & 15];
	DEBUG_PORT(0) = digits[sum >> 4 & 15];
	DEBUG_PORT(0) = digits[sum & 15];
	DEBUG_PORT(0) = '\\n';
#endif
}


"""+_h+'\tif (viewing)\n\t\tview_sum();\n')
_a='	view_at = VIEW(views & 1);\n'
assert s.count(_a)==1
s=s.replace(_a,_a+"""#if defined VIEW_SUM
	memset(view_at, 0xEE, 0x2000); // shows what nothing is drawn to
#endif
""")
_a='int main(void)\n{\n'
assert s.count(_a)==1
s=s.replace(_a,_a+'	memset(VIEW(0), 0, 0x2000);\n	memset(VIEW(1), 0, 0x2000);\n')
open('sa1/platform.c','w',newline='\n').write(s)
import re
print(re.findall(r'.*(?:send3|tx_burst|put\(|rx_burst|IO_).*',s))
# nothing to do while the pad stays as it is
s=open('sa1/platform.c').read()
_a='	uint16_t pad = shared(&PAD);\n	uint16_t now = 0;\n'
assert s.count(_a)==1
s=s.replace(_a,'	static uint16_t lastpad;\n	uint16_t pad = shared(&PAD);\n	if (pad == lastpad)\n		return;\n	lastpad = pad;\n	uint16_t now = 0;\n')
open('sa1/platform.c','w',newline='\n').write(s)
