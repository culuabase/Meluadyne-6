import { CanvasTheme } from '../types/pitch';

export interface AppearanceSettings {
  presetId: string;
  bgBrightness: number;   // -40 .. +40 (%)
  bgContrast: number;     //  50 .. 160 (%)
  bgHue: number;          //   0 .. 360 (deg)
  bgTint: number;         //   0 .. 100 (%)
  noteHue: number;        // -180 .. +180 (deg)
  noteBrightness: number; //  60 .. 140 (%)
  noteContrast: number;   //  60 .. 160 (%)
  noteSaturation: number; //  30 .. 160 (%)
}

export interface AppearancePreset {
  id: string;
  label: string;
  labelEn: string;
  theme: CanvasTheme;
  swatchBg: string;
  swatchNote: string;
  settings: Omit<AppearanceSettings, 'presetId'>;
}

export const DEFAULT_APPEARANCE: AppearanceSettings = {
  presetId: 'melodyne_classic',
  bgBrightness: 0,
  bgContrast: 100,
  bgHue: 220,
  bgTint: 0,
  noteHue: 0,
  noteBrightness: 100,
  noteContrast: 100,
  noteSaturation: 100,
};

export const APPEARANCE_PRESETS: AppearancePreset[] = [
  {
    id: 'melodyne_classic',
    label: 'Cổ điển (Melodyne)',
    labelEn: 'Melodyne Classic',
    theme: 'classic',
    swatchBg: '#e8eaee',
    swatchNote: '#ee783d',
    settings: {
      bgBrightness: 0,
      bgContrast: 100,
      bgHue: 220,
      bgTint: 0,
      noteHue: 0,
      noteBrightness: 100,
      noteContrast: 100,
      noteSaturation: 100,
    },
  },
  {
    id: 'melua_dark',
    label: 'Tối ấm (MeLửa)',
    labelEn: 'MeLửa Dark',
    theme: 'dark',
    swatchBg: '#191a1f',
    swatchNote: '#e84a2f',
    settings: {
      bgBrightness: 2,
      bgContrast: 108,
      bgHue: 12,
      bgTint: 16,
      noteHue: -8,
      noteBrightness: 104,
      noteContrast: 110,
      noteSaturation: 118,
    },
  },
  {
    id: 'vovious_midnight',
    label: 'Đêm xanh (Vovious)',
    labelEn: 'Vovious Midnight',
    theme: 'dark',
    swatchBg: '#121a2b',
    swatchNote: '#47b8f0',
    settings: {
      bgBrightness: 0,
      bgContrast: 115,
      bgHue: 218,
      bgTint: 48,
      noteHue: 185,
      noteBrightness: 102,
      noteContrast: 108,
      noteSaturation: 112,
    },
  },
  {
    id: 'high_contrast',
    label: 'Tương phản cao',
    labelEn: 'High Contrast',
    theme: 'dark',
    swatchBg: '#0b0c0f',
    swatchNote: '#ffb703',
    settings: {
      bgBrightness: -14,
      bgContrast: 145,
      bgHue: 220,
      bgTint: 6,
      noteHue: 18,
      noteBrightness: 114,
      noteContrast: 132,
      noteSaturation: 130,
    },
  },
  {
    id: 'warm_amber',
    label: 'Hổ phách ấm',
    labelEn: 'Warm Amber',
    theme: 'dark',
    swatchBg: '#1f1813',
    swatchNote: '#f5a623',
    settings: {
      bgBrightness: 6,
      bgContrast: 106,
      bgHue: 28,
      bgTint: 42,
      noteHue: 26,
      noteBrightness: 105,
      noteContrast: 108,
      noteSaturation: 105,
    },
  },
  {
    id: 'ocean_light',
    label: 'Biển xanh sáng',
    labelEn: 'Ocean Light',
    theme: 'classic',
    swatchBg: '#dde8ef',
    swatchNote: '#14b8a6',
    settings: {
      bgBrightness: -3,
      bgContrast: 110,
      bgHue: 198,
      bgTint: 38,
      noteHue: 152,
      noteBrightness: 96,
      noteContrast: 110,
      noteSaturation: 108,
    },
  },
];

export const NOTE_COLOR_SWATCHES: Array<{ label: string; labelEn: string; hue: number; color: string }> = [
  { label: 'Cam', labelEn: 'Orange', hue: 0, color: '#ee783d' },
  { label: 'Đỏ Lửa', labelEn: 'Red', hue: -18, color: '#e63946' },
  { label: 'Vàng', labelEn: 'Gold', hue: 28, color: '#f5b041' },
  { label: 'Ngọc', labelEn: 'Teal', hue: 148, color: '#2ec4b6' },
  { label: 'Dương', labelEn: 'Blue', hue: -158, color: '#3b82f6' },
  { label: 'Tím', labelEn: 'Purple', hue: -68, color: '#a855f7' },
];

/** Convert a 0..360 hue angle into a clear Vietnamese (or English) color name. */
export function getHueColorName(hueDeg: number, lang: 'vi' | 'en' = 'vi'): string {
  const h = ((hueDeg % 360) + 360) % 360;
  if (h < 18 || h >= 342) return lang === 'vi' ? 'Đỏ' : 'Red';
  if (h < 45) return lang === 'vi' ? 'Cam' : 'Orange';
  if (h < 70) return lang === 'vi' ? 'Vàng' : 'Yellow';
  if (h < 150) return lang === 'vi' ? 'Xanh lá' : 'Green';
  if (h < 195) return lang === 'vi' ? 'Xanh ngọc' : 'Cyan';
  if (h < 255) return lang === 'vi' ? 'Xanh dương' : 'Blue';
  if (h < 300) return lang === 'vi' ? 'Tím' : 'Purple';
  return lang === 'vi' ? 'Hồng' : 'Pink';
}

/** Convert a note hue shift (relative to classic Melodyne orange ~20 deg) into a color name. */
export function getNoteHueColorName(noteHueShift: number, lang: 'vi' | 'en' = 'vi'): string {
  return getHueColorName(20 + noteHueShift, lang);
}

function clamp01(v: number): number {
  return Math.max(0, Math.min(1, v));
}

function hexToRgb(hex: string): [number, number, number] {
  const clean = hex.replace('#', '');
  const n = parseInt(clean.length === 3 ? clean.split('').map((c) => c + c).join('') : clean, 16);
  return [((n >> 16) & 255) / 255, ((n >> 8) & 255) / 255, (n & 255) / 255];
}

function rgbToHex(r: number, g: number, b: number): string {
  const toByte = (v: number) =>
    Math.round(clamp01(v) * 255)
      .toString(16)
      .padStart(2, '0');
  return `#${toByte(r)}${toByte(g)}${toByte(b)}`;
}

function rgbToHsl(r: number, g: number, b: number): [number, number, number] {
  const max = Math.max(r, g, b);
  const min = Math.min(r, g, b);
  const l = (max + min) / 2;
  if (max === min) return [0, 0, l];
  const d = max - min;
  const s = l > 0.5 ? d / (2 - max - min) : d / (max + min);
  let h = 0;
  if (max === r) h = (g - b) / d + (g < b ? 6 : 0);
  else if (max === g) h = (b - r) / d + 2;
  else h = (r - g) / d + 4;
  return [h * 60, s, l];
}

function hslToRgb(h: number, s: number, l: number): [number, number, number] {
  const hn = ((h % 360) + 360) % 360;
  const c = (1 - Math.abs(2 * l - 1)) * clamp01(s);
  const x = c * (1 - Math.abs(((hn / 60) % 2) - 1));
  const m = l - c / 2;
  let r = 0,
    g = 0,
    b = 0;
  if (hn < 60) [r, g, b] = [c, x, 0];
  else if (hn < 120) [r, g, b] = [x, c, 0];
  else if (hn < 180) [r, g, b] = [0, c, x];
  else if (hn < 240) [r, g, b] = [0, x, c];
  else if (hn < 300) [r, g, b] = [x, 0, c];
  else [r, g, b] = [c, 0, x];
  return [r + m, g + m, b + m];
}

/** Fast check to skip per-pixel HSL math when default settings are active. */
export function isDefaultAppearance(a: AppearanceSettings): boolean {
  return (
    Math.abs(a.bgBrightness) < 0.5 &&
    Math.abs(a.bgContrast - 100) < 0.5 &&
    a.bgTint < 0.5 &&
    Math.abs(a.noteHue) < 0.5 &&
    Math.abs(a.noteBrightness - 100) < 0.5 &&
    Math.abs(a.noteContrast - 100) < 0.5 &&
    Math.abs(a.noteSaturation - 100) < 0.5
  );
}

/** Adjust a canvas background hex colour using brightness, contrast, hue tint & strength. */
export function adjustBgHex(hex: string, a: AppearanceSettings, isClassic: boolean): string {
  if (Math.abs(a.bgBrightness) < 0.5 && Math.abs(a.bgContrast - 100) < 0.5 && a.bgTint < 0.5) {
    return hex;
  }
  let [r, g, b] = hexToRgb(hex);

  // Contrast centered around classic light midtone or dark midtone so lane separation stays crisp
  const pivot = isClassic ? 0.88 : 0.11;
  const cf = a.bgContrast / 100;
  r = pivot + (r - pivot) * cf;
  g = pivot + (g - pivot) * cf;
  b = pivot + (b - pivot) * cf;

  // Brightness offset
  const bo = a.bgBrightness / 100;
  r = clamp01(r + bo);
  g = clamp01(g + bo);
  b = clamp01(b + bo);

  // Tint colour blend preserving perceived luminance
  if (a.bgTint > 0.5) {
    const [, , l] = rgbToHsl(r, g, b);
    const tintSat = isClassic ? 0.36 : 0.42;
    const [tr, tg, tb] = hslToRgb(a.bgHue, tintSat, clamp01(l));
    const mix = clamp01(a.bgTint / 100) * 0.65;
    r = r * (1 - mix) + tr * mix;
    g = g * (1 - mix) + tg * mix;
    b = b * (1 - mix) + tb * mix;
  }

  return rgbToHex(r, g, b);
}

/** Scale grid line alpha so horizontal/vertical grid stays crisp when background contrast changes. */
export function adjustGridAlpha(baseAlpha: number, a: AppearanceSettings): number {
  const cf = a.bgContrast / 100;
  return clamp01(baseAlpha * (0.45 + 0.55 * cf));
}

/** Adjust a note blob hex colour using hue rotation, saturation, brightness & contrast. */
export function adjustNoteHex(hex: string, a: AppearanceSettings): string {
  if (
    Math.abs(a.noteHue) < 0.5 &&
    Math.abs(a.noteBrightness - 100) < 0.5 &&
    Math.abs(a.noteContrast - 100) < 0.5 &&
    Math.abs(a.noteSaturation - 100) < 0.5
  ) {
    return hex;
  }
  const [r0, g0, b0] = hexToRgb(hex);
  const [h, s, l] = rgbToHsl(r0, g0, b0);
  const nh = h + a.noteHue;
  const ns = clamp01(s * (a.noteSaturation / 100));
  const nl = clamp01(l * (a.noteBrightness / 100));
  let [r, g, b] = hslToRgb(nh, ns, nl);

  const cf = a.noteContrast / 100;
  r = clamp01(0.5 + (r - 0.5) * cf);
  g = clamp01(0.5 + (g - 0.5) * cf);
  b = clamp01(0.5 + (b - 0.5) * cf);

  return rgbToHex(r, g, b);
}
