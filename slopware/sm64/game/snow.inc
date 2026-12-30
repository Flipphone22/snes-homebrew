/* Snow in Cool, Cool Mountain and Snowman's Land, and the flakes that hang in the water of the aquarium and round the sunken ship (envfx_snow.c): part of main.c.
   The SNES's own processor has them (snes/snow.s); for each picture it is told how many, and how the camera has moved since the last one: across, up, nearer, in 1/64 units, and its turns, 256 to a
   radian. The original moves a flake along with 1 / 1.2 of what the camera moves, or they would be gone at once; those in water stay where they are */
static void snow_tell(u16 n, u8 steps) {
    static s16 x, y, z; static u16 yaw, pitch, grown; static u8 level = 255, was;
    volatile unsigned short *to = SNOW(n);
    u8 kind = gLevel == 2 || gLevel == 5 ? 1 : gLevel == 34 || gLevel == 36 ? 2 : 0, many = 0;
    s16 dx, dy, dz, sy, cy, sp, cp, ahead, a, b, c, t, u;
    if (!kind && !was) { to[0] = 0; return; }
    if (level != gLevel) { level = gLevel; grown = 0; }
    if (kind == 1) { if (grown < 1700) grown += steps; many = 2 + (u8) (grown * 26UL >> 10); }        /* 5 of 140 more each 64 steps */
    else if (kind) { s16 deep = objects_deep() - 400; while (deep >= 1000 && many < 24) { deep -= 1000; many += 4; } }
#if !defined(SCRIPT) && !defined(MARKS)
    if (menu_on) many = 0;
#endif
    if (objects_text()) many = 0;
    was = many;
    dx = gView.x - x; dy = gView.y - y; dz = gView.z - z; t = gView.yaw - yaw; u = gView.pitch - pitch;
    x = gView.x; y = gView.y; z = gView.z; yaw = gView.yaw; pitch = gView.pitch;
    if (dx > 400 || dx < -400 || dy > 400 || dy < -400 || dz > 400 || dz < -400) dx = dy = dz = t = u = 0;
    sy = sine(yaw); cy = cosine(yaw); sp = sine(pitch); cp = cosine(pitch);
    dx <<= 3; dy <<= 3; dz <<= 3;
    ahead = -(mul_q15(sy, dx) + mul_q15(cy, dz));
    a = mul_q15(sy, dz) - mul_q15(cy, dx); b = -(mul_q15(sp, ahead) + mul_q15(cp, dy)); c = mul_q15(sp, dy) - mul_q15(cp, ahead);
    if (kind == 1) { a += (a >> 1) - (a >> 3); b += (b >> 1) - (b >> 3) - mul_q15(cp, steps << 7); c += (c >> 1) - (c >> 3) + mul_q15(sp, steps << 7); }
    else { a <<= 3; b <<= 3; c <<= 3; }
    t = mul_q15(t, 804); u = mul_q15(u, 804);
    if (t > 127) t = 127; else if (t < -127) t = -127;
    if (u > 127) u = 127; else if (u < -127) u = -127;
    to[0] = many | (kind == 2 ? 0x8000 : 0); to[1] = a; to[2] = b; to[3] = c; to[4] = (u8) t | (u16) (u8) u << 8;
}
