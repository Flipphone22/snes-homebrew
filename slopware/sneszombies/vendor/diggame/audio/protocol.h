#ifndef DEEP_AUDIO_PROTOCOL_H
#define DEEP_AUDIO_PROTOCOL_H
#define AUDIO_VERSION 1
/* CPU writes args to ports 2/3, opcode to 1, then publishes token in 0.
 * SPC replies: consumed token, status, live 256 Hz tick, protocol version.
 * QUERY substitutes latched data in ports 2/3 until the next normal command.
 * Separate directional latches: CPU writes never constitute SPC replies. */
#define AUDIO_PING 1
#define AUDIO_PLAY_FIXTURE 2
#define AUDIO_STOP_MUSIC 3
#define AUDIO_STOP_ALL 4
#define AUDIO_SFX 5 /* one-shots 0..7, 10 equipment, 11 blocked, 12 station; 8/9 reserved for machines */
#define AUDIO_LOOP 6
#define AUDIO_MUSIC_GAIN 7
#define AUDIO_SFX_GAIN 8
#define AUDIO_MUTE 9
#define AUDIO_PLAY_SONG 10 /* soundtrack index: 0 My Street, 1 7basement, 2 devhell1, 3 devhell2 */
#define AUDIO_PREPARE_SONG 11 /* a: soundtrack ID, b: unowned logical context 0/1 */
#define AUDIO_ASSIGN_SLOT 12 /* a: music slot 0..5, b: prepared context; fades via silence */
#define AUDIO_SET_DEPTH 13 /* unsigned world row, a low byte / b high byte; latest target wins */
#define AUDIO_QUERY 14 /* a selector, b index; reply bytes held in ports 2/3 until next command */
#define AUDIO_MACHINE_STATE 15 /* drill bit 0, jet bit 1; refresh within two seconds */
#define AUDIO_SET_SCENE 16 /* clears machine state; world alone allows machines */
#define AUDIO_MACHINE_DRILL 1
#define AUDIO_MACHINE_JET 2
#define AUDIO_SCENE_WORLD 0
#define AUDIO_SCENE_SHOP 1
#define AUDIO_SCENE_PAUSE 2
#define AUDIO_SCENE_RESCUE 3
#define AUDIO_SCENE_TITLE 4
#define AUDIO_SCENE_VICTORY 5
#define AUDIO_QUERY_MODE 0 /* version, music mode (0 stopped / 1 fixture / 2 native) */
#define AUDIO_QUERY_DEPTH 1 /* world row low/high */
#define AUDIO_QUERY_PROGRESS 2 /* smoothed progress low/high */
#define AUDIO_QUERY_TARGET 3 /* target progress low/high */
#define AUDIO_QUERY_CONTEXT 4 /* b context: canonical song ID (255 disabled), order */
#define AUDIO_QUERY_SLOT 5 /* b slot: canonical owner | waiting<<6 | fresh<<7 (255 stopped), gain */
#define AUDIO_QUERY_DEBT 6 /* maximum pending base ticks low/high */
#define AUDIO_QUERY_ERRORS 7 /* command error count, maximum hardware timer read */
#define AUDIO_QUERY_BANKS 8 /* resident song bitmask, enabled context bitmask */
#define AUDIO_QUERY_CLOCK 9 /* live base tick, consumed command count before this query */
#define AUDIO_QUERY_TRANSITION 10 /* depth state, adjacent lower-song ID or 255 */
#define AUDIO_QUERY_SFX_VOICE 11 /* b 0/1: effect ID or 255, alpha 0..8 | mode<<4 */
#define AUDIO_QUERY_MACHINE 12 /* requested flags, scene | selected loop<<4 */
#define AUDIO_QUERY_SFX_POLICY 13 /* merged, priority rejected counters */
#define AUDIO_QUERY_SFX_ACTIVITY 14 /* started, steals counters */
#define AUDIO_QUERY_WATCHDOG 15 /* remaining 256 Hz base ticks low/high */
#define AUDIO_QUERY_MACHINE_EXPIRED 16 /* watchdog expiration count, zero */
#define AUDIO_OK 0
#define AUDIO_BAD_COMMAND 1
#define AUDIO_BAD_ARGUMENT 2
#define AUDIO_PRIORITY_REJECTED 3
#define AUDIO_QUEUE_SIZE 16
#define AUDIO_ACK_FRAMES 30
#endif
