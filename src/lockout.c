// What a monochrome console shows. Bank 7 has the most headroom, and the only
// entry point is BANKED. Nothing here switches banks itself: the tile loader
// does it from bank 0, since code can't switch away from the bank it runs in.
#pragma bank 7

#include <gb/gb.h>
#include <stdint.h>

#include "core.h"
#include "lockout.h"

/**
 * The game is color only, and its color code can't run on a monochrome
 * console, so main() lands here. The title's dragon is drawn from the
 * background tiles that sit in VRAM bank 0, with a plate across its chest that
 * says what is needed, and the game stops.
 */

/**
 * Monochrome shades for the picture: white, light gray, dark gray, black for
 * color numbers 0 to 3, which the title's art maps to a dark picture, a light
 * plate and black text.
 */
#define LOCKOUT_BGP 0xE4

#define MAP_W 20
#define MAP_CELLS 360

/**
 * Attribute bits of a title map cell that a monochrome console can't apply.
 */
#define FLIP_H 0x20
#define FLIP_V 0x40

/**
 * The plate across the dragon's chest starts at this tilemap row.
 */
#define PLATE_ROW 15

/**
 * Tiles the plate's characters take: the top of the tile numbers, which the
 * picture above the plate never uses. The first is the blank that fills the
 * plate. GLYPH_TILES is the length of `glyphs` in show_color_required.
 */
#define GLYPH_TILES 23
#define GLYPH_TILE ((uint8_t)(256 - GLYPH_TILES))

/**
 * Where the mirrored copies of tiles go, and how many fit: the picture needs 32
 * mirrors and one tile flipped both ways, and the characters start at
 * GLYPH_TILE.
 */
#define FIRST_MIRROR_TILE 181
#define MAX_MIRRORS 40

/**
 * Where a background tile number lives in VRAM. Numbers 0 to 127 are at $9000,
 * and 128 to 255 at $8800, which is $8000 plus the number.
 */
static uint8_t *tile_vram(uint8_t id) {
  return (uint8_t *)(id < 128 ? 0x9000 + (uint16_t)id * BYTES_PER_TILE
                              : 0x8000 + (uint16_t)id * BYTES_PER_TILE);
}

static uint8_t reverse_bits(uint8_t b) {
  uint8_t r = 0, i;
  for (i = 0; i < 8; i++) {
    r = (r << 1) | (b & 1);
    b >>= 1;
  }
  return r;
}

void show_color_required(void) BANKED {
  static const Tileset title_tiles = { 224, 1, tile_title };
  static const Tileset title_map = { 45, 1, tilemap_title_screen };
  static const Tileset font = { 128, 10, tile_data_font };
  static const char glyphs[GLYPH_TILES + 1] = " Herbdagons!ThilytGmBC.";
  static const char *const lines[3] = {
    "Here be dragons!",
    "This labyrinth needs",
    "a Game Boy Color.",
  };
  uint8_t mirror_tile[MAX_MIRRORS];
  uint8_t mirror_flip[MAX_MIRRORS];
  uint8_t mirrors = 0;
  uint8_t cell[BYTES_PER_TILE];
  uint8_t tile[BYTES_PER_TILE];
  uint8_t row[MAP_W];
  uint16_t n;
  uint8_t x, y, i, j, t, id, flip;

  DISPLAY_OFF;
  BGP_REG = LOCKOUT_BGP;
  SCX_REG = 0;
  SCY_REG = 0;
  core.load_tiles(&title_tiles, (uint8_t *)0x9000, 0, 128);
  core.load_tiles(&title_tiles, (uint8_t *)0x8800, 128, 96);

  // The picture's tile numbers and flips. The map is read through the tile
  // loader, 8 cells at a time. A cell the monochrome console can't flip gets a
  // mirrored copy of its tile, the plate's rows get a blank, and the title's
  // PRESS START is left out.
  for (i = 0; i < MAP_CELLS / 8; i++) {
    core.load_tiles(&title_map, cell, i, 1);
    for (t = 0; t < 8; t++) {
      n = (uint16_t)i * 8 + t;
      x = n % MAP_W;
      y = n / MAP_W;
      id = cell[t * 2];
      flip = cell[t * 2 + 1] & (FLIP_H | FLIP_V);
      if (y >= PLATE_ROW) {
        id = GLYPH_TILE;
      } else if (y == 7 && x >= 6 && x <= 13) {
        id = 0;
      } else if (flip) {
        for (j = 0; j < mirrors; j++)
          if (mirror_tile[j] == id && mirror_flip[j] == flip)
            break;
        if (j == mirrors) {
          mirror_tile[j] = id;
          mirror_flip[j] = flip;
          mirrors++;
        }
        id = FIRST_MIRROR_TILE + j;
      }
      set_bkg_tile_xy(x, y, id);
    }
  }

  for (j = 0; j < mirrors; j++) {
    core.load_tiles(&title_tiles, cell, mirror_tile[j], 1);
    for (i = 0; i < 8; i++) {
      t = (mirror_flip[j] & FLIP_V) ? 7 - i : i;
      tile[i * 2] = cell[t * 2];
      tile[i * 2 + 1] = cell[t * 2 + 1];
      if (mirror_flip[j] & FLIP_H) {
        tile[i * 2] = reverse_bits(tile[i * 2]);
        tile[i * 2 + 1] = reverse_bits(tile[i * 2 + 1]);
      }
    }
    set_bkg_data(FIRST_MIRROR_TILE + j, 1, tile);
  }

  for (i = 0; glyphs[i]; i++)
    core.load_tiles(&font, tile_vram(GLYPH_TILE + i), glyphs[i], 1);

  for (y = 0; y < 3; y++) {
    for (x = 0; x < MAP_W; x++)
      row[x] = GLYPH_TILE;
    for (i = 0; lines[y][i]; i++) {}
    x = (MAP_W - i) / 2;
    for (i = 0; lines[y][i]; i++, x++) {
      for (t = 0; glyphs[t] != lines[y][i]; t++) {}
      row[x] = GLYPH_TILE + t;
    }
    set_bkg_tiles(0, PLATE_ROW + y, MAP_W, 1, row);
  }
  SHOW_BKG;
  DISPLAY_ON;
  while (1)
    wait_vbl_done();
}
