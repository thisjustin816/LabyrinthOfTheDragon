#ifndef _MUSIC_H
#define _MUSIC_H

#include <gb/gb.h>
#include <stdbool.h>
#include <stdint.h>

/**
 * The songs, in the order of `songs` in data/songs.c. `tools/music2c` checks
 * that assets/music.js lists them in this order.
 */
typedef enum SongId {
  SONG_NONE,
  SONG_TITLE,
  SONG_DUNGEON,
  SONG_BATTLE,
} SongId;

/**
 * Bank for the music player and the song data it reads.
 */
#define MUSIC_BANK 29

/**
 * Sound channels an effect can take from the music. The wave channel has no
 * entry because no effect uses it.
 */
typedef enum SfxChannel {
  SFX_CH1,
  SFX_CH2,
  SFX_CH4,
  SFX_CHANNELS,
} SfxChannel;

/**
 * Sound updates left, at 128 a second, before the music may use each channel
 * again. Effects set these through `music_yield`.
 */
extern volatile uint8_t sfx_hold[SFX_CHANNELS];

/**
 * Whether the music may still write to the note it last started on a channel.
 */
extern volatile bool music_note_on[SFX_CHANNELS];

/**
 * Keeps the music off a channel while an effect sounds on it. An effect calls
 * this before its first register write, for every channel it uses.
 * @param channel Channel the effect uses.
 * @param updates How long the effect sounds, fade included, at 128 a second.
 */
#define music_yield(channel, updates) do { \
    music_note_on[channel] = false; \
    if (sfx_hold[channel] < (updates)) \
      sfx_hold[channel] = (updates); \
  } while (0)

/**
 * Whether the player wants music.
 */
extern bool music_enabled;

/**
 * Loads the music setting from the cartridge.
 */
void music_init(void) BANKED;

/**
 * Starts a song from its beginning. Does nothing if it is already playing.
 * @param song Song to play.
 */
void music_play(SongId song) BANKED;

/**
 * Stops the music.
 */
void music_stop(void) BANKED;

/**
 * Stops the music and remembers the place for `music_resume`.
 */
void music_pause(void) BANKED;

/**
 * Plays a song from where `music_pause` stopped it, or from its beginning if
 * another song, or none, was stopped there.
 * @param song Song to play.
 */
void music_resume(SongId song) BANKED;

/**
 * Turns the music on or off and stores the choice on the cartridge.
 */
void music_toggle(void) BANKED;

/**
 * Updates for the timer interrupt, with `MUSIC_BANK` switched in. Each runs
 * 128 times a second, on a different tick of the timer from the others and
 * from the sound effects, so no single interrupt does all the work.
 */
void music_update_ch1(void);
void music_update_ch2(void);
void music_update_ch3_ch4(void);

/**
 * How a pulse channel plays a note.
 */
typedef struct PulseInstrument {
  /** Duty, for NR11 or NR21. */
  uint8_t duty;
  /** Envelope, for NR12 or NR22. */
  uint8_t envelope;
  /** Updates before vibrato starts, or 0 for none. Channel 2 only. */
  uint8_t vibrato_delay;
} PulseInstrument;

/**
 * How the wave channel plays a note.
 */
typedef struct WaveInstrument {
  /** NR32 level as the note starts. */
  uint8_t level;
  /** Updates until the level changes to `sustain`, or 0 to keep it. */
  uint8_t decay;
  /** NR32 level after `decay`. */
  uint8_t sustain;
  /** Whether the note starts high and drops to pitch, for a drum's punch. */
  uint8_t drop;
} WaveInstrument;

/**
 * A drum on the noise channel.
 */
typedef struct Drum {
  /** Envelope, for NR42. */
  uint8_t envelope;
  /** Clock and width, for NR43. */
  uint8_t noise;
} Drum;

/**
 * Song data for one of the four channels: a list of events. A byte below
 * `EVENT_REST` is a note (or a drum on channel 4) and the next byte is its
 * length in rows. `EVENT_REST` is silence, also with a length. A byte from
 * `EVENT_INSTRUMENT` selects an instrument for the notes after it, and
 * `EVENT_LOOP` goes back to the track's loop point.
 */
typedef struct SongTrack {
  const uint8_t *start;
  const uint8_t *loop;
} SongTrack;

typedef struct Song {
  /** Sound updates per row. */
  uint8_t row_updates;
  /** Channels 1 to 4. */
  SongTrack tracks[4];
} Song;

#define EVENT_REST 0x7F
#define EVENT_INSTRUMENT 0x80
#define EVENT_LOOP 0xFF

extern const Song songs[];
extern const PulseInstrument pulse_instruments[];
extern const WaveInstrument wave_instruments[];
extern const Drum drums[];
extern const uint16_t note_periods[];
extern const uint8_t bass_wave[16];

#endif
