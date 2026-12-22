export type ToolMode =
  | 'main'
  | 'pitch'
  | 'modulation'
  | 'drift'
  | 'formant'
  | 'amplitude'
  | 'sibilant'
  | 'timing'
  | 'attack'
  | 'split'
  | 'fade'
  | 'draw'
  | 'pan'
  | 'zoom';

export type AlgorithmMode = 'melodic' | 'percussive' | 'universal';

export type CanvasTheme = 'classic' | 'dark';

export type ScaleType =
  | 'chromatic'
  | 'major'
  | 'minor'
  | 'pentatonic_major'
  | 'pentatonic_minor'
  | 'harmonic_minor'
  | 'dorian';

export interface PitchContourPoint {
  /** Relative offset inside the original note [0..1] */
  t: number;
  /** Original deviation from originalMidi (floating point semitones) */
  origDelta: number;
  /** Normalized amplitude envelope [0..1] for waveform drawing inside the blob */
  amp: number;
}

/** Editable node on a Vovious-style custom drawn pitch curve */
export interface CustomCurveNode {
  /** Relative time inside note [0..1] */
  t: number;
  /** Pitch offset in semitones relative to note.targetMidi */
  offset: number;
}

/** Synthesized vocal vibrato parameters applied at the tail (or any onset) of a note */
export interface VibratoParams {
  enabled: boolean;
  /** Cường độ rung (0..150 cents) */
  depthCents: number;
  /** Vị trí bắt đầu rung trong nốt (0..90%) */
  onsetPct: number;
  /** Tốc độ rung (2.5..9.5 Hz) */
  rateHz: number;
  /** Độ tự nhiên / hữu cơ (0..100%) — ramp, jitter, amplitude swell */
  naturalPct: number;
  /** Độ vào mượt sau điểm bắt đầu rung (0..100%) */
  fadeInPct: number;
  /** Độ rơi/lơi đuôi nốt (-60..+40 cents) */
  tailDropCents: number;
}

export interface PitchNote {
  id: string;
  /** Original start time in the source audio buffer (seconds) */
  origStart: number;
  /** Original end time in the source audio buffer (seconds) */
  origEnd: number;
  /** Edited start time on the timeline (seconds) */
  start: number;
  /** Edited end time on the timeline (seconds) */
  end: number;
  /** Detected original average pitch (continuous MIDI float, e.g. 60.24) */
  origMidi: number;
  /** Edited target pitch center (continuous MIDI float, integer = exact pitch center) */
  targetMidi: number;
  /** Pitch modulation / vibrato scaling percentage (0 = flat robotic, 100 = natural, 200 = exaggerated) */
  modulationPct: number;
  /** Pitch drift scaling percentage (0 = completely locked flat, 100 = original drift) */
  driftPct: number;
  /** Formant shift in semitones (-12 to +12) */
  formantShift: number;
  /** Gain offset in decibels (-18 to +12 dB) */
  gainDb: number;
  /** Transition / glide smoothing duration at note boundary (ms) */
  transitionMs: number;
  /** Pitch transition softness from previous adjacent note (0 = sharp step, 50 = natural S-curve, 100 = ultra-soft legato glide) */
  transitionSmoothPct?: number;
  /** Attack speed / onset sharpness percentage (0 = soft, 100 = natural, 200 = crisp) */
  attackPct?: number;
  /** Optional synthesized tail vibrato configuration */
  vibrato?: VibratoParams;
  /** Optional Vovious-style custom drawn pitch curve nodes */
  customCurve?: CustomCurveNode[];
  /** Flag for breathy/sibilant consonants */
  isSibilant: boolean;
  /** High-resolution normalized pitch & amplitude curve inside this blob */
  contour: PitchContourPoint[];
  /** Downsampled signed peak envelope for crisp waveform rendering inside blob */
  waveformPeaks: number[];
}

export interface ProjectPreset {
  id: string;
  name: string;
  keyRoot: number;
  scaleType: ScaleType;
  pitchCenterMacro: number;
  pitchDriftMacro: number;
  snapToScale: boolean;
  timeQuantizePct: number;
  timeGrid: TimeGrid;
  bpm: number;
}

export type TimeGrid = '1/4' | '1/8' | '1/16' | '1/8T';

export type DemoStyle = 'pop' | 'ballad' | 'rnb';

export interface HistorySnapshot {
  notes: PitchNote[];
  label: string;
}

export interface AudioAnalysisResult {
  notes: PitchNote[];
  duration: number;
  sampleRate: number;
  peaks: number[];
}

export interface VstExportConfig {
  pluginName: string;
  manufacturer: string;
  manufacturerCode: string;
  pluginCode: string;
  version: string;
  sampleRateDefault: number;
  includeFormant: boolean;
  includeScaleQuantizer: boolean;
  includeMidiOut: boolean;
  includeAraNotes: boolean;
  enableAra2: boolean;
  includeGithubWorkflow: boolean;
}
