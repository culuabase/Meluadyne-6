import { ToolMode } from '../types/pitch';

export type ToolShortcutMap = Record<ToolMode, string>;

export const TOOL_SHORTCUT_META: Array<{ id: ToolMode; label: string }> = [
  { id: 'main', label: 'Main Tool' },
  { id: 'pitch', label: 'Pitch Tool' },
  { id: 'formant', label: 'Formant Tool' },
  { id: 'amplitude', label: 'Amplitude Tool' },
  { id: 'timing', label: 'Time Tool' },
  { id: 'split', label: 'Note Separation (Cut)' },
  { id: 'draw', label: 'Brush Draw (Vovious)' },
  { id: 'modulation', label: 'Pitch Modulation' },
  { id: 'drift', label: 'Pitch Drift' },
  { id: 'sibilant', label: 'Sibilant Balance' },
  { id: 'attack', label: 'Attack Speed' },
  { id: 'fade', label: 'Fade / Transition' },
  { id: 'pan', label: 'Scroll / Hand Tool' },
  { id: 'zoom', label: 'Zoom Tool' },
];

export const DEFAULT_TOOL_SHORTCUTS: ToolShortcutMap = {
  main: '1',
  pitch: '2',
  formant: '3',
  amplitude: '4',
  timing: '5',
  split: '6',
  draw: '7',
  modulation: 'm',
  drift: 'd',
  sibilant: 's',
  attack: 'a',
  fade: 'f',
  pan: 'h',
  zoom: 'z',
};

const SHORTCUTS_STORAGE_KEY = 'meluadyne_tool_shortcuts_v1';

export function loadToolShortcuts(): ToolShortcutMap {
  try {
    const raw = localStorage.getItem(SHORTCUTS_STORAGE_KEY);
    if (!raw) return { ...DEFAULT_TOOL_SHORTCUTS };
    const parsed = JSON.parse(raw) as Partial<ToolShortcutMap>;
    const next: ToolShortcutMap = { ...DEFAULT_TOOL_SHORTCUTS };
    for (const item of TOOL_SHORTCUT_META) {
      const val = parsed[item.id];
      if (typeof val === 'string' && val.length === 1) {
        next[item.id] = val.toLowerCase();
      }
    }
    return next;
  } catch {
    return { ...DEFAULT_TOOL_SHORTCUTS };
  }
}

export function saveToolShortcuts(map: ToolShortcutMap): void {
  try {
    localStorage.setItem(SHORTCUTS_STORAGE_KEY, JSON.stringify(map));
  } catch {
    // ignore storage errors
  }
}

export function formatShortcutKey(key: string): string {
  if (!key) return '-';
  return key.toUpperCase();
}
