"""Additional lossless anchors in otherwise unused sample-pointer slots."""
def accelerate(decoder):
    old=''' mov a, !HarnessPitchAnchors+y
 mov m4, a
 mov a, !HarnessPitchAnchors+1+y
 mov m4+1, a
'''
    assert decoder.count(old)==1
    decoder=decoder.replace(old,''' mov m6, #0
 mov a, !GameFastPitch
 beq GamePitchLower
 mov a, m6+1
 cmp a, #8
 bcc GamePitchLower
 setc
 sbc a, #8
 mov m6+1, a
 mov a, y
 lsr a
 mov y, a
 mov a, !MODULE+MOD_STABLE_L+16+y
 mov m4, a
 mov a, !MODULE+MOD_STABLE_H+16+y
 mov m4+1, a
 mov a, y
 asl a
 mov y, a
 mov m6, #4
 bra GamePitchAnchorReady
GamePitchLower:
'''+old+'''GamePitchAnchorReady:
''')
    needle=' adc m3+1, #0\n mov a, m6+1\n'
    assert decoder.count(needle)==1
    return decoder.replace(needle,''' adc m3+1, #0
 clrc
 adc m3, m6
 adc m3+1, #0
 mov a, m6+1
''')
