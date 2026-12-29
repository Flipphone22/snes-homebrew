// Looks for the buttons that lead out of a room, by playing the game itself:
//
//   solver ROUTE.bin SEED SECONDS NEEDS_FRUIT
//
// Plays the route so far (a byte for each tick, the PICO-8's buttons), then
// tries buttons at random from the places reached until now, those tried
// least first. Adds the ticks that leave the room, and prints how many.
// Made with bench/oldsite/route.py.

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "host.c"

extern char __data_start__[], __data_end__[], __bss_start__[], __bss_end__[];

#define PLACES_MAX 60000
#define TABLE_SIZE 262144u // a power of two
#define ROUTE_MAX 100000
#define ROOM_TICKS_MAX 4000

typedef struct {
    char *state;    // of the whole game
    uint64_t key;
    int parent;
    int ticks;      // from the start of the room
    int tried;
    uint8_t moves[24]; // from the parent
    uint8_t moveCount;
} Place;

// Not in the game's own variables, which are saved and put back.
static struct Search {
    Place places[PLACES_MAX];
    int table[TABLE_SIZE];
    int placeCount;
    uint8_t route[ROUTE_MAX];
    int routeLength;
    uint64_t random;
} *s_search;

static uint32_t randomBelow(uint32_t limit)
{
    struct Search *s = s_search;
    s->random ^= s->random << 13;
    s->random ^= s->random >> 7;
    s->random ^= s->random << 17;
    return (uint32_t)(s->random >> 32) % limit;
}

static size_t dataSize(void) { return (size_t)(__data_end__ - __data_start__); }
static size_t bssSize(void) { return (size_t)(__bss_end__ - __bss_start__); }

static void saveGame(char *to)
{
    memcpy(to, __data_start__, dataSize());
    memcpy(to + dataSize(), __bss_start__, bssSize());
}

static void loadGame(const char *from)
{
    memcpy(__data_start__, from, dataSize());
    memcpy(__bss_start__, from + dataSize(), bssSize());
}

// Two states with the same key are the same place.
static uint64_t placeKey(void)
{
    const struct sPlayerData *p = &GLOBAL_PlayerData;
    uint64_t key = (uint64_t)((p->objData.pos.x + 8) >> 2) | (uint64_t)((p->objData.pos.y + 8) >> 2) << 6;
    uint32_t objects = 0;
    int i;
    key |= (uint64_t)p->dashesLeft << 12 | (uint64_t)s_player.dreaming << 14;
    key |= (uint64_t)((p->spd.x > 0) + 2 * (p->spd.x < 0)) << 15 | (uint64_t)((p->spd.y > 0) + 2 * (p->spd.y < 0)) << 17;
    for (i = 1; i < GLOBAL_OBJ_LIST_SIZE; i++) {
        const OBJ_DATA *o = &GLOBAL_OBJList[i];
        uint32_t what = 0;
        if (o->eType == OBJ_TOKEN) {
            what = o->data.token.isCollected ? 1u : 2u;
        } else if (o->eType == OBJ_KEY || o->eType == OBJ_BREAKABLE_WALL || o->eType == OBJ_CHEST ||
                   o->eType == OBJ_STRAWBERRY || o->eType == OBJ_FLYING_BERRY) {
            what = 2u + o->eType;
        } else if (o->eType == OBJ_BIG_CHEST) { // opens slowly, while the player waits
            what = 200u + 100u * o->data.bigChest.state + o->data.bigChest.frameCount;
        } else if (o->eType == OBJ_DOUBLE_JUMP_ORB) {
            what = 600u + (uint32_t)o->pos.y;
        }
        objects = objects * 31u + what;
    }
    key |= (uint64_t)(objects & 0xFFFFFFu) << 20;
    key |= (uint64_t)p->doubleDashUnlocked << 44 | (uint64_t)(p->spawnState == PLAYER_SPAWN_DONE) << 45;
    key |= (uint64_t)(GLOBAL_FruitCount & 15u) << 46;
    return key + 1u;
}

// Remembers the state the game is in, if it is a new place. The number of the place, or -1.
static int addPlace(int parent, const uint8_t *moves, int moveCount)
{
    struct Search *s = s_search;
    uint64_t key = placeKey();
    uint32_t slot = (uint32_t)((key * 0x9E3779B97F4A7C15ull) >> 40) & (TABLE_SIZE - 1u);
    Place *place;
    while (s->table[slot] != 0) {
        if (s->places[s->table[slot] - 1].key == key) {
            return -1;
        }
        slot = (slot + 1u) & (TABLE_SIZE - 1u);
    }
    if (s->placeCount == PLACES_MAX) {
        return -1;
    }
    place = &s->places[s->placeCount++];
    s->table[slot] = s->placeCount;
    place->key = key;
    place->parent = parent;
    place->ticks = (parent < 0) ? 0 : s->places[parent].ticks + moveCount;
    place->moveCount = (uint8_t)moveCount;
    memcpy(place->moves, moves, (size_t)moveCount);
    place->state = malloc(dataSize() + bssSize());
    if (place->state == NULL) {
        exit(3);
    }
    saveGame(place->state);
    return s->placeCount - 1;
}

static int choosePlace(void)
{
    struct Search *s = s_search;
    int best = (int)randomBelow((uint32_t)s->placeCount);
    int i;
    for (i = 0; i < 6; i++) {
        int other = (int)randomBelow((uint32_t)s->placeCount);
        if (s->places[other].tried < s->places[best].tried) {
            best = other;
        }
    }
    s->places[best].tried++;
    return best;
}

static int randomButtons(void)
{
    static const uint8_t across[] = {0, 1, 2, 1, 2, 2};
    static const uint8_t along[] = {0, 0, 4, 4, 8};
    return across[randomBelow(6)] | along[randomBelow(5)] | (randomBelow(3) == 0 ? 16 : 0) | (randomBelow(3) == 0 ? 32 : 0);
}

static bool phoneAnswered(void)
{
    return GLOBAL_ActiveLevel.currentRoomID == ROOM_WITH_TELEPHONE && GLOBAL_FlagOverlayShow;
}

int main(int count, char **arguments)
{
    FILE *file;
    time_t end;
    uint16_t room;
    uint8_t fruitBefore, deaths;
    bool needsFruit;
    if (count != 5) {
        return 2;
    }
    s_search = calloc(1, sizeof(*s_search));
    s_search->random = 88172645463325252ull * (uint64_t)(2 * atoi(arguments[2]) + 1);
    end = time(NULL) + atoi(arguments[3]);
    needsFruit = atoi(arguments[4]) != 0;
    start(0, 0);
    file = fopen(arguments[1], "rb");
    if (file != NULL) {
        int i;
        s_search->routeLength = (int)fread(s_search->route, 1, ROUTE_MAX, file);
        fclose(file);
        for (i = 0; i < s_search->routeLength; i++) {
            tick(s_search->route[i]);
        }
    }
    room = GLOBAL_ActiveLevel.currentRoomID;
    fruitBefore = GLOBAL_FruitCount;
    deaths = (uint8_t)GLOBAL_DeathCount;
    addPlace(-1, NULL, 0);

    while (time(NULL) < end) {
        int parent = choosePlace();
        int length = 0;
        uint8_t moves[24];
        loadGame(s_search->places[parent].state);
        if (s_search->places[parent].ticks > ROOM_TICKS_MAX) {
            continue;
        }
        while (length < 24) {
            int buttons = randomButtons();
            int held = 1 + (int)randomBelow(8);
            while (held-- > 0 && length < 24) {
                int place;
                tick(buttons);
                moves[length++] = (uint8_t)buttons;
                if (GLOBAL_ActiveLevel.currentRoomID != room || phoneAnswered()) {
                    uint8_t path[ROOM_TICKS_MAX + 64];
                    int ticks = s_search->places[parent].ticks + length, at = ticks - length, p = parent;
                    if (needsFruit && GLOBAL_FruitCount == fruitBefore) {
                        goto next;
                    }
                    memcpy(path + at, moves, (size_t)length);
                    while (s_search->places[p].parent >= 0) {
                        at -= s_search->places[p].moveCount;
                        memcpy(path + at, s_search->places[p].moves, s_search->places[p].moveCount);
                        p = s_search->places[p].parent;
                    }
                    file = fopen(arguments[1], "ab");
                    fwrite(path, 1, (size_t)ticks, file);
                    fclose(file);
                    printf("room %u in %d ticks, fruit %u, places %d\n", room, ticks, GLOBAL_FruitCount, s_search->placeCount);
                    return 0;
                }
                if ((uint8_t)GLOBAL_DeathCount != deaths) {
                    goto next;
                }
                place = addPlace(parent, moves, length);
                if (place >= 0) {
                    parent = place;
                    length = 0;
                }
            }
        }
next:;
    }
    printf("room %u not solved, places %d, fruit %u\n", room, s_search->placeCount, GLOBAL_FruitCount);
    return 1;
}
