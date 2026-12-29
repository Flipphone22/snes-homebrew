#!/bin/sh
# Builds the library compare.py tests: build.sh FOLDER, with any more options in CFLAGS. Needs a 64-bit gcc for Windows.
cd "$(dirname "$0")/../.." || exit 1
rm -f "$1/oldsite.dll" # or a failed build would leave the old one to be tested
gcc -shared -O1 -g -std=gnu17 -Wall -Wextra -Wno-unused-parameter -DPORT_USES_COMMON -DOLD_SITE=1 $CFLAGS -Isrc -Isrc/port \
    -o "$1/oldsite.dll" bench/oldsite/host.c src/port/common.c src/assets/oldsite/common/rooms.c
