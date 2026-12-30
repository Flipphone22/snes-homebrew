#!/usr/bin/env python3
"""The view ROM draws what it is handed: same states, same pictures as the full demo.

1. The full demo plays a tour in mGBA. For every frame it shows, the runner
   records the state it was drawn from (demo/mailbox.h) and a hash of the
   picture on screen.
2. The view ROM, in which nothing moves Mario, is handed those states one by
   one and the runner hashes the picture that shows each of them.
3. Every state must give the same picture in both.
4. Control: one camera yaw changed by 32 units in one state must change that
   state's picture and no other.

Also reports how long the view ROM takes per state, now that the GBA does not
run the game: VBlanks from a state's arrival to its picture, and render cycles.
"""
import argparse
import os
import struct
import subprocess
import sys

STATE_WORDS = 25  # struct MailState: 25 32-bit fields


def run(cmd, **kw):
    p = subprocess.run(cmd, capture_output=True, text=True, **kw)
    if p.returncode != 0:
        sys.exit("FAIL: %s\n%s" % (" ".join(cmd), p.stderr[-2000:]))
    return p


def hashes(path):
    out = {}
    for line in open(path):
        k, h = line.split()
        out[int(k)] = h
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--runner", required=True)
    ap.add_argument("--demo", required=True)
    ap.add_argument("--view", required=True)
    ap.add_argument("--keys", required=True)
    ap.add_argument("--frames", type=int, default=2880)
    ap.add_argument("--out", required=True)
    ap.add_argument("--capture", action="store_true", help="also keep both sets of pictures as PPM files")
    a = ap.parse_args()

    os.makedirs(a.out, exist_ok=True)
    states = os.path.join(a.out, "states.bin")
    h_demo = os.path.join(a.out, "demo.hash")
    h_view = os.path.join(a.out, "view.hash")
    cap = []
    for name in ("demo", "view"):
        d = os.path.join(a.out, name + "_frames")
        if a.capture:
            os.makedirs(d, exist_ok=True)
        cap.append(["--mail-capture", d] if a.capture else [])

    run([a.runner, a.demo, "--frames", str(a.frames), "--keys", a.keys,
         "--mail-record", states, "--mail-hash", h_demo] + cap[0])
    n = os.path.getsize(states) // (4 * STATE_WORDS)
    if n == 0 or os.path.getsize(states) % (4 * STATE_WORDS):
        sys.exit("FAIL: no states recorded from the full demo (%d bytes)" % os.path.getsize(states))

    p = run([a.runner, a.view, "--frames", str(40 * a.frames), "--mail-play", states, "--mail-hash", h_view] + cap[1])
    timing = [tuple(int(x) for x in line.split()) for line in p.stdout.splitlines() if line and line[0].isdigit()]

    hd, hv = hashes(h_demo), hashes(h_view)
    # the first picture after a level change is drawn while the screen is still set up for the loading screen
    raw = open(states, "rb").read()
    level = [struct.unpack_from("<i", raw, 4 * STATE_WORDS * k)[0] for k in range(n)]
    quality = [struct.unpack_from("<i", raw, 4 * STATE_WORDS * k + 4)[0] for k in range(n)]
    bad = [k for k in range(n) if hd.get(k) != hv.get(k)]
    print("%d states recorded from the full demo (levels %s, quality steps %s)"
          % (n, sorted(set(level)), sorted(set(quality))))
    if len(hv) != n:
        sys.exit("FAIL: the view ROM showed %d of %d states" % (len(hv), n))
    if bad:
        print("FAIL: %d of %d states give a different picture; first: %s" % (len(bad), n, bad[:12]))
        sys.exit(1)
    # The check must be able to fail: one camera yaw changed by 32 units (0.18 degrees) in one state
    # has to change that state's picture and no other.
    k = n // 2
    broken = bytearray(raw)
    yaw = struct.unpack_from("<I", broken, 4 * STATE_WORDS * k + 4 * 22)[0]
    struct.pack_into("<I", broken, 4 * STATE_WORDS * k + 4 * 22, (yaw + 32) & 0xFFFF)
    states_b = os.path.join(a.out, "states_broken.bin")
    h_b = os.path.join(a.out, "view_broken.hash")
    open(states_b, "wb").write(broken)
    run([a.runner, a.view, "--frames", str(40 * a.frames), "--mail-play", states_b, "--mail-hash", h_b])
    hb = hashes(h_b)
    changed = [j for j in range(n) if hb.get(j) != hd.get(j)]
    if changed != [k]:
        sys.exit("FAIL: a camera yaw changed by 32 units in state %d changed the pictures of states %s (expected only that one)"
                 % (k, changed[:12]))
    vb = [t[1] for t in timing]
    cyc = [t[2] for t in timing]
    steady = [v for k, v in enumerate(vb) if k and level[k] == level[k - 1]]
    print("PASS: the view ROM shows the same picture as the full demo for all %d states" % n)
    print("  control: a camera yaw changed by 32 units in state %d changes that picture and no other" % k)
    print("  view ROM, per state (level loads left out): VBlanks mean %.2f max %d; render cycles mean %d max %d (a 60 Hz frame is 280896)"
          % (sum(steady) / len(steady), max(steady), sum(cyc) / len(cyc), max(cyc)))


if __name__ == "__main__":
    main()
