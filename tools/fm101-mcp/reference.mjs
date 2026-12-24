// SPDX-License-Identifier: MPL-2.0
// What the assistant can tell a learner beside FM 101's own lessons: for each lesson, the idea in plain words, what to
// listen for, where it is heard in music, and what to try after it (with the factory sounds that show it); where each
// control is on the panel; and what the words of FM mean. Written from the lessons (app/dsp/fm_lessons.c), the factory
// bank (app/dsp/fm_patch.c) and docs/FM_101_BUILD.md. test_mcp.mjs checks that every sound it names is there.

/* where each control is: the page, how to open it, and the knob */
const OP_PLACE = {
  ratio: ['EDIT', 1], pitch_mode: ['EDIT', 1, true], fixed_hz: ['EDIT', 1], fine: ['EDIT', 2], level: ['EDIT', 3], velocity: ['EDIT', 4, true],
  wave: ['EDIT', 4], attack: ['ENV', 1], decay: ['ENV', 2], sustain: ['ENV', 3], release: ['ENV', 4],
};
const REST_PLACE = {
  algorithm: 'the ALGORITHM knob, on any page',
  brightness: 'Home page (HOME): KNOB 1', feedback: 'Home page (HOME): KNOB 2', mod_decay: 'Home page (HOME): KNOB 3', output: 'Home page (HOME): KNOB 4',
  'lfo.wave': 'LFO page (LFO): KNOB 1', 'lfo.target': 'LFO page (LFO): KNOB 2', 'lfo.rate': 'LFO page (LFO): KNOB 3', 'lfo.depth': 'LFO page (LFO): KNOB 4',
  'delay.time': 'Echo and chorus page (FX): KNOB 1', 'delay.mix': 'Echo and chorus page (FX): KNOB 2', chorus: 'Echo and chorus page (FX): KNOB 3',
  'reverb.size': 'Reverb page (FX twice): KNOB 1', 'reverb.mix': 'Reverb page (FX twice): KNOB 2',
  'voice.mono': 'Voices page (SEQ): KNOB 1', 'voice.glide': 'Voices page (SEQ): KNOB 2',
};
const SETTINGS = ['theme', 'key_velocity', 'midi_channel', 'tune', 'ear_comfort', 'low_motion', 'zoom', 'sound_cues'];
const RHYTHM = { arp: ['Arpeggio', 'pattern', 'rate', 'octaves', 'gate'], chords: ['Chords', 'progression', 'voicing', 'rhythm', 'key'], euclid: ['Euclid', 'steps', 'hits', 'rotate', 'rate'], turing: ['Turing', 'length', 'change', 'range', 'rate'] };
export function place(key) {
  const op = key.match(/^op(\d)\.(\w+)$/);
  if (op) {
    const [page, knob, sel] = OP_PLACE[op[2]];
    return `${page === 'EDIT' ? 'Operator' : 'Envelope'} page (${page}), operator ${op[1]} (PRESETS picks the operator): ${sel ? 'hold SEL and turn ' : ''}KNOB ${knob}`;
  }
  if (key.startsWith('settings.')) return `Settings (GLO): SELECT to line ${SETTINGS.indexOf(key.slice(9)) + 1}, then KNOB 1`;
  if (key === 'rhythm.generator') return 'the ARP button: each press shows the next of the four';
  if (key === 'rhythm.tempo') return 'any of the four rhythm pages (ARP): hold SEL and turn KNOB 4, or tap SEL + PLAY in time';
  const [g, k] = key.split('.');
  if (RHYTHM[g]?.includes(k)) return `${RHYTHM[g][0]} page (ARP, until it shows): KNOB ${RHYTHM[g].indexOf(k)}`;
  return REST_PLACE[key];
}

export const CHAPTERS = [
  { idea: 'Finding your way around. Three operators, each one a wave with its own pitch, level and envelope, are wired together: SELECT picks a sound, ALGORITHM rewires it, PRESETS picks an operator, and the page buttons open its parts. The line under the knobs always says what is happening to the sound.',
    listen: 'Keep a key going while you turn BRIGHTNESS: the note stays the same, its edge comes and goes. Then use SEL + FX to hear before and after. That habit tells you whether a change helped.',
    music: 'This lesson\'s sound is an FM electric piano, the sound of countless 1980s ballads.',
    next: 'Browse the F sounds with SELECT and look at the wiring of each on Home. Compare F03 WARM TINES with F02 GLASS EP: the same wiring, a different ratio on operator 2.' },
  { idea: 'Before any FM: sine waves simply added. A sine is one harmonic, the plainest sound there is. Put others beside it at whole-number ratios and the ear hears one richer note, not three. Two at nearly the same pitch drift in and out of step, which is called beating.',
    listen: 'When operator 2 comes up, try to hear two notes, then notice how they melt into one. With FINE at a few cents, listen to a held note swell and fade, slowly.',
    music: 'Drawbar organs work exactly this way: gospel, jazz and rock organ are sines added by hand.',
    next: 'F04 DRAWBARS is this lesson finished: operators at x0.50, x1 and x3. Turn each operator\'s LEVEL as if it were a drawbar. F22 JAZZ ORGAN is another, at x1, x1.50 and x4. F40 DRIFT is the beating: three operators at x1, a few cents apart. Set every FINE to 0 and it stops moving.' },
  { idea: 'Where FM begins. Instead of being heard, one operator (the modulator) bends the pitch of another (the carrier) so fast that you hear new harmonics, not a wobble. How far it bends is the index: on this synth, the modulator\'s LEVEL.',
    listen: 'Index up: harmonics spread upwards and the sound goes from round to buzzing. Very high, the low part thins out. Index down: a pure sine again.',
    music: 'It does the job a filter does on other synths. Moving the index is how FM sounds open and close, from soft keys to hard basses.',
    next: 'Load F05 SOLID BASS and turn operator 2\'s LEVEL from low to high. BRIGHTNESS on Home moves every index at once. F25 GROWL BASS moves its index by itself: turn the LFO\'s DEPTH down and it stands still.' },
  { idea: 'The ratio, the modulator\'s pitch beside the carrier\'s, decides which harmonics appear. The index only decides how many. Whole-number ratios stay in tune: x1 gives every harmonic, x2 only the odd ones, x3 leaves out every third.',
    listen: 'x1 is full, like brass or a saw. x2 is hollow, like a clarinet. x3 is thinner and nasal. x14 with a low index is a bright little ping far above the note. x0.50 seems to drop the note an octave.',
    music: 'Brass, reeds and electric pianos are mostly a choice of ratio.',
    next: 'F02 GLASS EP has its tine at x14, F10 BRASS STACK is all x1, F06 RUBBER BASS has operator 2 at x0.50. Load each and change only that ratio. F18 REED PIANO has x2, the hollow one. F32 MUSIC BOX is whole numbers high up, x2, x6 and x10: bright, and still in tune. F36 HOLLOW LEAD is x2 again, held.' },
  { idea: 'Ratios that aren\'t whole numbers put harmonics between the notes of the scale, where nothing lines up. That clash is what metal and glass sound like. x3.50 is gentle, x2.76 was measured from real metal bars, x1.41 clashes the most.',
    listen: 'Ask yourself what note the bell is playing: at x3.50 it is clear, at x1.41 it is hard to say. Then hear how the length alone turns a bell into a block.',
    music: 'Tubular bells, gongs, chimes, mallets and the glassy sounds in film and ambient music.',
    next: 'F07 TUBE BELL (x3.50), F08 TEMPLE (x1.41 and x2.76 together) and F09 MARIMBA (short, with a carrier at x8.93). Make one longer or shorter with the carrier\'s DECAY. F20 TOY PIANO clashes too, at x5.40. F30 GAMELAN bends two carriers with one x2.76, and they are a few cents apart, so it shimmers: set both FINEs to 0 and the shimmer stops.' },
  { idea: 'The envelope of a carrier, an operator you hear, is loudness over time: ATTACK is how it starts, DECAY how long it falls, SUSTAIN the level while the key is held, RELEASE what happens after you let go.',
    listen: 'Hold a key and follow the dot on the screen. No sustain: struck or plucked. Slow attack: a swell with no strike at all. Long release: it rings after your hand has left.',
    music: 'Much of how we recognise an instrument is its start and its end: piano, organ and strings differ there as much as in tone.',
    next: 'Compare F09 MARIMBA (no sustain) with F13 SLOW GLASS (slow attack, high sustain). Give the marimba the pad\'s envelope and see what it turns into. F37 STRINGS and F46 HARP are the two ends: one swells and holds, one is struck and left to ring.' },
  { idea: 'A modulator has an envelope too, and it moves the brightness instead of the loudness. This is what makes FM sound alive: bright at the start and mellowing, or blooming late.',
    listen: 'Fast decay on the modulator: a flash of brightness at the start, like a pick. Slow attack: the brightness arrives after the note, like a brass player leaning in.',
    music: 'Plucked strings, electric pianos, slap basses and brass swells all depend on it.',
    next: 'F10 BRASS STACK: its modulators attack more slowly than the carrier. F02 GLASS EP: the tine is gone long before the body. MOD DECAY on Home stretches them all at once. F26 SLAP BASS is all in that first instant: turn MOD DECAY up and the slap becomes a bow. F39 LATE BLOOM is the other way round: hold a chord and the brightness arrives well after the note. F48 CELLO does it at the speed of a bow.' },
  { idea: 'How the sound answers your hands. VELOCITY on a modulator makes a firmer key brighter, on a carrier louder. MONO plays one note, the last one, and GLIDE slides the pitch between notes.',
    listen: 'Tap lightly, then press firmly. The FM-1\'s own keys only estimate how hard you press, so expect soft, medium and firm rather than fine shades. With glide, play overlapping keys and listen to the slide.',
    music: 'Expressive electric piano is mostly velocity on a modulator. Mono with glide is the sound of synth leads and basslines.',
    next: 'F02 GLASS EP answers strongly to touch. F05 SOLID BASS, F06 RUBBER BASS and F11 SAW LEAD are mono with glide. F34 TOUCH LEAD was made for this lesson: play one line softly, then firmly, and overlap the keys.' },
  { idea: 'Operator 3 can bend itself: feedback. One sine leans over into a saw, and at the very top it becomes noise. The other way to begin richer is the WAVE of an operator: half a sine, its absolute value, or odd harmonics only.',
    listen: 'Up to about 80% the tone gets steadily brighter while the note stays put. Beyond that it breaks into hiss. HALF is warm, ABS sounds an octave up, ODD is hollow and reedy.',
    music: 'Feedback gives FM its saw leads and basses, and at full it is the noise in snares, breath and wind.',
    next: 'F11 SAW LEAD is mostly one operator with feedback. F16 STEEL HIT has a lot of it at the top of a stack. F14 DEEP CHOIR has a HALF wave as its carrier. F27 GRIT BASS puts feedback over a low ODD wave: turn FEEDBACK from nothing up to where it breaks. F21 HARPSICHORD has both in one: feedback, and a HALF wave. In F35 FLUTE, feedback at full is the breath: turn it down and the player stops breathing.' },
  { idea: 'Algorithm 3: two modulators into one carrier. Each adds its own set of harmonics to the same voice, so one can make the body and the other the edge or the strike.',
    listen: 'Bring operator 3 in and out and hear a second layer on the first. With its DECAY short, the clash is only in the first instant: a mallet, then a clean tone.',
    music: 'Struck instruments are built like this: a hard, noisy hit on top of a pitched ring.',
    next: 'F08 TEMPLE is two clashing modulators on one carrier. F14 DEEP CHOIR uses the same wiring for a soft pad. F17 NIGHT KEYS and F24 SOFT GRAND have one modulator for the body and one for the strike. So has F31 KALIMBA: turn operator 3\'s LEVEL to zero and the pluck goes, but not the ring. F45 NYLON PLUCK is a finger on a string, made the same way.' },
  { idea: 'Algorithm 4: one modulator into two carriers. You hear operators 1 and 2, and they brighten and darken together. Set apart by a few cents they become two players. Set at a higher ratio, the second makes a peak that is almost a vowel.',
    listen: 'With operator 2 at x5, listen for "ah" or "eh" sitting over the note. With FINE at -7, listen to one voice become wide and slowly moving.',
    music: 'Vocal-like leads, wide pads and doubled brass.',
    next: 'F12 FORMANTS has its second carrier at x5. F13 SLOW GLASS spreads its two carriers with FINE. Play a chord on each. F23 CHAPEL has its second carrier at x4, like a second row of pipes. F33 VOWEL LEAD has it at x3, for one voice. F47 ACCORDION has two carriers a few cents apart: two reeds for every key.' },
  { idea: 'Algorithm 5, the stack: operator 3 bends 2, which bends 1. Harmonics of harmonics, the richest wiring and the easiest to overdo. A small change at the top is a big change in what you hear.',
    listen: 'Turn operator 3\'s LEVEL a little and hear how much moves. When it gets harsh, BRIGHTNESS on Home brings every index down and keeps the character.',
    music: 'Big FM brass, growling basses, metallic hits.',
    next: 'F10 BRASS STACK, F06 RUBBER BASS and F16 STEEL HIT are all stacks. F19 CLAV BITE and F28 METAL BASS are too. Set operator 3\'s LEVEL to zero on each: what is left is a plain pair.' },
  { idea: 'The LFO is a slow wave that moves something for you: the pitch (vibrato), the index (FM\'s own wah), or the level (tremolo). Its shape decides how: smooth, straight, stepping between two places, or somewhere new at random.',
    listen: 'Ask which of three things moves: the note, the brightness or the loudness. Then RATE: slow is a sweep, fast is a shimmer.',
    music: 'Vibrato on leads, tremolo on electric piano, slow index sweeps on pads, random steps in science fiction.',
    next: 'F12 FORMANTS and F13 SLOW GLASS move their index, one quickly and one very slowly. F03 WARM TINES and F29 VIBRAPHONE have a tremolo. F11 SAW LEAD has a light vibrato.' },
  { idea: 'Drums from the same three sines. FIXED takes an operator off the keys, so it plays one frequency everywhere. A low one with a short decay is the thump, a modulator that is gone at once is the beater, and feedback at full is the noise of a snare.',
    listen: 'The kick is in three parts: a click, a thump, and silence soon after. Headphones or a real speaker help, because the FM-1\'s own speaker loses most of 76 Hz.',
    music: 'FM kicks, toms and metal hits are all over electro, industrial and techno.',
    next: 'F15 FM KICK has all three operators fixed. F16 STEEL HIT follows the keys instead. Shorten or lengthen their DECAYs and listen to the size of the drum change. F41 FM SNARE, F42 DEEP TOM, F43 HI-HAT and F44 COWBELL finish the kit: all but the tom are fixed, so any key plays them.' },
  { idea: 'Finishing: echo, chorus and reverb put the sound somewhere, OUTPUT makes it match your others. Then two broken sounds to mend by ear, with everything from the course.',
    listen: 'For the space, short notes tell you most. For the two repairs, press PLAY, which gives the real sound and then yours, and ask one thing at a time: is it the pitch of the clash, the amount of brightness, or how it moves in time?',
    music: 'This is how sound designers work: hear a sound, name its parts, and rebuild it.',
    next: 'The Ear Trainer, below the lessons in the Hub, does the same with new sounds each time. F13 SLOW GLASS shows echo, chorus II and a big reverb together. F38 WIDE SKY is only three added sines: turn ECHO AMOUNT, REVERB and CHORUS off and hear how much was the finishing.' },
];

export const GLOSSARY = {
  fm: 'Frequency modulation: one wave bends the pitch of another so fast that you hear new harmonics instead of a wobble.',
  operator: 'One wave with its own ratio, level and envelope. FM 101 has three. Each is either heard (a carrier) or bends another (a modulator).',
  carrier: 'An operator you hear. On Home, the boxes on the bottom line. Its LEVEL is a loudness.',
  modulator: 'An operator you don\'t hear by itself: it bends another one and so adds harmonics to it. Its LEVEL is the index.',
  index: 'How strongly a modulator bends its carrier, from 0 to 8 here. More index, more harmonics: it is FM\'s brightness. It is the LEVEL of a modulator.',
  ratio: 'An operator\'s pitch as a multiple of the key\'s: x2 is an octave up. Whole numbers stay in tune, others ring like bells. On a modulator it decides which harmonics appear.',
  algorithm: 'How the three operators are wired: which are heard and which bend others. 1 ADD: all three heard. 2 PAIR+1: 2 into 1, and 3 by itself. 3 Y-SUM: 2 and 3 into 1. 4 SPLIT: 3 into 1 and 2. 5 STACK: 3 into 2 into 1.',
  feedback: 'Operator 3 bending itself. It leans from a sine to a saw, and near the top turns into noise.',
  harmonic: 'A quieter tone above the note, at a whole multiple of its frequency. The mix of them is the tone\'s colour.',
  sideband: 'The proper name of the new frequencies FM makes: they sit either side of the carrier, spaced by the modulator\'s frequency.',
  inharmonic: 'Frequencies that aren\'t whole multiples of the note, from ratios such as x1.41 or x2.76. They sound like metal, bells and gongs.',
  fundamental: 'The lowest frequency of a note, usually the pitch you hear.',
  sine: 'The plainest wave: one harmonic and nothing else.',
  wave: 'An operator\'s own shape. SINE is pure. HALF keeps its upper half and is warm, ABS folds the lower half up and sounds an octave higher, ODD has only odd harmonics and is hollow.',
  saw: 'A bright, buzzy wave with every harmonic. FM makes one with a ratio of x1, or with feedback near 80%.',
  envelope: 'A shape over time that each key starts: attack, decay, sustain, release. On a carrier it moves loudness, on a modulator brightness.',
  adsr: 'Attack (time to full level), Decay (time to fall to the sustain level), Sustain (the level while the key is down), Release (the fade after you let go).',
  attack: 'How long an operator takes to reach full level.',
  decay: 'How long it then takes to fall to the sustain level.',
  sustain: 'The level held while the key is down. At zero the sound dies away even if you hold on.',
  release: 'How long it fades after you let go.',
  level: 'On a carrier, how loud it is. On a modulator, its index: how many harmonics it adds.',
  fine: 'A small detune in cents, hundredths of a semitone. Two operators a few cents apart beat.',
  beating: 'The slow swell and fade you hear when two pitches are almost, but not quite, the same.',
  'fixed pitch': 'An operator that plays one frequency whatever the key: for kicks, clicks and drums. Hold SEL and turn KNOB 1 on the Operator page.',
  brightness: 'The knob on Home that moves every modulator\'s index at once. 100% is as the sound was made.',
  'mod decay': 'The knob on Home that stretches or shortens every modulator\'s decay and release at once.',
  velocity: 'How hard a key is played. The FM-1\'s own keys only estimate it. A MIDI keyboard sends it exactly.',
  lfo: 'Low-frequency oscillator: a slow wave that moves the pitch, the index or the level for you.',
  vibrato: 'The pitch wavering: the LFO on PITCH.',
  tremolo: 'The loudness pulsing: the LFO on LEVEL.',
  'sample and hold': 'The LFO wave that jumps to a new random place each time: S&H.',
  mono: 'One note at a time, the last one played. A key still held comes back when the later one is let go.',
  poly: 'Chords: up to eight notes at once here.',
  glide: 'The pitch slides from one note to the next.',
  delay: 'Echoes of the sound, left then right, each quieter.',
  reverb: 'The sound of a room around the note, from small to a hall.',
  chorus: 'A second, slowly moving copy: wider and softer.',
  formant: 'A peak in the harmonics that stays above the note, like the ones that make vowels.',
  arpeggio: 'A chord played one note after another. The ARP button\'s first page does it for you.',
  'euclidean rhythm': 'Hits spread as evenly as possible over a number of steps. 3 in 8 and 5 in 8 are rhythms found all over the world.',
  'turing machine': 'A loop of notes that sometimes changes one as it goes round. CHANGE at 0 locks it.',
  tempo: 'How fast the beat goes, in beats a minute (BPM).',
  gate: 'How much of its step a note lasts. Short is detached, long is joined.',
  compare: 'SEL + FX switches between A, the sound as it was, and B, yours.',
};
