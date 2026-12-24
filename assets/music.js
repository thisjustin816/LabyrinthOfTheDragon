/**
 * The game's songs. `tools/music2c` compiles them into data/songs.c for the
 * player in src/music.c.
 *
 * A bar is 16 rows. A melody bar is a string of `note:rows`, with `-` for a
 * rest and `@name` to change instrument. A drum bar has one character a row: a
 * drum's letter, or `.` for nothing.
 *
 *   harmony  channel 1, which most sound effects interrupt
 *   lead     channel 2, which few of them do
 *   bass     wave channel, which none do
 *   drums    noise channel
 *
 * Effects reach volume 15. The music stays well below that so they stand out.
 */

/**
 * Pulse channels: `duty` is NRx1 (0x00 is 12.5%, 0x40 is 25%, 0x80 is 50%),
 * `envelope` is NRx2 (volume, then 64ths of a second for each step down), and
 * `vibrato` is how many 128ths of a second pass before it starts.
 */
const pulse = {
  horn: { duty: 0x80, envelope: 0x67, vibrato: 40 },
  flute: { duty: 0x80, envelope: 0x57, vibrato: 48 },
  blade: { duty: 0x40, envelope: 0x66, vibrato: 30 },
  stab: { duty: 0x40, envelope: 0x62, vibrato: 0 },
  harp: { duty: 0x40, envelope: 0x44, vibrato: 0 },
  drip: { duty: 0x00, envelope: 0x53, vibrato: 0 },
  chug: { duty: 0x00, envelope: 0x52, vibrato: 0 },
};

/**
 * Wave channel levels: 0x20 is full, 0x40 half, 0x60 a quarter. `drop` starts
 * the note high and lets it fall, which sounds like a drum under the note.
 */
const wave = {
  hold: { level: 0x40, decay: 0, sustain: 0x40, drop: 0 },
  pluck: { level: 0x40, decay: 40, sustain: 0x60, drop: 0 },
  thump: { level: 0x20, decay: 6, sustain: 0x40, drop: 1 },
  pulse: { level: 0x40, decay: 9, sustain: 0x60, drop: 0 },
};

/**
 * Drums: NR42 and NR43.
 */
const drums = {
  k: { envelope: 0x61, noise: 0x66 }, // Kick, under a `thump` bass note
  s: { envelope: 0x71, noise: 0x35 }, // Snare
  g: { envelope: 0x41, noise: 0x35 }, // Quiet snare
  h: { envelope: 0x31, noise: 0x08 }, // Hat
  o: { envelope: 0x33, noise: 0x10 }, // Open hat
  t: { envelope: 0x62, noise: 0x54 }, // Tom
  f: { envelope: 0x33, noise: 0x73 }, // Footfall
};

/**
 * The wave channel's 32 samples: a rounded saw, whose overtones carry the low
 * notes on a small speaker.
 */
const bassWave = '8BDEFFEEDCCBBAA99877665544332110';

/** A bar that plays the notes in turn, all the same length. */
const run = (notes, rows = 2) =>
  notes.split(' ').map(note => `${note}:${rows}`).join(' ');

/** The bar `n` times. */
const times = (n, bar) => Array(n).fill(bar);

//------------------------------------------------------------------------------
// Title: D minor, a slow march
//------------------------------------------------------------------------------

const march = 'k..gs...k.k.s.gg';
const marchFill = 'k..gs...k.ttt.ss';

/** The dragon's theme, which its fight plays too. */
const dragonTheme = [
  'D4:4 A4:8 G4:2 A4:2', 'Bb4:6 A4:2 F4:4 D4:4',
  'E4:4 G4:8 F4:2 G4:2', 'A4:6 G4:2 F4:4 E4:4',
  'D4:4 Bb4:8 A4:2 Bb4:2', 'D5:6 C5:2 A4:4 F4:4',
  'Bb4:6 G4:2 Eb4:4 G4:4', 'A4:8 C#5:4 E5:4',
];

const title = {
  id: 'SONG_TITLE',
  rowUpdates: 19,
  intro: {
    harmony: ['@harp -:16', run('D3 F3 A3 F3 D3 F3 A3 F3'),
      run('D3 G3 Bb3 G3 D3 G3 Bb3 G3'), run('C#3 E3 A3 E3 C#3 E3 G3 A3')],
    lead: ['@horn -:16', '-:8 D4:4 Eb4:4', 'D4:12 Bb3:4', 'A3:4 C#4:4 E4:4 G4:4'],
    bass: ['@hold D2:16', 'D2:16', 'G2:16', 'A2:12 @thump A2:2 A2:2'],
    drums: ['................', '................',
      't.......t.......', 't...t...t.t.tttt'],
  },
  loop: {
    harmony: [
      run('D3 A3 F3 A3 D3 A3 F3 A3'), run('D3 Bb3 F3 Bb3 D3 Bb3 F3 Bb3'),
      run('E3 C4 G3 C4 E3 C4 G3 C4'), run('F3 A3 D3 A3 F3 A3 D3 A3'),
      run('G3 Bb3 D3 Bb3 G3 Bb3 D3 Bb3'), run('F3 A3 D3 A3 F3 A3 D3 A3'),
      run('Eb3 Bb3 G3 Bb3 Eb3 Bb3 G3 Bb3'), run('E3 A3 C#4 A3 E3 A3 C#4 A3'),

      run('F3 C4 A3 C4 F3 C4 A3 C4'), run('E3 C4 G3 C4 E3 C4 G3 C4'),
      run('G3 D4 Bb3 D4 G3 D4 Bb3 D4'), run('F3 D4 A3 D4 F3 D4 A3 D4'),
      run('F3 Bb3 D4 Bb3 F3 Bb3 D4 Bb3'), run('G3 Bb3 D3 Bb3 G3 Bb3 D3 Bb3'),
      run('E3 A3 C#4 A3 E3 A3 C#4 A3'), run('G3 A3 C#4 A3 G3 A3 E3 C#3'),
    ],
    lead: [
      ...dragonTheme,

      'A4:4 C5:4 F5:8', 'E5:6 D5:2 C5:8',
      'Bb4:4 D5:4 G5:6 F5:2', 'F5:4 E5:4 D5:8',
      'D5:6 C5:2 Bb4:4 D5:4', 'Bb4:6 A4:2 G4:4 Bb4:4',
      'A4:6 Bb4:2 A4:4 G4:2 E4:2', 'C#5:4 E5:4 A4:8',
    ],
    bass: [
      ...['D2 A2', 'Bb1 F2', 'C2 G2', 'D2 A2', 'G2 D2', 'D2 A2', 'Eb2 Bb1', 'A1 E2',
        'F2 C2', 'C2 G2', 'G2 D2', 'D2 A2', 'Bb1 F2', 'G2 D2', 'A2 E2'].map(pair => {
        const [root, fifth] = pair.split(' ');
        return `@thump ${root}:6 @pluck ${root}:2 @thump ${root}:2 ${root}:2 @pluck ${fifth}:4`;
      }),
      '@thump A2:6 @pluck A2:2 @thump A2:2 G2:2 E2:2 C#2:2',
    ],
    drums: [...times(7, march), marchFill, ...times(7, march), marchFill],
  },
};

//------------------------------------------------------------------------------
// Dungeon: E minor, sparse, to sit under a lot of walking
//------------------------------------------------------------------------------

const step = 'f.......f.......';
const stepDrip = 'f.......f.....h.';

const dungeon = {
  id: 'SONG_DUNGEON',
  rowUpdates: 22,
  loop: {
    harmony: [
      '@drip ' + run('E3 B3 E4 G4 F#4 B3 E4 B3'), run('E3 B3 E4 G4 F#4 B3 E4 B3'),
      run('C3 G3 E4 G4 B3 G3 E4 G3'), run('C3 G3 E4 G4 B3 G3 E4 G3'),
      run('A3 C4 E4 A4 G4 C4 E4 C4'), run('A3 C4 E4 A4 G4 C4 E4 C4'),
      run('B3 D#4 F#4 A4 F#4 D#4 F#4 B3'), run('B3 D#4 F#4 A4 F#4 D#4 A3 F#3'),

      run('E3 B3 E4 G4 F#4 B3 E4 B3'), run('D3 A3 D4 F#4 E4 A3 D4 A3'),
      run('C3 G3 E4 G4 B3 G3 E4 G3'), run('B2 G3 D4 G4 D4 G3 D4 G3'),
      run('A3 C4 E4 A4 G4 C4 E4 C4'), run('E3 B3 E4 G4 F#4 B3 E4 B3'),
      run('F3 C4 F4 A4 G4 C4 F4 C4'), run('B3 D#4 F#4 A4 F#4 D#4 A3 F#3'),

      'E4:2 -:6 B3:2 -:6', 'F4:2 -:6 C4:2 -:2 A3:2 -:2',
      'E4:2 -:6 B3:2 -:6', 'F4:2 -:6 C4:2 -:2 A3:2 -:2',
      run('D3 A3 D4 F4 D4 A3 D4 A3'), run('A3 C4 E4 A4 G4 C4 E4 C4'),
      run('F3 C4 F4 A4 G4 C4 F4 C4'), run('B3 D#4 F#4 A4 F#4 D#4 F#4 B3'),

      run('E3 B3 E4 G4 F#4 B3 E4 B3'), run('C3 G3 E4 G4 B3 G3 E4 G3'),
      run('A3 C4 E4 A4 G4 C4 E4 C4'), run('B3 D#4 F#4 A4 F#4 D#4 F#4 B3'),
      run('E3 B3 E4 G4 F#4 B3 E4 B3'), run('F3 C4 F4 A4 G4 C4 F4 C4'),
      run('B3 D#4 F#4 A4 F#4 D#4 A3 F#3'), 'E3:2 B3:2 E4:2 G4:2 F#4:8',
    ],
    lead: [
      '@flute -:16', '-:8 B4:6 A4:2', 'B4:12 -:4', '-:8 G4:4 B4:4',
      'C5:8 B4:4 A4:4', 'E5:10 -:6', 'D#5:6 C5:2 B4:8', '-:16',

      'E5:8 D5:4 B4:4', 'A4:8 F#4:4 A4:4', 'G4:6 A4:2 B4:8', 'D5:12 -:4',
      'C5:6 B4:2 A4:4 C5:4', 'B4:12 -:4', 'A4:6 C5:2 F5:4 E5:4', 'D#5:12 -:4',

      '-:16', '-:8 C5:2 -:2 A4:2 -:2', '-:16', '-:8 F5:2 -:2 C5:2 -:2',
      'D5:6 E5:2 F5:4 A4:4', 'E5:8 C5:4 A4:4', 'C5:6 B4:2 A4:8', 'A4:4 B4:4 D#5:8',

      'E5:8 F#5:4 G5:4', 'G5:6 F#5:2 E5:8', 'C5:6 B4:2 A4:4 E5:4', 'D#5:8 F#5:4 D#5:4',
      'E5:6 D5:2 B4:8', 'A4:6 C5:2 F5:4 E5:4', 'D#5:6 C5:2 B4:4 A4:4', 'B4:12 -:4',
    ],
    bass: [
      '@pluck E2:14 -:2', 'E2:12 D2:2 -:2', 'C2:14 -:2', 'C2:12 G2:2 -:2',
      'A2:14 -:2', 'A2:12 C3:2 -:2', 'B2:14 -:2', 'B2:8 A2:4 F#2:2 -:2',

      'E2:14 -:2', 'D2:14 -:2', 'C2:14 -:2', 'B1:14 -:2',
      'A2:14 -:2', 'E2:14 -:2', 'F2:14 -:2', 'B2:8 A2:4 F#2:2 -:2',

      'E2:6 G2:2 F2:4 E2:2 -:2', 'F2:6 A2:2 G2:4 F2:2 -:2',
      'E2:6 G2:2 F2:4 E2:2 -:2', 'F2:6 A2:2 G2:4 F2:2 -:2',
      'D2:14 -:2', 'A2:14 -:2', 'F2:14 -:2', 'B2:8 A2:4 F#2:2 -:2',

      'E2:14 -:2', 'C2:14 -:2', 'A2:14 -:2', 'B2:14 -:2',
      'E2:14 -:2', 'F2:14 -:2', 'B2:8 F#2:6 -:2', 'E2:14 -:2',
    ],
    drums: [
      ...times(3, step), stepDrip, ...times(3, step), stepDrip,
      ...times(3, step), stepDrip, ...times(3, step), stepDrip,
      'f.............h.', 'f.........h.....', 'f.............h.', 'f.....h.........',
      ...times(3, step), stepDrip, ...times(3, step), stepDrip,
      ...times(3, step), 'f...............',
    ],
  },
};

//------------------------------------------------------------------------------
// Battle: A minor, fast
//------------------------------------------------------------------------------

const drive = 'k.h.s.h.k.k.s.h.';
const driveFill = 'k.h.s.h.s.sgs.ss';

/** Eighths on the root and its octave, with the kicks on `drive`'s kicks. */
const gallop = (low, high) =>
  `@thump ${low}:2 @pulse ${high}:2 ${low}:2 ${high}:2 ` +
  `@thump ${low}:2 ${low}:2 @pulse ${low}:2 ${high}:2`;

/** Off-beat broken chord. */
const chop = (a, b, c) =>
  `-:2 ${a}:1 ${b}:1 ${c}:2 ${b}:2 -:2 ${a}:1 ${b}:1 ${c}:2 ${b}:2`;

const battle = {
  id: 'SONG_BATTLE',
  rowUpdates: 13,
  intro: {
    harmony: ['@chug ' + run('A3 G#3 A3 C4 B3 G#3 E3 G#3'), run('A3 B3 C4 D4 D#4 E4 G#4 B4')],
    lead: ['@stab ' + run('A4 G#4 A4 C5 B4 G#4 E4 G#4'), run('A4 B4 C5 D5 D#5 E5 G#5 B5')],
    bass: ['@thump A2:4 A2:4 E2:4 E2:4', 'A2:4 A2:4 E2:2 E2:2 E2:2 E2:2'],
    drums: ['k...k...s...s...', 'k...k...s.s.ssss'],
  },
  loop: {
    harmony: [
      ...[['E3', 'A3', 'C4'], ['E3', 'A3', 'C4'], ['F3', 'A3', 'C4'], ['G3', 'B3', 'D4'],
        ['E3', 'A3', 'C4'], ['E3', 'A3', 'C4'], ['F3', 'A3', 'C4'], ['E3', 'G#3', 'B3'],
        ['D3', 'F3', 'A3'], ['E3', 'A3', 'C4'], ['E3', 'G#3', 'B3'], ['E3', 'A3', 'C4'],
        ['D3', 'F3', 'A3'], ['E3', 'A3', 'C4'], ['F3', 'A3', 'C4'], ['E3', 'G#3', 'B3'],
      ].map(chord => chop(...chord)),
      'A3:2 -:2 A3:2 C4:2 -:2 A3:2 D#4:2 D4:2', 'C4:2 A3:2 -:2 G3:2 A3:4 -:4',
      'A3:2 -:2 A3:2 C4:2 -:2 A3:2 D#4:2 D4:2', 'C4:2 D4:2 -:2 D#4:2 E4:4 -:4',
      chop('E3', 'A3', 'C4'), chop('D3', 'G3', 'B3'),
      chop('C3', 'F3', 'A3'), run('E3 G#3 B3 E4 D4 B3 G#3 E3'),
    ],
    lead: [
      '@blade A4:4 C5:2 E5:6 D5:2 C5:2', 'B4:4 C5:2 A4:6 -:4',
      'C5:4 A4:2 F5:6 E5:2 D5:2', 'B4:4 D5:2 G5:6 F5:2 D5:2',
      'E5:4 C5:2 A5:6 G5:2 E5:2', 'D5:4 E5:2 C5:6 -:4',
      'A4:2 C5:2 F5:4 E5:4 C5:4', 'B4:4 G#4:4 E5:6 -:2',

      'F5:6 E5:2 D5:4 A4:4', 'E5:6 D5:2 C5:4 A4:4',
      'G#4:4 B4:4 D5:4 E5:4', 'C5:4 B4:2 A4:10',
      'D5:2 E5:2 F5:4 A5:8', 'G5:2 F5:2 E5:4 C5:8',
      'A4:4 C5:4 F5:4 A5:4', 'G#5:8 E5:4 B4:4',

      '@stab A4:2 -:2 A4:2 C5:2 -:2 A4:2 D#5:2 D5:2', 'C5:2 A4:2 -:2 G4:2 A4:4 -:4',
      'A4:2 -:2 A4:2 C5:2 -:2 A4:2 D#5:2 D5:2', 'C5:2 D5:2 -:2 D#5:2 E5:4 -:4',
      '@blade A5:6 G5:2 E5:4 C5:4', 'G5:6 F5:2 D5:4 B4:4',
      'F5:6 E5:2 C5:4 A4:4', 'G#4:4 B4:4 E5:4 G#5:4',
    ],
    bass: [
      gallop('A1', 'A2'), gallop('A1', 'A2'), gallop('F2', 'F3'), gallop('G2', 'G3'),
      gallop('A1', 'A2'), gallop('A1', 'A2'), gallop('F2', 'F3'), gallop('E2', 'E3'),
      gallop('D2', 'D3'), gallop('A1', 'A2'), gallop('E2', 'E3'), gallop('A1', 'A2'),
      gallop('D2', 'D3'), gallop('A1', 'A2'), gallop('F2', 'F3'), gallop('E2', 'E3'),
      gallop('A1', 'A2'), gallop('A1', 'A2'), gallop('A1', 'A2'), gallop('E2', 'E3'),
      gallop('A1', 'A2'), gallop('G2', 'G3'), gallop('F2', 'F3'), gallop('E2', 'E3'),
    ],
    drums: [
      ...times(7, drive), driveFill, ...times(7, drive), driveFill,
      ...times(3, drive), driveFill, ...times(3, drive), driveFill,
    ],
  },
};

//------------------------------------------------------------------------------
// Dragon: D minor, the title's theme at a run
//------------------------------------------------------------------------------

const charge = 'k.hks.h.k.kks.h.';
const chargeFill = 'k.k.s.s.tttts.ss';
const stalk = 'k.......s.....k.';

/** The battle gallop with sixteenths between the kicks. */
const stampede = (low, high) =>
  `@thump ${low}:2 @pulse ${low}:1 ${low}:1 @thump ${low}:2 @pulse ${low}:1 ${low}:1 ` +
  `@thump ${low}:2 @pulse ${high}:2 @thump ${low}:2 @pulse ${high}:2`;

const snarl = [
  'D4:2 -:1 D4:1 F4:2 D4:2 Ab4:2 G4:2 F4:2 D4:2', 'D4:2 -:1 D4:1 F4:2 G4:2 A4:4 -:4',
  'Eb4:2 -:1 Eb4:1 G4:2 Eb4:2 Bb4:2 A4:2 G4:2 Eb4:2', 'Eb4:2 -:1 Eb4:1 G4:2 Bb4:2 Eb5:4 -:4',
];
const octaveDown = bar => bar.replace(/\d(?=:)/g, octave => octave - 1);

const dragon = {
  id: 'SONG_DRAGON',
  rowUpdates: 12,
  intro: {
    harmony: ['@chug -:16', run('Eb3 G3 Bb3 G3 Eb3 G3 Bb3 G3'),
      run('D3 F3 A3 F3 D3 F3 A3 F3'), run('D3 F3 A3 D3 A3 C#4 E4 A4')],
    lead: ['@horn D4:12 A3:4', 'Eb4:12 G4:4',
      '@stab ' + run('D4 D4 F4 D4 A4 D4 F4 D4'), run('A4 Bb4 A4 F4 E4 G4 C#5 E5')],
    bass: ['@hold D2:16', 'Eb2:16', '@thump D2:4 D2:4 D2:4 D2:4',
      'D2:2 D2:2 D2:2 D2:2 A1:2 A1:2 A1:2 A1:2'],
    drums: ['t...............', 't.......t.......', 'k...k...k...k...', 'k.k.k.k.s.s.ssss'],
  },
  loop: {
    harmony: [
      ...[['D3', 'F3', 'A3'], ['D3', 'F3', 'Bb3'], ['E3', 'G3', 'C4'], ['D3', 'F3', 'A3'],
        ['D3', 'G3', 'Bb3'], ['D3', 'F3', 'A3'], ['Eb3', 'G3', 'Bb3'], ['E3', 'A3', 'C#4'],
      ].map(chord => chop(...chord)),
      ...snarl.map(octaveDown),
      chop('D3', 'F3', 'A3'), chop('F3', 'A3', 'C4'),
      chop('G3', 'Bb3', 'D4'), chop('E3', 'A3', 'C#4'),

      '@harp ' + run('F3 Bb3 D4 Bb3 F3 Bb3 D4 Bb3'), run('G3 C4 E4 C4 G3 C4 E4 C4'),
      run('A3 D4 F4 D4 A3 D4 F4 D4'), run('A3 C#4 E4 C#4 A3 C#4 E4 C#4'),
      '@chug ' + run('G3 Bb3 Eb4 Bb3 G3 Bb3 Eb4 Bb3'), run('A3 D4 F4 D4 A3 D4 F4 D4'),
      run('G3 Bb3 D4 Bb3 G3 Bb3 D4 Bb3'), run('E3 A3 C#4 G3 E3 A3 C#4 G3'),
    ],
    lead: [
      '@blade ' + dragonTheme[0], ...dragonTheme.slice(1),
      '@stab ' + snarl[0], ...snarl.slice(1),
      '@blade F5:6 E5:2 D5:4 A4:4', 'A5:6 G5:2 F5:4 C5:4',
      'Bb5:4 A5:2 G5:6 D5:4', 'A5:4 G5:2 E5:4 C#5:6',

      '@horn D5:12 C5:2 D5:2', 'E5:12 D5:2 E5:2', 'F5:8 A5:8', 'E5:12 -:4',
      '@blade G5:8 Bb5:4 G5:4', 'F5:8 A5:4 F5:4',
      'D5:4 G5:4 Bb5:4 A5:4', run('C#5 E5 G5 E5 C#5 E5 A5 C#5'),
    ],
    bass: [
      stampede('D2', 'D3'), stampede('Bb1', 'Bb2'), stampede('C2', 'C3'), stampede('D2', 'D3'),
      stampede('G2', 'G3'), stampede('D2', 'D3'), stampede('Eb2', 'Eb3'), stampede('A1', 'A2'),
      stampede('D2', 'D3'), stampede('D2', 'D3'), stampede('Eb2', 'Eb3'), stampede('Eb2', 'Eb3'),
      stampede('D2', 'D3'), stampede('F2', 'F3'), stampede('G2', 'G3'), stampede('A1', 'A2'),

      ...['Bb1', 'C2', 'D2', 'A1'].map(root => `@thump ${root}:8 @pluck ${root}:6 @thump ${root}:2`),
      stampede('Eb2', 'Eb3'), stampede('D2', 'D3'), stampede('G2', 'G3'), stampede('A1', 'A2'),
    ],
    drums: [
      ...times(7, charge), chargeFill, ...times(7, charge), chargeFill,
      ...times(4, stalk), ...times(3, charge), chargeFill,
    ],
  },
};

module.exports = { pulse, wave, drums, bassWave, songs: [title, dungeon, battle, dragon] };
