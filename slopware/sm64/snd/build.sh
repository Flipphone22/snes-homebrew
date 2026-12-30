# snd/build.sh OUT SONG: the sound chip's program, OUT (from 0x360 on), OUT.far (from 0xF800 on), OUT.listen
C=/c/llvm-mos/bin; $C/clang.exe --target=mos -mcpu=mosspc700 -c -o $1.o snd/driver.s && $C/ld.lld.exe --defsym=SONG=$2 -T snd/spc.ld -o $1.x.elf $1.o && $C/llvm-objcopy.exe -O binary -j .text $1.x.elf $1 && $C/llvm-objcopy.exe -O binary -j .far $1.x.elf $1.far && echo 0x$($C/llvm-nm.exe $1.x.elf | grep " listen" | cut -c5-8) > $1.listen || exit 1; ls -l $1 $1.far
python snd/branches.py "$1.b" || exit 1
