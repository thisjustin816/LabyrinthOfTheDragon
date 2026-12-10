"""T64 - what an original Game Boy shows.

The game is Game Boy Color only. A monochrome console doesn't read the header's
color flag and runs the game, which stops in main() because it isn't a color
console. It used to stop on a white screen. It now draws the title's dragon
with a plate across its chest that reads "Here be dragons! / This labyrinth
needs / a Game Boy Color." (src/lockout.c).

PyBoy 2.7.0 hands any ROM the color boot values when cgb=False, so the game
would take its color path on a monochrome-looking screen. Booting with PyBoy's
own DMG boot ROM gives the monochrome values (A=$01), as a console does.

The plate's text is checked against assets/tiles/font.png, drawn cell by cell,
and the picture against itself: the title's wings are one wing mirrored, which
a monochrome console can't do with a flag, so the right half's outer columns
must be the left half's mirror image.
"""
import os, shutil, tempfile
from PIL import Image
from pyboy import PyBoy
import pyboy
from lotd import ROM, REPO, Checker

chk = Checker("t64_dmg_lockout")

LINES = ["Here be dragons!", "This labyrinth needs", "a Game Boy Color."]
PLATE_ROW = 15
BOOT = os.path.join(os.path.dirname(pyboy.__file__), "core", "bootrom_dmg.bin")


def boot_dmg():
    tmp = tempfile.mkdtemp(prefix="t64_")
    rom = os.path.join(tmp, "game.gbc")
    shutil.copy(ROM, rom)
    pb = PyBoy(rom, window="null", cgb=False, bootrom=BOOT, sound_emulated=False)
    pb.set_emulation_speed(0)
    return pb


def font_mask(ch):
    """The 8x8 ink of a character in the font's source image, as a set of
    (x, y). Ink is the image's black."""
    im = Image.open(os.path.join(REPO, "assets", "tiles", "font.png")).convert("RGB")
    c = ord(ch)
    x0, y0 = (c % 16) * 8, (c // 16) * 8
    return {(x, y) for y in range(8) for x in range(8)
            if im.getpixel((x0 + x, y0 + y)) == (0, 0, 0)}


def lum(p):
    return sum(p)


pb = boot_dmg()
pb.tick(300, True)
frame = pb.screen.image.convert("RGB")
pb.tick(60, True)
later = pb.screen.image.convert("RGB")
pb.stop(save=False)

# The screen shows something other than the blank it used to.
colors = {frame.getpixel((x, y)) for x in range(160) for y in range(144)}
chk("the screen has the picture's shades, not one flat color", len(colors) >= 3, len(colors))
chk("the screen holds still", list(frame.getdata()) == list(later.getdata()))

# The plate's three rows, cell by cell.
plate = frame.crop((0, PLATE_ROW * 8, 160, 144))
shades = sorted({plate.getpixel((x, y)) for x in range(160) for y in range(24)}, key=lum)
chk("the plate has two shades, ink and ground", len(shades) == 2, shades)
ink = shades[0]
if len(shades) != 2:
    for r, text in enumerate(LINES):
        chk(f"plate row {r + 1} reads {text!r}", False, "no plate")
else:
    for r, text in enumerate(LINES):
        first = (20 - len(text)) // 2
        wrong = []
        for cell in range(20):
            ch = text[cell - first] if 0 <= cell - first < len(text) else " "
            want = font_mask(ch) if ch != " " else set()
            got = {(x, y) for y in range(8) for x in range(8)
                   if plate.getpixel((cell * 8 + x, r * 8 + y)) == ink}
            if got != want:
                wrong.append((cell, ch))
        chk(f"plate row {r + 1} reads {text!r}", not wrong, wrong[:6])

# The title's PRESS START is gone: its eight cells, (6..13, 7), are one shade.
box = frame.crop((6 * 8, 7 * 8, 14 * 8, 8 * 8))
chk("no PRESS START on the plate screen", len({p for p in box.getdata()}) == 1)

# The dragon's wings: the outer columns of the right half mirror the left
# half. The art itself differs at ten pixels, read from the same region of the
# stock ROM's color title in PyBoy 2.7.0, so those are allowed and no others.
ART_ASYMMETRY = {(26, 87), (26, 88), (26, 89), (20, 93), (11, 101), (10, 102),
                 (9, 104), (8, 105), (5, 111), (5, 112)}
bad = {(x, y) for y in range(7 * 8, PLATE_ROW * 8) for x in range(0, 6 * 8)
       if frame.getpixel((x, y)) != frame.getpixel((159 - x, y))} ^ ART_ASYMMETRY
wing = {frame.getpixel((x, y)) for y in range(7 * 8, PLATE_ROW * 8) for x in range(0, 6 * 8)}
chk("the wings are drawn", len(wing) >= 3, len(wing))
chk("the wings mirror left to right", not bad, sorted(bad)[:6])

out = os.environ.get("LOTD_SHOTS")
if out:
    frame.save(os.path.join(out, "t64_dmg_lockout.png"))
chk.summary()
