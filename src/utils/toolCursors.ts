import { ToolMode } from '../types/pitch';

/**
 * Crisp inline SVG cursor strings matching MelodyneToolIcons.tsx 1-to-1.
 * Every icon renders a soft white halo underneath a dark charcoal stroke so
 * it stays razor-sharp on both Classic Light and Dark Studio canvases.
 */
function buildSvgCursor(body: string, hotspotX = 13, hotspotY = 13): string {
  const svg = [
    `<svg xmlns="http://www.w3.org/2000/svg" width="26" height="26" viewBox="0 0 24 24" fill="none" stroke-linecap="round" stroke-linejoin="round">`,
    `<g stroke="#ffffff" stroke-width="3.6" fill="none">${body}</g>`,
    `<g stroke="#14161b" stroke-width="1.8" fill="none">${body}</g>`,
    `</svg>`,
  ].join('');
  return `url("data:image/svg+xml;charset=utf-8,${encodeURIComponent(svg)}") ${hotspotX} ${hotspotY}, auto`;
}

const TOOL_SVG_BODIES: Record<Exclude<ToolMode, 'main'>, { body: string; hx?: number; hy?: number }> = {
  pitch: {
    body: `<path d="M12 3V7.5M9.5 5.6L12 3L14.5 5.6"/><path d="M12 21V16.5M9.5 18.4L12 21L14.5 18.4"/><ellipse cx="12" cy="12" rx="4.4" ry="2.5"/>`,
  },
  modulation: {
    body: `<path d="M12 3V21M9.6 5.4L12 3L14.4 5.4M9.6 18.6L12 21L14.4 18.6"/><path d="M4.2 13C6.2 7.5 8.5 16.5 12 12C15.5 7.5 17.8 16.5 19.8 11"/>`,
  },
  drift: {
    body: `<path d="M4 15.2C6.8 15.2 8.8 9.2 12.2 9.2C15.6 9.2 17.4 14.8 20 14.8"/><path d="M6.2 4.5V10.5M4.4 8.7L6.2 10.5L8 8.7"/><path d="M17.8 19.5V13.5M16 15.3L17.8 13.5L19.6 15.3"/>`,
  },
  draw: {
    body: `<path d="M15.6 4.0L20.0 8.4L11.0 17.4L3.5 20.5L6.6 13.0L15.6 4.0Z"/><path d="M15.6 4.0C16.8 2.8 18.8 2.8 20.0 4.0C21.2 5.2 21.2 7.2 20.0 8.4"/><path d="M13.8 5.8L18.2 10.2"/><path d="M6.6 13.0L11.0 17.4"/><path d="M10.8 20.8C13.6 18.2 16.6 22.6 20.6 19.2"/>`,
    hx: 4,
    hy: 21,
  },
  formant: {
    body: `<path d="M3 18.5H21"/><path d="M5.5 18.5V9.5M8.8 18.5V13M12 18.5V6.5M15.2 18.5V11.5M18.5 18.5V15"/>`,
  },
  amplitude: {
    body: `<path d="M5 4H19M5 20H19"/><path d="M12 7.5V16.5M9 10.2L12 7.5L15 10.2M9 13.8L12 16.5L15 13.8"/>`,
  },
  fade: {
    body: `<path d="M3.5 18.5H20.5"/><path d="M5.5 18.5L9.5 7H14.5L18.5 18.5"/><line x1="12" y1="7" x2="12" y2="18.5"/>`,
  },
  sibilant: {
    body: `<path d="M5 4V20" stroke-dasharray="2 2"/><path d="M11 4V20"/><path d="M14.5 9V15M17.5 6.5V17.5M20.5 10.5V13.5"/><path d="M7.5 12H10"/>`,
  },
  timing: {
    body: `<circle cx="12" cy="12" r="2.1"/><path d="M3.5 12H9.2M6 9.2L3.5 12L6 14.8"/><path d="M20.5 12H14.8M18 9.2L20.5 12L18 14.8"/>`,
  },
  attack: {
    body: `<circle cx="12" cy="12" r="2.1"/><path d="M12 4V20M9.8 6L12 4L14.2 6M9.8 18L12 20L14.2 18"/><path d="M4 12H20M6 9.8L4 12L6 14.2M18 9.8L20 12L18 14.2"/>`,
  },
  split: {
    body: `<path d="M12 4V20" stroke-dasharray="2.5 2.5"/><path d="M3.5 12H9M6.2 9.6L9 12L6.2 14.4"/><path d="M20.5 12H15M17.8 9.6L15 12L17.8 14.4"/>`,
  },
  pan: {
    body: `<path d="M8.5 12V6.2C8.5 5.4 9.1 4.8 9.9 4.8S11.3 5.4 11.3 6.2V11"/><path d="M11.3 11V5C11.3 4.2 11.9 3.6 12.7 3.6S14.1 4.2 14.1 5V11"/><path d="M14.1 11V6.3C14.1 5.5 14.7 4.9 15.5 4.9S16.9 5.5 16.9 6.3V13.6C16.9 17.2 14.8 20 11.8 20C9.1 20 7.2 18.2 6.1 15.6L4.6 12.2C4.2 11.4 4.8 10.6 5.6 10.6C6.3 10.6 6.8 11 7.1 11.6L8.5 13.5"/>`,
  },
  zoom: {
    body: `<circle cx="10.5" cy="10.5" r="5.5"/><path d="M14.8 14.8L20 20"/>`,
    hx: 11,
    hy: 11,
  },
};

const CURSOR_CACHE = new Map<ToolMode, string>();

export function getToolCursorCss(tool: ToolMode): string {
  if (tool === 'main') return 'default';
  const cached = CURSOR_CACHE.get(tool);
  if (cached) return cached;
  const spec = TOOL_SVG_BODIES[tool];
  const cursor = buildSvgCursor(spec.body, spec.hx ?? 13, spec.hy ?? 13);
  CURSOR_CACHE.set(tool, cursor);
  return cursor;
}
