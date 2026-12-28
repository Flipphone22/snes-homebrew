#ifndef PORT_NEOGEO_COMMANDS_H
#define PORT_NEOGEO_COMMANDS_H

// The bytes that the game sends to the sound program on the Z80.
// The BIOS uses the values below 0x20.

#define COMMAND_EFFECT 0x40u // plus the number of the sound effect, 0 to 63
#define COMMAND_MUSIC 0x80u  // plus the number of the pattern
#define COMMAND_MUSIC_MASK 0x7Fu // the pattern bits
#define COMMAND_MUSIC_STOP 0x7Fu

#endif // PORT_NEOGEO_COMMANDS_H
