. build/rc0/env.sh; B=build/rc0; mkdir -p $B/web/ship; cd $B; l=""; for t in world squeeze crunch notelog levels goddard lists accel; do l="$l wasm/$t.wasm web/ship/$t.wasm"; done
python3 web/delta.py "$Z" $l & python3 web/delta.py "$Z" web/pack/tree.bin web/ship/tree.bin & python3 web/delta.py "$Z" web/pack/decomp.bin web/ship/decomp.bin & wait
