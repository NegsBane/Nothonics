"""A dozen people put together from the finished parts, as a judge of how they fit: bl.sh People_show.py out.png [name …] [close=1] [turns=] [pose=]"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleShots import *
M = lambda h, *p: '+'.join([h, 'BodyM_1', *p]); F = lambda h, *p: '+'.join([h, 'BodyF_1', *p])
_red, _wine, _blue, _green, _brown, _cream, _dark = (.42, .05, .04), (.22, .02, .05), (.05, .10, .30), (.08, .20, .09), (.20, .12, .07), (.62, .54, .40), (.05, .05, .06)
# name: (parts, colors of the slots)
CAST = {
 'knight': (M('HeadM_2+EarsRound_1+HairShort_2+BeardSmall_1', 'ArmorM_1+TrousersM_1+Greaves_1+Cuisses_1+Poleyns_1+Sabatons_1+Gauntlets_1-GlovesFist'), dict(main=_blue, trim=(.7, .5, .2), hair=(.09, .05, .03), legs=_dark)),
 'mage': (M('HeadM_5+EarsRound_2+BeardFull_2+WizardHat_1', 'RobeM_1+TrousersM_1+Slippers_1+HandsOpenM_1+BeltBottles_1'), dict(main=(.10, .08, .28), trim=(.7, .5, .2), hat=(.10, .08, .28), hatTrim=(.7, .5, .2), hair=(.6, .6, .6), eyes=(.3, .5, .7))),
 'ranger': (F('HeadElfF_1+EarsPointed_1+HairBraids_1', 'TunicF_1+TrousersF_2+Boots_2+Bracers_1+HandsOpenF_1+Clasp_3'), dict(main=_green, trim=_cream, hair=(.55, .36, .14), legs=_brown, eyes=(.2, .5, .2))),
 'smith': (M('HeadDwarfM_1+EarsRound_3+HairMohawk_1+BeardBraided_1', 'ApronM_1+TrousersM_2+Boots_3+HandsFistM_1+Pouches_1'), dict(main=_brown, trim=_dark, hair=(.35, .09, .02), legs=_dark, skin=(.62, .36, .25))),
 'orc': (M('HeadOrcM_1+EarsPointed_2+HairPonytail_2', 'FursM_1+TrousersM_3+Boots_4+HandsFistM_1+ShoulderPlates_2+Bracers_2'), dict(skin=(.22, .30, .13), hair=(.02, .02, .02), main=_brown, legs=_dark, eyes=(.6, .25, .02))),
 'goblin': (M('HeadGoblin_1+EarsLong_1', 'VestM_1+TrousersM_1+Sandals_1+HandsOpenM_1+Pouches_2'), dict(skin=(.30, .38, .12), main=_red, trim=_cream, legs=_brown, eyes=(.8, .6, .05))),
 'skeleton': (M('HeadSkull_1+Hood_1', 'ShroudM_1+TrousersM_3+Boots_2+Gloves_1-GlovesOpen'), dict(main=_dark, trim=_wine, hat=_dark, legs=_dark)),
 'noblewoman': (F('HeadF_1+EarsRound_1+HairBun_1+Circlet_1', 'DressF_1+TrousersF_1+Slippers_2+HandsOpenF_1+Jewelry_3'), dict(main=_wine, trim=(.75, .55, .25), hair=(.10, .04, .02), eyes=(.25, .35, .2))),
 'peasant': (M('HeadM_7+EarsRound_2+HairShort_1+Straw_1', 'TunicM_3+TrousersM_2+Boots_1+HandsOpenM_1+Backpack_3'), dict(main=_cream, trim=_brown, hair=(.25, .15, .07), legs=_brown, skin=(.72, .44, .30))),
 'monk': (M('HeadM_4+EarsRound_1', 'RobeM_2+TrousersM_1+Sandals_2+HandsOpenM_1'), dict(main=(.60, .24, .05), trim=_wine, belt=_wine, skin=(.40, .22, .13))),
 'dragonfolk': (M('HeadDragonfolk_1', 'ArmorM_3+TrousersM_1+Boots_3+HandsFistM_1+Tail_1+Bracers_3'), dict(skin=(.42, .10, .06), tail=(.42, .10, .06), main=_wine, legs=_dark, horn=(.25, .2, .15), eyes=(.9, .6, .05))),
 'mummy': (M('HeadWraps_1', 'ShroudM_2+TrousersM_3+Boots_4+HandsOpenM_1'), dict(main=(.52, .45, .32), trim=(.45, .38, .26), legs=(.42, .36, .26), skin=(.40, .33, .24)))}
if __name__ == '__main__':
    opt = dict(a.split('=') for a in ARGS[1:] if '=' in a); names = [a for a in ARGS[1:] if '=' not in a] or list(CAST); close = 'close' in opt; px = (460, 520) if close else (330, 640)
    for n in names: # what is not there yet is left out
        parts = CAST[n][0].split('+'); there = [p for p in parts if os.path.exists(os.path.join(ASSETS, 'Models', 'People', p.split('-')[0] + '.glb'))]; CAST[n] = ('+'.join(there), CAST[n][1]); len(there) < len(parts) and print('missing for', n, set(parts) - set(there))
    t = tiles([CAST[n][0] for n in names], px, [float(x) for x in opt.get('turns', '158').split(',')], opt.get('pose', 'rest').split(','), (1.46, 1.92) if close else (0, 2.0), samples=20, tints=[CAST[n][1] for n in names]); sheet(t, px, min(len(t), int(opt.get('cols', 6))), ARGS[0])
