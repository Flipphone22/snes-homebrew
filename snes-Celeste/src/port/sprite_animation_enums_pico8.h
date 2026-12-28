#ifndef SPRITE_ANIMATION_ENUMS_PICO8_H
#define SPRITE_ANIMATION_ENUMS_PICO8_H

// Sprite numbers for the consoles that keep the PICO-8 sprite sheet order.
// Doubled, because the shared code steps through animation frames two at a time.
#define PICO8_SPRITE(oamTile) ((uint8_t)((oamTile) >> 1))

enum ePlayerSprite {
    PLAYER_SPRITE_IDLE = 2 * 1,
    PLAYER_SPRITE_WALK_1 = 2 * 2,
    PLAYER_SPRITE_WALK_2 = 2 * 3,
    PLAYER_SPRITE_WALK_3 = 2 * 4,
    PLAYER_SPRITE_WALL = 2 * 5,
    PLAYER_SPRITE_DOWN = 2 * 6,
    PLAYER_SPRITE_UP = 2 * 7
};

enum eKeySprite {
    KEY_SPRITE_1 = 2 * 8,
    KEY_SPRITE_2 = 2 * 9,
    KEY_SPRITE_3 = 2 * 10
};

enum ePlatMovSprite {
    PLATMOV_SPRITE_1 = 2 * 11,
    PLATMOV_SPRITE_2 = 2 * 12
};

enum eBalloonSprite {
    BALLOON_STRING_1 = 2 * 13,
    BALLOON_STRING_2 = 2 * 14,
    BALLOON_STRING_3 = 2 * 15,
    BALLOON_SPRITE_1 = 2 * 22
};

enum eSpringSprite {
    SPRING_SPRITE_1 = 2 * 18,
    SPRING_SPRITE_2 = 2 * 19
};

enum eChestSprite {
    CHEST_SPRITE_1 = 2 * 20
};

enum eCollapseTileSprite {
    COLLAPSE_TILE_SPRITE_1 = 2 * 23,
    COLLAPSE_TILE_SPRITE_2 = 2 * 24,
    COLLAPSE_TILE_SPRITE_3 = 2 * 25
};

enum eStrawberrySprite {
    STRAWBERRY_SPRITE_1 = 2 * 26
};

enum eFlyingBerrySprite {
    FLYING_BERRY_SPRITE_1 = 2 * 28,
    WING_SPRITE_1 = 2 * 45,
    WING_SPRITE_2 = 2 * 46,
    WING_SPRITE_3 = 2 * 47
};

enum smokeStates {
    SMOKE_SPRITE_1 = 2 * 29,
    SMOKE_SPRITE_2 = 2 * 30,
    SMOKE_SPRITE_3 = 2 * 31
};

enum eFlowerSprite {
    FLOWER_SPRITE_1 = 2 * 62
};

enum eBreakableWallSprite {
    BREAKABLE_WALL_SPRITE_1 = 2 * 64
};

enum eMonumentSprite {
    MONUMENT_SPRITE_1 = 2 * 70,
    MONUMENT_SPRITE_2 = 2 * 71,
    MONUMENT_SPRITE_3 = 2 * 86,
    MONUMENT_SPRITE_4 = 2 * 87
};

enum eBigChestSprite {
    BIG_CHEST_SPRITE_1 = 2 * 96,
    BIG_CHEST_SPRITE_2 = 2 * 97
};

enum eDoubleJumpOrbSprite {
    DOUBLE_JUMP_ORB_SPRITE_1 = 2 * 102
};

enum eFlagSprite {
    FLAG_SPRITE_1 = 2 * 118,
    FLAG_SPRITE_2 = 2 * 119,
    FLAG_SPRITE_3 = 2 * 120
};

enum eDecoTreeSprite {
    DECO_TREE_SPRITE_1 = 2 * 60
};

#endif // SPRITE_ANIMATION_ENUMS_PICO8_H
