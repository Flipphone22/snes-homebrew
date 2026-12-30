"""Use the game's unused legacy SFX-directory area for the echo poller."""


def adapt(source):
    # Game effects share nonlooping source80 at0340, latched at KON. The old
    # LOADE handler is removed, leaving sources64..79 at0300..033F unused.
    assert source.count('EffectDirectory') == 1
    begin=source.index('GamePollEcho:\n')
    end=source.index('GameGainOnlyEnabled:\n',begin)
    auxiliary=source[begin:end]
    source=source[:begin]+source[end:]
    anchor='.ORG $FF00\n'
    assert source.count(anchor)==1
    return source.replace(anchor,'.ORG $0300\n.SECTION "GAME_AUX" FORCE\n'+auxiliary+'GameAuxEnd:\n.ENDS\n'+anchor,1)
