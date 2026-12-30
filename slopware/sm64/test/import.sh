#!/bin/bash
# In WSL: the levels' polygons, colours and textures from the decomp, into ~/sm64sa1/worldall
cd "$(dirname "$0")/.."; H=~/sm64sa1; mkdir -p $H/worldall $H/objs; export SCENES=$H/objs; [ -n "$SCENES_DONE" ] || python3 tools/objects.py $H/gba "${ROM64:?the cartridge image}" $H/objs || exit 1; #grep -n "def static_dls" -A40 $H/gba/tools/n64gfx.py | grep -n "static_dls\|geo_tree(" | head
A="bob wf ccm bitdw castle_grounds sl jrb lll thi wdw castle_courtyard bits castle_inside castle_inside2 castle_inside3 bbh hmc ssl ssl2 ssl3 ttm ttc rr ddd ddd2 bitfs bowser_1 bowser_2 bowser_3 pss totwc cotmc vcutm wmotr sa ccm2 jrb2 lll2 sl2 thi2 thi3 ttm2 ttm3 ttm4 wdw2"
time python3 -u tools/import_world.py $H/gba "${ROM64:?the cartridge image}" $H/worldall/world_data.c $A 2>&1 | cut -c1-600; ls -la $H/worldall/world_data.c
