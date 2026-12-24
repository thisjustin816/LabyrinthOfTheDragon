#pragma bank 30

#include "core.h"
#include "music.h"
#include "sound.h"

/**
 * Denotes the end of a sound register array.
 */
#define SOUND_END 0

/**
 * Sweep definition helper.
 * @param t Sweep time.
 * @param d Sweep direction.
 * @param s Sweep shift.
 */
#define sweep(t, d, s) \
  (uint8_t)((((t) & 0x3) << 4) | (((d) & 1) << 3) | ((s) & 0x3))

/**
 * Envelope helper.
 * @param i Initial volume for the envelope.
 * @param d Direction, `1` grow louder, `0` grow quieter.
 * @param l Length of each step. Smaller values go faster.
 */
#define envelope(i, d, l) \
  (uint8_t)((((i) & 0xF) << 4) | (((d) & 1) << 3) | ((l) & 0x03))

/**
 * Noise frequency.
 * @param shift Shift clock frequency.
 * @param steps Polynomial counter steps (0: 15, 1: 7).
 * @param ratio Dividing ratio frequency.
 */
#define noise_freq(shift, steps, ratio) \
  (uint8_t)((((shift) & 0xF) << 4) | ((steps & 0x1) << 3) | (ratio & 0x3))

/**
 * The two register values of a pulse channel's pitch, in hertz. `hz_start` is
 * the high one with the bit that starts the note and its envelope.
 */
#define hz_low(f) (uint8_t)(2048 - 131072 / (f))
#define hz_high(f) (uint8_t)((2048 - 131072 / (f)) >> 8)
#define hz_start(f) (uint8_t)(0x80 | hz_high(f))

/**
 * Sound register data structure.
 */
typedef struct SoundRegister {
  /**
   * Memory mapped I/O address for the sound register.
   */
  uint8_t *address;
  /**
   * Pointer to the data array for the register.
   */
  uint8_t *data;
  /**
   * Whether or not the register is currently enabled.
   */
  bool enabled;
  /**
   * Delay timer for the register.
   */
  Timer timer;
} SoundRegister;

/**
 * Disabled the given register.
 * @param r The register to disable.
 */
inline void register_disable(SoundRegister *r) {
  r->enabled = false;
}

/**
 * Reads the next data entry for the register.
 * @param r Register to read.
 */
inline void register_next(SoundRegister *r) {
  if (!r->enabled)
    return;

  const uint8_t frames = *r->data++;
  if (!frames) {
    r->enabled = false;
    return;
  }
  init_timer(r->timer, frames);

  const uint8_t value = *r->data++;
  *r->address = value;
}

/**
 * Updates the register.
 * @param r Register to update.
 */
inline void register_update(SoundRegister *r) {
  if (!r->enabled)
    return;

  if (!update_timer(r->timer))
    return;

  register_next(r);
}

volatile SoundRegister nr10 = { (void *)0xFF10 };
volatile SoundRegister nr11 = { (void *)0xFF11 };
volatile SoundRegister nr12 = { (void *)0xFF12 };
volatile SoundRegister nr13 = { (void *)0xFF13 };
volatile SoundRegister nr14 = { (void *)0xFF14 };

volatile SoundRegister nr21 = { (void *)0xFF16 };
volatile SoundRegister nr22 = { (void *)0xFF17 };
volatile SoundRegister nr23 = { (void *)0xFF18 };
volatile SoundRegister nr24 = { (void *)0xFF19 };

volatile SoundRegister nr41 = { (void *)0xFF20 };
volatile SoundRegister nr42 = { (void *)0xFF21 };
volatile SoundRegister nr43 = { (void *)0xFF22 };
volatile SoundRegister nr44 = { (void *)0xFF23 };


/**
 * Initializes a sound register to begin playing the given data.
 * @param r Register to initialize.
 * @param data Time & value data for the register.
 */
void register_init(SoundRegister *r, uint8_t *data) {
  r->data = data;
  r->enabled = true;
  register_next(r);
}

/**
 * Takes a channel for an effect: stops what the last effect still had queued
 * on it, and keeps the music off it. An effect calls this before its first
 * register write, for every channel it uses.
 * @param channel Channel the effect uses.
 * @param updates How long the effect sounds, fade included, at 128 a second.
 */
static void take_channel(SfxChannel channel, uint8_t updates) {
  switch (channel) {
  case SFX_CH1:
    register_disable(&nr10);
    register_disable(&nr11);
    register_disable(&nr12);
    register_disable(&nr13);
    register_disable(&nr14);
    break;
  case SFX_CH2:
    register_disable(&nr21);
    register_disable(&nr22);
    register_disable(&nr23);
    register_disable(&nr24);
    break;
  case SFX_CH4:
    register_disable(&nr41);
    register_disable(&nr42);
    register_disable(&nr43);
    register_disable(&nr44);
    break;
  }
  music_note_on[channel] = false;
  sfx_hold[channel] = updates;
}

/**
 * Global sound update timer.
 */
Timer sound_update_timer;

/**
 * Timer interrupt, 512 times a second. The effects and the music's channels
 * each take one tick in four, to keep every tick short. The music's ticks also
 * let other interrupts in, so the battle screen's LCD interrupt still splits
 * the screen on its own line. Neither it nor VBlank switches banks.
 */
void update_sound_isr(void) NONBANKED {
  uint8_t _prev_bank = CURRENT_BANK;

  if (!update_timer(sound_update_timer)) {
    SWITCH_ROM(MUSIC_BANK);
    enable_interrupts();
    if (sound_update_timer.counter == 3)
      music_update_ch1();
    else if (sound_update_timer.counter == 2)
      music_update_ch2();
    else
      music_update_ch3_ch4();
    SWITCH_ROM(_prev_bank);
    return;
  }
  reset_timer(sound_update_timer);

  SWITCH_ROM(BANK_30);

  register_update(&nr10);
  register_update(&nr11);
  register_update(&nr12);
  register_update(&nr13);
  register_update(&nr14);

  register_update(&nr21);
  register_update(&nr22);
  register_update(&nr23);
  register_update(&nr24);

  register_update(&nr41);
  register_update(&nr42);
  register_update(&nr43);
  register_update(&nr44);

  SWITCH_ROM(_prev_bank);
}

void sound_init(void) NONBANKED {
  // Note: SO1 (left) and SO2 (right)
  // Enable sound
  NR52_REG = 0b10000000;
  // SO1 & SO2 on at maximum volume
  NR50_REG = 0b01110111;
  // Send every channel to both SO1 & SO2
  NR51_REG = 0b11111111;

  music_init();

  init_timer(sound_update_timer, 4);
  add_TIM(update_sound_isr);
  TAC_REG = 0b00000110;
  set_interrupts(TIM_IFLAG | VBL_IFLAG);
}

void play_sound(void (*sound)(void)) NONBANKED {
  uint8_t _prev_bank = CURRENT_BANK;
  SWITCH_ROM(BANK_30);
  sound();
  SWITCH_ROM(_prev_bank);
}

#define SFX_STAIRS_DURATION 28

const uint8_t sfx_stairs_nr42[] = {
  SFX_STAIRS_DURATION, (6 << 4) | 1,
  SFX_STAIRS_DURATION, (5 << 4) | 1,
  SFX_STAIRS_DURATION, (4 << 4) | 1,
  SFX_STAIRS_DURATION, (3 << 4) | 1,
  SOUND_END
};

const uint8_t sfx_stairs_nr44[] = {
  SFX_STAIRS_DURATION, 0xC0,
  SFX_STAIRS_DURATION, 0xC0,
  SFX_STAIRS_DURATION, 0xC0,
  SFX_STAIRS_DURATION, 0xC0,
  SOUND_END
};

void sfx_stairs(void) {
  take_channel(SFX_CH4, 93);
  NR41_REG = 0x00;
  NR43_REG = (2 << 4)| 3;
  register_init(&nr42, sfx_stairs_nr42);
  register_init(&nr44, sfx_stairs_nr44);
}

static const uint8_t freq_error[] = {
  10, 0xAC,
  10, 0xE5,
  SOUND_END
};

static const uint8_t trigger_error[] = {
  10, 0x85,
  10, 0x84,
  SOUND_END
};

void sfx_error(void) {
  take_channel(SFX_CH1, 36);
  NR10_REG = 0;
  NR11_REG = 0;
  NR12_REG = envelope(13, 0, 1);
  register_init(&nr13, freq_error);
  register_init(&nr14, trigger_error);
}

void sfx_wall_hit(void) {
  take_channel(SFX_CH1, 26);
  NR10_REG = 0b00111011;
  NR11_REG = 0b10000000;
  NR12_REG = envelope(12, 0, 1);
  NR13_REG = 0x62;
  NR14_REG = 0xC5;
}

#define SFX_MENU_MOVE_DURATION 2

const uint8_t sfx_menu_move_nr13[] = {
  SFX_MENU_MOVE_DURATION, 0x82,
  SFX_MENU_MOVE_DURATION, 0x9C,
  SFX_MENU_MOVE_DURATION, 0xAC,
  SFX_MENU_MOVE_DURATION, 0xC1,
  SOUND_END
};

const uint8_t sfx_menu_move_nr14[] = {
  SFX_MENU_MOVE_DURATION, 0xC7,
  SFX_MENU_MOVE_DURATION, 0xC7,
  SFX_MENU_MOVE_DURATION, 0xC7,
  SFX_MENU_MOVE_DURATION, 0xC7,
  SOUND_END
};

void sfx_menu_move(void) {
  take_channel(SFX_CH1, 13);
  NR10_REG = 0;
  NR11_REG = 0b01000000 | 50;
  NR12_REG = envelope(8, 0, 1);
  register_init(&nr13, sfx_menu_move_nr13);
  register_init(&nr14, sfx_menu_move_nr14);
}

#define SFX_NEXT_ROUND_DURATION 13

const uint8_t sfx_next_round_nr13[] = {
  SFX_NEXT_ROUND_DURATION, 0xA2,
  SFX_NEXT_ROUND_DURATION, 0x82,
  SOUND_END
};

const uint8_t sfx_next_round_nr14[] = {
  SFX_NEXT_ROUND_DURATION, 0x87,
  SFX_NEXT_ROUND_DURATION, 0x87,
  SOUND_END
};

void sfx_next_round(void) {
  take_channel(SFX_CH1, 45);
  NR10_REG = 0;
  NR11_REG = 0b01000000 | 0;
  NR12_REG = envelope(7, 0, 6);
  register_init(&nr13, sfx_next_round_nr13);
  register_init(&nr14, sfx_next_round_nr14);
}

#define SFX_TRANSPORTER 4

const uint8_t sfx_transporter_nr13[] = {
  SFX_TRANSPORTER, 0x6B,
  SFX_TRANSPORTER, 0x39,
  SFX_TRANSPORTER, 0x6B,
  SFX_TRANSPORTER, 0x73,
  SFX_TRANSPORTER, 0x6B,
  SFX_TRANSPORTER, 0x39,
  SFX_TRANSPORTER, 0x6B,
  SFX_TRANSPORTER, 0x73,
  SOUND_END
};

const uint8_t sfx_transporter_nr14[] = {
  SFX_TRANSPORTER, 0xC7,
  SFX_TRANSPORTER, 0xC7,
  SFX_TRANSPORTER, 0xC7,
  SFX_TRANSPORTER, 0xC7,
  SFX_TRANSPORTER, 0xC7,
  SFX_TRANSPORTER, 0xC7,
  SFX_TRANSPORTER, 0xC7,
  SFX_TRANSPORTER, 0xC7,
  SOUND_END
};

void sfx_no_no_square(void) {
  take_channel(SFX_CH1, 37);
  NR10_REG = 0;
  NR11_REG = 0b01000000 | 0;
  NR12_REG = envelope(7, 0, 6);
  register_init(&nr13, sfx_transporter_nr13);
  register_init(&nr14, sfx_transporter_nr14);
}

const uint8_t sfx_melee_attack_nr42[] = {
  20, envelope(1, 1, 2),
  10, envelope(10, 0, 1),
  SOUND_END
};

const uint8_t sfx_melee_attack_nr43[] = {
  20, noise_freq(3, 0, 1),
  10, noise_freq(5, 0, 1),
  SOUND_END
};

const uint8_t sfx_melee_attack_nr44[] = {
  20, 0x80,
  10, 0x80,
  SOUND_END
};

const uint8_t sfx_melee_attack_nr10[] = {
  40, 0,
  30, sweep(1, 0, 7),
  SOUND_END
};

const uint8_t sfx_melee_attack_nr11[] = {
  40, 0,
  30, 0,
  SOUND_END
};

const uint8_t sfx_melee_attack_nr12[] = {
  40, 0,
  30, envelope(15, 0, 7),
  SOUND_END
};

const uint8_t sfx_melee_attack_nr13[] = {
  40, 0,
  30, 0xFF,
  SOUND_END
};

const uint8_t sfx_melee_attack_nr14[] = {
  40, 0x02,
  30, 0x82,
  SOUND_END
};

void sfx_melee_attack(void) {
  take_channel(SFX_CH1, 52);
  take_channel(SFX_CH4, 43);
  NR41_REG = 63;
  register_init(&nr42, sfx_melee_attack_nr42);
  register_init(&nr43, sfx_melee_attack_nr43);
  register_init(&nr44, sfx_melee_attack_nr44);

  register_init(&nr10, sfx_melee_attack_nr10);
  register_init(&nr11, sfx_melee_attack_nr11);
  register_init(&nr12, sfx_melee_attack_nr12);
  register_init(&nr13, sfx_melee_attack_nr13);
  register_init(&nr14, sfx_melee_attack_nr14);
}

void sfx_monster_death(void) {
  take_channel(SFX_CH4, 75);
  NR41_REG = 0;
  NR42_REG = envelope(12, 0, 7);
  NR43_REG = noise_freq(8, 0, 1);
  NR44_REG = 0x80;
}

const uint8_t nr13_level_up[] = {
  14, 0x15,
  14, 0xE4,
  14, 0x63,
  14, 0x0B,
  14, 0x72,
  14, 0xB1,
  14, 0x05,
  SOUND_END
};

const uint8_t nr14_level_up[] = {
  14, 0x84,
  14, 0x84,
  14, 0x85,
  14, 0x86,
  14, 0x86,
  14, 0x86,
  14, 0x87,
  SOUND_END
};

const uint8_t nr23_level_up[] = {
  14, 0xE4,
  14, 0x63,
  14, 0x0B,
  14, 0x72,
  14, 0xB1,
  14, 0x05,
  14, 0x39,
  SOUND_END
};

const uint8_t nr24_level_up[] = {
  14, 0x84,
  14, 0x85,
  14, 0x86,
  14, 0x86,
  14, 0x86,
  14, 0x87,
  14, 0x87,
  SOUND_END
};

void sfx_level_up(void) {
  take_channel(SFX_CH1, 116);
  take_channel(SFX_CH2, 135);
  NR10_REG = 0;
  NR11_REG = 0;
  NR12_REG = envelope(14, 0, 5);
  register_init(&nr13, nr13_level_up);
  register_init(&nr14, nr14_level_up);

  NR21_REG = 0;
  NR22_REG = envelope(8, 0, 7);
  register_init(&nr23, nr23_level_up);
  register_init(&nr24, nr24_level_up);
}

const uint8_t nr41_light_fire[] = {
  10, 16,
  30, 0,
  SOUND_END
};

const uint8_t nr42_light_fire[] = {
  10, envelope(0, 1, 1),
  30, envelope(10, 0, 1),
  SOUND_END
};

const uint8_t nr43_light_fire[] = {
  1, noise_freq(9, 1, 0),
  SOUND_END
};

const uint8_t nr44_light_fire[] = {
  10, 0xC0,
  30, 0x80,
  SOUND_END
};

void sfx_light_fire(void) {
  take_channel(SFX_CH4, 35);
  register_init(&nr41, nr41_light_fire);
  register_init(&nr42, nr42_light_fire);
  register_init(&nr43, nr43_light_fire);
  register_init(&nr44, nr44_light_fire);
}

const uint8_t nr13_chest_open[] = {
  8, 0xD6,
  8, 0xCE,
  8, 0xE0,
  SOUND_END
};

const uint8_t nr14_chest_open[] = {
  8, 0x87,
  8, 0x87,
  8, 0x87,
  SOUND_END
};

void sfx_open_chest(void) {
  take_channel(SFX_CH1, 48);
  NR10_REG = 0;
  NR11_REG = 0;
  NR12_REG = envelope(14, 0, 1);
  register_init(&nr13, nr13_chest_open);
  register_init(&nr14, nr14_chest_open);
}

#define DOOR_UNLOCK_DELAY 20

const uint8_t nr41_door_unlock[] = {
  1, 0x63,
  SOUND_END,
};

const uint8_t nr42_door_unlock[] = {
  DOOR_UNLOCK_DELAY, envelope(8, 0, 1),
  DOOR_UNLOCK_DELAY, envelope(10, 0, 1),
  SOUND_END
};

const uint8_t nr43_door_unlock[] = {
  DOOR_UNLOCK_DELAY, noise_freq(8, 1, 2),
  DOOR_UNLOCK_DELAY, noise_freq(1, 0, 0),
  SOUND_END
};

const uint8_t nr44_door_unlock[] = {
  DOOR_UNLOCK_DELAY, 0xC0,
  DOOR_UNLOCK_DELAY, 0x80,
  SOUND_END
};

void sfx_door_unlock(void) {
  take_channel(SFX_CH4, 43);
  NR41_REG = 0;
  register_init(&nr42, nr42_door_unlock);
  register_init(&nr43, nr43_door_unlock);
  register_init(&nr44, nr44_door_unlock);
}

void sfx_big_door_open(void) {
  take_channel(SFX_CH4, 64);
  NR41_REG = 0;
  NR42_REG = envelope(15, 0, 2);
  NR43_REG = noise_freq(9, 1, 1);
  NR44_REG = 0x80;
}

#define BATTLE_START_DELAY 15
#define BATTLE_START_DELAY2 18
#define BATTLE_START_VOLUME 5

const uint8_t nr42_battle_start[] = {
  BATTLE_START_DELAY, envelope(BATTLE_START_VOLUME, 0, 0),
  BATTLE_START_DELAY, envelope(BATTLE_START_VOLUME, 0, 0),
  BATTLE_START_DELAY, envelope(BATTLE_START_VOLUME, 0, 0),
  BATTLE_START_DELAY2, envelope(BATTLE_START_VOLUME, 0, 3),
  BATTLE_START_DELAY, envelope(BATTLE_START_VOLUME, 0, 0),
  BATTLE_START_DELAY, envelope(BATTLE_START_VOLUME, 0, 0),
  BATTLE_START_DELAY, envelope(BATTLE_START_VOLUME, 0, 0),
  BATTLE_START_DELAY2, envelope(BATTLE_START_VOLUME, 0, 3),
  SOUND_END
};

const uint8_t nr43_battle_start[] = {
  BATTLE_START_DELAY, noise_freq(4, 0, 0),
  BATTLE_START_DELAY, noise_freq(6, 0, 1),
  BATTLE_START_DELAY, noise_freq(6, 0, 2),
  BATTLE_START_DELAY2, noise_freq(8, 1, 2),
  BATTLE_START_DELAY, noise_freq(4, 0, 0),
  BATTLE_START_DELAY, noise_freq(6, 0, 1),
  BATTLE_START_DELAY, noise_freq(6, 0, 2),
  BATTLE_START_DELAY2, noise_freq(8, 1, 2),
  SOUND_END,
};

const uint8_t nr44_battle_start[] = {
  BATTLE_START_DELAY, 0x80,
  BATTLE_START_DELAY, 0x80,
  BATTLE_START_DELAY, 0x80,
  BATTLE_START_DELAY2, 0x80,
  BATTLE_START_DELAY, 0x80,
  BATTLE_START_DELAY, 0x80,
  BATTLE_START_DELAY, 0x80,
  BATTLE_START_DELAY2, 0x80,
  SOUND_END
};

void sfx_start_battle(void) {
  take_channel(SFX_CH4, 142);
  NR41_REG = 0;
  register_init(&nr42, nr42_battle_start);
  register_init(&nr43, nr43_battle_start);
  register_init(&nr44, nr44_battle_start);
}

#define MONSTER_ATTACK_DELAY 18

const uint8_t nr10_monster_attack1[] = {
  MONSTER_ATTACK_DELAY, sweep(7, 0, 5),
  MONSTER_ATTACK_DELAY, sweep(7, 0, 5),
  SOUND_END
};

const uint8_t nr12_monster_attack1[] = {
  MONSTER_ATTACK_DELAY, envelope(14, 0, 0),
  MONSTER_ATTACK_DELAY, envelope(14, 0, 2),
  SOUND_END
};

const uint8_t nr14_monster_attack[] = {
  MONSTER_ATTACK_DELAY, 0x80,
  MONSTER_ATTACK_DELAY, 0x80,
  SOUND_END
};

void sfx_monster_attack1(void) {
  take_channel(SFX_CH1, 37);
  register_init(&nr10, nr10_monster_attack1);
  NR11_REG = 0;
  register_init(&nr12, nr12_monster_attack1);
  NR13_REG = 0x9B;
  register_init(&nr14, nr14_monster_attack);
}

void sfx_monster_critical(void) {
  take_channel(SFX_CH1, 34);
  take_channel(SFX_CH4, 94);
  NR10_REG = sweep(1, 1, 3);
  NR11_REG = 0b10000000;
  NR12_REG = envelope(15, 0, 1);
  NR13_REG = 0x80;
  NR14_REG = 0x87;

  NR41_REG = 0;
  NR42_REG = envelope(15, 0, 3);
  NR43_REG = noise_freq(6, 0, 2);
  NR44_REG = 0x80;
}

#define MONSTER_ATTACK2_DURATION 4

const uint8_t nr13_monster_attack2[] = {
  MONSTER_ATTACK2_DURATION, 0x15,
  MONSTER_ATTACK2_DURATION, 0xB5,
  MONSTER_ATTACK2_DURATION, 0x63,
  MONSTER_ATTACK2_DURATION, 0x0B,
  MONSTER_ATTACK2_DURATION, 0x72,
  MONSTER_ATTACK2_DURATION, 0x9D,
  MONSTER_ATTACK2_DURATION, 0x05,
  SOUND_END
};

const uint8_t nr14_monster_attack2[] = {
  MONSTER_ATTACK2_DURATION, 0x84,
  MONSTER_ATTACK2_DURATION, 0x84,
  MONSTER_ATTACK2_DURATION, 0x85,
  MONSTER_ATTACK2_DURATION, 0x86,
  MONSTER_ATTACK2_DURATION, 0x86,
  MONSTER_ATTACK2_DURATION, 0x86,
  MONSTER_ATTACK2_DURATION, 0x87,
  SOUND_END
};


void sfx_monster_attack2(void) {
  take_channel(SFX_CH1, 45);
  NR10_REG = 0;
  NR11_REG = 0;
  NR12_REG = envelope(9, 0, 1);
  register_init(&nr13, nr13_monster_attack2);
  register_init(&nr14, nr14_monster_attack2);
}

#define BATTLE_SUCCESS_DELAY 15


const uint8_t env_battle_success[] = {
  BATTLE_SUCCESS_DELAY, envelope(11, 0, 1),
  BATTLE_SUCCESS_DELAY, envelope(12, 0, 3),
  SOUND_END
};

const uint8_t trigger_battle_success[] = {
  BATTLE_SUCCESS_DELAY, 0x87,
  BATTLE_SUCCESS_DELAY, 0x87,
  SOUND_END
};

void sfx_battle_success(void) {
  take_channel(SFX_CH1, 93);
  take_channel(SFX_CH2, 93);
  NR10_REG = 0;
  NR11_REG = 0;
  NR13_REG = 0x05;
  register_init(&nr12, env_battle_success);
  register_init(&nr14, trigger_battle_success);

  NR21_REG = 0b11000000;
  NR23_REG = 0x39;
  register_init(&nr22, env_battle_success);
  register_init(&nr24, trigger_battle_success);
}

#define BATTLE_DEATH_DURATION1 16
#define BATTLE_DEATH_DURATION2 37

const uint8_t env_battle_death[] = {
  BATTLE_DEATH_DURATION1, envelope(10, 0, 1),
  BATTLE_DEATH_DURATION1, envelope(9, 0, 1),
  BATTLE_DEATH_DURATION1, envelope(9, 0, 1),
  BATTLE_DEATH_DURATION1, envelope(8, 0, 1),
  BATTLE_DEATH_DURATION1, envelope(8, 0, 1),
  BATTLE_DEATH_DURATION1, envelope(7, 0, 1),
  BATTLE_DEATH_DURATION2, envelope(7, 0, 3),
  BATTLE_DEATH_DURATION1, envelope(12, 0, 3),
  SOUND_END,
};

const uint8_t freq_battle_death[] = {
  BATTLE_DEATH_DURATION1, 0x6B,
  BATTLE_DEATH_DURATION1, 0x39,
  BATTLE_DEATH_DURATION1, 0x05,
  BATTLE_DEATH_DURATION1, 0xD6,
  BATTLE_DEATH_DURATION1, 0x72,
  BATTLE_DEATH_DURATION1, 0x0B,
  BATTLE_DEATH_DURATION2, 0xAC,
  BATTLE_DEATH_DURATION1, 0x58,
  SOUND_END,
};

const uint8_t trigger_battle_death[] = {
  BATTLE_DEATH_DURATION1, 0x87,
  BATTLE_DEATH_DURATION1, 0x87,
  BATTLE_DEATH_DURATION1, 0x87,
  BATTLE_DEATH_DURATION1, 0x86,
  BATTLE_DEATH_DURATION1, 0x86,
  BATTLE_DEATH_DURATION1, 0x86,
  BATTLE_DEATH_DURATION2, 0x85,
  BATTLE_DEATH_DURATION1, 0x83,
  SOUND_END
};

void sfx_battle_death(void) {
  take_channel(SFX_CH1, 210);
  NR10_REG = 0;
  NR11_REG = 0;
  register_init(&nr12, env_battle_death);
  register_init(&nr13, freq_battle_death);
  register_init(&nr14, trigger_battle_death);
}

static const uint8_t freq_monster_fail[] = {
  10, 0xB5,
  10, 0x3B,
  10, 0xB5,
  SOUND_END
};

static const uint8_t trigger_monster_fail[] = {
  10, 0x84,
  10, 0x85,
  10, 0x84,
  SOUND_END
};

void sfx_monster_fail(void) {
  take_channel(SFX_CH1, 50);
  NR10_REG = 0;
  NR11_REG = 0;
  NR12_REG = envelope(13, 0, 1);
  register_init(&nr13, freq_monster_fail);
  register_init(&nr14, trigger_monster_fail);
}

const uint8_t env_action_surge[] = {
  4, envelope(0, 1, 1),
  4, envelope(10, 0, 0),
  4, envelope(10, 0, 0),
  10, envelope(8, 0, 1),
  4, envelope(0, 1, 1),
  4, envelope(10, 0, 0),
  4, envelope(10, 0, 0),
  4, envelope(8, 0, 1),
  SOUND_END
};

const uint8_t freq_action_surge[] = {
  4, noise_freq(1, 0, 0),
  4, noise_freq(2, 0, 1),
  4, noise_freq(3, 0, 2),
  10, noise_freq(4, 0, 3),
  4, noise_freq(1, 0, 0),
  4, noise_freq(2, 0, 1),
  4, noise_freq(3, 0, 2),
  4, noise_freq(4, 0, 3),
  SOUND_END
};

const uint8_t trigger_action_surge[] = {
  4, 0x80,
  4, 0x80,
  4, 0x80,
  10, 0x80,
  4, 0x80,
  4, 0x80,
  4, 0x80,
  4, 0x80,
  SOUND_END
};

void sfx_action_surge(void) {
  take_channel(SFX_CH4, 54);
  NR41_REG = 0;
  register_init(&nr42, env_action_surge);
  register_init(&nr43, freq_action_surge);
  register_init(&nr44, trigger_action_surge);
}

const uint8_t freq_miss[] = {
  12, 0xDA,
  10, 0x15,
  SOUND_END
};

const uint8_t trigger_miss[] = {
  12, 0x83,
  10, 0x84,
  SOUND_END
};

void sfx_miss(void) {
  take_channel(SFX_CH1, 39);
  NR10_REG = 0;
  NR11_REG = 0;
  NR12_REG = envelope(12, 0, 1);
  register_init(&nr13, freq_miss);
  register_init(&nr14, trigger_miss);
}

static const uint8_t freq_heal[] = {
  15, 0x82,
  15, 0x9C,
  15, 0xAC,
  15, 0xBD,
  SOUND_END
};

static const uint8_t trigger_heal[] = {
  15, 0x87,
  15, 0x87,
  15, 0x87,
  15, 0x87,
  SOUND_END
};

static const uint8_t env_heal2[] = {
  30, envelope(0, 0, 1),
  15, envelope(8, 0, 1),
  15, envelope(7, 0, 1),
  15, envelope(6, 0, 1),
  15, envelope(5, 0, 1),
  SOUND_END,
};

static const uint8_t freq_heal2[] = {
  30, 0,
  15, 0x82,
  15, 0x9C,
  15, 0xAC,
  15, 0xBD,
  SOUND_END
};

static const uint8_t trigger_heal2[] = {
  30, 0x00,
  15, 0x87,
  15, 0x87,
  15, 0x87,
  15, 0x87,
  SOUND_END
};

void sfx_heal(void) {
  take_channel(SFX_CH1, 69);
  take_channel(SFX_CH2, 90);
  NR10_REG = 0;
  NR11_REG = 0;
  NR12_REG = envelope(10, 0, 1);
  register_init(&nr13, freq_heal);
  register_init(&nr14, trigger_heal);

  NR21_REG = 0;
  register_init(&nr22, env_heal2);
  register_init(&nr23, freq_heal2);
  register_init(&nr24, trigger_heal2);
}

static const uint8_t freq_big_powerup[] = {
  8, 0x15,
  8, 0x83,
  8, 0xE4,
  8, 0x11,
  8, 0x63,
  SOUND_END
};

static const uint8_t trigger_big_powerup[] = {
  8, 0x84,
  8, 0x84,
  8, 0x84,
  8, 0x85,
  8, 0x85,
  SOUND_END
};

static const uint8_t env_big_powerup2[] = {
  10, envelope(0, 0, 1),
  40, envelope(7, 0, 1),
  1, envelope(2, 0, 1),
  SOUND_END
};

static const uint8_t freq_big_powerup2[] = {
  10, 0,
  8, 0x0B,
  8, 0x41,
  8, 0x72,
  8, 0x88,
  8, 0xB1,
  8, 0x41,
  8, 0x72,
  8, 0x88,
  8, 0xB1,
  SOUND_END
};

static const uint8_t trigger_big_powerup2[] = {
  10, 0,
  8, 0x86,
  8, 0x86,
  8, 0x86,
  8, 0x86,
  8, 0x86,
  8, 0x86,
  8, 0x86,
  8, 0x86,
  8, 0x86,
  SOUND_END
};

void sfx_big_powerup(void) {
  take_channel(SFX_CH1, 56);
  take_channel(SFX_CH2, 82);
  NR10_REG = 0;
  NR11_REG = 0;
  NR12_REG = envelope(10, 0, 1);
  register_init(&nr13, freq_big_powerup);
  register_init(&nr14, trigger_big_powerup);
  NR21_REG = 0b10000000;
  register_init(&nr22, env_big_powerup2);
  register_init(&nr23, freq_big_powerup2);
  register_init(&nr24, trigger_big_powerup2);
}

void sfx_mid_powerup(void) {
  take_channel(SFX_CH1, 66);
  NR10_REG = sweep(7, 0, 7);
  NR11_REG = 0;
  NR12_REG = envelope(13, 0, 3);
  NR13_REG = 0x34;
  NR14_REG = 0x83;
}

void sfx_poison_spray(void) {
  take_channel(SFX_CH4, 52);
  NR41_REG = 0;
  NR42_REG = envelope(12, 0, 2);
  NR43_REG = noise_freq(2, 0, 1);
  NR44_REG = 0x80;
}

const uint8_t monk_strike_envelope[] = {
  40, envelope(0, 0, 1),
  1, envelope(12, 0, 1),
  SOUND_END
};

const uint8_t monk_strike_trigger[] = {
  40, 0,
  1, 0x80,
  SOUND_END
};

void sfx_monk_strike(void) {
  take_channel(SFX_CH1, 26);
  take_channel(SFX_CH4, 67);
  // Punch 1
  NR10_REG = sweep(1, 1, 3);
  NR11_REG = 0;
  NR12_REG = envelope(12, 0, 1);
  NR13_REG = 0x00;
  NR14_REG = 0x87;

  // Punch 2
  NR41_REG = 0;
  register_init(&nr42, monk_strike_envelope);
  NR43_REG = noise_freq(4, 0, 3);
  register_init(&nr44, monk_strike_trigger);
}

static const uint8_t env_evade[] = {
  SFX_STAIRS_DURATION, envelope(9, 0, 1),
  SFX_STAIRS_DURATION, envelope(8, 0, 1),
  SOUND_END
};

static const uint8_t trigger_evade[] = {
  SFX_STAIRS_DURATION, 0xC0,
  SFX_STAIRS_DURATION, 0xC0,
  SOUND_END
};

void sfx_evade(void) {
  take_channel(SFX_CH4, 37);
  NR41_REG = 0x00;
  NR43_REG = (2 << 4)| 3;
  register_init(&nr42, env_evade);
  register_init(&nr44, trigger_evade);
}

static const uint8_t freq_magic_missile[] = {
  15, 0x6B,
  15, 0x7B,
  15, 0x82,
  15, 0xAC,
  SOUND_END
};

static const uint8_t trigger_magic_missile[] = {
  15, 0x87,
  15, 0x87,
  15, 0x87,
  15, 0x87,
  SOUND_END
};

static const uint8_t env_magic_missile2[] = {
  30, envelope(0, 0, 1),
  15, envelope(8, 0, 1),
  15, envelope(7, 0, 1),
  15, envelope(6, 0, 1),
  15, envelope(5, 0, 1),
  SOUND_END,
};

static const uint8_t freq_magic_missile2[] = {
  30, 0,
  15, 0x6B,
  15, 0x7B,
  15, 0x82,
  15, 0xAC,
  SOUND_END
};

static const uint8_t trigger_magic_missile2[] = {
  30, 0x00,
  15, 0x87,
  15, 0x87,
  15, 0x87,
  15, 0x87,
  SOUND_END
};

void sfx_magic_missile(void) {
  take_channel(SFX_CH1, 69);
  take_channel(SFX_CH2, 90);
  NR10_REG = 0;
  NR11_REG = 0;
  NR12_REG = envelope(10, 0, 1);
  register_init(&nr13, freq_magic_missile);
  register_init(&nr14, trigger_magic_missile);

  NR21_REG = 0;
  register_init(&nr22, env_magic_missile2);
  register_init(&nr23, freq_magic_missile2);
  register_init(&nr24, trigger_magic_missile2);
}

static const uint8_t freq_falling[] = {
  2, 0xAC,
  4, 0x82,
  8, 0x7B,
  16, 0x6B,
  32, 0x37,
  SOUND_END
};

static const uint8_t trigger_falling[] = {
  2, 0x87,
  4, 0x87,
  8, 0x87,
  16, 0x87,
  32, 0x87,
  SOUND_END
};

void sfx_falling(void) {
  take_channel(SFX_CH1, 73);
  NR10_REG = 0;
  NR11_REG = 0;
  NR12_REG = envelope(10, 0, 2);
  register_init(&nr13, freq_falling);
  register_init(&nr14, trigger_falling);
}

void sfx_neshacker_presents(void) {
  sfx_magic_missile();
}

const uint8_t noise_title_fire[] = {
  4, noise_freq(8, 0, 1),
  4, noise_freq(8, 0, 1),
  4, noise_freq(8, 0, 1),
  4, noise_freq(8, 0, 1),
  4, noise_freq(8, 0, 1),
  4, noise_freq(8, 0, 1),
  4, noise_freq(7, 0, 1),
  4, noise_freq(6, 0, 1),
  4, noise_freq(5, 0, 1),
  SOUND_END,
};

const uint8_t trigger_title_fire[] = {
  10, 0x80,
  10, 0x80,
  10, 0x80,
  10, 0x80,
  10, 0x80,
  10, 0x80,
  4, 0x80,
  4, 0x80,
  4, 0x80,
  SOUND_END,
};

void sfx_title_fire(void) {
  take_channel(SFX_CH4, 189);
  NR41_REG = 0;
  NR42_REG = envelope(12, 0, 7);
  register_init(&nr43, noise_title_fire);
  register_init(&nr44, trigger_title_fire);
}

void sfx_hero_selected(void) {
  sfx_battle_success();
}

/**
 * A puzzle solved: a chime over the sound of the door it opens.
 */
static const uint8_t env_solved[] = {
  9, envelope(8, 0, 1),
  9, envelope(8, 0, 1),
  9, envelope(8, 0, 1),
  9, envelope(8, 0, 1),
  9, envelope(8, 0, 3),
  SOUND_END
};

static const uint8_t freq_solved[] = {
  9, 0x39,
  9, 0x59,
  9, 0x7B,
  9, 0x90,
  9, 0x9D,
  SOUND_END
};

static const uint8_t trigger_solved[] = {
  9, 0x87,
  9, 0x87,
  9, 0x87,
  9, 0x87,
  9, 0x87,
  SOUND_END
};

static const uint8_t env_solved2[] = {
  12, 8,
  9, envelope(5, 0, 1),
  9, envelope(5, 0, 1),
  9, envelope(5, 0, 1),
  9, envelope(5, 0, 1),
  9, envelope(5, 0, 3),
  SOUND_END
};

static const uint8_t freq_solved2[] = {
  12, 0,
  9, 0x39,
  9, 0x59,
  9, 0x7B,
  9, 0x90,
  9, 0x9D,
  SOUND_END
};

static const uint8_t trigger_solved2[] = {
  12, 0x80,
  9, 0x87,
  9, 0x87,
  9, 0x87,
  9, 0x87,
  9, 0x87,
  SOUND_END
};

void sfx_solved(void) {
  sfx_big_door_open();

  take_channel(SFX_CH1, 110);
  NR10_REG = 0;
  NR11_REG = 0b10000000;
  register_init(&nr12, env_solved);
  register_init(&nr13, freq_solved);
  register_init(&nr14, trigger_solved);

  take_channel(SFX_CH2, 94);
  NR21_REG = 0b10000000;
  register_init(&nr22, env_solved2);
  register_init(&nr23, freq_solved2);
  register_init(&nr24, trigger_solved2);
}

/**
 * A key or the torch out of a chest. It waits for the chest's own sound, which
 * plays on channel 1.
 */
static const uint8_t env_found[] = {
  26, 8,
  9, envelope(8, 0, 1),
  9, envelope(8, 0, 1),
  9, envelope(8, 0, 1),
  9, envelope(9, 0, 3),
  SOUND_END
};

static const uint8_t freq_found[] = {
  26, 0,
  9, 0x59,
  9, 0x7B,
  9, 0x90,
  9, 0xAC,
  SOUND_END
};

static const uint8_t trigger_found[] = {
  26, 0x80,
  9, 0x87,
  9, 0x87,
  9, 0x87,
  9, 0x87,
  SOUND_END
};

void sfx_found(void) {
  take_channel(SFX_CH2, 133);
  NR21_REG = 0b10000000;
  register_init(&nr22, env_found);
  register_init(&nr23, freq_found);
  register_init(&nr24, trigger_found);
}

static const uint8_t noise_torch_out[] = {
  10, noise_freq(1, 0, 1),
  10, noise_freq(3, 0, 1),
  10, noise_freq(5, 0, 1),
  SOUND_END
};

void sfx_torch_out(void) {
  take_channel(SFX_CH4, 48);
  NR41_REG = 0;
  NR42_REG = envelope(11, 0, 2);
  register_init(&nr43, noise_torch_out);
  NR44_REG = 0x80;
}

/**
 * Something that won't budge: a locked door or chest, or a stuck lever.
 */
static const uint8_t noise_locked[] = {
  14, noise_freq(4, 1, 1),
  14, noise_freq(5, 1, 1),
  SOUND_END
};

static const uint8_t trigger_locked[] = {
  14, 0x80,
  14, 0x80,
  SOUND_END
};

void sfx_locked(void) {
  take_channel(SFX_CH4, 42);
  NR41_REG = 0;
  NR42_REG = envelope(10, 0, 1);
  register_init(&nr43, noise_locked);
  register_init(&nr44, trigger_locked);
}

/**
 * Opening a sign, turning a page of text, or closing the box. It never cuts
 * another effect short, so a chime carries on while the player reads.
 */
void sfx_text(void) {
  if (sfx_hold[SFX_CH1])
    return;
  take_channel(SFX_CH1, 8);
  NR10_REG = 0;
  NR11_REG = 0b01000000 | 54;
  NR12_REG = envelope(8, 0, 1);
  NR13_REG = 0x7B;
  NR14_REG = 0xC7;
}

// Boss roars. The dragon roars with sfx_title_fire.

/**
 * Plays a pulse voice from its tables: the volumes, and the two halves of the
 * pitch.
 */
static void play_voice(
  SfxChannel channel,
  uint8_t duty,
  uint8_t *env,
  uint8_t *low,
  uint8_t *high,
  uint8_t updates
) {
  take_channel(channel, updates);
  if (channel == SFX_CH1) {
    NR10_REG = 0;
    NR11_REG = duty;
    register_init(&nr12, env);
    register_init(&nr13, low);
    register_init(&nr14, high);
  } else {
    NR21_REG = duty;
    register_init(&nr22, env);
    register_init(&nr23, low);
    register_init(&nr24, high);
  }
}

static const uint8_t env_goblin[] = {
  40, envelope(13, 0, 0), 1, envelope(13, 0, 2),
  SOUND_END
};

static const uint8_t low_goblin[] = {
  2, hz_low(120), 2, hz_low(95), 2, hz_low(135), 2, hz_low(107), 2, hz_low(151), 2, hz_low(120),
  2, hz_low(169), 2, hz_low(134), 2, hz_low(190), 2, hz_low(139), 2, hz_low(181), 2, hz_low(132),
  2, hz_low(172), 2, hz_low(126), 2, hz_low(164), 2, hz_low(120), 2, hz_low(156), 2, hz_low(114),
  2, hz_low(149), 2, hz_low(109), 2, hz_low(141), 2, hz_low(103), 2, hz_low(135), 2, hz_low(98),
  2, hz_low(128), 2, hz_low(94), 2, hz_low(123), 2, hz_low(91), 2, hz_low(119), 2, hz_low(88),
  2, hz_low(116), 2, hz_low(85), 2, hz_low(112), 2, hz_low(83), 2, hz_low(109), 2, hz_low(80),
  2, hz_low(106), 2, hz_low(78), 2, hz_low(102), 2, hz_low(76), 2, hz_low(99), 2, hz_low(73),
  2, hz_low(96), 2, hz_low(71), 2, hz_low(93),
  SOUND_END
};

static const uint8_t high_goblin[] = {
  2, hz_start(120), 2, hz_high(95), 2, hz_high(135), 2, hz_high(107), 2, hz_high(151), 2, hz_high(120),
  2, hz_high(169), 2, hz_high(134), 2, hz_high(190), 2, hz_high(139), 2, hz_high(181), 2, hz_high(132),
  2, hz_high(172), 2, hz_high(126), 2, hz_high(164), 2, hz_high(120), 2, hz_high(156), 2, hz_high(114),
  2, hz_high(149), 2, hz_high(109), 2, hz_start(141), 2, hz_high(103), 2, hz_high(135), 2, hz_high(98),
  2, hz_high(128), 2, hz_high(94), 2, hz_high(123), 2, hz_high(91), 2, hz_high(119), 2, hz_high(88),
  2, hz_high(116), 2, hz_high(85), 2, hz_high(112), 2, hz_high(83), 2, hz_high(109), 2, hz_high(80),
  2, hz_high(106), 2, hz_high(78), 2, hz_high(102), 2, hz_high(76), 2, hz_high(99), 2, hz_high(73),
  2, hz_high(96), 2, hz_high(71), 2, hz_high(93),
  SOUND_END
};

static const uint8_t env_goblin_noise[] = {
  40, envelope(8, 0, 0), 1, envelope(8, 0, 3),
  SOUND_END
};

static const uint8_t noise_goblin[] = {
  16, noise_freq(6, 0, 1), 16, noise_freq(5, 0, 2), 40, noise_freq(6, 0, 2),
  SOUND_END
};

static const uint8_t trigger_goblin_noise[] = {
  40, 0x80, 1, 0x80,
  SOUND_END
};

/**
 * The goblin: a short, gruff growl.
 */
void sfx_roar_goblin(void) {
  play_voice(SFX_CH1, 0b01000000, env_goblin, low_goblin, high_goblin, 94);
  take_channel(SFX_CH4, 90);
  NR41_REG = 0;
  register_init(&nr42, env_goblin_noise);
  register_init(&nr43, noise_goblin);
  register_init(&nr44, trigger_goblin_noise);
}

static const uint8_t env_owlbear[] = {
  76, envelope(12, 0, 0), 1, envelope(12, 0, 3),
  SOUND_END
};

static const uint8_t low_owlbear[] = {
  3, hz_low(1100), 3, hz_low(1126), 3, hz_low(1451), 3, hz_low(1485), 3, hz_low(1915), 3, hz_low(1865),
  3, hz_low(2073), 3, hz_low(1829), 3, hz_low(2033), 3, hz_low(1793), 3, hz_low(1993), 3, hz_low(1759),
  3, hz_low(1955), 3, hz_low(1725), 3, hz_low(1917), 3, hz_low(1691), 3, hz_low(1880), 3, hz_low(1659),
  3, hz_low(1844), 3, hz_low(1626), 3, hz_low(1808), 3, hz_low(1595), 3, hz_low(1773), 3, hz_low(1564),
  3, hz_low(1694), 1, hz_low(1437), 2, hz_low(1437), 3, hz_low(1536), 3, hz_low(1304), 3, hz_low(1394),
  3, hz_low(1182), 3, hz_low(1264), 3, hz_low(1072), 3, hz_low(1146), 3, hz_low(973), 3, hz_low(1040),
  3, hz_low(882), 3, hz_low(943), 3, hz_low(800), 3, hz_low(855), 3, hz_low(726), 3, hz_low(776),
  3, hz_low(658), 3, hz_low(704), 3, hz_low(597), 3, hz_low(638), 3, hz_low(541), 3, hz_low(579),
  3, hz_low(491), 3, hz_low(525),
  SOUND_END
};

static const uint8_t high_owlbear[] = {
  3, hz_start(1100), 3, hz_high(1126), 3, hz_high(1451), 3, hz_high(1485), 3, hz_high(1915), 3, hz_high(1865),
  3, hz_high(2073), 3, hz_high(1829), 3, hz_high(2033), 3, hz_high(1793), 3, hz_high(1993), 3, hz_high(1759),
  3, hz_high(1955), 3, hz_high(1725), 3, hz_high(1917), 3, hz_high(1691), 3, hz_high(1880), 3, hz_high(1659),
  3, hz_high(1844), 3, hz_high(1626), 3, hz_high(1808), 3, hz_high(1595), 3, hz_high(1773), 3, hz_high(1564),
  3, hz_high(1694), 1, hz_high(1437), 2, hz_start(1437), 3, hz_high(1536), 3, hz_high(1304), 3, hz_high(1394),
  3, hz_high(1182), 3, hz_high(1264), 3, hz_high(1072), 3, hz_high(1146), 3, hz_high(973), 3, hz_high(1040),
  3, hz_high(882), 3, hz_high(943), 3, hz_high(800), 3, hz_high(855), 3, hz_high(726), 3, hz_high(776),
  3, hz_high(658), 3, hz_high(704), 3, hz_high(597), 3, hz_high(638), 3, hz_high(541), 3, hz_high(579),
  3, hz_high(491), 3, hz_high(525),
  SOUND_END
};

static const uint8_t env_owlbear_noise[] = {
  76, envelope(7, 0, 0), 1, envelope(7, 0, 3),
  SOUND_END
};

static const uint8_t noise_owlbear[] = {
  14, noise_freq(3, 0, 1), 60, noise_freq(2, 0, 1), 40, noise_freq(3, 0, 2),
  SOUND_END
};

static const uint8_t trigger_owlbear_noise[] = {
  76, 0x80, 1, 0x80,
  SOUND_END
};

/**
 * The owlbear: a screech that breaks and falls.
 */
void sfx_roar_owlbear(void) {
  play_voice(SFX_CH1, 0b00000000, env_owlbear, low_owlbear, high_owlbear, 150);
  take_channel(SFX_CH4, 120);
  NR41_REG = 0;
  register_init(&nr42, env_owlbear_noise);
  register_init(&nr43, noise_owlbear);
  register_init(&nr44, trigger_owlbear_noise);
}

static const uint8_t env_gcube[] = {
  52, envelope(12, 0, 3), 52, envelope(12, 0, 3),
  SOUND_END
};

static const uint8_t low_gcube[] = {
  2, hz_low(190), 2, hz_low(232), 2, hz_low(282), 2, hz_low(344), 2, hz_low(420), 2, hz_low(361),
  2, hz_low(311), 2, hz_low(267), 2, hz_low(230), 2, hz_low(261), 2, hz_low(296), 2, hz_low(335),
  2, hz_low(380), 2, hz_low(315), 2, hz_low(262), 2, hz_low(217), 2, hz_low(180), 2, hz_low(205),
  2, hz_low(232), 2, hz_low(264), 2, hz_low(300), 2, hz_low(280), 2, hz_low(262), 2, hz_low(245),
  2, hz_low(229), 2, hz_low(214), 2, hz_low(152), 2, hz_low(185), 2, hz_low(226), 2, hz_low(276),
  2, hz_low(336), 2, hz_low(289), 2, hz_low(249), 2, hz_low(214), 2, hz_low(184), 2, hz_low(209),
  2, hz_low(237), 2, hz_low(268), 2, hz_low(304), 2, hz_low(252), 2, hz_low(209), 2, hz_low(174),
  2, hz_low(144), 2, hz_low(172), 2, hz_low(204), 2, hz_low(243), 2, hz_low(290), 2, hz_low(246),
  2, hz_low(209), 2, hz_low(177), 2, hz_low(150), 2, hz_low(165), 2, hz_low(181), 2, hz_low(199),
  2, hz_low(218), 2, hz_low(240), 2, hz_low(212), 2, hz_low(188), 2, hz_low(166), 2, hz_low(147),
  2, hz_low(130), 2, hz_low(138), 2, hz_low(148), 2, hz_low(157), 2, hz_low(167), 2, hz_low(178),
  2, hz_low(190), 2, hz_low(173), 2, hz_low(158), 2, hz_low(145), 2, hz_low(132), 2, hz_low(120),
  2, hz_low(110), 2, hz_low(108), 2, hz_low(106), 2, hz_low(104), 2, hz_low(102), 2, hz_low(100),
  2, hz_low(99), 2, hz_low(97), 2, hz_low(95), 2, hz_low(93), 2, hz_low(92),
  SOUND_END
};

static const uint8_t high_gcube[] = {
  2, hz_start(190), 2, hz_high(232), 2, hz_high(282), 2, hz_high(344), 2, hz_high(420), 2, hz_high(361),
  2, hz_high(311), 2, hz_high(267), 2, hz_high(230), 2, hz_high(261), 2, hz_high(296), 2, hz_high(335),
  2, hz_high(380), 2, hz_high(315), 2, hz_high(262), 2, hz_high(217), 2, hz_high(180), 2, hz_high(205),
  2, hz_high(232), 2, hz_high(264), 2, hz_high(300), 2, hz_high(280), 2, hz_high(262), 2, hz_high(245),
  2, hz_high(229), 2, hz_high(214), 2, hz_start(152), 2, hz_high(185), 2, hz_high(226), 2, hz_high(276),
  2, hz_high(336), 2, hz_high(289), 2, hz_high(249), 2, hz_high(214), 2, hz_high(184), 2, hz_high(209),
  2, hz_high(237), 2, hz_high(268), 2, hz_high(304), 2, hz_high(252), 2, hz_high(209), 2, hz_high(174),
  2, hz_high(144), 2, hz_high(172), 2, hz_high(204), 2, hz_high(243), 2, hz_high(290), 2, hz_high(246),
  2, hz_high(209), 2, hz_high(177), 2, hz_high(150), 2, hz_high(165), 2, hz_high(181), 2, hz_high(199),
  2, hz_high(218), 2, hz_high(240), 2, hz_high(212), 2, hz_high(188), 2, hz_high(166), 2, hz_high(147),
  2, hz_high(130), 2, hz_high(138), 2, hz_high(148), 2, hz_high(157), 2, hz_high(167), 2, hz_high(178),
  2, hz_high(190), 2, hz_high(173), 2, hz_high(158), 2, hz_high(145), 2, hz_high(132), 2, hz_high(120),
  2, hz_high(110), 2, hz_high(108), 2, hz_high(106), 2, hz_high(104), 2, hz_high(102), 2, hz_high(100),
  2, hz_high(99), 2, hz_high(97), 2, hz_high(95), 2, hz_high(93), 2, hz_high(92),
  SOUND_END
};

/**
 * The gelatinous cube: two wobbles of jelly.
 */
void sfx_roar_gcube(void) {
  play_voice(SFX_CH1, 0b10000000, env_gcube, low_gcube, high_gcube, 126);
}

static const uint8_t env_dbeast[] = {
  14, envelope(6, 0, 0), 84, envelope(8, 0, 0), 1, envelope(8, 0, 3),
  SOUND_END
};

static const uint8_t low_dbeast[] = {
  3, hz_low(420), 3, hz_low(476), 3, hz_low(521), 3, hz_low(552), 2, hz_low(583), 1, hz_low(583),
  3, hz_low(634), 3, hz_low(709), 3, hz_low(797), 3, hz_low(867), 3, hz_low(910), 3, hz_low(950),
  3, hz_low(939), 3, hz_low(962), 3, hz_low(994), 3, hz_low(998), 3, hz_low(965), 3, hz_low(924),
  3, hz_low(909), 3, hz_low(930), 3, hz_low(962), 3, hz_low(969), 3, hz_low(939), 3, hz_low(898),
  3, hz_low(881), 3, hz_low(898), 3, hz_low(930), 3, hz_low(940), 3, hz_low(901), 3, hz_low(826),
  3, hz_low(774), 3, hz_low(755), 3, hz_low(749), 2, hz_low(729), 1, hz_low(729), 3, hz_low(682),
  3, hz_low(625), 3, hz_low(584), 3, hz_low(567), 3, hz_low(563), 3, hz_low(549), 3, hz_low(515),
  3, hz_low(473), 3, hz_low(444), 3, hz_low(433), 3, hz_low(434), 3, hz_low(428), 3, hz_low(407),
  3, hz_low(377), 3, hz_low(353), 3, hz_low(343),
  SOUND_END
};

static const uint8_t high_dbeast[] = {
  3, hz_start(420), 3, hz_high(476), 3, hz_high(521), 3, hz_high(552), 2, hz_high(583), 1, hz_start(583),
  3, hz_high(634), 3, hz_high(709), 3, hz_high(797), 3, hz_high(867), 3, hz_high(910), 3, hz_high(950),
  3, hz_high(939), 3, hz_high(962), 3, hz_high(994), 3, hz_high(998), 3, hz_high(965), 3, hz_high(924),
  3, hz_high(909), 3, hz_high(930), 3, hz_high(962), 3, hz_high(969), 3, hz_high(939), 3, hz_high(898),
  3, hz_high(881), 3, hz_high(898), 3, hz_high(930), 3, hz_high(940), 3, hz_high(901), 3, hz_high(826),
  3, hz_high(774), 3, hz_high(755), 3, hz_high(749), 2, hz_high(729), 1, hz_start(729), 3, hz_high(682),
  3, hz_high(625), 3, hz_high(584), 3, hz_high(567), 3, hz_high(563), 3, hz_high(549), 3, hz_high(515),
  3, hz_high(473), 3, hz_high(444), 3, hz_high(433), 3, hz_high(434), 3, hz_high(428), 3, hz_high(407),
  3, hz_high(377), 3, hz_high(353), 3, hz_high(343),
  SOUND_END
};

static const uint8_t env_dbeast2[] = {
  14, envelope(4, 0, 0), 84, envelope(6, 0, 0), 1, envelope(6, 0, 3),
  SOUND_END
};

static const uint8_t low_dbeast2[] = {
  3, hz_low(452), 3, hz_low(508), 3, hz_low(563), 3, hz_low(611), 2, hz_low(653), 1, hz_low(653),
  3, hz_low(692), 3, hz_low(736), 3, hz_low(799), 3, hz_low(884), 3, hz_low(986), 3, hz_low(1092),
  3, hz_low(1090), 3, hz_low(1066), 3, hz_low(1031), 3, hz_low(1000), 3, hz_low(986), 3, hz_low(993),
  3, hz_low(1014), 3, hz_low(1038), 3, hz_low(1047), 3, hz_low(1035), 3, hz_low(1006), 3, hz_low(972),
  3, hz_low(949), 3, hz_low(945), 3, hz_low(959), 3, hz_low(982), 3, hz_low(986), 3, hz_low(945),
  3, hz_low(888), 3, hz_low(824), 3, hz_low(765), 2, hz_low(723), 1, hz_low(723), 3, hz_low(697),
  3, hz_low(682), 3, hz_low(669), 3, hz_low(648), 3, hz_low(615), 3, hz_low(574), 3, hz_low(532),
  3, hz_low(497), 3, hz_low(478), 3, hz_low(469), 3, hz_low(465), 3, hz_low(458), 3, hz_low(443),
  3, hz_low(421), 3, hz_low(394), 3, hz_low(369),
  SOUND_END
};

static const uint8_t high_dbeast2[] = {
  3, hz_start(452), 3, hz_high(508), 3, hz_high(563), 3, hz_high(611), 2, hz_high(653), 1, hz_start(653),
  3, hz_high(692), 3, hz_high(736), 3, hz_high(799), 3, hz_high(884), 3, hz_high(986), 3, hz_high(1092),
  3, hz_high(1090), 3, hz_high(1066), 3, hz_high(1031), 3, hz_high(1000), 3, hz_high(986), 3, hz_high(993),
  3, hz_high(1014), 3, hz_high(1038), 3, hz_high(1047), 3, hz_high(1035), 3, hz_high(1006), 3, hz_high(972),
  3, hz_high(949), 3, hz_high(945), 3, hz_high(959), 3, hz_high(982), 3, hz_high(986), 3, hz_high(945),
  3, hz_high(888), 3, hz_high(824), 3, hz_high(765), 2, hz_high(723), 1, hz_start(723), 3, hz_high(697),
  3, hz_high(682), 3, hz_high(669), 3, hz_high(648), 3, hz_high(615), 3, hz_high(574), 3, hz_high(532),
  3, hz_high(497), 3, hz_high(478), 3, hz_high(469), 3, hz_high(465), 3, hz_high(458), 3, hz_high(443),
  3, hz_high(421), 3, hz_high(394), 3, hz_high(369),
  SOUND_END
};

static const uint8_t env_dbeast_noise[] = {
  20, envelope(2, 0, 0), 78, envelope(4, 0, 0), 1, envelope(5, 0, 3),
  SOUND_END
};

static const uint8_t noise_dbeast[] = {
  80, noise_freq(4, 0, 1), 50, noise_freq(3, 0, 1),
  SOUND_END
};

static const uint8_t trigger_dbeast_noise[] = {
  20, 0x80, 78, 0x80, 1, 0x80,
  SOUND_END
};

/**
 * The displacer beast: a yowl in two voices.
 */
void sfx_roar_dbeast(void) {
  play_voice(SFX_CH1, 0b01000000, env_dbeast, low_dbeast, high_dbeast, 148);
  play_voice(SFX_CH2, 0b01000000, env_dbeast2, low_dbeast2, high_dbeast2, 136);
  take_channel(SFX_CH4, 130);
  NR41_REG = 0;
  register_init(&nr42, env_dbeast_noise);
  register_init(&nr43, noise_dbeast);
  register_init(&nr44, trigger_dbeast_noise);
}

static const uint8_t env_dknight[] = {
  50, envelope(14, 0, 3), 50, envelope(14, 0, 3), 60, envelope(14, 0, 3),
  SOUND_END
};

static const uint8_t low_dknight[] = {
  50, hz_low(196), 50, hz_low(156), 60, hz_low(131),
  SOUND_END
};

static const uint8_t high_dknight[] = {
  50, hz_start(196), 50, hz_start(156), 60, hz_start(131),
  SOUND_END
};

static const uint8_t env_dknight2[] = {
  50, envelope(11, 0, 3), 50, envelope(11, 0, 3), 60, envelope(11, 0, 3),
  SOUND_END
};

static const uint8_t low_dknight2[] = {
  50, hz_low(208), 50, hz_low(165), 60, hz_low(139),
  SOUND_END
};

static const uint8_t high_dknight2[] = {
  50, hz_start(208), 50, hz_start(165), 60, hz_start(139),
  SOUND_END
};

static const uint8_t env_dknight_noise[] = {
  50, envelope(5, 0, 0), 50, envelope(6, 0, 0), 30, envelope(7, 0, 0), 1, envelope(7, 0, 3),
  SOUND_END
};

static const uint8_t noise_dknight[] = {
  20, noise_freq(6, 0, 1), 20, noise_freq(5, 0, 2), 20, noise_freq(5, 0, 1), 20, noise_freq(5, 0, 2), 20, noise_freq(6, 0, 1), 60, noise_freq(6, 0, 2),
  SOUND_END
};

static const uint8_t trigger_dknight_noise[] = {
  50, 0x80, 50, 0x80, 30, 0x80, 1, 0x80,
  SOUND_END
};

/**
 * The death knight: three tolls that sink, over a cold wind.
 */
void sfx_roar_dknight(void) {
  play_voice(SFX_CH1, 0b10000000, env_dknight, low_dknight, high_dknight, 186);
  play_voice(SFX_CH2, 0b10000000, env_dknight2, low_dknight2, high_dknight2, 168);
  take_channel(SFX_CH4, 174);
  NR41_REG = 0;
  register_init(&nr42, env_dknight_noise);
  register_init(&nr43, noise_dknight);
  register_init(&nr44, trigger_dknight_noise);
}

static const uint8_t env_mflayer[] = {
  100, envelope(11, 0, 0), 1, envelope(11, 0, 3),
  SOUND_END
};

static const uint8_t low_mflayer[] = {
  3, hz_low(440), 3, hz_low(488), 3, hz_low(497), 3, hz_low(486), 3, hz_low(507), 3, hz_low(568),
  3, hz_low(619), 3, hz_low(618), 3, hz_low(609), 3, hz_low(650), 3, hz_low(732), 3, hz_low(780),
  3, hz_low(767), 3, hz_low(768), 3, hz_low(839), 3, hz_low(910), 3, hz_low(861), 3, hz_low(765),
  3, hz_low(711), 3, hz_low(719), 3, hz_low(724), 3, hz_low(669), 3, hz_low(595), 3, hz_low(567),
  3, hz_low(579), 3, hz_low(572), 3, hz_low(518), 3, hz_low(465), 3, hz_low(454), 3, hz_low(465),
  3, hz_low(471), 3, hz_low(454), 3, hz_low(446), 1, hz_low(479), 2, hz_low(479), 3, hz_low(525),
  3, hz_low(533), 3, hz_low(510), 3, hz_low(513), 3, hz_low(559), 3, hz_low(605), 3, hz_low(600),
  3, hz_low(576), 3, hz_low(592), 3, hz_low(652), 3, hz_low(692), 3, hz_low(674), 3, hz_low(653),
  3, hz_low(688), 3, hz_low(759), 3, hz_low(786), 3, hz_low(756), 3, hz_low(746), 3, hz_low(802),
  3, hz_low(878), 3, hz_low(889),
  SOUND_END
};

static const uint8_t high_mflayer[] = {
  3, hz_start(440), 3, hz_high(488), 3, hz_high(497), 3, hz_high(486), 3, hz_high(507), 3, hz_high(568),
  3, hz_high(619), 3, hz_high(618), 3, hz_high(609), 3, hz_high(650), 3, hz_high(732), 3, hz_high(780),
  3, hz_high(767), 3, hz_high(768), 3, hz_high(839), 3, hz_high(910), 3, hz_high(861), 3, hz_high(765),
  3, hz_high(711), 3, hz_high(719), 3, hz_high(724), 3, hz_high(669), 3, hz_high(595), 3, hz_high(567),
  3, hz_high(579), 3, hz_high(572), 3, hz_high(518), 3, hz_high(465), 3, hz_high(454), 3, hz_high(465),
  3, hz_high(471), 3, hz_high(454), 3, hz_high(446), 1, hz_high(479), 2, hz_start(479), 3, hz_high(525),
  3, hz_high(533), 3, hz_high(510), 3, hz_high(513), 3, hz_high(559), 3, hz_high(605), 3, hz_high(600),
  3, hz_high(576), 3, hz_high(592), 3, hz_high(652), 3, hz_high(692), 3, hz_high(674), 3, hz_high(653),
  3, hz_high(688), 3, hz_high(759), 3, hz_high(786), 3, hz_high(756), 3, hz_high(746), 3, hz_high(802),
  3, hz_high(878), 3, hz_high(889),
  SOUND_END
};

static const uint8_t env_mflayer2[] = {
  100, envelope(10, 0, 0), 1, envelope(10, 0, 3),
  SOUND_END
};

static const uint8_t low_mflayer2[] = {
  3, hz_low(440), 3, hz_low(444), 3, hz_low(411), 3, hz_low(366), 3, hz_low(347), 3, hz_low(354),
  3, hz_low(351), 3, hz_low(319), 3, hz_low(286), 3, hz_low(278), 3, hz_low(285), 3, hz_low(276),
  3, hz_low(247), 3, hz_low(225), 3, hz_low(223), 3, hz_low(235), 3, hz_low(245), 3, hz_low(241),
  3, hz_low(247), 3, hz_low(275), 3, hz_low(306), 3, hz_low(312), 3, hz_low(306), 3, hz_low(322),
  3, hz_low(363), 3, hz_low(395), 3, hz_low(395), 3, hz_low(392), 3, hz_low(422), 3, hz_low(476),
  3, hz_low(479), 3, hz_low(433), 3, hz_low(400), 1, hz_low(403), 2, hz_low(403), 3, hz_low(415),
  3, hz_low(395), 3, hz_low(355), 3, hz_low(335), 3, hz_low(343), 3, hz_low(348), 3, hz_low(325),
  3, hz_low(292), 3, hz_low(282), 3, hz_low(292), 3, hz_low(291), 3, hz_low(266), 3, hz_low(242),
  3, hz_low(240), 3, hz_low(248), 3, hz_low(241), 3, hz_low(218), 3, hz_low(202), 3, hz_low(204),
  3, hz_low(209), 3, hz_low(199),
  SOUND_END
};

static const uint8_t high_mflayer2[] = {
  3, hz_start(440), 3, hz_high(444), 3, hz_high(411), 3, hz_high(366), 3, hz_high(347), 3, hz_high(354),
  3, hz_high(351), 3, hz_high(319), 3, hz_high(286), 3, hz_high(278), 3, hz_high(285), 3, hz_high(276),
  3, hz_high(247), 3, hz_high(225), 3, hz_high(223), 3, hz_high(235), 3, hz_high(245), 3, hz_high(241),
  3, hz_high(247), 3, hz_high(275), 3, hz_high(306), 3, hz_high(312), 3, hz_high(306), 3, hz_high(322),
  3, hz_high(363), 3, hz_high(395), 3, hz_high(395), 3, hz_high(392), 3, hz_high(422), 3, hz_high(476),
  3, hz_high(479), 3, hz_high(433), 3, hz_high(400), 1, hz_high(403), 2, hz_start(403), 3, hz_high(415),
  3, hz_high(395), 3, hz_high(355), 3, hz_high(335), 3, hz_high(343), 3, hz_high(348), 3, hz_high(325),
  3, hz_high(292), 3, hz_high(282), 3, hz_high(292), 3, hz_high(291), 3, hz_high(266), 3, hz_high(242),
  3, hz_high(240), 3, hz_high(248), 3, hz_high(241), 3, hz_high(218), 3, hz_high(202), 3, hz_high(204),
  3, hz_high(209), 3, hz_high(199),
  SOUND_END
};

/**
 * The mind flayer: two voices that slide apart and back.
 */
void sfx_roar_mflayer(void) {
  play_voice(SFX_CH1, 0b01000000, env_mflayer, low_mflayer, high_mflayer, 168);
  play_voice(SFX_CH2, 0b00000000, env_mflayer2, low_mflayer2, high_mflayer2, 162);
}

static const uint8_t env_beholder[] = {
  20, envelope(4, 0, 0), 20, envelope(5, 0, 0), 20, envelope(6, 0, 0), 20, envelope(7, 0, 0), 20, envelope(8, 0, 0), 1, envelope(9, 0, 2),
  SOUND_END
};

static const uint8_t low_beholder[] = {
  2, hz_low(150), 2, hz_low(194), 2, hz_low(159), 2, hz_low(205), 2, hz_low(168), 2, hz_low(217),
  2, hz_low(177), 2, hz_low(229), 2, hz_low(187), 2, hz_low(243), 2, hz_low(198), 2, hz_low(256),
  2, hz_low(209), 2, hz_low(271), 2, hz_low(221), 2, hz_low(286), 2, hz_low(234), 2, hz_low(303),
  2, hz_low(247), 2, hz_low(320), 2, hz_low(261), 2, hz_low(338), 2, hz_low(276), 2, hz_low(358),
  2, hz_low(292), 2, hz_low(378), 2, hz_low(308), 2, hz_low(400), 2, hz_low(326), 2, hz_low(422),
  2, hz_low(345), 2, hz_low(446), 2, hz_low(364), 2, hz_low(472), 2, hz_low(385), 2, hz_low(499),
  2, hz_low(407), 2, hz_low(527), 2, hz_low(430), 2, hz_low(557), 2, hz_low(455), 2, hz_low(589),
  2, hz_low(481), 2, hz_low(623), 2, hz_low(508), 2, hz_low(658), 2, hz_low(537), 2, hz_low(696),
  2, hz_low(568), 2, hz_low(735), 2, hz_low(600), 2, hz_low(1890), 2, hz_low(1349), 2, hz_low(1529),
  2, hz_low(1091), 2, hz_low(1237), 2, hz_low(883), 2, hz_low(1000), 2, hz_low(714), 2, hz_low(809),
  2, hz_low(578), 2, hz_low(654), 2, hz_low(467), 2, hz_low(529), 2, hz_low(378), 2, hz_low(428),
  2, hz_low(306), 2, hz_low(346), 2, hz_low(247), 2, hz_low(280),
  SOUND_END
};

static const uint8_t high_beholder[] = {
  2, hz_start(150), 2, hz_high(194), 2, hz_high(159), 2, hz_high(205), 2, hz_high(168), 2, hz_high(217),
  2, hz_high(177), 2, hz_high(229), 2, hz_high(187), 2, hz_high(243), 2, hz_start(198), 2, hz_high(256),
  2, hz_high(209), 2, hz_high(271), 2, hz_high(221), 2, hz_high(286), 2, hz_high(234), 2, hz_high(303),
  2, hz_high(247), 2, hz_high(320), 2, hz_start(261), 2, hz_high(338), 2, hz_high(276), 2, hz_high(358),
  2, hz_high(292), 2, hz_high(378), 2, hz_high(308), 2, hz_high(400), 2, hz_high(326), 2, hz_high(422),
  2, hz_start(345), 2, hz_high(446), 2, hz_high(364), 2, hz_high(472), 2, hz_high(385), 2, hz_high(499),
  2, hz_high(407), 2, hz_high(527), 2, hz_high(430), 2, hz_high(557), 2, hz_start(455), 2, hz_high(589),
  2, hz_high(481), 2, hz_high(623), 2, hz_high(508), 2, hz_high(658), 2, hz_high(537), 2, hz_high(696),
  2, hz_high(568), 2, hz_high(735), 2, hz_start(600), 2, hz_high(1890), 2, hz_high(1349), 2, hz_high(1529),
  2, hz_high(1091), 2, hz_high(1237), 2, hz_high(883), 2, hz_high(1000), 2, hz_high(714), 2, hz_high(809),
  2, hz_high(578), 2, hz_high(654), 2, hz_high(467), 2, hz_high(529), 2, hz_high(378), 2, hz_high(428),
  2, hz_high(306), 2, hz_high(346), 2, hz_high(247), 2, hz_high(280),
  SOUND_END
};

static const uint8_t env_beholder2[] = {
  20, envelope(3, 0, 0), 20, envelope(4, 0, 0), 20, envelope(5, 0, 0), 20, envelope(6, 0, 0), 20, envelope(7, 0, 0), 1, envelope(8, 0, 2),
  SOUND_END
};

static const uint8_t low_beholder2[] = {
  4, hz_low(159), 4, hz_low(168), 4, hz_low(178), 4, hz_low(188), 4, hz_low(198), 4, hz_low(210),
  4, hz_low(222), 4, hz_low(234), 4, hz_low(248), 4, hz_low(262), 4, hz_low(277), 4, hz_low(293),
  4, hz_low(309), 4, hz_low(327), 4, hz_low(346), 4, hz_low(365), 4, hz_low(386), 4, hz_low(408),
  4, hz_low(431), 4, hz_low(456), 4, hz_low(482), 4, hz_low(509), 4, hz_low(539), 4, hz_low(569),
  4, hz_low(602), 4, hz_low(636), 4, hz_low(905), 4, hz_low(741), 4, hz_low(607), 4, hz_low(497),
  4, hz_low(407), 4, hz_low(333), 4, hz_low(273), 4, hz_low(224), 4, hz_low(183),
  SOUND_END
};

static const uint8_t high_beholder2[] = {
  4, hz_start(159), 4, hz_high(168), 4, hz_high(178), 4, hz_high(188), 4, hz_high(198), 4, hz_start(210),
  4, hz_high(222), 4, hz_high(234), 4, hz_high(248), 4, hz_high(262), 4, hz_start(277), 4, hz_high(293),
  4, hz_high(309), 4, hz_high(327), 4, hz_high(346), 4, hz_start(365), 4, hz_high(386), 4, hz_high(408),
  4, hz_high(431), 4, hz_high(456), 4, hz_start(482), 4, hz_high(509), 4, hz_high(539), 4, hz_high(569),
  4, hz_high(602), 4, hz_start(636), 4, hz_high(905), 4, hz_high(741), 4, hz_high(607), 4, hz_high(497),
  4, hz_high(407), 4, hz_high(333), 4, hz_high(273), 4, hz_high(224), 4, hz_high(183),
  SOUND_END
};

static const uint8_t env_beholder_noise[] = {
  100, envelope(3, 0, 0), 1, envelope(8, 0, 3),
  SOUND_END
};

static const uint8_t noise_beholder[] = {
  100, noise_freq(4, 0, 1), 12, noise_freq(3, 0, 1), 24, noise_freq(4, 0, 1),
  SOUND_END
};

static const uint8_t trigger_beholder_noise[] = {
  100, 0x80, 1, 0x80,
  SOUND_END
};

/**
 * The beholder: a stare that builds to a flash.
 */
void sfx_roar_beholder(void) {
  play_voice(SFX_CH1, 0b10000000, env_beholder, low_beholder, high_beholder, 138);
  play_voice(SFX_CH2, 0b10000000, env_beholder2, low_beholder2, high_beholder2, 134);
  take_channel(SFX_CH4, 150);
  NR41_REG = 0;
  register_init(&nr42, env_beholder_noise);
  register_init(&nr43, noise_beholder);
  register_init(&nr44, trigger_beholder_noise);
}

void sfx_test(void) {
  sfx_falling();

  // NR10_REG = sweep(7, 0, 7);
  // NR11_REG = 0;
  // NR12_REG = envelope(10, 0, 1);
  // NR13_REG = 0x2C;
  // NR14_REG = 0x80;

  // NR10_REG = sweep(7, 0, 5);
  // NR11_REG = 0;
  // NR12_REG = envelope(14, 0, 2);
  // NR13_REG = 0x9B;
  // NR14_REG = 0x80;

  // NR10_REG = sweep(7, 0, 5);
  // NR12_REG = envelope(14, 0, 2);


  // Punch 1
  // NR10_REG = sweep(1, 1, 3);
  // NR11_REG = 0;
  // NR12_REG = envelope(10, 0, 1);
  // NR13_REG = 0x00;
  // NR14_REG = 0x87;

  // Punch 2
  // NR41_REG = 0;
  // NR42_REG = envelope(12, 0, 1);
  // NR43_REG = noise_freq(4, 0, 3);
  // NR44_REG = 0x80;

  // Boingg 2
  // NR10_REG = sweep(7, 0, 7);
  // NR11_REG = 0;
  // NR12_REG = envelope(14, 0, 2);
  // NR13_REG = 0x9B;
  // NR14_REG = 0x80;

  // Boingg
  // NR10_REG = sweep(7, 0, 7);
  // NR11_REG = 0;
  // NR12_REG = envelope(13, 0, 1);
  // NR13_REG = 0x68;
  // NR14_REG = 0x82;

  // "Hard Fall"
  // NR10_REG = sweep(7, 1, 7);
  // NR11_REG = 0;
  // NR12_REG = envelope(15, 0, 7);
  // NR13_REG = 0x68;
  // NR14_REG = 0x85;

  // "Brrrrunnn" Sound
  // NR10_REG = sweep(5, 1, 7);
  // NR11_REG = 0;
  // NR12_REG = envelope(15, 0, 7);
  // NR13_REG = 0xFF;
  // NR14_REG = 0x84;

  // "Zip Up" Sound
  // NR10_REG = sweep(2, 0, 7);
  // NR11_REG = 0;
  // NR12_REG = envelope(15, 0, 7);
  // NR13_REG = 0xFF;
  // NR14_REG = 0x80;

  // "Rip" Sound
  // NR10_REG = sweep(1, 0, 7);
  // NR11_REG = 0;
  // NR12_REG = envelope(15, 0, 7);
  // NR13_REG = 0xFF;
  // NR14_REG = 0x82;
}
