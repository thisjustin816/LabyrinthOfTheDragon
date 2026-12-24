"""T69 - the sounds of the map and the menus: signs and pages of text, things
that won't budge, keys out of chests, solved puzzles, the torch going out, the
screens that take START or B, each boss's roar, and the dragon's battle song. Each cue
is caught by a breakpoint on its function while the game is played to it.
The last checks cut one effect short with another, which must sound the way it
does by itself.
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "playtest"))
from pyboy import PyBoy
from lotd import *
from helpers import *
from starts import start_on

chk = Checker("t69_sound_cues")
SONG = STATIC["music.now"]
DRAGON_SONG = 4


def act(g, x, y, d, press="a", wait=12):
    """Stand on (x, y) facing `d`, press a button, and return the sounds that
    started, up to the frame the text box is still opening."""
    log = sounds_heard(g)
    if (x, y, d) != (None, None, None):
        g.teleport(x, y, d)
        g.tick(5)
    mark = len(log)
    g.press(press, wait=wait)
    return [name for _, name in log[mark:]]


def cue(label, heard, want):
    chk(f"T69 {label}", heard == want, f"heard={heard} want={want}")


def close(g):
    log = sounds_heard(g)
    mark = len(log)
    g.close_textboxes()
    return [name for _, name in log[mark:]]


# -- Menus -------------------------------------------------------------------
g = Game(tag="t69a")
g.wait_for(lambda: g.rd8(SONG) == 1, 900)
g.tick(200)
cue("START on the title", act(g, None, None, None, "start"), ["sfx_hero_selected", "sfx_battle_success"])   # one plays the other
g.boot_to_save_select()
g.save_select_pick(0)
cue("B on hero select", act(g, None, None, None, "b"), ["sfx_menu_move"])
g.close()

# -- Signs, text, chests, locks and the torch ---------------------------------
g, _ = start_on(2, tag="t69b", keys=0)
cue("a sign opens", act(g, 10, 20, "UP"), ["sfx_text"])
pages = close(g)
chk("T69 every page and the end of a sign tick", pages and set(pages) == {"sfx_text"}, pages)
cue("a door that needs a key", act(g, 3, 11, "UP"), ["sfx_locked"])
close(g)
cue("a lever by itself", act(g, 10, 22, "UP"), ["sfx_door_unlock"])
g.wr8(PL + POFF["has_torch"], 1)
g.wr8(PL + POFF["torch_color"], 1)
g.wr8(PL + POFF["torch_gauge"], 1)
g.teleport(10, 20, "DOWN")
g.tick(5)
mark = len(sounds_heard(g))
assert any(g.step(d) for d in ("DOWN", "LEFT", "RIGHT"))
cue("the torch goes out", [n for _, n in sounds_heard(g)[mark:] if n != "sfx_wall_hit"], ["sfx_torch_out"])
g.close()

g, _ = start_on(5, tag="t69c", keys=0)
cue("a chest with a key", act(g, 6, 17, "UP"), ["sfx_open_chest", "sfx_found"])
g.close()

g, _ = start_on(7, tag="t69d", keys=0)
cue("a stuck lever", act(g, 7, 29, "UP"), ["sfx_locked"])
g.close()

# -- Puzzles -----------------------------------------------------------------
g, _ = start_on(4, tag="t69e")
cue("floor 4's first lever", act(g, 10, 17, "UP"), ["sfx_door_unlock"])
cue("floor 4's levers solved", act(g, 18, 17, "RIGHT"), ["sfx_solved", "sfx_big_door_open"])
g.close()

g, _ = start_on(3, tag="t69f")
heard = [act(g, x, y, "UP") for x, y in ((3, 26), (9, 26), (22, 3), (28, 3))]
cue("floor 3's flames", heard, [["sfx_light_fire"]] * 3 + [["sfx_solved", "sfx_big_door_open"]])
g.close()

g, _ = start_on(2, tag="t69j")
reenter_floor(g, 2, 2, 7, map_id=1)
heard = [act(g, x, 7, "UP") for x in (2, 10)]
cue("floor 2's flames", heard, [["sfx_light_fire"], ["sfx_light_fire", "sfx_solved", "sfx_big_door_open"]])
g.close()

g, _ = start_on(5, tag="t69g")
PULLS = [(10, 13), (2, 4), (2, 4), (27, 21), (27, 21), (27, 21)]
heard = [act(g, x, y, "UP") for x, y in PULLS]
cue("floor 5's flames", heard, [["sfx_door_unlock"]] * 5 + [["sfx_solved", "sfx_big_door_open"]])
g.close()

# -- The bosses' roars --------------------------------------------------------
# (floor, map, the tile below its boss, roar)
BOSSES = [
    (1, 0, 12, 6, "goblin"),
    (2, 0, 10, 4, "owlbear"),
    (3, 0, 4, 15, "gcube"),
    (4, 0, 28, 22, "dbeast"),
    (5, 1, 3, 4, "dknight"),
    (6, 1, 3, 5, "mflayer"),
    (7, 0, 27, 8, "beholder"),
]
for floor, map_id, x, y, roar in BOSSES:
    g, _ = start_on(floor, tag=f"t69r{floor}")
    reenter_floor(g, floor, x, y, map_id=map_id)
    cue(f"floor {floor}'s boss roars", act(g, x, y, "UP"), [f"sfx_roar_{roar}"])
    g.close()

# -- The dragon --------------------------------------------------------------
g, _ = start_on(8, tag="t69h", level=60)
cue("the dragon roars", act(g, 8, 4, "UP"), ["sfx_title_fire"])
g.close_textboxes()
g.wait_for(lambda: g.gs() == GS["BATTLE"], 900)
chk("T69 the dragon's fight has its own song", g.rd8(SONG) == DRAGON_SONG, g.rd8(SONG))
g.close()


# -- One effect over another -------------------------------------------------
def bump_after(effect, gap, second="sfx_wall_hit"):
    """Loudness of channel 1, a frame at a time, from `second`, by default a
    bump into a wall, `gap` frames into `effect`, with the music off. The effects play in place of the menu's
    cursor sound."""
    g = Game(tag="t69k")
    g.pb.stop(False)
    g.pb = PyBoy(g.rom, window="null", cgb=True, sound_emulated=True, sound_volume=100)
    g.pb.set_emulation_speed(0)
    sram = bytearray(SRAM_BANK_SIZE)
    sram[0x1F00] = 0x5A
    g.set_sram(sram)
    assert g.boot_to_save_select()
    g.tick(120)

    def play(name, wait):
        to = SYM[name]
        for k, byte in enumerate((0xC3, to & 0xFF, to >> 8)):   # jp name
            g.pb.memory[30, SYM["sfx_menu_move"] + k] = byte
        g.press("down", hold=2, wait=wait)

    if effect:
        play(effect, gap - 2)
    play(second, 0)
    levels = []
    for _ in range(60):
        g.pb.memory[0xFF25] = 0x11
        g.pb.tick(1, False, True)
        levels.append(float(g.pb.sound.ndarray[:, 0].astype(float).std()))
    g.close()
    return levels


chk("T69 the bump and the text tick are heard",
    max(bump_after(None, 0)) > 1 and max(bump_after(None, 0, "sfx_text")) > 1)
for effect in ("sfx_level_up", "sfx_battle_death", "sfx_heal"):
    late = max(bump_after(effect, 12)[14:])
    chk(f"T69 a bump ends {effect}", late < 0.6, f"loudest after the bump {late:.1f}")
late = max(bump_after("sfx_level_up", 12, "sfx_text")[14:])
chk("T69 a text tick lets the level up fanfare play on", late > 1, f"loudest after the tick {late:.1f}")

chk.summary()
