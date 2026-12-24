"""T31 - Flurry of Blows is two blows at every level, and Open Palm is one. Both
step up a damage tier at level 30.

Each trial fights floor 2's bugbear from one savestate and one battle seed, so
every cast in it rolls the same d16. AGL 70 clamps levels 29, 30, and 57 all to
attack level 99, so the only difference between the casts is the tier,
player_dmg[B_TIER][98] = 732 against player_dmg[A_TIER][98] = 941 (src/tables.c).
Flurry at level 57 has to print the same line as at level 30: more blows or a
higher tier there would let it fell the dragon in one turn.

Each line is checked against the exact values calc_damage()'s roll modifiers
allow (damage_roll_modifier, data/bank05.c), not a range.
"""
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "playtest"))
from lotd import *
from helpers import *
from starts import start_on

chk = Checker("t31_flurry")
MONK, OPEN_PALM, FLURRY = 2, 1, 3    # monk1 and monk3, src/player.data.c
PRE, POST = SYM["battle_pre_message"], SYM["battle_post_message"]
SEED = SYM["__rand_seed"]
MON0 = SYM["encounter"] + 1
M_MAX_HP, M_HP, M_TARGET_HP, M_PARAMETER = 12, 14, 16, 58
M_IMMUNE, M_RESIST, M_VULN = 30, 31, 32
MODIFIERS = (12, 13, 13, 14, 14, 15, 15, 16, 16, 17, 17, 18, 18, 19, 19, 20)
HIGH_AGL = 70                        # 29 + 70, 30 + 70, and 57 + 70 all clamp to 99
BLOW_B, BLOW_A = 732, 941            # player_dmg[B_TIER][98], player_dmg[A_TIER][98]
SEEDS = [0x1D3B + 0x2F11 * k & 0xFFFF for k in range(8)]


def lines(base):
    """Every damage line a base damage can print, mapped to its modifier."""
    return {base * m // 16: m for m in MODIFIERS}


def set_up(g, level):
    """The level under test at attack level 99, full bars, and a bugbear that
    can't die, resist, or roar the monk into shivering instead of attacking."""
    g.wr8(PL + POFF["level"], level)
    g.wr8(PL + POFF["agl_base"], HIGH_AGL)
    g.wr8(PL + POFF["agl"], HIGH_AGL)
    for off in ("hp", "max_hp", "sp", "max_sp"):
        g.wr16(PL + POFF[off], 200)
    for off in (M_MAX_HP, M_HP, M_TARGET_HP):
        g.wr16(MON0 + off, 60000)
    for off in (M_IMMUNE, M_RESIST, M_VULN, M_PARAMETER):
        g.wr8(MON0 + off, 0)


def ability_damage(g, row, words):
    """Cast the ability at `row` and read its damage, or None when it misses.
    `words` are tokens of the ability's own lines, so a monster's line can't
    be read in its place."""
    g.wr8(PRE, 0)
    g.wr8(POST, 0)
    if not cast(g, row):
        return None
    done = lambda: any(w in cstr(g, PRE) for w in words) and any(
        w in cstr(g, POST) for w in ("damage", "miss"))
    if not g.wait_for(done, 600):
        return None
    for tok in cstr(g, POST).replace("!", " ").split():
        if tok.isdigit():
            return int(tok)
    return None


g, _ = start_on(2, class_id=MONK, level=57, abilities=0x3F, tag="t31_flurry")
# NPC_1, the bugbear elite, stands at (3,5) (src/floor2.c).
g.teleport(3, 6, "UP"); g.tick(4)
g.interact()
chk("T31 the monk reaches the bugbear fight", g.wait_for(lambda: at_menu(g), 1800),
    f"gs={g.gs()}")
save_checkpoint(g, "t31_menu.state")



def same_roll(row, words, levels):
    """One tuple per seed: the seed, then the ability's damage at each level."""
    trials = []
    for seed in SEEDS:
        load_checkpoint(g, "t31_menu.state")
        g.wr16(SEED, seed)
        save_checkpoint(g, "t31_trial.state")
        damage = []
        for level in levels:
            load_checkpoint(g, "t31_trial.state")
            set_up(g, level)
            damage.append(ability_damage(g, row, words))
        trials.append((seed, *damage))
    return trials


flurries = same_roll(FLURRY, ("flurry",), (29, 30, 57))
palms = same_roll(OPEN_PALM, ("palm", "trip"), (29, 30))
g.close()

print("(seed, Flurry at 29, at 30, at 57):", flurries)
landed = [t for t in flurries if None not in t]
two_b, two_a = lines(BLOW_B * 2), lines(BLOW_A * 2)
chk("T31 most Flurry trials land every cast", len(landed) >= 6, f"{len(landed)}/{len(flurries)}")
chk("T31 Flurry at level 29 is two B tier blows: 2 x 732 x modifier / 16",
    landed and all(b in two_b for _, b, _, _ in landed), str(landed))
chk("T31 Flurry at level 30 is two A tier blows: 2 x 941 x modifier / 16, same modifier",
    landed and all(a in two_a and two_a[a] == two_b.get(b) for _, b, a, _ in landed), str(landed))
chk("T31 Flurry at level 57 deals what it deals at level 30",
    landed and all(late == a for _, _, a, late in landed), str(landed))

print("(seed, Open Palm at 29, at 30):", palms)
palm_landed = [t for t in palms if None not in t]
one_b, one_a = lines(BLOW_B), lines(BLOW_A)
chk("T31 most Open Palm trials land both casts", len(palm_landed) >= 6, f"{len(palm_landed)}/{len(palms)}")
chk("T31 Open Palm at level 29 is a B tier blow: 732 x modifier / 16",
    palm_landed and all(b in one_b for _, b, _ in palm_landed), str(palm_landed))
chk("T31 Open Palm at level 30 is an A tier blow: 941 x modifier / 16, same modifier",
    palm_landed and all(a in one_a and one_a[a] == one_b.get(b) for _, b, a in palm_landed), str(palm_landed))
chk.summary()
