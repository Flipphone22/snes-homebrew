#pragma once
#include "render.h"
// The SNES's pad
#define PAD_B 0x8000
#define PAD_Y 0x4000
#define PAD_SELECT 0x2000
#define PAD_START 0x1000
#define PAD_UP 0x0800
#define PAD_DOWN 0x0400
#define PAD_LEFT 0x0200
#define PAD_RIGHT 0x0100
#define PAD_A 0x0080
#define PAD_X 0x0040
#define PAD_L 0x0020
#define PAD_R 0x0010
extern int gLevel;
extern struct View gView;
void game_start(void);
void game_level(int n);
extern u8 gGod;                 // a cheat: nothing hurts him
int game_leaves(void);          // after a step: the area to load, or -1; then game_level, render_level, game_arrive
void game_arrive(void);
void game_place(s16 x, s16 y, s16 z, u16 yaw);
extern const unsigned char *gDemo;        // the title's: it plays
void demo_new(const unsigned char *data);
void game_step(u16 pad);      // 1/30 second of Mario
void game_camera(u16 pad);    // and of the camera, into gView
void game_camera_place(void);   // and before each picture
void game_pose(void);         // how Mario looks now, into gPose
#ifdef GAME_LOG
extern s16 gLogStick[2], gLogYaw;
extern u16 gLogButtons;
#endif
void game_camera_reach(s16 dist);
void intro_arrive(s16 x, s16 y, s16 z, u16 yaw); // out of the pipe before the castle
