#!/bin/bash
# html.sh: the page, playtest/sm64-sa1-RC0-builder.html, from web/ and wasm/ (after pack.sh)
cd /path/to/sm64; ./wsl build/rc0/s62.sh; cd build/rc0; python web/build.py ../../playtest/sm64-sa1-RC0-builder.html 965b8df9bb8bb54627d495207a5d065c1267d2ba; ls -la ../../playtest/*.html | awk '{print $5,$9}'
