#include "clouds.h"

#define ROOM_SIZE 128

static int16_t s_cloudX[CLOUD_COUNT];
static const uint8_t cloudWidths[CLOUD_COUNT] = {52, 38, 60, 30, 46};
static const uint8_t cloudSpeeds[CLOUD_COUNT] = {1, 2, 1, 3, 2};

void clouds_reset(void)
{
    uint8_t i;
    for (i = 0; i < CLOUD_COUNT; i++) {
        s_cloudX[i] = (int16_t)(uint8_t)(i * 37u) - 20;
    }
}

void clouds_move(uint8_t i, uint8_t *left, uint8_t *right)
{
    int16_t from = s_cloudX[i] + cloudSpeeds[i];
    int16_t to;
    if (from >= ROOM_SIZE) {
        from = -64;
    }
    s_cloudX[i] = from;
    to = from + cloudWidths[i];
    if (from < 0) from = 0;
    if (to > ROOM_SIZE) to = ROOM_SIZE;
    if (to < from) to = from;
    *left = (uint8_t)from;
    *right = (uint8_t)to;
}
