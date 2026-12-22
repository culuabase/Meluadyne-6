import { DemoStyle } from '../types/pitch';
import { midiToFreq } from '../utils/musicTheory';

interface DemoNoteSpec {
  start: number;
  end: number;
  midi: number; // Slightly imperfect human pitch!
  vowel: 'a' | 'e' | 'i' | 'o' | 'u';
  vibratoDepth: number; // semitones
  vibratoRate: number; // Hz
  drift: number; // semitones across note
  gain: number;
}

const DEMO_PHRASES: Record<DemoStyle, { bpm: number; keyRoot: number; scale: 'major' | 'minor'; duration: number; notes: DemoNoteSpec[] }> = {
  pop: {
    bpm: 112,
    keyRoot: 0, // C major
    scale: 'major',
    duration: 5.2,
    notes: [
      { start: 0.25, end: 0.72, midi: 59.78, vowel: 'a', vibratoDepth: 0.08, vibratoRate: 5.2, drift: 0.14, gain: 0.85 }, // slightly flat C4
      { start: 0.74, end: 1.24, midi: 64.26, vowel: 'e', vibratoDepth: 0.14, vibratoRate: 5.6, drift: -0.1, gain: 0.92 }, // sharp E4
      { start: 1.26, end: 1.82, midi: 66.74, vowel: 'o', vibratoDepth: 0.18, vibratoRate: 5.8, drift: 0.18, gain: 1.0 },  // flat G4
      { start: 1.98, end: 2.42, midi: 65.34, vowel: 'a', vibratoDepth: 0.10, vibratoRate: 5.3, drift: -0.12, gain: 0.86 }, // sharp F4
      { start: 2.44, end: 2.94, midi: 63.82, vowel: 'i', vibratoDepth: 0.12, vibratoRate: 5.4, drift: 0.15, gain: 0.84 },  // flat E4
      { start: 2.96, end: 3.55, midi: 62.29, vowel: 'o', vibratoDepth: 0.16, vibratoRate: 5.7, drift: -0.14, gain: 0.90 }, // sharp D4
      { start: 3.74, end: 4.92, midi: 60.19, vowel: 'a', vibratoDepth: 0.28, vibratoRate: 5.9, drift: 0.22, gain: 0.96 },  // expressive C4 vibrato
    ],
  },
  ballad: {
    bpm: 78,
    keyRoot: 9, // A minor
    scale: 'minor',
    duration: 6.0,
    notes: [
      { start: 0.3, end: 1.08, midi: 56.81, vowel: 'o', vibratoDepth: 0.22, vibratoRate: 5.0, drift: 0.16, gain: 0.82 },  // flat A3
      { start: 1.12, end: 1.85, midi: 60.27, vowel: 'a', vibratoDepth: 0.16, vibratoRate: 5.4, drift: -0.14, gain: 0.88 }, // sharp C4
      { start: 1.88, end: 2.62, midi: 63.76, vowel: 'e', vibratoDepth: 0.25, vibratoRate: 5.5, drift: 0.20, gain: 0.96 },  // flat E4
      { start: 2.86, end: 3.65, midi: 62.28, vowel: 'u', vibratoDepth: 0.19, vibratoRate: 5.2, drift: -0.18, gain: 0.85 }, // sharp D4
      { start: 3.68, end: 4.42, midi: 59.72, vowel: 'a', vibratoDepth: 0.14, vibratoRate: 5.3, drift: 0.12, gain: 0.80 },  // flat C4
      { start: 4.46, end: 5.65, midi: 57.21, vowel: 'o', vibratoDepth: 0.30, vibratoRate: 5.6, drift: 0.24, gain: 0.94 },  // A3 long vibrato
    ],
  },
  rnb: {
    bpm: 94,
    keyRoot: 5, // F major
    scale: 'major',
    duration: 5.4,
    notes: [
      { start: 0.2, end: 0.62, midi: 65.24, vowel: 'a', vibratoDepth: 0.10, vibratoRate: 6.0, drift: -0.08, gain: 0.88 },
      { start: 0.63, end: 0.92, midi: 68.78, vowel: 'e', vibratoDepth: 0.08, vibratoRate: 6.2, drift: 0.12, gain: 0.84 },
      { start: 0.94, end: 1.38, midi: 70.31, vowel: 'i', vibratoDepth: 0.15, vibratoRate: 6.1, drift: -0.15, gain: 0.95 },
      { start: 1.40, end: 1.72, midi: 68.82, vowel: 'o', vibratoDepth: 0.09, vibratoRate: 5.8, drift: 0.11, gain: 0.82 },
      { start: 1.74, end: 2.38, midi: 67.25, vowel: 'a', vibratoDepth: 0.22, vibratoRate: 6.0, drift: 0.18, gain: 0.92 },
      { start: 2.65, end: 3.12, midi: 64.79, vowel: 'u', vibratoDepth: 0.12, vibratoRate: 5.9, drift: -0.12, gain: 0.85 },
      { start: 3.14, end: 3.55, midi: 62.30, vowel: 'a', vibratoDepth: 0.14, vibratoRate: 5.7, drift: 0.14, gain: 0.82 },
      { start: 3.57, end: 4.10, midi: 63.77, vowel: 'e', vibratoDepth: 0.16, vibratoRate: 5.8, drift: -0.11, gain: 0.90 },
      { start: 4.12, end: 5.05, midi: 65.18, vowel: 'o', vibratoDepth: 0.28, vibratoRate: 6.1, drift: 0.20, gain: 0.98 },
    ],
  },
};

const VOWEL_FORMANTS: Record<DemoNoteSpec['vowel'], Array<{ f: number; bw: number; g: number }>> = {
  a: [
    { f: 730, bw: 90, g: 1.0 },
    { f: 1120, bw: 110, g: 0.65 },
    { f: 2550, bw: 170, g: 0.28 },
  ],
  e: [
    { f: 520, bw: 80, g: 1.0 },
    { f: 1840, bw: 120, g: 0.58 },
    { f: 2580, bw: 170, g: 0.30 },
  ],
  i: [
    { f: 310, bw: 65, g: 1.0 },
    { f: 2240, bw: 130, g: 0.52 },
    { f: 2980, bw: 180, g: 0.24 },
  ],
  o: [
    { f: 460, bw: 75, g: 1.0 },
    { f: 860, bw: 95, g: 0.55 },
    { f: 2420, bw: 160, g: 0.20 },
  ],
  u: [
    { f: 330, bw: 65, g: 1.0 },
    { f: 780, bw: 95, g: 0.42 },
    { f: 2300, bw: 150, g: 0.16 },
  ],
};

function makeBandpassCoeffs(freq: number, bw: number, sr: number) {
  const r = Math.exp((-Math.PI * bw) / sr);
  const a1 = -2 * r * Math.cos((2 * Math.PI * freq) / sr);
  const a2 = r * r;
  const gain = (1 - r) * Math.sqrt(1 - 2 * r * Math.cos((4 * Math.PI * freq) / sr) + r * r);
  return { a1, a2, gain };
}

export function getDemoMetadata(style: DemoStyle) {
  return DEMO_PHRASES[style];
}

export function generateDemoVocalBuffer(
  ctx: BaseAudioContext,
  style: DemoStyle
): AudioBuffer {
  const spec = DEMO_PHRASES[style];
  const sr = ctx.sampleRate;
  const length = Math.ceil(spec.duration * sr);
  const buffer = ctx.createBuffer(1, length, sr);
  const out = buffer.getChannelData(0);

  let phase = 0;

  for (const note of spec.notes) {
    const startIdx = Math.max(0, Math.floor(note.start * sr));
    const endIdx = Math.min(length, Math.floor(note.end * sr));
    const noteLen = Math.max(1, endIdx - startIdx);

    const formants = VOWEL_FORMANTS[note.vowel].map((f) => ({
      ...makeBandpassCoeffs(f.f, f.bw, sr),
      g: f.g,
      y1: 0,
      y2: 0,
    }));

    // Deterministic PRNG for slight breath noise
    let noiseSeed = Math.floor(note.start * 9973) + 1337;
    const rand = () => {
      noiseSeed = (noiseSeed * 1664525 + 1013904223) >>> 0;
      return (noiseSeed / 0xffffffff) * 2 - 1;
    };

    for (let i = 0; i < noteLen; i++) {
      const tNorm = i / noteLen;
      const tSec = i / sr;

      // Natural vocal attack scoop, brief overshoot, drift & expressive vibrato with micro-detail
      const scoop = -0.85 * Math.exp(-tSec / 0.042);
      const overshoot = 0.42 * Math.exp(-Math.pow((tSec - 0.068) / 0.028, 2));
      const drift = note.drift * (tNorm - 0.5) * 1.65;
      const vibEnv = Math.min(1, Math.max(0, (tSec - 0.06) / 0.14));
      const vibrato = Math.sin(2 * Math.PI * note.vibratoRate * tSec) * (note.vibratoDepth * 1.45) * vibEnv;
      const microWobble = Math.sin(2 * Math.PI * 13.7 * tSec + note.start * 5) * 0.055;
      const instMidi = note.midi + scoop + overshoot + drift + vibrato + microWobble;
      const freq = midiToFreq(instMidi);

      phase += freq / sr;
      if (phase >= 1) phase -= 1;

      // Soft glottal pulse wave (rich natural harmonics)
      const p = phase;
      const glottal =
        p < 0.42
          ? Math.sin((Math.PI * p) / 0.42) * (1 - 0.25 * p)
          : -0.25 * Math.exp(-(p - 0.42) * 10);

      // Gentle breathiness at consonant onset
      const breathAmt = 0.06 + 0.14 * Math.exp(-tSec / 0.035);
      const source = glottal + rand() * breathAmt;

      // Parallel formant filter bank
      let voiced = 0;
      for (const flt of formants) {
        const y = flt.gain * source - flt.a1 * flt.y1 - flt.a2 * flt.y2;
        flt.y2 = flt.y1;
        flt.y1 = y;
        voiced += y * flt.g;
      }

      // Natural amplitude envelope
      const attack = Math.min(1, tSec / 0.032);
      const release = Math.min(1, ((noteLen - 1 - i) / sr) / 0.055);
      const env = attack * release * (0.92 + 0.08 * Math.sin(2 * Math.PI * note.vibratoRate * tSec) * vibEnv);

      out[startIdx + i] += voiced * env * note.gain * 0.45;
    }
  }

  // Normalize cleanly to -1.5 dBFS
  let peak = 0;
  for (let i = 0; i < length; i++) {
    const abs = Math.abs(out[i]);
    if (abs > peak) peak = abs;
  }
  if (peak > 0.001) {
    const norm = 0.84 / peak;
    for (let i = 0; i < length; i++) {
      out[i] *= norm;
    }
  }

  return buffer;
}
