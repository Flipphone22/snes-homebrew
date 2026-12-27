# Every attempt at 108 x 144

SA-1 cycles a view, before and after: the three demos' average (one tic a view) and the attract demo. "Before" is the
version kept last. Made by build/attempts.py from build/goal/log.tsv. Attract moves by up to about 1% from any change, as it
shifts which tics fall into which view, so small gains were also judged by build/model.py, which weighs fixed work.

| | what | demos before | after | | attract before | after | | kept |
|---|---|---|---|---|---|---|---|---|
| w5 | BACKLOG 20 | 1088840 | 1106696 | +1.64% | 1533540 | 1528232 | -0.35% | no |
| w6 | view upload | 1088840 | 1083299 | -0.51% | 1533540 | 1521589 | -0.78% | yes |
| w7 | BACKLOG and BEHIND 30 | 1083299 | 1076667 | -0.61% | 1521589 | 1520762 | -0.05% | yes |
| w8 | 14/14 | 1076667 | 1083115 | +0.60% | 1520762 | 1546739 | +1.71% | no |
| w9 | 14/40 | 1076667 | 1080405 | +0.35% | 1520762 | 1526898 | +0.40% | no |
| w10 | 6/6 | 1076667 | 1090190 | +1.26% | 1520762 | 1533125 | +0.81% | no |
| w11 | repeat of the base: the baseline here | 1076667 | 1078182 | +0.14% | 1520762 | 1540649 | +1.31% | yes |
| w12 | QUICK 7 | 1078182 | 1078808 | +0.06% | 1540649 | 1547204 | +0.43% | no |
| w13 | QUICK 14 | 1078182 | 1078334 | +0.01% | 1540649 | 1534132 | -0.42% | no |
| w14 | QUICK 20 | 1078182 | 1078114 | -0.01% | 1540649 | 1534726 | -0.38% | no |
| x1 | step towards x2 | 1078182 | 1076707 | -0.14% | 1540649 | 1520772 | -1.29% | yes |
| x2 | blocks' and subsectors' tables of what one-sided lines hide | 1076707 | 1051373 | -2.35% | 1520772 | 1451871 | -4.53% | yes |
| x3 | sight table in more places | 1051373 | 1050252 | -0.11% | 1451871 | 1411246 | -2.80% | yes |
| x4 | trace ends | 1050252 | 1049530 | -0.07% | 1411246 | 1394593 | -1.18% | yes |
| x5 | SNES: noise table, tile cache | 1049530 | 980195 | -6.61% | 1394593 | 1298502 | -6.89% | yes |
| x6 | thresholds 30/30/10, equal | 980195 | 981253 | +0.11% | 1298502 | 1308098 | +0.74% | yes |
| x7 | BACKLOG 45 | 981253 | 979791 | -0.15% | 1308098 | 1298869 | -0.71% | no |
| x8 | BACKLOG 70 | 981253 | 987834 | +0.67% | 1308098 | 1294795 | -1.02% | no |
| x9 | BACKLOG 110 | 981253 | 1028429 | +4.81% | 1308098 | 1355015 | +3.59% | no |
| x10 | game logic | 981253 | 978996 | -0.23% | 1308098 | 1307977 | -0.01% | yes |
| x11 | game logic | 978996 | 977382 | -0.16% | 1307977 | 1288989 | -1.45% | yes |
| x12 | game logic | 977382 | 976200 | -0.12% | 1288989 | 1298394 | +0.73% | yes |
| x13 | game logic | 976200 | 976176 | -0.00% | 1298394 | 1293668 | -0.36% | yes |
| x14 | game logic | 976176 | 976172 | -0.00% | 1293668 | 1288941 | -0.37% | yes |
| x15 | game logic | 976172 | 974594 | -0.16% | 1288941 | 1284261 | -0.36% | yes |
| x16 | game logic | 974594 | 974460 | -0.01% | 1284261 | 1270419 | -1.08% | yes |
| x17 | game logic | 974460 | 973944 | -0.05% | 1270419 | 1270394 | -0.00% | yes |
| x18 | game logic | 973944 | 969989 | -0.41% | 1270394 | 1261270 | -0.72% | yes |
| x19 | game logic | 969989 | 966210 | -0.39% | 1261270 | 1261241 | -0.00% | yes |
| x20 | heights in halves | 966210 | 965571 | -0.07% | 1261241 | 1256796 | -0.35% | yes |
| x21 | mover's path, friction | 965571 | 965044 | -0.05% | 1256796 | 1243494 | -1.06% | yes |
| x22 | message letters as a list | 965044 | 965045 | +0.00% | 1243494 | 1252278 | +0.71% | no |
| x23 | clear cells: no line near | 965044 | 962844 | -0.23% | 1243494 | 1230577 | -1.04% | yes |
| x24 | sprite texture place | 962844 | 961663 | -0.12% | 1230577 | 1239101 | +0.69% | yes |
| x25 | selective hand-over | 961663 | 962532 | +0.09% | 1239101 | 1243189 | +0.33% | no |
| x26 | 512 corner angles | 961663 | 962170 | +0.05% | 1239101 | 1234753 | -0.35% | no |
| x27 | columns in pairs | 961663 | 959485 | -0.23% | 1239101 | 1226334 | -1.03% | yes |
| x28 | item heights | 959485 | 958982 | -0.05% | 1226334 | 1234745 | +0.69% | yes |
| x29 | status bar | 958982 | 959480 | +0.05% | 1234745 | 1239090 | +0.35% | yes |
| x30 | FixedDiv in assembly | 959480 | 956163 | -0.35% | 1239090 | 1226256 | -1.04% | yes |
| x31 | no repeated box test | 956163 | 955145 | -0.11% | 1226256 | 1221989 | -0.35% | yes |
| x32 | sector blocks direct | 955145 | 955146 | +0.00% | 1221989 | 1213585 | -0.69% | yes |
| x33 | 64-unit start cells | 955146 | 954647 | -0.05% | 1213585 | 1217776 | +0.35% | yes |
| x34 | line sides by word | 954647 | 953621 | -0.11% | 1217776 | 1213593 | -0.34% | yes |
| x35 | half pointers in SetMobjState | 953621 | 954135 | +0.05% | 1213593 | 1205313 | -0.68% | yes |
| x36 | short traces via nearline | 954135 | 953110 | -0.11% | 1205313 | 1209392 | +0.34% | yes |
| x37 | blocked move split out | 953110 | 952492 | -0.06% | 1209392 | 1205347 | -0.33% | yes |
| x38 | sa1_xymove | 952492 | 951998 | -0.05% | 1205347 | 1205295 | -0.00% | yes |
| x39 | 16-bit state | 951998 | 952482 | +0.05% | 1205295 | 1213555 | +0.69% | yes |
| x40 | sa1_fullblock | 952482 | 952477 | -0.00% | 1213555 | 1217738 | +0.34% | yes |
| x41 | CalcHeight rework | 952477 | 952482 | +0.00% | 1217738 | 1209501 | -0.68% | no |
| x42 | square = FixedMul | 952477 | 952485 | +0.00% | 1217738 | 1209445 | -0.68% | yes |
| x43 | A_Chase 16-bit turn | 952485 | 952482 | -0.00% | 1209445 | 1213563 | +0.34% | no |
| x44 | window switches inline | 952485 | 949344 | -0.33% | 1209445 | 1201177 | -0.68% | yes |
| x45 | texture copy set-up | 949344 | 948215 | -0.12% | 1201177 | 1193086 | -0.67% | yes |
| x46 | ROWAT keeps the row | 948215 | 946711 | -0.16% | 1193086 | 1205227 | +1.02% | yes |
| x47 | sleeper table | 946711 | 946236 | -0.05% | 1205227 | 1205220 | -0.00% | yes |
| x48 | sector and group in the table | 946236 | 945229 | -0.11% | 1205220 | 1197011 | -0.68% | yes |
| x49 | sector box cache | 945229 | 945729 | +0.05% | 1197011 | 1197048 | +0.00% | yes |
| x50 | box only when needed | 945729 | 946228 | +0.05% | 1197048 | 1197091 | +0.00% | no |
| x51 | one visit per trace block | 945729 | 945733 | +0.00% | 1197048 | 1197061 | +0.00% | yes |
| x52 | status widgets in assembly | 945733 | 944725 | -0.11% | 1197061 | 1201070 | +0.33% | yes |
| x53 | line flags if changed | 944725 | 942629 | -0.22% | 1201070 | 1201018 | -0.00% | yes |
| x54 | 256 block buckets | 942629 | 942131 | -0.05% | 1201018 | 1188906 | -1.01% | yes |
| x55 | sleepers' turn | 942131 | 942137 | +0.00% | 1188906 | 1188992 | +0.01% | yes |
| x56 | block loop, clamping | 942137 | 941666 | -0.05% | 1188992 | 1181022 | -0.67% | yes |
| x57 | sight: crossing first | 941666 | 940045 | -0.17% | 1181022 | 1177081 | -0.33% | yes |
| x58 | sight: box rejection | 940045 | 940038 | -0.00% | 1177081 | 1177074 | -0.00% | no |
| x59 | texel runs | 940045 | 933363 | -0.71% | 1177081 | 1165491 | -0.98% | yes |
| x60 | low strip walls | 933363 | 930228 | -0.34% | 1165491 | 1165397 | -0.01% | yes |
| x61 | low strip floors | 930228 | 923681 | -0.70% | 1165397 | 1161532 | -0.33% | yes |
| x62 | clips filled at the end | 923681 | 923657 | -0.00% | 1161532 | 1161483 | -0.00% | yes |
| x63 | traces end at solid walls | 923657 | 917908 | -0.62% | 1161483 | 1153862 | -0.66% | yes |
| x64 | sight: axis-aligned lines | 917908 | 915929 | -0.22% | 1153862 | 1153718 | -0.01% | yes |
| x65 | fast clear for effects | 915929 | 915470 | -0.05% | 1153718 | 1149960 | -0.33% | yes |
| x66 | 16-bit boolean | 915470 | 915018 | -0.05% | 1149960 | 1135334 | -1.27% | yes |
| x67 | 16-bit enums: demo1's logic differed | 915018 | 918596 | +0.39% | 1135334 | 1056313 | -6.96% | no |
| x69 | static locals in P_PathTraverse | 915018 | 915034 | +0.00% | 1135334 | 1150016 | +1.29% | yes |
| x70 | A_Chase in assembly | 915034 | 913056 | -0.22% | 1150016 | 1131585 | -1.60% | yes |
| x71 | state changes in assembly | 913056 | 911669 | -0.15% | 1131585 | 1128029 | -0.31% | yes |
| x72 | sleepers' sight in assembly | 911669 | 911240 | -0.05% | 1128029 | 1131592 | +0.32% | yes |
| x73b | P_CheckSight in assembly | 911240 | 910198 | -0.11% | 1131592 | 1124340 | -0.64% | yes |
| x74 | call edge for A_Chase (safety) | 910198 | 910198 | -0.00% | 1124340 | 1124340 | -0.00% | yes |
| x75 | trace crossings in assembly | 910198 | 907771 | -0.27% | 1124340 | 1124273 | -0.01% | yes |
| x76 | trace block step in assembly | 907771 | 907761 | -0.00% | 1124273 | 1117213 | -0.63% | yes |
| x77 | effects in assembly | 907761 | 907332 | -0.05% | 1117213 | 1113675 | -0.32% | yes |
| x78 | view height in assembly | 907332 | 907321 | -0.00% | 1113675 | 1110209 | -0.31% | yes |
| x79 | PIT_CheckLine in assembly | 907321 | 905383 | -0.21% | 1110209 | 1106705 | -0.32% | yes |
| x80 | distance rejection | 905383 | 905969 | +0.06% | 1106705 | 1106693 | -0.00% | no |
| x81 | unrolled sa1_zero | 905383 | 905372 | -0.00% | 1106705 | 1110127 | +0.31% | yes |
| x82 | ordinary touches in assembly | 905372 | 905395 | +0.00% | 1110127 | 1103237 | -0.62% | yes |
| x83 | player's movement in assembly | 905395 | 904954 | -0.05% | 1103237 | 1099749 | -0.32% | yes |
| x84 | weapon's tic: frames overlapped, attract froze | 904954 | 904939 | -0.00% | 1099749 | 2854227 | +159.53% | no |
| x84b | the same with separated frames | 904954 | 904516 | -0.05% | 1099749 | 1103152 | +0.31% | yes |
| x85 | status bar face, short path | 904516 | 904937 | +0.05% | 1103152 | 1106608 | +0.31% | yes |
| x86 | nearest intercept in assembly | 904937 | 904934 | -0.00% | 1106608 | 1110070 | +0.31% | yes |
| x87 | resting things in assembly | 904934 | 903922 | -0.11% | 1110070 | 1116984 | +0.62% | yes |
| x88 | no bar redraw on a palette flash | 903922 | 873418 | -3.37% | 1116984 | 1027119 | -8.05% | yes |
| x89 | BACKLOG and BEHIND 45 | 873418 | 871817 | -0.18% | 1027119 | 1021489 | -0.55% | yes |
| x90 | 60/60 | 871817 | 874951 | +0.36% | 1021489 | 1018837 | -0.26% | no |
| x91 | 45/80 | 871817 | 874567 | +0.32% | 1021489 | 1021526 | +0.00% | no |
| x92 | noise flood as a worklist | 871817 | 870440 | -0.16% | 1021489 | 1015643 | -0.57% | yes |
| x93 | free block search in assembly | 870440 | 870441 | +0.00% | 1015643 | 1018555 | +0.29% | yes |
| x94 | list of dirty status widgets | 870441 | 870860 | +0.05% | 1018555 | 1015646 | -0.29% | yes |
| x95 | texel runs on the SNES CPU | 870860 | 864233 | -0.76% | 1015646 | 995927 | -1.94% | yes |
| x96 | bar background restored by words | 864233 | 864232 | -0.00% | 995927 | 995968 | +0.00% | no |
| x97 | 60/60 again | 864233 | 868161 | +0.45% | 995927 | 996172 | +0.02% | no |
| x98 | SNES QUICK 11 | 864233 | 865565 | +0.15% | 995927 | 998717 | +0.28% | no |
| x99 | weapon hides, posts walked | 864233 | 866159 | +0.22% | 995927 | 1004551 | +0.87% | no |
| x99b | the same with a ROM table: 16 of 867 pictures differed | 864233 | 857866 | -0.74% | 995927 | 996079 | +0.02% | no |
| x100 | sprite loop with a 16-bit index | 864233 | 863699 | -0.06% | 995927 | 1001519 | +0.56% | yes |
| x101 | column to column directly | 863699 | 859976 | -0.43% | 1001519 | 998733 | -0.28% | yes |
| x102 | step words | 859976 | 859982 | +0.00% | 998733 | 998781 | +0.00% | no |
| x103 | repeating textures in the quick loops | 859976 | 859069 | -0.11% | 998733 | 996197 | -0.25% | yes |
| x104 | own DMA channel | 859069 | 857788 | -0.15% | 996197 | 993466 | -0.27% | yes |
| x105 | spectre's odd pixels unrolled | 857788 | 857776 | -0.00% | 993466 | 993463 | -0.00% | no |
| x106 | 60/45 | 857788 | 861323 | +0.41% | 993466 | 988220 | -0.53% | no |
| x106b | 70/45 | 857788 | 864751 | +0.81% | 993466 | 991062 | -0.24% | no |
| x106c | 53/45 | 857788 | 859948 | +0.25% | 993466 | 993605 | +0.01% | no |
| x107 | walls' runs shortened behind the weapon | 857788 | 861848 | +0.47% | 993466 | 999242 | +0.58% | no |
| x108 | SNES quick set-up | 857788 | 857425 | -0.04% | 993466 | 993483 | +0.00% | yes |
| x109 | weapon: only the needed fields | 857425 | 857423 | -0.00% | 993483 | 993483 | -0.00% | no |
| x110 | blocks of moving sectors settled first | 857425 | 856617 | -0.09% | 993483 | 996256 | +0.28% | no |
| x111 | leaf lookup without a page switch | 857425 | 857425 | -0.00% | 993483 | 993469 | -0.00% | yes |
| x112 | light table lookup | 857425 | 854887 | -0.30% | 993469 | 990704 | -0.28% | yes |
| x113 | sprite scale kept in the multiplier, below half size (step) | 854887 | 855276 | +0.05% | 990704 | 990666 | -0.00% | yes |
| x113b | also to life size | 855276 | 854354 | -0.11% | 990666 | 990672 | +0.00% | yes |
| x114 | tile converter by exchanges | 854354 | 851472 | -0.34% | 990672 | 985200 | -0.55% | yes |
| x115 | picture blitters in runs | 851472 | 850595 | -0.10% | 985200 | 977119 | -0.82% | yes |
| x116 | step words in DMA registers | 850595 | 849443 | -0.14% | 977119 | 977181 | +0.01% | yes |
| x117 | SNES columns prepared by the SA-1, 128 entries | 849443 | 894777 | +5.34% | 977181 | 1047749 | +7.22% | no |
| x117b | two lists of 256 | 849443 | 871558 | +2.60% | 977181 | 1003083 | +2.65% | no |
| x117c | 65/60 | 849443 | 871798 | +2.63% | 977181 | 997994 | +2.13% | no |
| x117d | 90/80 | 849443 | 883026 | +3.95% | 977181 | 1015593 | +3.93% | no |
| x117e | 90/80/14 | 849443 | 883126 | +3.97% | 977181 | 1021500 | +4.54% | no |
| x117f | prepared from a backlog of 20 on | 849443 | 868893 | +2.29% | 977181 | 1000055 | +2.34% | no |
| x117g | from 32 on, 60/45 | 849443 | 868143 | +2.20% | 977181 | 1000442 | +2.38% | no |
| x118 | backlog by the tics run | 849443 | 849858 | +0.05% | 977181 | 977515 | +0.03% | no |
| x119 | tile cache hash, 2048 slots | 849443 | 848571 | -0.10% | 977181 | 971842 | -0.55% | yes |
| x120 | shorter second texel copy | 848571 | 845720 | -0.34% | 971842 | 971964 | +0.01% | yes |
| x121 | a column's values loaded once | 845720 | 844132 | -0.19% | 971964 | 969410 | -0.26% | yes |
| x122 | steps by parity, stack once | 844132 | 843777 | -0.04% | 969410 | 966800 | -0.27% | yes |
| x123 | queue looked at in place | 843777 | 842526 | -0.15% | 966800 | 966819 | +0.00% | yes |
| x124 | shorter idle pause | 842526 | 843819 | +0.15% | 966819 | 966812 | -0.00% | no |
| t1 | SNES QUICK 11/20 | 842526 | 843023 | +0.06% | 966819 | 964198 | -0.27% | no |
| t2 | SNES QUICK 12, BACKLOG and BEHIND 52 | 842526 | 841842 | -0.08% | 966819 | 964356 | -0.25% | yes |
| x125 | thinker loop's dispatch | 841842 | 842615 | +0.09% | 964356 | 969660 | +0.55% | yes |
| x126 | shorter HDMA tables | 842615 | 838074 | -0.54% | 969660 | 961803 | -0.81% | yes |
| x127 | data bank 0 in the column loop | 838074 | 836871 | -0.14% | 961803 | 956687 | -0.53% | yes |
| x128 | the SA-1's own column set-up | 836871 | 836866 | -0.00% | 956687 | 951520 | -0.54% | yes |
| x129 | list counters in the direct page | 836866 | 833565 | -0.39% | 951520 | 954103 | +0.27% | yes |
| x130 | start of each line | 833565 | 832802 | -0.09% | 954103 | 954098 | -0.00% | yes |
| x131 | slope division without the check where it cannot matter | 832802 | 830666 | -0.26% | 954098 | 951506 | -0.27% | yes |
| x132 | walk back through the drawsegs | 830666 | 830674 | +0.00% | 951506 | 951516 | +0.00% | yes |
| x133 | quarter heights by the multiplier | 830674 | 829427 | -0.15% | 951516 | 951487 | -0.00% | yes |
| x134 | segs' shared corners compared once | 829427 | 829422 | -0.00% | 951487 | 948957 | -0.27% | yes |
| x135 | list's wrap checked every 8th column | 829422 | 829434 | +0.00% | 948957 | 949002 | +0.00% | yes |
| x136 | sprite clip rows read as bytes | 829434 | 827831 | -0.19% | 949002 | 948976 | -0.00% | yes |

Without numbers: x68 and an earlier try built the engine or its hot files with -O2, which does not fit the ROM's code banks;
x73 is x73b with a bug that crashed.

# Every attempt with 54 columns

For 20 fps, from x136 on. Frame rates are the attract demo's, frames 2100 to 5100 (999 views are 20.01 fps); one view more or less
is 0.02 fps, and any change moves the result by a few views.

First the limits, with throwaway ROMs of 108 columns: 11.27 fps as it was; without sprites 15.42; without monsters' and things' logic
18.24; without pixels 18.33; without pixels and sprites 22.87. With 54 columns and no pixels: 23.50.

| | what | before | after | kept |
|---|---|---|---|---|
| y1 | 54 columns, walls, sprites and clipping for 54 | 11.52 | 18.61 | yes |
| | backlog that adapts | 18.61 | 18.53 to 18.59 | no |
| | WALLMIN and POSTMIN, thresholds in segs.S | 18.61 | no gain | no |
| y2 | shot traces look at one block after the other | 18.61 | 18.83 | yes |
| | walls hidden according to a table of what sees what | | only counted: 5 of 30 box checks, no walls | no |
| | flat-coloured walls far away, from 384 units on | 18.83 | 19.01 | no, not needed |
| y3 | columns of 144 bytes in a row, upload by columns | 18.83 | 19.37 | yes |
| | exact drawing of runs that go around a texture more than once | 19.37 | 19.35 | yes, a bug |
| | limits: no Spectre shading 19.53, no status bar 19.95, neither 20.15 | 19.35 | | |
| y4 | status bar by a second thread on the SNES's CPU, from ROM | 19.35 | 19.37 | yes |
| y4 | that thread in work RAM | 19.37 | 19.77 | yes |
| y5 | the interrupt in work RAM | 19.77 | 19.99 | yes |
| y6 | a turned copy of the texture for runs that go around it | 19.99 | 19.99 | yes, with BEHIND |
| y6 | BEHIND 75 to 110 instead of 52 | 19.99 | 20.03 | yes, 90 |
| | BACKLOG 44 to 70, WALLMIN 9, BARCREDIT 0, 8, 12, 20, 24, 32, 48, 64 | | equal or slower | no |
| y7 | the interrupt looks at the beam before each tile | 20.03 | 20.03 | yes, a bug |

y6 passed build/finish.sh but had wrong tiles in the status bar: the upload ran into the picture now and then. finish.sh does not look
at the bar; `test/barchk.sh` does since y7.

Not needed and not built: a Spectre without its shimmer, no small distant items.

## After y7, for a margin

| | what | before | after | kept |
|---|---|---|---|---|
| z1 | column loops in bank $7E, 24 light tables in low WRAM instead | 20.01 | 20.25 | yes |
| | QUICK 7, 8, 9, 10; QUICKALL 24 | 20.27 | 20.23 to 20.25 | no |
| | light tables 4 to 27 or 8 to 31 there instead of 0 to 23 | 20.25 | 20.21, 20.09 | no |
| | limits: no status bar 20.43, no Spectre shading 20.45, no pixels on the SNES's CPU 22.28 | 20.27 | | |
| | limit: all texels from BW-RAM instead of ROM; only 24 KB are free | 20.25 | 20.47 | no |

The same sources give 1011 or 1012 views, depending on whether test/fps.sh or build/lim.sh counts them. Codex was asked for ideas (build/codex-a.txt): none it could
support above 1%. Not tried from it: side and texture data decoded when a level is loaded (its estimate: 0.4%).

## z2: Gemini Neon's ideas

Asked with `agy --model gemini-4-neon-xhigh --mode plan --sandbox` on a copy of the sources (build/neon-q.txt, build/neon-a.txt). Its counts were
guesses; build/ncount.sh has the real ones. Views of the attract demo, by build/lim.sh (z1: 1012):

| | what | before | after | kept |
|---|---|---|---|---|
| z2 | a hidden seg is left before it is copied (sa1_lines) | 1012 | 1015 | yes |
| z2 | a monster that clearly faces the player: no R_PointToAngle3 (think.S, .Lfront) | 1012 | 1015 | yes |
| z2 | no more sprites are looked for once there are 8 (sa1_addsprites) | | 1033 with both above | yes |
| | how far to a side each sprite reaches instead of 128 for all, and the farthest depth, before sa1_rotate | 1033 | 1034 | no, noise |
| | box checks end once column 0 says that all 54 are solid | 1012 | 1012 | no |
| | not built: three planes before the box checks: 6.5 of 26 boxes a view are outside, not 15 of 30 | | | |
| | not built: a wheel for sleepers: the scan is 5,543 cycles a view, but 18 are due in each | | | |
| | not built: lists of lines for P_CheckPosition: its lines are about 3,000 cycles a view, not 10,000 | | | |
| | not built: wall textures in bank $7F; the limit above, all texels out of ROM, was 1% | | | |

tools/frames.py took P_CheckPosition's table of the words 1 to 128 for a `jsr $4000`; it knows that table now.

## z3: walls close by

Both on both CPUs: .Lnear and .Laround in sa1/segs.S, close and runsaround in snes/main.s. -DNOCLOSE and -DNOAROUND (in EXTRA, and with -D in
CADEF for the SNES's) leave them out. build/closevar.sh measures them, build/closemodel.py checks their arithmetic against the plain rule.

| | what | attract, views | demo1 / demo2 / demo3, cycles a view | kept |
|---|---|---|---|---|
| z2 | | 1033 | 473,588 / 514,724 / 611,215 | |
| z3 | a step below 86, 6 pixels a texel or more: 1.0 column a view on the SA-1, 1.3 on the SNES | 1037 | 473,084 / 513,529 / 608,706 | yes |
| z3 | runs that go around the texture once, as runs: 0.85 a view on the SNES | 1038 with the above, 1032 alone | 472,592 / 512,951 / 607,866 with the above | yes, for the demos |

The attract demo cannot tell the second one from noise; the demos, where the work is the same whatever the speed, gain in all three.
The ROM as built for good showed 1037 views, 20.77 fps.
