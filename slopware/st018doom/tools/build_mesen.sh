#!/bin/bash
# In WSL (Ubuntu 22.04): builds st018run from MesenCE with tools/mesen-st018.patch in ~/mesen-st018, the Windows disk being slow.
set -e
src=${1:-$(cd "$(dirname "$0")/../.." && pwd)/ext/MesenCE}
mkdir -p ~/mesen-st018
rsync -a --exclude .git --exclude UI --exclude bin --exclude '*.o' --exclude 'obj*' "$src/" ~/mesen-st018/
cd ~/mesen-st018
USE_GCC=true LTO=false make -j${JOBS:-14} st018run > build.log 2>&1 && ls -l bin/st018run || { grep -nE 'error|Error' build.log | head -20; exit 1; }
