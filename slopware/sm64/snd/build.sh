# snd/build.sh OUT SONG: the sound chip's program, OUT (from 0x360 on), OUT.far (from 0xF800 on), OUT.listen
C=${TOOLS:-$HOME/v329-sa1}; export TOOLS=$C; $C/clang --target=mos -mcpu=mosspc700 -c -o $1.o snd/driver.s && $C/ld.lld --defsym=SONG=$2 -T snd/spc.ld -o $1.x.elf $1.o && ${OBJCOPY:-$C/llvm-objcopy} -O binary -j .text $1.x.elf $1 && ${OBJCOPY:-$C/llvm-objcopy} -O binary -j .far $1.x.elf $1.far && echo 0x$($C/llvm-nm $1.x.elf | grep " listen" | cut -c5-8) > $1.listen || exit 1; ls -l $1 $1.far
python3 snd/branches.py "$1.b" || exit 1
