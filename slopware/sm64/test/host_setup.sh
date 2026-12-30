#!/bin/bash
# In WSL: 32-bit x86 libraries without root, in ~/sm64sa1/m32, for the reference harness
set -e
D=~/sm64sa1/m32; mkdir -p $D/debs; cd $D/debs
[ -f ../ok ] && exit 0
apt-get download libc6-dev-i386 libc6-i386 lib32gcc-s1 lib32gcc-11-dev libc6-dev linux-libc-dev >/dev/null 2>&1 || apt-get download libc6-dev-i386 libc6-i386 lib32gcc-s1 lib32gcc-11-dev
for f in *.deb; do dpkg -x $f ..; done
touch ../ok; ls ..; find .. -name 'crti.o' -o -name 'libgcc.a' -o -name 'libc.so*' -o -name ld-linux.so.2
