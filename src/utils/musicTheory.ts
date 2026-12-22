import { ScaleType, TimeGrid } from '../types/pitch';

export const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'] as const;

export const BLACK_KEY_CLASSES = new Set([1, 3, 6, 8, 10]);

export const SCALE_DEFINITIONS: Record<ScaleType, { label: string; intervals: number[] }> = {
  chromatic: {
    label: 'Chromatic (12 nốt)',
    intervals: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11],
  },
  major: {
    label: 'Major (Trưởng)',
    intervals: [0, 2, 4, 5, 7, 9, 11],
  },
  minor: {
    label: 'Natural Minor (Thứ)',
    intervals: [0, 2, 3, 5, 7, 8, 10],
  },
  pentatonic_major: {
    label: 'Pentatonic Major',
    intervals: [0, 2, 4, 7, 9],
  },
  pentatonic_minor: {
    label: 'Pentatonic Minor',
    intervals: [0, 3, 5, 7, 10],
  },
  harmonic_minor: {
    label: 'Harmonic Minor',
    intervals: [0, 2, 3, 5, 7, 8, 11],
  },
  dorian: {
    label: 'Dorian Mode',
    intervals: [0, 2, 3, 5, 7, 9, 10],
  },
};

export const MIDI_MIN = 40; // E2
export const MIDI_MAX = 84; // C6

export function midiToFreq(midi: number): number {
  return 440 * Math.pow(2, (midi - 69) / 12);
}

export function freqToMidi(freq: number): number {
  if (freq <= 0) return 0;
  return 69 + 12 * Math.log2(freq / 440);
}

export function midiToNoteName(midi: number): string {
  const rounded = Math.round(midi);
  const name = NOTE_NAMES[((rounded % 12) + 12) % 12];
  const octave = Math.floor(rounded / 12) - 1;
  return `${name}${octave}`;
}

export function getCentsDeviation(midi: number): number {
  return Math.round((midi - Math.round(midi)) * 100);
}

export function formatCents(cents: number): string {
  const rounded = Math.round(cents);
  if (rounded === 0) return '0¢';
  return rounded > 0 ? `+${rounded}¢` : `${rounded}¢`;
}

export function isMidiInScale(midi: number, keyRoot: number, scaleType: ScaleType): boolean {
  if (scaleType === 'chromatic') return true;
  const intervals = SCALE_DEFINITIONS[scaleType].intervals;
  const pc = (((Math.round(midi) - keyRoot) % 12) + 12) % 12;
  return intervals.includes(pc);
}

export function snapMidiToScale(
  midi: number,
  keyRoot: number,
  scaleType: ScaleType
): number {
  const base = Math.round(midi);
  if (scaleType === 'chromatic') return base;
  const intervals = SCALE_DEFINITIONS[scaleType].intervals;

  let best = base;
  let bestDist = Infinity;

  for (let delta = -6; delta <= 6; delta++) {
    const candidate = base + delta;
    const pc = (((candidate - keyRoot) % 12) + 12) % 12;
    if (intervals.includes(pc)) {
      const dist = Math.abs(candidate - midi);
      if (dist < bestDist) {
        bestDist = dist;
        best = candidate;
      }
    }
  }

  return best;
}

export function getGridStepSeconds(bpm: number, grid: TimeGrid): number {
  const beat = 60 / Math.max(40, Math.min(240, bpm));
  switch (grid) {
    case '1/4':
      return beat;
    case '1/8':
      return beat / 2;
    case '1/16':
      return beat / 4;
    case '1/8T':
      return beat / 3;
  }
}

export function formatTime(sec: number): string {
  const clamped = Math.max(0, sec);
  const mins = Math.floor(clamped / 60);
  const secs = Math.floor(clamped % 60);
  const ms = Math.floor((clamped % 1) * 100);
  return `${String(mins).padStart(2, '0')}:${String(secs).padStart(2, '0')}.${String(ms).padStart(2, '0')}`;
}

export function formatDb(db: number): string {
  const rounded = Math.round(db * 10) / 10;
  if (Math.abs(rounded) < 0.05) return '0.0 dB';
  return `${rounded > 0 ? '+' : ''}${rounded.toFixed(1)} dB`;
}

export function dbToLinear(db: number): number {
  return Math.pow(10, db / 20);
}

export function clamp(value: number, min: number, max: number): number {
  return Math.max(min, Math.min(max, value));
}

// Krumhansl-Schmuckler pitch-class tone profiles for automatic key & scale detection
const MAJOR_PROFILE = [6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88];
const MINOR_PROFILE = [6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17];

function correlateProfile(hist: number[], root: number, profile: number[]): number {
  let meanH = 0;
  let meanP = 0;
  for (let i = 0; i < 12; i++) {
    meanH += hist[(root + i) % 12];
    meanP += profile[i];
  }
  meanH /= 12;
  meanP /= 12;
  let num = 0;
  let denH = 0;
  let denP = 0;
  for (let i = 0; i < 12; i++) {
    const dh = hist[(root + i) % 12] - meanH;
    const dp = profile[i] - meanP;
    num += dh * dp;
    denH += dh * dh;
    denP += dp * dp;
  }
  const denom = Math.sqrt(denH * denP);
  return denom > 1e-8 ? num / denom : 0;
}

export function detectKeyAndScale(
  notes: Array<{ origMidi: number; start: number; end: number; isSibilant?: boolean }>
): { keyRoot: number; scaleType: ScaleType; confidence: number } {
  const hist = new Array<number>(12).fill(0);
  let totalWeight = 0;
  for (const n of notes) {
    if (n.isSibilant) continue;
    const dur = Math.max(0.02, n.end - n.start);
    const pc = (((Math.round(n.origMidi) % 12) + 12) % 12);
    hist[pc] += dur;
    totalWeight += dur;
  }
  if (totalWeight <= 0.01) {
    return { keyRoot: 0, scaleType: 'major', confidence: 0 };
  }

  let bestRoot = 0;
  let bestScale: ScaleType = 'major';
  let bestScore = -2;

  for (let root = 0; root < 12; root++) {
    const majScore = correlateProfile(hist, root, MAJOR_PROFILE);
    if (majScore > bestScore) {
      bestScore = majScore;
      bestRoot = root;
      bestScale = 'major';
    }
    const minScore = correlateProfile(hist, root, MINOR_PROFILE);
    if (minScore > bestScore) {
      bestScore = minScore;
      bestRoot = root;
      bestScale = 'minor';
    }
  }

  // Refine minor sub-mode (harmonic minor vs dorian vs natural minor) when dominant evidence exists
  if (bestScale === 'minor') {
    const wHarm7 = hist[(bestRoot + 11) % 12];
    const wNat7 = hist[(bestRoot + 10) % 12];
    const wMaj6 = hist[(bestRoot + 9) % 12];
    const wMin6 = hist[(bestRoot + 8) % 12];
    if (wHarm7 > wNat7 * 1.45 && wHarm7 > totalWeight * 0.04) {
      bestScale = 'harmonic_minor';
    } else if (wMaj6 > wMin6 * 1.45 && wMaj6 > totalWeight * 0.05) {
      bestScale = 'dorian';
    }
  }

  return {
    keyRoot: bestRoot,
    scaleType: bestScale,
    confidence: clamp((bestScore + 1) * 0.5, 0, 1),
  };
}

