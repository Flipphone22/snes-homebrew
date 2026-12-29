/* The cartridge header, start-up and interrupts of the Neo Geo Pocket.
 *
 * The console reads the header at the start of the ROM, so this file is linked
 * first and begins with it. It goes to the compiler as it is, without
 * python/plainC.py, which does not know __interrupt and __asm. */

typedef unsigned char Byte;
typedef void (*Entry)(void);
typedef void __interrupt Interrupt(void);

extern void start(void);

const char cart_licence[28] = " LICENSED BY SNK CORPORATION";
const Entry cart_entry = start;
const short cart_number = 0;
const short cart_system = 0x1000; /* uses colour when the console has it */
#ifdef OLD_SITE
const char cart_title[12] = "OLD SITE    ";
#else
const char cart_title[12] = "CELESTE     ";
#endif
const long cart_reserved[4] = {0, 0, 0, 0};

#define WATCHDOG (*(volatile Byte *)0x006F) /* the console resets when this is not written for a while */
#define WATCHDOG_KEEP 0x4E
#define POWER_OFF_WANTED (*(volatile Byte *)0x6F85)
#define VECTORS ((Interrupt **)0x6FB8)
#define VECTOR_COUNT 18
#define VECTOR_VBLANK 5

/* From the linker. */
extern Byte Bss_START[];
extern Byte Bss_END[];
extern Byte DataROM_START[];
extern Byte DataROM_END[];
extern Byte DataRAM_START[];

extern void main(void);
extern void ngp_frame(void);

static void powerOff(void)
{
    __asm(" ld rw3,0"); /* the BIOS call for it */
    __asm(" ldf 3");
    __asm(" add w,w");
    __asm(" add w,w");
    __asm(" ld xix,0xfffe00");
    __asm(" ld xix,(xix+w)");
    __asm(" call xix");
}

void __interrupt ignoreInterrupt(void)
{
}

void __interrupt frameInterrupt(void)
{
    WATCHDOG = WATCHDOG_KEEP;
    if (POWER_OFF_WANTED) {
        powerOff();
    }
    ngp_frame();
}

void start(void)
{
    Byte *to;
    Byte *from;
    Byte i;

    __asm(" di");
    for (to = Bss_START; to != Bss_END; to++) {
        *to = 0;
    }
    to = DataRAM_START;
    for (from = DataROM_START; from != DataROM_END; from++) {
        *to = *from;
        to++;
    }
    for (i = 0; i < VECTOR_COUNT; i++) {
        VECTORS[i] = ignoreInterrupt;
    }
    VECTORS[VECTOR_VBLANK] = frameInterrupt;
    __asm(" ei");
    main();
}

/* python/plainC.py turns every 32-bit * and / of the game into a call of these.
 * Written in place, they would overwrite a register the compiler still uses. */

long longTimes(long a, long b)
{
    return a * b;
}

long longDivide(long a, long b)
{
    return a / b;
}
