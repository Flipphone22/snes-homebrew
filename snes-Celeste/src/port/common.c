#include "common.h"

#define SPARK_COUNT 8u
#define SPARK_LIFETIME 10u
#define ROOM_INFO_SIZE 42u
#if OLD_SITE
#define ROOM_OBJECT_BYTES 33u // this game's rooms leave the rest of the room information empty
#else
#define ROOM_OBJECT_BYTES (ROOM_INFO_SIZE - 3u)
#endif
#define TITLE_ROOM 32u

extern const uint8_t FAR_DATA roomTiles[];     // 256 tiles per room
extern const uint8_t FAR_DATA roomInfo[];      // spawn x, spawn y, object count, then type, x, y per object
extern const uint8_t FAR_DATA tileCollision[]; // collision flags of each tile

extern bool GLOBAL_FlagOverlayShow;
extern bool GLOBAL_FlagOverlayDirty;
extern bool GLOBAL_FlagOverlayRevealDirty;
extern unsigned char GLOBAL_FlagOverlayLine0[FLAG_OVERLAY_LINE_SIZE];
extern unsigned char GLOBAL_FlagOverlayLine1[FLAG_OVERLAY_LINE_SIZE];
extern unsigned char GLOBAL_FlagOverlayLine2[FLAG_OVERLAY_LINE_SIZE];

uint8_t roomCells[ROOM_CELLS];

#ifdef PORT_COLLISION_FROM_ROM
#define TILE_COLLISION(tile) tileCollision[tile] // read where it is
#else
static uint8_t s_tileCollision[128];
#define TILE_COLLISION(tile) s_tileCollision[tile]
#endif
static bool s_titleMode;
static bool s_sceneChanged;
static uint8_t s_hairColour;

typedef struct {
    int16_t x;
    int16_t y;
} Point;

static Point s_sparkOrigin;
static uint8_t s_sparkTime;

typedef struct {
    uint8_t x;
    uint8_t y;
    uint8_t speed;
} SnowFlake;

static SnowFlake s_snow[SNOW_COUNT];
static uint8_t s_random = 0x5Au;

// ---------------------------------------------------------------- start-up and frame

void port_init(void)
{
    uint8_t i;
    console_init();
#ifndef PORT_COLLISION_FROM_ROM
    console_copyRoomData(s_tileCollision, tileCollision, sizeof(s_tileCollision));
#endif
    for (i = 0; i < SNOW_COUNT; i++) {
        s_snow[i].x = (uint8_t)(i * 53u) & 127u;
        s_snow[i].y = (uint8_t)(i * 37u) & 127u;
        s_snow[i].speed = (uint8_t)(1u + (i % 3u));
    }
}

static void drawScene(void);

void port_vblank(void)
{
    static bool skippedLast = false;
    bool late;

    if (s_titleMode) {
        if (GLOBAL_FrameCount & 1u) {
            drawScene();
            if ((GLOBAL_FrameCount & 1u) == 0u) { // drawing took the whole frame
                return;
            }
        }
        console_waitFrame();
        return;
    }
    // When behind, leave out every other picture and go straight on to the next tick.
    late = (framesSinceGameplayTick() >= 2u);
    if (s_sceneChanged) {
        s_sceneChanged = false;
        skippedLast = late && !skippedLast;
        if (!skippedLast) {
            drawScene();
            late = (framesSinceGameplayTick() >= 2u);
        }
    }
    if (!late) {
        console_waitFrame();
    }
}

// Called at the end of every game tick.
void port_levelAnimAdvance(void)
{
    s_sceneChanged = true;
}

// ---------------------------------------------------------------- room

static void setCell(uint8_t cell, uint8_t tile)
{
    if (roomCells[cell] != tile) {
        roomCells[cell] = tile;
        console_updateCell(cell);
    }
}

static const uint8_t FAR_DATA *currentRoomTiles(void)
{
    return &roomTiles[(uint16_t)(GLOBAL_ActiveLevel.currentRoomID - 1u) << 8];
}

static void showRoomCell(uint8_t cell)
{
    uint8_t tile;
    console_copyRoomData(&tile, currentRoomTiles() + cell, 1u);
    setCell(cell, tile);
}

void port_LoadRoomData(uint16_t roomID)
{
    uint8_t info[ROOM_INFO_SIZE];
    uint16_t i;

    GLOBAL_ActiveLevel.isLevelLoadedVRAM = false;
    console_copyRoomData(info, &roomInfo[(roomID - 1u) * ROOM_INFO_SIZE], ROOM_INFO_SIZE);
    GLOBAL_ActiveLevel.playerSpawnX = info[0];
    GLOBAL_ActiveLevel.playerSpawnY = info[1];
    GLOBAL_ActiveLevel.objectCount = info[2];
    for (i = 0; i < ROOM_OBJECT_BYTES; i++) {
        GLOBAL_ActiveLevel.objectData[i] = info[i + 3u];
    }

    console_copyRoomData(roomCells, currentRoomTiles(), ROOM_CELLS);
    for (i = 0; i < ROOM_CELLS; i++) {
        uint8_t flags = TILE_COLLISION(roomCells[i]);
#ifndef PORT_COLLISION_FROM_ROM
        GLOBAL_ActiveLevel.collisionFlagsReset[i] = flags;
#endif
        GLOBAL_ActiveLevel.collisionFlagsArr[i] = flags;
    }

    s_sparkTime = 0;
    s_hairColour = 0;
    s_sceneChanged = true;
    console_showRoom(s_titleMode);
    GLOBAL_ActiveLevel.isLevelLoadedVRAM = true;
}

// Put the room back as it was loaded, before its objects are created again.
void port_restorePlayerCollisionFlags(void)
{
    uint8_t row[16];
    uint8_t cell = 0;
    const uint8_t FAR_DATA *tiles = currentRoomTiles();

    do {
        uint8_t i;
        console_copyRoomData(row, tiles + cell, sizeof(row));
        for (i = 0; i < sizeof(row); i++) {
#ifdef PORT_COLLISION_FROM_ROM
            GLOBAL_ActiveLevel.collisionFlagsArr[cell] = TILE_COLLISION(row[i]);
#else
            GLOBAL_ActiveLevel.collisionFlagsArr[cell] = GLOBAL_ActiveLevel.collisionFlagsReset[cell];
#endif
            setCell(cell, row[i]);
            cell++;
        }
    } while (cell != 0u);
}

#ifdef PORT_COLLISION_FROM_ROM
static void restoreCollision(uint8_t cell)
{
    uint8_t tile;
    console_copyRoomData(&tile, currentRoomTiles() + cell, 1u);
    GLOBAL_ActiveLevel.collisionFlagsArr[cell] = TILE_COLLISION(tile);
}

void port_restoreBreakableWallCollision(uint16_t i0, uint16_t i1, uint16_t i2, uint16_t i3)
{
    restoreCollision((uint8_t)i0);
    restoreCollision((uint8_t)i1);
    restoreCollision((uint8_t)i2);
    restoreCollision((uint8_t)i3);
}
#else
void port_restoreBreakableWallCollision(uint16_t i0, uint16_t i1, uint16_t i2, uint16_t i3)
{
    GLOBAL_ActiveLevel.collisionFlagsArr[i0] = GLOBAL_ActiveLevel.collisionFlagsReset[i0];
    GLOBAL_ActiveLevel.collisionFlagsArr[i1] = GLOBAL_ActiveLevel.collisionFlagsReset[i1];
    GLOBAL_ActiveLevel.collisionFlagsArr[i2] = GLOBAL_ActiveLevel.collisionFlagsReset[i2];
    GLOBAL_ActiveLevel.collisionFlagsArr[i3] = GLOBAL_ActiveLevel.collisionFlagsReset[i3];
}
#endif

static uint8_t objectCell(const OBJ_DATA *obj)
{
    return (uint8_t)(((uint8_t)obj->pos.y & 0xF8u) << 1) | ((uint8_t)obj->pos.x >> 3);
}

// Tells port_updateCollapseTileNametable to show the floor behind the wall.
void port_onBreakableWallBroken(uint8_t index)
{
    GLOBAL_OBJList[index].oamTile = 0;
}

// Draw the objects that are background tiles.
void port_updateCollapseTileNametable(uint8_t index)
{
    const OBJ_DATA *obj = &GLOBAL_OBJList[index];
    uint8_t cell = objectCell(obj);

    switch (obj->eType) {
        case OBJ_COLLAPSE_TILE:
            setCell(cell, (obj->data.collapseTile.state == PORT_COLLAPSE_TILE_STATE_VALUE_HIDDEN)
                              ? 0u : PICO8_SPRITE(obj->oamTile));
            break;
        case OBJ_BREAKABLE_WALL:
            if (obj->oamTile != 0u) {
                setCell(cell, 64u);
                setCell((uint8_t)(cell + 1u), 65u);
                setCell((uint8_t)(cell + 16u), 80u);
                setCell((uint8_t)(cell + 17u), 81u);
            } else {
                showRoomCell(cell);
                showRoomCell((uint8_t)(cell + 1u));
                showRoomCell((uint8_t)(cell + 16u));
                showRoomCell((uint8_t)(cell + 17u));
            }
            break;
        case OBJ_BIG_CHEST: {
            bool closed = (obj->data.bigChest.state == 0u);
            setCell(cell, closed ? 96u : 0u);
            setCell((uint8_t)(cell + 1u), closed ? 97u : 0u);
            setCell((uint8_t)(cell + 16u), 112u);
            setCell((uint8_t)(cell + 17u), 113u);
            break;
        }
#if OLD_SITE
        case OBJ_MIRROR:
            setCell(cell, 86u);
            setCell((uint8_t)(cell + 1u), 87u);
            setCell((uint8_t)(cell - 16u), 70u);
            setCell((uint8_t)(cell - 15u), 71u);
            break;
#endif
        default:
            break;
    }
}

// ---------------------------------------------------------------- sprites

// Nothing is ever further than 64 pixels outside the room, so a byte holds any position.
static void drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    if ((uint8_t)(x + 7u) < 135u && (uint8_t)(y + 7u) < 135u) {
        console_drawSprite(sprite, x, y, flip);
    }
}

static void drawBerry(uint8_t sprite, uint8_t x, uint8_t y, uint8_t collected)
{
    if (collected) {
        drawSprite(SPRITE_SCORE_10, x, y, 0);
        drawSprite(SPRITE_SCORE_00, x + 8u, y, 0);
    } else {
        drawSprite(sprite, x, y, 0);
    }
}

static void drawWings(const OBJ_DATA *obj)
{
    int16_t y = obj->pos.y;
    uint8_t wing = PICO8_SPRITE(WING_SPRITE_2);

    if (y < obj->data.flyingBerry.startY) {
        wing = PICO8_SPRITE(WING_SPRITE_1);
    } else if (y > obj->data.flyingBerry.startY) {
        wing = PICO8_SPRITE(WING_SPRITE_3);
    }
    drawSprite(wing, (uint8_t)obj->pos.x - 6u, (uint8_t)y - 2u, SPRITE_FLIP_X);
    drawSprite(wing, (uint8_t)obj->pos.x + 6u, (uint8_t)y - 2u, 0);
}

#if OLD_SITE
static uint8_t tokenTile(bool isCollected)
{
    static const uint8_t turning[8] = {
        TILE_TOKEN_1, TILE_TOKEN_2, TILE_TOKEN_3, TILE_TOKEN_4,
        TILE_TOKEN_COLLECTED_1, TILE_TOKEN_COLLECTED_2, TILE_TOKEN_COLLECTED_3, TILE_TOKEN_COLLECTED_4
    };
    if (GLOBAL_AllTokensCollected) {
        return TILE_TOKEN_ALL_COLLECTED;
    }
    return turning[GLOBAL_TokenFrame + (isCollected ? 4u : 0u)];
}

// The player's reflection has Badeline's colours. It shows only where all of it is
// behind the glass: these consoles cannot cut a sprite off at the frame.
static void drawReflection(const OBJ_DATA *mirror)
{
    const OBJ_DATA *player = &GLOBAL_PlayerData.objData;
    uint8_t x = (uint8_t)(2 * mirror->pos.x - player->pos.x + 8);
    uint8_t y = (uint8_t)player->pos.y;

    if (GLOBAL_PlayerData.spawnState == 0xFFu && (uint8_t)(x - (uint8_t)mirror->pos.x) <= 8u &&
        (uint8_t)(y - (uint8_t)mirror->pos.y + 7u) <= 7u) {
        drawSprite(SPRITE_BADELINE - 1u + PICO8_SPRITE(player->oamTile), x, y,
                   GLOBAL_PlayerData.isFliped ? 0u : SPRITE_FLIP_X);
    }
}
#endif

static void drawObject(const OBJ_DATA *obj)
{
    uint8_t sprite = PICO8_SPRITE(obj->oamTile);
    uint8_t x = (uint8_t)obj->pos.x;
    uint8_t y = (uint8_t)obj->pos.y;

    switch (obj->eType) {
        case OBJ_SPRING:
            setCell(objectCell(obj), obj->data.spring.isDisabled ? 0u : sprite);
            break;
        case OBJ_PLATMOV_L:
        case OBJ_PLATMOV_R:
            drawSprite(PICO8_SPRITE(PLATMOV_SPRITE_1), x, y, 0);
            drawSprite(PICO8_SPRITE(PLATMOV_SPRITE_2), x + 8u, y, 0);
            break;
        case OBJ_BALLOON:
            if (obj->data.balloon.state == 0u) {
                y += obj->data.balloon.spriteYOffset;
                drawSprite(sprite, x, y, 0);
                drawSprite(PICO8_SPRITE(obj->data.balloon.stringTile), x, y + 8u, 0);
            }
            break;
        case OBJ_STRAWBERRY:
            drawBerry(sprite, x, y, obj->data.strawberry.isCollected);
            break;
        case OBJ_FLYING_BERRY:
            drawBerry(sprite, x, y, obj->data.flyingBerry.isCollected);
            if (!obj->data.flyingBerry.isCollected) {
                drawWings(obj);
            }
            break;
        case OBJ_SMOKE:
            drawSprite(sprite, x, y, obj->oamProps >> 6);
            break;
#if OLD_SITE
        case OBJ_TOKEN:
            setCell(objectCell(obj), tokenTile(obj->data.token.isCollected));
            break;
        case OBJ_MIRROR:
            drawReflection(obj);
            break;
        case OBJ_FLAG: // a telephone
            drawSprite(118u, x, y, 0);
            drawSprite(119u, x, y - 8u, 0);
            drawSprite(120u, x, y - 16u, 0);
            break;
#endif
        case OBJ_KEY:
        case OBJ_CHEST:
        case OBJ_DOUBLE_JUMP_ORB:
#if !OLD_SITE
        case OBJ_FLAG:
#endif
            drawSprite(sprite, x, y, (obj->oamProps >> 6) & SPRITE_FLIP_X);
            break;
        default:
            break;
    }
}

// Collapse tiles are drawn by port_updateCollapseTileNametable when they change.
static bool isDrawnEveryTick(const OBJ_DATA *obj)
{
    return obj->eType != OBJ_UNUSED && obj->eType != OBJ_COLLAPSE_TILE;
}

static void drawObjects(void)
{
    static bool backwards = false;
    uint8_t i;

    const OBJ_DATA *obj;

    // Swap the order every tick, so that crowded lines flicker
    // instead of always losing the same sprites.
    backwards = !backwards;
    if (backwards) {
        obj = &GLOBAL_OBJList[GLOBAL_OBJ_LIST_SIZE - 1u];
        for (i = GLOBAL_OBJ_LIST_SIZE - 1u; i != 0u; i--) {
            if (isDrawnEveryTick(obj)) drawObject(obj);
            obj--;
        }
    } else {
        obj = &GLOBAL_OBJList[1];
        for (i = GLOBAL_OBJ_LIST_SIZE - 1u; i != 0u; i--) {
            if (isDrawnEveryTick(obj)) drawObject(obj);
            obj++;
        }
    }
}

static void drawPlayer(void)
{
    const OBJ_DATA *obj = &GLOBAL_PlayerData.objData;
    drawSprite(PICO8_SPRITE(obj->oamTile), (uint8_t)obj->pos.x, (uint8_t)obj->pos.y,
               GLOBAL_PlayerData.isFliped ? SPRITE_FLIP_X : 0u);
}

#if OLD_SITE
static struct sHairParticle s_badelineHair[HAIR_DRAWN];
static bool s_badelineHadHair;

static void drawBadeline(void)
{
    const struct sBadeline *badeline = &GLOBAL_Badeline;
    uint8_t i;

    if (!badeline->isVisible) {
        return;
    }
    drawSprite(SPRITE_BADELINE - 1u + badeline->sprite, (uint8_t)badeline->x, (uint8_t)badeline->y,
               badeline->isFlipped ? SPRITE_FLIP_X : 0u);
    if (!BADELINE_HAIR || !s_badelineHadHair) {
        return;
    }
    for (i = 0; i < HAIR_DRAWN; i++) {
        uint8_t x = (uint8_t)((uint16_t)s_badelineHair[i].x >> 8);
        uint8_t y = (uint8_t)((uint16_t)s_badelineHair[i].y >> 8);
        if (i < 2u) {
            drawSprite(SPRITE_BADELINE_HAIR_BIG, x - 2u, y - 2u, 0);
        } else {
            drawSprite(SPRITE_BADELINE_HAIR_SMALL, x - 1u, y - 1u, 0);
        }
    }
}

// Now and then the stars in one tile of a dream block move.
static void animateDreamBlocks(void)
{
    static uint8_t cell;
    uint8_t tile;
    cell += 37u; // every cell gets its turn
    tile = roomCells[cell];
    if (tile == TILE_DREAM_1) {
        setCell(cell, TILE_DREAM_2);
    } else if (tile == TILE_DREAM_2) {
        setCell(cell, TILE_DREAM_3);
    } else if (tile == TILE_DREAM_3) {
        setCell(cell, TILE_DREAM_1);
    }
}
#endif

static void drawHair(void)
{
    uint8_t i;
    for (i = 0; i < HAIR_DRAWN; i++) {
        uint8_t x = (uint8_t)((uint16_t)GLOBAL_PlayerData.hair[i].x >> 8);
        uint8_t y = (uint8_t)((uint16_t)GLOBAL_PlayerData.hair[i].y >> 8);
        if (i < 2u) {
            drawSprite(SPRITE_HAIR_BIG, x - 2u, y - 2u, 0);
        } else {
            drawSprite(SPRITE_HAIR_SMALL, x - 1u, y - 1u, 0);
        }
    }
}

static void drawSnow(void)
{
    uint8_t i;
    for (i = 0; i < SNOW_COUNT; i++) {
        SnowFlake *flake = &s_snow[i];
        flake->x += flake->speed;
        if (flake->x >= 128u) {
            s_random = (uint8_t)(s_random * 5u + 113u);
            flake->x = 0;
            flake->y = s_random & 127u;
        }
        console_drawSprite((i & 3u) ? SPRITE_SNOW_SMALL : SPRITE_SNOW_BIG, flake->x, flake->y, 0);
    }
}

static void drawSparks(void)
{
    static const int8_t directionX[SPARK_COUNT] = {3, 2, 0, -2, -3, -2, 0, 2};
    static const int8_t directionY[SPARK_COUNT] = {0, 2, 3, 2, 0, -2, -3, -2};
    int8_t elapsed = (int8_t)(SPARK_LIFETIME - s_sparkTime);
    uint8_t i;
    for (i = 0; i < SPARK_COUNT; i++) {
        drawSprite(SPRITE_SPARK,
                   (uint8_t)(s_sparkOrigin.x + directionX[i] * elapsed),
                   (uint8_t)(s_sparkOrigin.y + directionY[i] * elapsed), 0);
    }
}

static void drawScene(void)
{
    console_beginSprites();
    if (!s_titleMode) {
        drawPlayer();
#if OLD_SITE
        drawBadeline();
        animateDreamBlocks();
#endif
        if (s_sparkTime != 0u) {
            drawSparks();
        }
        drawObjects();
        drawHair();
        if (GLOBAL_FlagOverlayShow) {
            drawSprite(PICO8_SPRITE(STRAWBERRY_SPRITE_1), 50, 7 + PORT_SCORE_ICON_DOWN, 0);
        }
    }
    drawSnow();
    console_endSprites();
}

// ---------------------------------------------------------------- hair and death

void port_resetPlayerHair(struct sPlayerData *player)
{
    uint8_t i;
    int16_t x = (int16_t)((player->objData.pos.x + 4) << 8);
    int16_t y = (int16_t)((player->objData.pos.y + 3) << 8);
    for (i = 0; i < PLAYER_HAIR_PARTS; i++) {
        player->hair[i].x = x;
        player->hair[i].y = y;
    }
}

// About two thirds of a distance: 1/2 + 1/8 + 1/32.
static int16_t twoThirds(int16_t distance)
{
    int16_t part = distance >> 1;
    int16_t sum = part;
    part >>= 2;
    sum += part;
    part >>= 2;
    return sum + part;
}

#if OLD_SITE
// Each part, an x and a y, follows the one before it.
static void moveHair(int16_t *part, int16_t x, int16_t y, bool isFlipped)
{
    int16_t targetX = (int16_t)((x + (isFlipped ? 6 : 2)) << 8);
    int16_t targetY = (int16_t)((y + 3) << 8);
    uint8_t i;
    for (i = 0; i < HAIR_DRAWN; i++) {
        targetX = part[0] + twoThirds(targetX - part[0]);
        targetY = part[1] + twoThirds(targetY - part[1]);
        part[0] = targetX;
        part[1] = targetY;
        part += 2;
    }
}

static void updateBadelineHair(void)
{
    const struct sBadeline *badeline = &GLOBAL_Badeline;
    uint8_t i;

    if (badeline->hasHair && !s_badelineHadHair) {
        for (i = 0; i < HAIR_DRAWN; i++) {
            s_badelineHair[i].x = (int16_t)(badeline->x << 8);
            s_badelineHair[i].y = (int16_t)(badeline->y << 8);
        }
    }
    s_badelineHadHair = badeline->hasHair;
    if (badeline->hasHair) {
        moveHair(&s_badelineHair[0].x, badeline->x, badeline->y, badeline->isFlipped);
    }
}
#endif

void port_updatePlayerHair(struct sPlayerData *player)
{
#if OLD_SITE
    uint8_t colour;
    moveHair(&player->hair[0].x, player->objData.pos.x, player->objData.pos.y, player->isFliped);
    if (BADELINE_HAIR) {
        updateBadelineHair();
    }
#else
    int16_t targetX = (int16_t)((player->objData.pos.x + (player->isFliped ? 6 : 2)) << 8);
    int16_t targetY = (int16_t)((player->objData.pos.y + 3) << 8);
    uint8_t colour;
    uint8_t i;

    for (i = 0; i < HAIR_DRAWN; i++) {
        targetX = player->hair[i].x += twoThirds(targetX - player->hair[i].x);
        targetY = player->hair[i].y += twoThirds(targetY - player->hair[i].y);
    }
#endif

    // Red with a dash left, blue without, flashing with two.
    if (player->dashesLeft == 1u) {
        colour = 8u;
    } else if (player->dashesLeft == 0u) {
        colour = 12u;
    } else {
        colour = (GLOBAL_FrameCount & 8u) ? 7u : 11u;
    }
    if (colour != s_hairColour) {
        s_hairColour = colour;
        console_setHairColour(colour);
    }
}

void port_spawnDeadParticles(int16_t cx, int16_t cy)
{
    s_sparkOrigin.x = cx - 1;
    s_sparkOrigin.y = cy - 1;
    s_sparkTime = SPARK_LIFETIME;
}

void port_tickDeadParticles(void)
{
    if (s_sparkTime != 0u) {
        s_sparkTime--;
    }
}

// ---------------------------------------------------------------- text

// Text positions are in game pixels. A character is 4 wide, a row is 8 high.
static uint8_t textRow(uint8_t y)
{
    return (uint8_t)(y + 4u) >> 3;
}

void port_drawTextPico8N(const unsigned char *text, uint8_t length, uint8_t x, uint8_t y)
{
    uint8_t column = x >> 2;
    uint8_t row = textRow(y);
    while (length != 0u && *text != 0u) {
        console_drawChar(column, row, *text);
        text++;
        column++;
        length--;
    }
}

void port_drawTextWhiteOnBlack(const unsigned char *text, uint8_t x, uint8_t y)
{
    port_drawTextPico8N(text, 32u, x, y);
}

static void drawText(const char *text, uint8_t x, uint8_t y)
{
    port_drawTextWhiteOnBlack((const unsigned char *)text, x, y);
}

bool port_reservePico8RunN(uint8_t x, uint8_t y, uint8_t length, uint8_t advancePx)
{
    (void)x;
    (void)y;
    (void)length;
    (void)advancePx;
    return true;
}

bool port_clearReservedPico8RunN(uint8_t x, uint8_t y, uint8_t length, uint8_t advancePx)
{
    uint8_t column = x >> 2;
    uint8_t row = textRow(y);
    uint8_t count = (uint8_t)((uint8_t)(length * advancePx) + 3u) >> 2;
    while (count != 0u) {
        console_drawChar(column, row, 0);
        column++;
        count--;
    }
    return true;
}

// The score board at the summit flag.
void port_renderTextOverlays(void)
{
    if (!GLOBAL_FlagOverlayShow || !(GLOBAL_FlagOverlayDirty || GLOBAL_FlagOverlayRevealDirty)) {
        return;
    }
    GLOBAL_FlagOverlayDirty = false;
    GLOBAL_FlagOverlayRevealDirty = false;
    port_drawTextWhiteOnBlack(GLOBAL_FlagOverlayLine0, 60u, 8u + PORT_SCORE_DOWN);
    port_drawTextWhiteOnBlack(GLOBAL_FlagOverlayLine1, 48u, 16u + PORT_SCORE_DOWN);
    port_drawTextWhiteOnBlack(GLOBAL_FlagOverlayLine2, 48u, 24u + PORT_SCORE_DOWN);
}

// ---------------------------------------------------------------- title screen

void port_setTitleMode(bool enabled)
{
    s_titleMode = enabled;
}

void port_showTitleScreen(void)
{
    console_copyRoomData(roomCells, &roomTiles[(TITLE_ROOM - 1u) * ROOM_CELLS], ROOM_CELLS);
    console_showRoom(s_titleMode);
    drawText("press start", 44u, PORT_TITLE_START_Y);
#if OLD_SITE
    drawText("original by matt thorson", 16u, PORT_TITLE_CREDITS_Y);
    drawText("and noel berry", 36u, PORT_TITLE_CREDITS_Y + 8u);
    drawText("by amegpo", 46u, PORT_TITLE_CREDITS_Y + 16u);
#else
    drawText("matt thorson", 40u, PORT_TITLE_CREDITS_Y);
    drawText("noel berry", 44u, PORT_TITLE_CREDITS_Y + 8u);
#endif
}

void port_showGameplayScreen(void)
{
    console_setTitleFlash(FLASH_OFF);
}

void port_applyTitleFlash(int8_t flash)
{
    TitleFlash phase = FLASH_BLACK;
    if (flash > 10) {
        phase = (((GLOBAL_FrameCount >> 1) % 10u) < 5u) ? FLASH_WHITE : FLASH_OFF;
    } else if (flash > 5) {
        phase = FLASH_PURPLE;
    } else if (flash > 0) {
        phase = FLASH_BLUE;
    }
    console_setTitleFlash(phase);
}

void port_showDedicationScreen(void)
{
    uint8_t cell = 0;
    do {
        roomCells[cell] = 0;
        cell++;
    } while (cell != 0u);
    console_showRoom(s_titleMode);
}

void port_drawDedicationText(void)
{
    drawText("dedicated to", 40u, 32u);
    drawText("fae", 56u, 48u);
    drawText("the joy of my life", 28u, 64u);
    drawText("loving me through", 28u, 80u);
    drawText("all my trials", 36u, 96u);
}

void port_endDedicationScreen(void)
{
}
