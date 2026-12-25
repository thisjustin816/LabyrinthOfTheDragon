"""T68 - the music (src/music.c): which song plays on each screen, a fight
putting the dungeon song back where it stopped, every sound effect sounding the
same over the music as without it and giving its channels back, SELECT in the
menu turning the music off and on, and the cartridge remembering that.

The effects are heard by sending sound on one channel at a time and comparing
its loudness frame by frame. Each is played by making the menu's cursor sound
jump to it.
"""
import os, re, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "playtest"))
from pyboy import PyBoy
from helpers import *
chk = Checker("t68_music")

NONE, TITLE, DUNGEON, BATTLE = range(4)
SETTING = 0x1F00
OFF_MARK = 0x5A
SFX_BANK = 30
MUSIC_BANK = 29
SONG_SIZE = 17
NR51 = 0xFF25
SOLO = {1: 0x11, 2: 0x22, 4: 0x88}
NOW = STATIC["music.now"]
# MusicPlace: the song, its row length, the updates left, then a pointer first
# in each channel's track.
LEAD_PLACE = NOW + 3 + 6


def song(g):
    return g.rd8(NOW)


class SoundGame(Game):
    """A game whose sound can be read. `music` False stores the off setting."""

    def __init__(self, tag, music=True, effect=None):
        sram = bytearray(SRAM_BANK_SIZE)
        if not music:
            sram[SETTING] = OFF_MARK
        super().__init__(tag=tag)
        self.pb.stop(False)
        self.pb = PyBoy(self.rom, window="null", cgb=True, sound_emulated=True, sound_volume=100)
        self.pb.set_emulation_speed(0)
        self.set_sram(sram)
        if effect and effect != "sfx_menu_move":
            at, to = SYM["sfx_menu_move"], SYM[effect]
            for k, byte in enumerate((0xC3, to & 0xFF, to >> 8)):   # jp effect
                self.pb.memory[SFX_BANK, at + k] = byte

    def levels(self, channel, frames):
        """Loudness of one channel on each of the next `frames` frames."""
        out = []
        for _ in range(frames):
            self.pb.memory[NR51] = SOLO[channel]
            self.pb.tick(1, False, True)
            out.append(float(self.pb.sound.ndarray[:, 0].astype(float).std()))
        return out


# -- Songs by screen ---------------------------------------------------------
g = Game(tag="t68a")
g.tick(60)
chk("T68 the studio card has no music", song(g) == NONE, song(g))
chk("T68 the title starts its song", g.wait_for(lambda: song(g) == TITLE, 900))
assert g.boot_to_save_select()
place = g.rd16(LEAD_PLACE)
g.press("b", wait=30)
chk("T68 the title song carries on from the file screen", g.gs() == GS["TITLE"] and song(g) == TITLE and g.rd16(LEAD_PLACE) >= place)
assert g.boot_to_save_select()
g.save_select_pick(0)
chk("T68 hero select keeps the title song", song(g) == TITLE)
assert g.hero_select_pick(0)
chk("T68 the map plays the dungeon song", song(g) == DUNGEON, song(g))

g.tick(1500)
before = []
g.pb.hook_register(MUSIC_BANK, SYM["music_pause"], lambda _: before.append(g.rd16(LEAD_PLACE)), None)
assert g.walk_until_battle()
chk("T68 a fight plays the battle song", song(g) == BATTLE, song(g))
g.tick(200)
outcome = resolve_battle(g)
chk("T68 the fight is won or fled", outcome in ("victory", "fled"), outcome)
g.wait_for(lambda: song(g) == DUNGEON, 600)
after = g.rd16(LEAD_PLACE)
lead = SYM["songs"] + DUNGEON * SONG_SIZE + 1 + 4      # past row_updates and channel 1
start = g.pb.memory[MUSIC_BANK, lead] | g.pb.memory[MUSIC_BANK, lead + 1] << 8
chk("T68 the dungeon song goes on from where the fight stopped it",
    len(before) == 1 and before[0] != start and 0 <= after - before[0] <= 4, f"start={start:x} before={before} after={after:x}")

# -- The setting -------------------------------------------------------------
g.wait_map_idle(900)
saves = g.sram()
g.press("start", wait=14)
g.press("select", wait=10)
chk("T68 SELECT in the menu says MUSIC OFF", find_text(g.pb.tilemap_window, "MUSIC OFF") is not None)
place = g.rd16(LEAD_PLACE)
g.tick(200)
chk("T68 music off stops the song", g.rd16(LEAD_PLACE) == place and g.rd8(0xFF1C) & 0x60 == 0)
chk("T68 the setting leaves the saves alone", g.sram() == saves)
g.press("b", wait=20)
g = g.power_cycle(tag="t68b")
g.tick(700)
chk("T68 the setting outlasts the power", g.get("music_enabled") == 0)
chk("T68 a title with music off starts no song", song(g) == TITLE and g.rd8(STATIC["music.playing"]) == 0)
assert g.boot_to_save_select()
g.save_select_pick(0)
assert g.wait_map_idle(900)
g.tick(20)
g.press("start", wait=14)
g.press("up", wait=8)
g.press("right", wait=8)
MENU_CURSOR = SYM["map_menu"] + 1
on_quit = g.rd8(MENU_CURSOR)
g.press("select", wait=10)
chk("T68 SELECT on QUIT says MUSIC ON and moves the hand to RETURN",
    find_text(g.pb.tilemap_window, "MUSIC ON") is not None and on_quit != 0 and g.rd8(MENU_CURSOR) == 0,
    f"cursor {on_quit} to {g.rd8(MENU_CURSOR)}")
shot = g.shot("music_on")
place = g.rd16(LEAD_PLACE)
g.tick(400)
chk("T68 the dungeon song plays once music is on", song(g) == DUNGEON and g.rd16(LEAD_PLACE) != place)
g.close()

# -- Effects over the music --------------------------------------------------
src = open(os.path.join(REPO, "src", "sound.c")).read()
effects = {}
for name, body in re.findall(r"^void (sfx_\w+)\(void\) \{\n(.*?)^\}", src, re.M | re.S):
    if name == "sfx_test":
        continue
    code = re.sub(r"//.*", "", body)
    # play_voice() takes the channel it is handed and writes its registers.
    code = re.sub(r"play_voice\((SFX_CH(\d)),.*?(\d+)\);", r"take_channel(\1, \3); NR\g<2>1;", code, flags=re.S)
    used = sorted({int(c) for c in re.findall(r"(?:NR|&nr)(\d)\d", code)})
    if used:
        effects[name] = (used, {int(c): int(n) for c, n in re.findall(r"take_channel\(SFX_CH(\d), (\d+)\)", code)})
chk("T68 every effect takes exactly the channels it uses",
    len(effects) == 43 and all(sorted(held) == used for used, held in effects.values()),
    [n for n, (used, held) in effects.items() if sorted(held) != used] or len(effects))

UPDATES_PER_FRAME = 128 / 59.73


def heard(effect, channel, music, frames):
    g = SoundGame("t68c", music=music, effect=effect)
    assert g.boot_to_save_select()
    g.tick(120)
    g.pb.button_press("down")
    levels = g.levels(channel, frames)
    g.close()
    return levels


def difference(alone, over, frames):
    """How far apart two recordings of an effect are. The timer ticks at
    another point of the frame in each run, so the loudness is averaged over
    three frames and one recording may be a frame ahead."""
    def smooth(levels):
        return [sum(levels[k - 1:k + 2]) / 3 for k in range(1, len(levels) - 1)]
    a, b = smooth(alone), smooth(over)
    return min(max((abs(a[k] - b[k + shift]) for k in range(2, frames - 2)), default=0)
               for shift in (-1, 0, 1))


for name, (used, held) in effects.items():
    for channel in used:
        frames = int(held[channel] / UPDATES_PER_FRAME)
        alone = heard(name, channel, False, frames + 30)
        over = heard(name, channel, True, frames + 30)
        worst = difference(alone, over, frames)
        tail = max(alone[frames + 1:])
        chk(f"T68 {name} channel {channel} is whole over the music and done when it yields back",
            max(alone) > 1 and worst < 0.9 and tail < 0.6, f"peak {max(alone):.1f}, off by {worst:.2f}, tail {tail:.2f}")

for channel in (1, 2, 4):
    g = SoundGame("t68d", effect="sfx_level_up" if channel != 4 else "sfx_stairs")
    assert g.boot_to_save_select()
    g.tick(120)
    g.press("down", wait=160)
    back = max(g.levels(channel, 240))
    chk(f"T68 the music comes back to channel {channel} after an effect", back > 1, f"{back:.1f}")
    g.close()

chk.summary()
