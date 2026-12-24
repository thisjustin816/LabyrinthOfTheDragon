// The song data is in this bank too, so the interrupt switches banks once.
#pragma bank 29

#include "core.h"
#include "music.h"
#include "save.h"

/**
 * Bits of NRx4 that start a note.
 */
#define TRIGGER 0x80

/**
 * An envelope at volume 0 that leaves the channel's DAC on, since switching a
 * DAC off or on pops.
 */
#define SILENT_ENVELOPE 0x08

#define WAVE_MUTE 0x00

/**
 * Notes the bass drops through at the start of a note with `drop` set, one an
 * update.
 */
#define DROP_UPDATES 3
#define DROP_SEMITONES 7

/**
 * Where the music setting is stored, past the end of the save slots in the
 * same bank. One byte can't be torn by a power cut, and any value but
 * `MUSIC_OFF_MARK` means on, so a cartridge that has never been written plays
 * music.
 */
#define MUSIC_SETTING ((uint8_t *)(SAVE_SRAM_BASE + 0x1F00u))
#define MUSIC_OFF_MARK 0x5A

typedef char music_setting_is_past_the_saves[
  (SAVE_COPY_COUNT * SAVE_SLOT_COUNT * SAVE_SLOT_SIZE <= 0x1F00) ? 1 : -1];

/**
 * A channel's place in its song.
 */
typedef struct Track {
  const uint8_t *next;
  const uint8_t *loop;
  /** Rows until the next event. */
  uint8_t rows;
  uint8_t instrument;
} Track;

/**
 * Everything needed to carry on with a song.
 */
typedef struct MusicPlace {
  SongId song;
  uint8_t row_updates;
  /** Updates until the next row. */
  uint8_t updates;
  Track tracks[4];
} MusicPlace;

volatile uint8_t sfx_hold[SFX_CHANNELS];
volatile bool music_note_on[SFX_CHANNELS];
bool music_enabled = true;

/**
 * Whether the interrupt plays the current song. While this is `false` the
 * interrupt touches none of the state below, so the main code can change it.
 */
static volatile bool playing;
static MusicPlace now;
static MusicPlace paused;

/**
 * Set on the tick that starts a row and read by the channels' later ticks.
 */
static bool row_starts;

static uint8_t vibrato_wait;
static uint8_t vibrato_step;
static uint16_t vibrato_period;

static uint8_t wave_decay;
static uint8_t wave_sustain;
static uint8_t drop_left;
static uint8_t bass_note;

/**
 * One cycle of vibrato, in NR23 units. Each entry lasts four updates.
 */
static const int8_t vibrato[8] = { 0, 1, 2, 1, 0, -1, -2, -1 };

/**
 * Counts a row off a track and reads its next event when one is due.
 * @param t Track to advance.
 * @return The note, drum or rest that starts on this row, or `EVENT_LOOP` if
 *  the current one goes on.
 */
static uint8_t next_event(Track *t) {
  if (--t->rows)
    return EVENT_LOOP;

  const uint8_t *p = t->next;
  uint8_t event;
  while ((event = *p++) >= EVENT_INSTRUMENT) {
    if (event == EVENT_LOOP)
      p = t->loop;
    else
      t->instrument = event - EVENT_INSTRUMENT;
  }
  t->rows = *p++;
  t->next = p;
  return event;
}

void music_update_ch1(void) {
  if (sfx_hold[SFX_CH1])
    sfx_hold[SFX_CH1]--;
  if (!playing)
    return;

  row_starts = false;
  if (--now.updates)
    return;
  now.updates = now.row_updates;
  row_starts = true;

  const uint8_t note = next_event(&now.tracks[0]);
  if (note == EVENT_LOOP || sfx_hold[SFX_CH1])
    return;

  if (note == EVENT_REST) {
    NR12_REG = SILENT_ENVELOPE;
    NR14_REG = TRIGGER;
    music_note_on[SFX_CH1] = false;
    return;
  }

  const PulseInstrument *i = &pulse_instruments[now.tracks[0].instrument];
  const uint16_t period = note_periods[note];
  NR10_REG = 0;
  NR11_REG = i->duty;
  NR12_REG = i->envelope;
  NR13_REG = (uint8_t)period;
  NR14_REG = (uint8_t)(period >> 8) | TRIGGER;
  music_note_on[SFX_CH1] = true;
}

void music_update_ch2(void) {
  if (sfx_hold[SFX_CH2])
    sfx_hold[SFX_CH2]--;
  if (!playing)
    return;

  if (row_starts) {
    const uint8_t note = next_event(&now.tracks[1]);
    if (note != EVENT_LOOP) {
      if (sfx_hold[SFX_CH2])
        return;

      if (note == EVENT_REST) {
        NR22_REG = SILENT_ENVELOPE;
        NR24_REG = TRIGGER;
        music_note_on[SFX_CH2] = false;
        return;
      }

      const PulseInstrument *i = &pulse_instruments[now.tracks[1].instrument];
      const uint16_t period = note_periods[note];
      NR21_REG = i->duty;
      NR22_REG = i->envelope;
      NR23_REG = (uint8_t)period;
      NR24_REG = (uint8_t)(period >> 8) | TRIGGER;
      music_note_on[SFX_CH2] = true;
      vibrato_wait = i->vibrato_delay;
      vibrato_step = 0;
      vibrato_period = period;
      return;
    }
  }

  if (!vibrato_wait || !music_note_on[SFX_CH2])
    return;
  if (vibrato_wait > 1) {
    vibrato_wait--;
    return;
  }
  vibrato_step++;
  if (vibrato_step & 3)
    return;
  const uint16_t period = vibrato_period + vibrato[(vibrato_step >> 2) & 7];
  NR23_REG = (uint8_t)period;
  NR24_REG = (uint8_t)(period >> 8);
}

/**
 * Sets the wave channel's pitch without restarting its wave.
 * @param note Note to play.
 */
static void set_bass_pitch(uint8_t note) {
  const uint16_t period = note_periods[note];
  NR33_REG = (uint8_t)period;
  NR34_REG = (uint8_t)(period >> 8);
}

static void update_bass(void) {
  if (row_starts) {
    const uint8_t note = next_event(&now.tracks[2]);
    if (note == EVENT_REST) {
      NR32_REG = WAVE_MUTE;
      drop_left = 0;
      wave_decay = 0;
      return;
    }
    if (note != EVENT_LOOP) {
      const WaveInstrument *i = &wave_instruments[now.tracks[2].instrument];
      bass_note = note;
      drop_left = 0;
      if (i->drop) {
        drop_left = DROP_UPDATES;
        bass_note += DROP_UPDATES * DROP_SEMITONES;
      }
      set_bass_pitch(bass_note);
      NR32_REG = i->level;
      wave_decay = i->decay;
      wave_sustain = i->sustain;
      return;
    }
  }

  if (drop_left) {
    drop_left--;
    bass_note -= DROP_SEMITONES;
    set_bass_pitch(bass_note);
  }
  if (wave_decay && !--wave_decay)
    NR32_REG = wave_sustain;
}

void music_update_ch3_ch4(void) {
  if (sfx_hold[SFX_CH4])
    sfx_hold[SFX_CH4]--;
  if (!playing)
    return;

  update_bass();

  if (!row_starts)
    return;
  const uint8_t event = next_event(&now.tracks[3]);
  // Every drum fades out by itself, so a rest has nothing to stop.
  if (event >= EVENT_REST || sfx_hold[SFX_CH4])
    return;
  const Drum *d = &drums[event];
  NR41_REG = 0;
  NR42_REG = d->envelope;
  NR43_REG = d->noise;
  NR44_REG = TRIGGER;
  music_note_on[SFX_CH4] = true;
}

/**
 * Holds the interrupt off the song and silences the notes the music left
 * sounding. A channel an effect has taken is left alone.
 */
static void silence(void) {
  playing = false;
  NR32_REG = WAVE_MUTE;
  if (music_note_on[SFX_CH1]) {
    music_note_on[SFX_CH1] = false;
    NR12_REG = SILENT_ENVELOPE;
    NR14_REG = TRIGGER;
  }
  if (music_note_on[SFX_CH2]) {
    music_note_on[SFX_CH2] = false;
    NR22_REG = SILENT_ENVELOPE;
    NR24_REG = TRIGGER;
  }
  if (music_note_on[SFX_CH4]) {
    music_note_on[SFX_CH4] = false;
    NR42_REG = SILENT_ENVELOPE;
    NR44_REG = TRIGGER;
  }
}

/**
 * Lets the interrupt play the current song, if the player wants music.
 */
static void unsilence(void) {
  vibrato_wait = 0;
  drop_left = 0;
  wave_decay = 0;
  row_starts = false;
  playing = music_enabled && now.song != SONG_NONE;
}

void music_init(void) BANKED {
  // Wave RAM can only be written with the wave channel's DAC off. The channel
  // then runs, muted, for as long as the game does.
  NR30_REG = 0;
  for (uint8_t k = 0; k < 16; k++)
    ((volatile uint8_t *)0xFF30)[k] = bass_wave[k];
  NR30_REG = 0x80;
  NR31_REG = 0;
  NR32_REG = WAVE_MUTE;
  NR33_REG = 0;
  NR34_REG = TRIGGER;

  ENABLE_RAM;
  SWITCH_RAM(0);
  music_enabled = *MUSIC_SETTING != MUSIC_OFF_MARK;
  DISABLE_RAM;
}

void music_play(SongId song) BANKED {
  if (now.song == song)
    return;

  silence();
  now.song = song;
  if (song != SONG_NONE) {
    const Song *s = &songs[song];
    now.row_updates = s->row_updates;
    now.updates = 1;
    for (uint8_t k = 0; k < 4; k++) {
      Track *t = &now.tracks[k];
      t->next = s->tracks[k].start;
      t->loop = s->tracks[k].loop;
      t->rows = 1;
      t->instrument = 0;
    }
  }
  unsilence();
}

void music_stop(void) BANKED {
  music_play(SONG_NONE);
}

void music_pause(void) BANKED {
  silence();
  paused = now;
  now.song = SONG_NONE;
}

void music_resume(SongId song) BANKED {
  if (paused.song != song) {
    music_play(song);
    return;
  }

  silence();
  now = paused;
  paused.song = SONG_NONE;
  unsilence();
}

void music_toggle(void) BANKED {
  music_enabled = !music_enabled;

  ENABLE_RAM;
  SWITCH_RAM(0);
  *MUSIC_SETTING = music_enabled ? 0 : MUSIC_OFF_MARK;
  DISABLE_RAM;

  silence();
  unsilence();
}
