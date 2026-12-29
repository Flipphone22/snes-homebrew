"""Plays the Old Site cartridge's own program and the game in C side by side, and
stops at the first frame in which the player, Badeline or the tokens differ.

  python compare.py CARTRIDGE.p8 FOLDER_OF_oldsite.dll [--seed N] [--rooms 11,12] [--games N]

The player is put in random places, with buttons pressed at random. CARTRIDGE.p8.rom,
the cartridge's data, must be beside the cartridge. Needs Python 3 with lupa.
"""
import argparse
import ctypes
import random
import sys
from collections import Counter
from pathlib import Path

from pico8 import Cartridge, DASH, DOWN, JUMP, LEFT, RIGHT, UP

FIELDS = ("alive room deaths x y speed_x speed_y dashes dreaming dash_time dash_effect tokens collected "
          "badeline_shown badeline_x badeline_y badeline_sprite badeline_flipped badeline_timer badeline_hair "
          "objects_most dream_collisions fruit music rest_x rest_y").split()
FRAMES = 240
FRAMES_AFTER_DEATH = 30  # less than Badeline needs to catch a player who stands still


class Game:
    def __init__(self, folder):
        self.dll = ctypes.CDLL(str(Path(folder).resolve() / "oldsite.dll"))
        self.out = (ctypes.c_int32 * 64)()

    def start(self, room, double_dash):
        self.dll.start(room, double_dash)

    def tick(self, buttons, moved_to=None):
        if moved_to:
            self.dll.tickMoved(buttons, *moved_to)
        else:
            self.dll.tick(buttons)

    def state(self):
        self.dll.state(self.out)
        return dict(zip(FIELDS, self.out))


def random_buttons(rng, length):
    out = []
    while len(out) < length:
        held = rng.choice((0, LEFT, RIGHT, LEFT, RIGHT, LEFT, RIGHT)) | rng.choice((0, 0, UP, DOWN, UP))
        held |= rng.choice((0, 0, JUMP)) | rng.choice((0, DASH))
        out += [held] * rng.randint(1, 14)
    return out[:length]


def expected(noted):
    x, y, speed_x, speed_y, dashes, dreaming, dash_time, effect, collected, tokens, timer, bx, by, sprite, flipped, collisions = noted
    out = dict(x=x, y=y, speed_x=round(speed_x * 65536), speed_y=round(speed_y * 65536), dashes=dashes, dreaming=dreaming,
               dash_time=max(0, dash_time), dash_effect=max(0, effect), tokens=tokens, collected=collected, dream_collisions=collisions)
    if timer > 30:
        out.update(badeline_shown=1, badeline_x=bx, badeline_y=by, badeline_sprite=int(sprite), badeline_flipped=flipped)
    elif timer:
        out.update(badeline_shown=0)
    return out


def random_place(cartridge, room, rng):
    """A place to put the player, more often near a dream block."""
    cells = [cartridge.g.mget(room % 8 * 16 + i % 16, room // 8 * 16 + i // 16) for i in range(256)]
    free = [i for i, t in enumerate(cells) if not cartridge.data[0x3000 + t] & 1 and t not in (17, 27, 43, 59, 73)]
    near = [i for i in free if any(cells[j] == 73 for j in (i - 2, i + 2, i - 32, i + 32) if 0 <= j < 256)]
    place = rng.choice(near if near and rng.random() < 0.8 else free)
    return place % 16 * 8, place // 16 * 8


def play_after_death(cartridge, game, seen):
    """Waits for the new player in both, who then has to stay alive without any buttons. Returns what differed, or None."""
    deaths = cartridge.g.deaths
    for _ in range(120):
        cartridge.frame(0)
        if cartridge.player():
            break
    else:
        return "no new player in the cartridge"
    for _ in range(120):
        if game.state()["alive"]:
            break
        game.tick(0)
    else:
        return "no new player in C"
    for n in range(FRAMES_AFTER_DEATH):
        cartridge.frame(0)
        game.tick(0)
        died, died_in_c = cartridge.g.deaths > deaths, game.state()["deaths"] > deaths
        if died != died_in_c:  # one of them can be a frame ahead
            cartridge.frame(0)
            game.tick(0)
            died, died_in_c = cartridge.g.deaths > deaths, game.state()["deaths"] > deaths
        if died != died_in_c:
            return f"frame {n} after a death: died again {'in C' if died_in_c else 'in the cartridge'} only"
        if died:
            return None
    player, state = cartridge.player(), game.state()
    if (player.x, player.y) != (state["x"], state["y"]):
        return f"after a death: at {player.x}, {player.y}, in C {state['x']}, {state['y']}"
    seen["lives after a death"] += 1
    return None


def play(cartridge, game, room, rng, seen):
    """One game. Returns what differed, or None; and the game's states."""
    cartridge.start(room, room >= 22)
    game.start(room, room >= 22)
    buttons = random_buttons(rng, FRAMES + 1)
    place, move_at = random_place(cartridge, room, rng), rng.randint(30, 60)
    states = [game.state()]
    for n in range(FRAMES):
        frozen = cartridge.frame(buttons[n])
        # Half way through its frame the cartridge is where the game was after the last tick.
        noted, state = cartridge.noted(), states[-1]
        if noted:
            wrong = {k: (v, state[k]) for k, v in expected(noted).items() if state[k] != v}
            if wrong:
                return f"frame {n}: " + ", ".join(f"{k} {a}, in C {b}" for k, (a, b) in wrong.items()), states
            seen["frames compared"] += 1
            for field in ("dreaming", "badeline_shown", "collected", "dash_effect"):
                seen[f"with {field}"] += state[field] > 0

        moved_to = None
        player = cartridge.player()
        if n >= move_at and place and player and not frozen and cartridge.g.freeze == 0:
            moved_to, place = place, None
            player.x, player.y = moved_to
            player.spd.x = player.spd.y = player.rem.x = player.rem.y = 0
        game.tick(buttons[n], moved_to)
        states.append(game.state())
        states[-1]["buttons"], states[-1]["moved_to"] = buttons[n], moved_to
        state = states[-1]

        if cartridge.g.deaths > state["deaths"]:
            return f"frame {n}: died, but not in C", states
        if state["deaths"]:
            if not cartridge.g.deaths:  # by Badeline, whose turn comes a frame later in the cartridge
                while cartridge.frame(buttons[n + 1]):  # after a dash everything stands still
                    pass
                if not cartridge.g.deaths:
                    return f"frame {n}: died in C only", states
                seen["deaths by Badeline"] += 1
            seen["deaths"] += 1
            seen["deaths in dream blocks"] += states[-2]["dream_collisions"] >= 3
            return play_after_death(cartridge, game, seen), states
        if cartridge.room() != state["room"]:
            return f"frame {n}: in room {cartridge.room()}, in C {state['room']}", states
        if state["room"] != room:
            seen["exits"] += 1
            return None, states
    return None, states


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cartridge")
    parser.add_argument("folder")
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--games", type=int, default=20, help="in each room")
    parser.add_argument("--rooms", default=",".join(map(str, range(31))))
    arguments = parser.parse_args()
    cartridge, game = Cartridge(arguments.cartridge), Game(arguments.folder)
    seen, failures = Counter(), []
    for room in map(int, arguments.rooms.split(",")):
        for number in range(arguments.games):
            name = f"{arguments.seed}:{room}:{number}"
            wrong, states = play(cartridge, game, room, random.Random(name), seen)
            seen["games"] += 1
            if wrong:
                failures.append(name)
                if len(failures) <= 6:
                    print(f"{name}: {wrong}")
                    for state in states[-4:]:
                        print("   ", {k: v for k, v in state.items() if k not in ("objects_most", "fruit", "music", "room", "alive")})
    print(f"{len(failures)} of {seen['games']} games differ;", ", ".join(f"{v} {k}" for k, v in sorted(seen.items())),
          "; most objects", game.state()["objects_most"])
    sys.exit(bool(failures))


if __name__ == "__main__":
    main()
