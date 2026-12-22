import React, { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import {
  evaluateCustomCurveOffset,
  evaluateDisplayedMidi,
  simplifyFreehandCurveToNodes,
} from '../audio/renderer';
import { CanvasTheme, CustomCurveNode, PitchNote, ScaleType, TimeGrid, ToolMode } from '../types/pitch';
import {
  BLACK_KEY_CLASSES,
  clamp,
  dbToLinear,
  formatCents,
  formatDb,
  getCentsDeviation,
  getGridStepSeconds,
  isMidiInScale,
  MIDI_MAX,
  MIDI_MIN,
  midiToNoteName,
  NOTE_NAMES,
  SCALE_DEFINITIONS,
  snapMidiToScale,
} from '../utils/musicTheory';
import {
  adjustBgHex,
  adjustGridAlpha,
  adjustNoteHex,
  AppearanceSettings,
  DEFAULT_APPEARANCE,
} from '../utils/appearance';
import { getToolCursorCss } from '../utils/toolCursors';

interface PitchCanvasProps {
  notes: PitchNote[];
  duration: number;
  globalPeaks: number[];
  selectedIds: Set<string>;
  tool: ToolMode;
  canvasTheme: CanvasTheme;
  appearance?: AppearanceSettings;
  keyRoot: number;
  scaleType: ScaleType;
  snapToScale: boolean;
  bpm: number;
  timeGrid: TimeGrid;
  pxPerSecond: number;
  pxPerSemitone: number;
  playheadTime: number;
  isPlaying: boolean;
  isBypassed: boolean;
  showOriginalNotes: boolean;
  loopRange: [number, number] | null;
  onSelectNotes: (ids: Set<string>) => void;
  onNotesChange: (nextNotes: PitchNote[], commitHistory?: boolean, label?: string) => void;
  onSplitNote: (noteId: string, timelineTime: number) => void;
  onMergeNotes: (leftId: string, rightId: string) => void;
  onSeek: (time: number) => void;
  onAuditionMidi: (midi: number) => void;
  onStartHoldAudition: (midi: number) => void;
  onUpdateHoldAudition: (midi: number) => void;
  onStopHoldAudition: () => void;
  onZoomChange: (nextPxPerSec: number, nextPxPerSemi: number) => void;
  onOpenContextPalette: (screenX: number, screenY: number) => void;
  onDoubleClickEmpty?: (time: number) => void;
  trackKey?: number;
}

type DragKind =
  | 'move-pitch'
  | 'move-time'
  | 'resize-left'
  | 'resize-right'
  | 'modulation'
  | 'drift'
  | 'formant'
  | 'amplitude'
  | 'sibilant'
  | 'attack'
  | 'fade'
  | 'draw-freehand'
  | 'drag-curve-node'
  | 'transition-smooth'
  | 'pan'
  | 'zoom-drag'
  | 'marquee'
  | 'scrub';

interface DragState {
  kind: DragKind;
  startX: number;
  startY: number;
  pointerX: number;
  pointerY: number;
  startScrollLeft: number;
  startScrollTop: number;
  initialNotes: Map<string, PitchNote>;
  primaryId: string | null;
  fineMode: boolean;
  lastAuditionMidi: number | null;
  hasMutated: boolean;
  nodeIndex?: number;
  nodeStartOffset?: number;
  drawPendingAnchor?: boolean;
  startPxPerSec?: number;
  startPxPerSemi?: number;
  anchorTime?: number;
  anchorMidi?: number;
  altDown?: boolean;
  neighborSnapshots?: Map<string, PitchNote>;
}

const COL_TUNING_WIDTH = 22;
const COL_SCALE_WIDTH = 80;
const COL_CLEF_WIDTH = 30;
const KEYBOARD_WIDTH = COL_TUNING_WIDTH + COL_SCALE_WIDTH + COL_CLEF_WIDTH; // 132px 3-column Melodyne Studio ruler
const RULER_HEIGHT = 32;
const NUM_SEMITONES = MIDI_MAX - MIDI_MIN + 1;

/**
 * Generates an organic Melodyne-style waveform blob path using smoothed envelope peaks.
 * Keeps flat vertical slices when adjacent notes sit close together (like real Melodyne separations).
 */
function traceOrganicBlobPath(
  ctx: CanvasRenderingContext2D,
  x: number,
  width: number,
  cy: number,
  maxHalfH: number,
  peaks: number[],
  gainScale: number,
  flatLeft: boolean,
  flatRight: boolean
) {
  const sampleCount = Math.max(12, Math.min(56, Math.round(width / 4.5)));
  const topPts: Array<{ x: number; y: number }> = [];
  const botPts: Array<{ x: number; y: number }> = [];

  // Smooth the peak envelope lightly so contours look lush & organic like Melodyne
  const env: number[] = new Array(sampleCount);
  for (let i = 0; i < sampleCount; i++) {
    const t = sampleCount > 1 ? i / (sampleCount - 1) : 0.5;
    let raw = 0.55;
    if (peaks && peaks.length > 0) {
      const fIdx = t * (peaks.length - 1);
      const i0 = Math.floor(fIdx);
      const i1 = Math.min(peaks.length - 1, i0 + 1);
      const frac = fIdx - i0;
      raw = peaks[i0] * (1 - frac) + peaks[i1] * frac;
    }

    // Taper smoothly at free ends; stay full at sliced vertical separations
    let edgeTaper = 1;
    if (!flatLeft && t < 0.08) edgeTaper = Math.sin(((t / 0.08) * Math.PI) / 2);
    if (!flatRight && t > 0.92) edgeTaper = Math.sin((((1 - t) / 0.08) * Math.PI) / 2);

    // Subtle organic harmonic ripple
    const organic = 0.88 + 0.12 * Math.sin(t * Math.PI * 6.5 + i * 0.45);
    const amp = clamp(raw * gainScale * organic, 0.16, 1.08) * edgeTaper;
    env[i] = Math.max(flatLeft && i === 0 ? maxHalfH * 0.55 : flatRight && i === sampleCount - 1 ? maxHalfH * 0.55 : 2.5, amp * maxHalfH);
  }

  // Light 3-tap smoothing pass
  for (let i = 0; i < sampleCount; i++) {
    const prev = env[Math.max(0, i - 1)];
    const curr = env[i];
    const next = env[Math.min(sampleCount - 1, i + 1)];
    const smoothed = prev * 0.22 + curr * 0.56 + next * 0.22;
    const px = x + (sampleCount > 1 ? (i / (sampleCount - 1)) * width : 0);
    topPts.push({ x: px, y: cy - smoothed });
    botPts.push({ x: px, y: cy + smoothed });
  }

  ctx.beginPath();
  // Top edge (left -> right)
  ctx.moveTo(topPts[0].x, topPts[0].y);
  for (let i = 1; i < topPts.length - 1; i++) {
    const xc = (topPts[i].x + topPts[i + 1].x) * 0.5;
    const yc = (topPts[i].y + topPts[i + 1].y) * 0.5;
    ctx.quadraticCurveTo(topPts[i].x, topPts[i].y, xc, yc);
  }
  const lastTop = topPts[topPts.length - 1];
  ctx.lineTo(lastTop.x, lastTop.y);

  // Right vertical seam or rounded cap
  const lastBot = botPts[botPts.length - 1];
  if (flatRight) {
    ctx.lineTo(lastBot.x, lastBot.y);
  } else {
    ctx.quadraticCurveTo(lastTop.x + 4, cy, lastBot.x, lastBot.y);
  }

  // Bottom edge (right -> left)
  for (let i = botPts.length - 2; i > 0; i--) {
    const xc = (botPts[i].x + botPts[i - 1].x) * 0.5;
    const yc = (botPts[i].y + botPts[i - 1].y) * 0.5;
    ctx.quadraticCurveTo(botPts[i].x, botPts[i].y, xc, yc);
  }
  ctx.lineTo(botPts[0].x, botPts[0].y);

  // Left vertical seam or rounded cap
  if (flatLeft) {
    ctx.closePath();
  } else {
    ctx.quadraticCurveTo(topPts[0].x - 4, cy, topPts[0].x, topPts[0].y);
    ctx.closePath();
  }
}

export const PitchCanvas: React.FC<PitchCanvasProps> = ({
  notes,
  duration,
  globalPeaks,
  selectedIds,
  tool,
  canvasTheme,
  appearance = DEFAULT_APPEARANCE,
  keyRoot,
  scaleType,
  snapToScale,
  bpm,
  timeGrid,
  pxPerSecond,
  pxPerSemitone,
  playheadTime,
  isPlaying,
  isBypassed,
  showOriginalNotes,
  loopRange,
  onSelectNotes,
  onNotesChange,
  onSplitNote,
  onMergeNotes,
  onSeek,
  onAuditionMidi,
  onStartHoldAudition,
  onUpdateHoldAudition,
  onStopHoldAudition,
  onZoomChange,
  onOpenContextPalette,
  onDoubleClickEmpty,
  trackKey = 0,
}) => {
  const containerRef = useRef<HTMLDivElement>(null);
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const [viewport, setViewport] = useState({ width: 1000, height: 520 });
  const [scrollLeft, setScrollLeft] = useState(0);
  const [scrollTop, setScrollTop] = useState(0);
  const [hoveredId, setHoveredId] = useState<string | null>(null);
  const [hoverSplitPos, setHoverSplitPos] = useState<{ noteId: string; x: number } | null>(null);
  const [hoverMergeSeam, setHoverMergeSeam] = useState<{ leftId: string; rightId: string; x: number; yMid: number } | null>(null);
  const [dragLabel, setDragLabel] = useState<{ x: number; y: number; text: string } | null>(null);
  const [pointerPos, setPointerPos] = useState<{ x: number; y: number } | null>(null);
  const [draftCurve, setDraftCurve] = useState<{ noteId: string; nodes: CustomCurveNode[] } | null>(null);
  const [freehandStroke, setFreehandStroke] = useState<{ noteId: string; pts: CustomCurveNode[] } | null>(null);
  const [worldStroke, setWorldStroke] = useState<Array<{ time: number; midi: number }> | null>(null);
  const [hoveredNode, setHoveredNode] = useState<{ noteId: string; index: number } | null>(null);
  const [hoveredCurveInsert, setHoveredCurveInsert] = useState<{ noteId: string; t: number; offset: number; x: number; y: number } | null>(null);
  const [hoveredTransitionId, setHoveredTransitionId] = useState<string | null>(null);
  const [blobScale, setBlobScale] = useState<number>(() => {
    try {
      const saved = Number(localStorage.getItem('meluadyne_blob_scale_v1'));
      return Number.isFinite(saved) && saved >= 0.4 && saved <= 2.4 ? saved : 1.0;
    } catch {
      return 1.0;
    }
  });
  useEffect(() => {
    try {
      localStorage.setItem('meluadyne_blob_scale_v1', String(blobScale));
    } catch {
      // Ignore quota errors
    }
  }, [blobScale]);
  const [isGrabbing, setIsGrabbing] = useState<boolean>(false);
  const dragRef = useRef<DragState | null>(null);
  const freehandPtsRef = useRef<CustomCurveNode[]>([]);
  const worldStrokeRef = useRef<Array<{ time: number; midi: number }>>([]);
  const cornerDragRef = useRef<{
    startX: number;
    startY: number;
    initPxSec: number;
    initPxSemi: number;
    centerTime: number;
    centerMidi: number;
  } | null>(null);
  const blobSliderDragRef = useRef<{
    startY: number;
    initScale: number;
  } | null>(null);

  const isClassic = canvasTheme === 'classic';

  const totalWidth = useMemo(
    () => Math.max(viewport.width - KEYBOARD_WIDTH, Math.ceil((duration + 1.0) * pxPerSecond)),
    [duration, pxPerSecond, viewport.width]
  );
  const totalHeight = useMemo(() => NUM_SEMITONES * pxPerSemitone, [pxPerSemitone]);

  useEffect(() => {
    const el = containerRef.current;
    if (!el) return;
    const ro = new ResizeObserver((entries) => {
      for (const entry of entries) {
        const { width, height } = entry.contentRect;
        setViewport({ width: Math.max(320, width), height: Math.max(280, height) });
      }
    });
    ro.observe(el);
    return () => ro.disconnect();
  }, []);

  const lastCenteredKeyRef = useRef<number | null>(null);
  useEffect(() => {
    if (lastCenteredKeyRef.current === trackKey || viewport.height <= 300 || notes.length === 0) return;
    const avgMidi = notes.reduce((acc, n) => acc + n.origMidi, 0) / notes.length;
    const targetRowY = (MIDI_MAX - avgMidi) * pxPerSemitone;
    const desiredScrollTop = clamp(
      targetRowY - (viewport.height - RULER_HEIGHT) * 0.5,
      0,
      Math.max(0, totalHeight - (viewport.height - RULER_HEIGHT))
    );
    setScrollLeft(0);
    setScrollTop(desiredScrollTop);
    lastCenteredKeyRef.current = trackKey;
  }, [notes, pxPerSemitone, totalHeight, trackKey, viewport.height]);

  const timeToScreenX = useCallback(
    (time: number) => KEYBOARD_WIDTH + time * pxPerSecond - scrollLeft,
    [pxPerSecond, scrollLeft]
  );

  const screenXToTime = useCallback(
    (x: number) => (x - KEYBOARD_WIDTH + scrollLeft) / pxPerSecond,
    [pxPerSecond, scrollLeft]
  );

  const midiToScreenY = useCallback(
    (midi: number) => RULER_HEIGHT + (MIDI_MAX - midi + 0.5) * pxPerSemitone - scrollTop,
    [pxPerSemitone, scrollTop]
  );

  const screenYToMidi = useCallback(
    (y: number) => MIDI_MAX + 0.5 - (y - RULER_HEIGHT + scrollTop) / pxPerSemitone,
    [pxPerSemitone, scrollTop]
  );

  const getTransitionArcGeometry = useCallback(
    (a: PitchNote, b: PitchNote) => {
      const smoothPct = clamp(b.transitionSmoothPct ?? 20, 0, 100);
      const aWidth = Math.max(12, (a.end - a.start) * pxPerSecond);
      const bWidth = Math.max(12, (b.end - b.start) * pxPerSecond);
      const pullA = Math.min(aWidth * 0.34, 2.5 + (smoothPct / 100) * Math.max(18, aWidth * 0.28));
      const pullB = Math.min(bWidth * 0.34, 2.5 + (smoothPct / 100) * Math.max(18, bWidth * 0.28));
      const ax = timeToScreenX(a.end) - pullA;
      const ay = midiToScreenY(a.targetMidi);
      const bx = timeToScreenX(b.start) + pullB;
      const by = midiToScreenY(b.targetMidi);
      const midX = (ax + bx) * 0.5;
      // Tight natural transition at default 20%; soft sweeping glide when dragged up toward 100%
      const tension = 0.04 + (smoothPct / 100) * 0.38;
      const c1x = ax + (bx - ax) * (0.5 - tension * 0.65);
      const c2x = bx - (bx - ax) * (0.5 - tension * 0.65);
      return { ax, ay, bx, by, midX, c1x, c2x, smoothPct };
    },
    [midiToScreenY, pxPerSecond, timeToScreenX]
  );

  const hitTestTransitionArc = useCallback(
    (x: number, y: number): { leftNote: PitchNote; rightNote: PitchNote } | null => {
      if (x < KEYBOARD_WIDTH || y < RULER_HEIGHT) return null;
      const sorted = [...notes].sort((p, q) => p.start - q.start);
      let best: { leftNote: PitchNote; rightNote: PitchNote; distSq: number } | null = null;
      for (let i = 0; i < sorted.length - 1; i++) {
        const a = sorted[i];
        const b = sorted[i + 1];
        if (b.start - a.end > 0.28) continue;
        const { ax, ay, bx, by, c1x, c2x } = getTransitionArcGeometry(a, b);
        if (x < Math.min(ax, bx) - 10 || x > Math.max(ax, bx) + 10) continue;
        for (let s = 0; s <= 18; s++) {
          const t = s / 18;
          // Only activate transition tool in the MIDDLE section between the two notes (avoid misclicks near note heads/tails)
          if (t < 0.3 || t > 0.7) continue;
          const u = 1 - t;
          const px = u * u * u * ax + 3 * u * u * t * c1x + 3 * u * t * t * c2x + t * t * t * bx;
          const py = u * u * u * ay + 3 * u * u * t * ay + 3 * u * t * t * by + t * t * t * by;
          const dSq = (x - px) ** 2 + (y - py) ** 2;
          if (dSq <= 10 * 10 && (!best || dSq < best.distSq)) {
            best = { leftNote: a, rightNote: b, distSq: dSq };
          }
        }
      }
      return best ? { leftNote: best.leftNote, rightNote: best.rightNote } : null;
    },
    [getTransitionArcGeometry, notes]
  );

  const findAdjacentSeamAt = useCallback(
    (x: number, y: number): { leftId: string; rightId: string; x: number; yMid: number } | null => {
      if (x < KEYBOARD_WIDTH || y < RULER_HEIGHT) return null;
      const sorted = [...notes].sort((p, q) => p.start - q.start);
      const halfH = Math.max(18, pxPerSemitone * 1.15);
      for (let i = 0; i < sorted.length - 1; i++) {
        const a = sorted[i];
        const b = sorted[i + 1];
        if (b.start - a.end > 0.12) continue;
        const seamX = (timeToScreenX(a.end) + timeToScreenX(b.start)) * 0.5;
        const cyA = midiToScreenY(a.targetMidi);
        const cyB = midiToScreenY(b.targetMidi);
        const minY = Math.min(cyA, cyB) - halfH;
        const maxY = Math.max(cyA, cyB) + halfH;
        if (Math.abs(x - seamX) <= 9 && y >= minY && y <= maxY) {
          return { leftId: a.id, rightId: b.id, x: seamX, yMid: (cyA + cyB) * 0.5 };
        }
      }
      return null;
    },
    [midiToScreenY, notes, pxPerSemitone, timeToScreenX]
  );

  const hitTestNote = useCallback(
    (x: number, y: number): { note: PitchNote; edge: 'left' | 'right' | 'body' } | null => {
      if (x < KEYBOARD_WIDTH || y < RULER_HEIGHT) return null;
      const halfH = Math.max(14, pxPerSemitone * 0.95);
      for (let i = notes.length - 1; i >= 0; i--) {
        const n = notes[i];
        const x1 = timeToScreenX(n.start);
        const x2 = timeToScreenX(n.end);
        const cy = midiToScreenY(n.targetMidi);
        if (x >= x1 - 4 && x <= x2 + 4 && Math.abs(y - cy) <= halfH) {
          if (Math.abs(x - x1) <= 9) return { note: n, edge: 'left' };
          if (Math.abs(x - x2) <= 9) return { note: n, edge: 'right' };
          return { note: n, edge: 'body' };
        }
      }
      return null;
    },
    [midiToScreenY, notes, pxPerSemitone, timeToScreenX]
  );

  const findCurveNodeAt = useCallback(
    (x: number, y: number): { note: PitchNote; index: number; node: CustomCurveNode } | null => {
      const hitRadius = 10;
      // Prioritize active draft curve nodes
      if (draftCurve) {
        const dn = notes.find((n) => n.id === draftCurve.noteId);
        if (dn) {
          const bw = Math.max(12, (dn.end - dn.start) * pxPerSecond);
          const nx1 = timeToScreenX(dn.start);
          for (let i = draftCurve.nodes.length - 1; i >= 0; i--) {
            const pt = draftCurve.nodes[i];
            const px = nx1 + pt.t * bw;
            const py = midiToScreenY(dn.targetMidi + pt.offset);
            if ((x - px) ** 2 + (y - py) ** 2 <= hitRadius * hitRadius) {
              return { note: dn, index: i, node: pt };
            }
          }
        }
      }
      // Check committed customCurve nodes on visible notes
      if (tool === 'draw') {
        for (let ni = notes.length - 1; ni >= 0; ni--) {
          const n = notes[ni];
          if (!n.customCurve || n.customCurve.length === 0) continue;
          const bw = Math.max(12, (n.end - n.start) * pxPerSecond);
          const nx1 = timeToScreenX(n.start);
          for (let i = n.customCurve.length - 1; i >= 0; i--) {
            const pt = n.customCurve[i];
            const px = nx1 + pt.t * bw;
            const py = midiToScreenY(n.targetMidi + pt.offset);
            if ((x - px) ** 2 + (y - py) ** 2 <= hitRadius * hitRadius) {
              return { note: n, index: i, node: pt };
            }
          }
        }
      }
      return null;
    },
    [draftCurve, midiToScreenY, notes, pxPerSecond, timeToScreenX, tool]
  );

  const findCurveSegmentAt = useCallback(
    (x: number, y: number): { note: PitchNote; t: number; offset: number; px: number; py: number; insertIndex: number; baseNodes: CustomCurveNode[] } | null => {
      if (tool !== 'draw' && !draftCurve) return null;
      const hitDist = 9;
      const candidates: Array<{ note: PitchNote; nodes: CustomCurveNode[] }> = [];
      if (draftCurve && draftCurve.nodes.length >= 2) {
        const dn = notes.find((n) => n.id === draftCurve.noteId);
        if (dn) candidates.push({ note: dn, nodes: draftCurve.nodes });
      }
      if (tool === 'draw') {
        for (let ni = notes.length - 1; ni >= 0; ni--) {
          const n = notes[ni];
          if (draftCurve && draftCurve.noteId === n.id) continue;
          if (n.customCurve && n.customCurve.length >= 2) {
            candidates.push({ note: n, nodes: n.customCurve });
          }
        }
      }
      for (const { note, nodes: activeNodes } of candidates) {
        const bw = Math.max(12, (note.end - note.start) * pxPerSecond);
        const nx1 = timeToScreenX(note.start);
        const firstX = nx1 + activeNodes[0].t * bw;
        const lastX = nx1 + activeNodes[activeNodes.length - 1].t * bw;
        if (x < firstX - hitDist || x > lastX + hitDist) continue;
        const t = clamp((x - nx1) / bw, activeNodes[0].t, activeNodes[activeNodes.length - 1].t);
        const sampledOff = evaluateCustomCurveOffset(activeNodes, t);
        if (sampledOff === null) continue;
        const cy = midiToScreenY(note.targetMidi + sampledOff);
        if (Math.abs(y - cy) <= hitDist) {
          let insertIndex = activeNodes.length;
          for (let i = 0; i < activeNodes.length; i++) {
            if (activeNodes[i].t > t) {
              insertIndex = i;
              break;
            }
          }
          return { note, t, offset: sampledOff, px: nx1 + t * bw, py: cy, insertIndex, baseNodes: [...activeNodes] };
        }
      }
      return null;
    },
    [draftCurve, midiToScreenY, notes, pxPerSecond, timeToScreenX, tool]
  );

  const commitDraftCurve = useCallback(() => {
    if (!draftCurve) return;
    const updated = notes.map((n) =>
      n.id === draftCurve.noteId
        ? { ...n, customCurve: draftCurve.nodes.length >= 2 ? draftCurve.nodes : undefined }
        : n
    );
    onNotesChange(updated, true, 'Vẽ đường cao độ (Vovious)');
    setDraftCurve(null);
  }, [draftCurve, notes, onNotesChange]);

  const cancelDraftCurve = useCallback(() => {
    setDraftCurve(null);
    setFreehandStroke(null);
  }, []);

  const clearNoteCurve = useCallback(
    (noteId: string) => {
      const updated = notes.map((n) => (n.id === noteId ? { ...n, customCurve: undefined } : n));
      onNotesChange(updated, true, 'Xóa đường vẽ cao độ');
      if (draftCurve?.noteId === noteId) setDraftCurve(null);
    },
    [draftCurve, notes, onNotesChange]
  );

  // Clear orphaned draft curve if the note disappears (undo, delete, split, merge, new track)
  useEffect(() => {
    if (draftCurve && !notes.some((n) => n.id === draftCurve.noteId)) {
      setDraftCurve(null);
      setFreehandStroke(null);
    }
  }, [draftCurve, notes]);

  useEffect(() => {
    if (tool !== 'draw') {
      setHoveredCurveInsert(null);
    }
  }, [tool]);

  // Confirm/cancel/clear draft curve with Enter / Escape / Delete / Backspace
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      const tag = (e.target as HTMLElement | null)?.tagName;
      if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT') return;
      if (draftCurve) {
        if (e.key === 'Enter') {
          e.preventDefault();
          commitDraftCurve();
          return;
        }
        if (e.key === 'Escape') {
          e.preventDefault();
          cancelDraftCurve();
          return;
        }
        if (e.key === 'Delete' || e.key === 'Backspace') {
          e.preventDefault();
          clearNoteCurve(draftCurve.noteId);
          return;
        }
      } else if (tool === 'draw' && (e.key === 'Delete' || e.key === 'Backspace')) {
        const targetId = hoveredId && notes.some((n) => n.id === hoveredId && n.customCurve?.length)
          ? hoveredId
          : notes.find((n) => selectedIds.has(n.id) && n.customCurve?.length)?.id;
        if (targetId) {
          e.preventDefault();
          clearNoteCurve(targetId);
        }
      }
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, [cancelDraftCurve, clearNoteCurve, commitDraftCurve, draftCurve, hoveredId, notes, selectedIds, tool]);

  // High-DPI Melodyne Canvas Rendering
  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const w = viewport.width;
    const h = viewport.height;
    if (canvas.width !== Math.round(w * dpr) || canvas.height !== Math.round(h * dpr)) {
      canvas.width = Math.round(w * dpr);
      canvas.height = Math.round(h * dpr);
    }
    const ctx = canvas.getContext('2d');
    if (!ctx) return;

    ctx.save();
    ctx.scale(dpr, dpr);

    // 1. Canvas Background
    ctx.fillStyle = adjustBgHex(isClassic ? '#f5f6f8' : '#131417', appearance, isClassic);
    ctx.fillRect(0, 0, w, h);

    // 2. Pitch Grid Clip Region
    ctx.save();
    ctx.beginPath();
    ctx.rect(KEYBOARD_WIDTH, RULER_HEIGHT, w - KEYBOARD_WIDTH, h - RULER_HEIGHT);
    ctx.clip();

    // Horizontal semitone rows (clean Melodyne Studio alternating silver-gray lanes)
    for (let midi = MIDI_MIN; midi <= MIDI_MAX; midi++) {
      const yTop = RULER_HEIGHT + (MIDI_MAX - midi) * pxPerSemitone - scrollTop;
      if (yTop + pxPerSemitone < RULER_HEIGHT || yTop > h) continue;
      const pc = ((midi % 12) + 12) % 12;
      const isBlack = BLACK_KEY_CLASSES.has(pc);
      const inScale = isMidiInScale(midi, keyRoot, scaleType);
      const isRoot = scaleType !== 'chromatic' && pc === keyRoot;

      let laneHex: string;
      if (isClassic) {
        if (scaleType !== 'chromatic') {
          laneHex = isRoot ? '#f6f7f9' : inScale ? '#f2f3f5' : '#e1e3e7';
        } else {
          laneHex = isBlack ? '#e2e4e8' : '#f3f4f6';
        }
      } else {
        if (scaleType !== 'chromatic') {
          laneHex = isRoot ? '#20242c' : inScale ? '#1a1d24' : '#13151a';
        } else {
          laneHex = isBlack ? '#131519' : '#181b21';
        }
      }
      ctx.fillStyle = adjustBgHex(laneHex, appearance, isClassic);
      ctx.fillRect(KEYBOARD_WIDTH, yTop, w - KEYBOARD_WIDTH, pxPerSemitone);

      const lineBaseAlpha = isClassic
        ? isRoot
          ? 0.22
          : pc === 0
            ? 0.14
            : 0.08
        : isRoot
          ? 0.16
          : pc === 0
            ? 0.10
            : 0.045;
      const lineAlpha = adjustGridAlpha(lineBaseAlpha, appearance).toFixed(3);
      ctx.strokeStyle = isClassic ? `rgba(0,0,0,${lineAlpha})` : `rgba(255,255,255,${lineAlpha})`;
      ctx.lineWidth = 1;
      ctx.beginPath();
      ctx.moveTo(KEYBOARD_WIDTH, Math.floor(yTop) + 0.5);
      ctx.lineTo(w, Math.floor(yTop) + 0.5);
      ctx.stroke();
    }

    // Vertical BPM grid
    const beatSec = 60 / Math.max(40, bpm);
    const stepSec = getGridStepSeconds(bpm, timeGrid);
    const startSec = Math.max(0, Math.floor(screenXToTime(KEYBOARD_WIDTH) / stepSec) * stepSec);
    const endSec = Math.ceil(screenXToTime(w) / stepSec) * stepSec;

    for (let t = startSec; t <= endSec; t += stepSec) {
      const x = timeToScreenX(t);
      if (x < KEYBOARD_WIDTH) continue;
      const beatIndex = t / beatSec;
      const isBar = Math.abs(beatIndex - Math.round(beatIndex / 4) * 4) < 0.01;
      const isBeat = Math.abs(beatIndex - Math.round(beatIndex)) < 0.01;

      const vBaseAlpha = isClassic
        ? isBar
          ? 0.18
          : isBeat
            ? 0.09
            : 0.035
        : isBar
          ? 0.14
          : isBeat
            ? 0.07
            : 0.025;
      const vAlpha = adjustGridAlpha(vBaseAlpha, appearance).toFixed(3);
      ctx.strokeStyle = isClassic ? `rgba(0,0,0,${vAlpha})` : `rgba(255,255,255,${vAlpha})`;
      ctx.lineWidth = 1;
      ctx.beginPath();
      ctx.moveTo(Math.floor(x) + 0.5, RULER_HEIGHT);
      ctx.lineTo(Math.floor(x) + 0.5, h);
      ctx.stroke();
    }

    // Subtle bottom timeline reference waveform
    if (globalPeaks.length > 0 && duration > 0) {
      const stripBottom = h - 6;
      const stripH = 22;
      ctx.fillStyle = isClassic ? 'rgba(0,0,0,0.06)' : 'rgba(255,255,255,0.045)';
      const bucketSec = duration / globalPeaks.length;
      for (let i = 0; i < globalPeaks.length; i++) {
        const bx = timeToScreenX(i * bucketSec);
        if (bx < KEYBOARD_WIDTH - 2 || bx > w + 2) continue;
        const bw = Math.max(1.2, bucketSec * pxPerSecond - 0.5);
        const bh = Math.max(1, globalPeaks[i] * stripH);
        ctx.fillRect(bx, stripBottom - bh, bw, bh);
      }
    }

    // Determine adjacency for flat vertical Melodyne cuts
    const sorted = [...notes].sort((a, b) => a.start - b.start);
    const flatLeftSet = new Set<string>();
    const flatRightSet = new Set<string>();
    for (let i = 0; i < sorted.length - 1; i++) {
      const a = sorted[i];
      const b = sorted[i + 1];
      if (b.start - a.end < 0.08) {
        flatRightSet.add(a.id);
        flatLeftSet.add(b.id);
      }
    }

    // 2.8. Melodyne Gray Metallic Note Target Boxes & Vertical Cut Lines (Pitch & Split tools)
    if (showOriginalNotes && (tool === 'pitch' || tool === 'split')) {
      const boxH = Math.max(10, pxPerSemitone);
      const cutExt = Math.max(9, pxPerSemitone * 0.52);
      for (const note of notes) {
        const x = timeToScreenX(note.start);
        const bw = Math.max(12, (note.end - note.start) * pxPerSecond);
        if (x + bw < KEYBOARD_WIDTH - 12 || x > w + 12) continue;

        const isSel = selectedIds.has(note.id);
        const rowCenter = midiToScreenY(Math.round(note.targetMidi));
        const boxTop = rowCenter - boxH * 0.5;

        const grad = ctx.createLinearGradient(x, boxTop, x, boxTop + boxH);
        if (isClassic) {
          grad.addColorStop(0, isSel ? '#c9cdd5' : '#d2d5dc');
          grad.addColorStop(0.55, isSel ? '#eaecf0' : '#f5f6f8');
          grad.addColorStop(1, isSel ? '#dfe2e8' : '#eceef2');
        } else {
          grad.addColorStop(0, isSel ? '#343a47' : '#272c36');
          grad.addColorStop(1, isSel ? '#232732' : '#1b1f27');
        }
        ctx.fillStyle = grad;
        ctx.fillRect(x, boxTop, bw, boxH);

        ctx.strokeStyle = isClassic
          ? isSel
            ? '#2f343d'
            : '#5b6069'
          : isSel
            ? '#8e98ab'
            : '#4a5160';
        ctx.lineWidth = isSel ? 1.15 : 0.85;
        ctx.strokeRect(x + 0.5, boxTop + 0.5, Math.max(1, bw - 1), Math.max(1, boxH - 1));

        const showL = tool === 'split' || flatLeftSet.has(note.id);
        const showR = tool === 'split' || flatRightSet.has(note.id);
        ctx.strokeStyle = isClassic ? '#5a5f68' : '#8f97a8';
        ctx.lineWidth = 1;
        if (showL) {
          ctx.beginPath();
          ctx.moveTo(x + 0.5, boxTop - cutExt);
          ctx.lineTo(x + 0.5, boxTop + boxH + cutExt);
          ctx.stroke();
        }
        if (showR) {
          ctx.beginPath();
          ctx.moveTo(x + bw + 0.5, boxTop - cutExt);
          ctx.lineTo(x + bw + 0.5, boxTop + boxH + cutExt);
          ctx.stroke();
        }
      }
    }

    // 3. Draw Organic Melodyne Thermal Blobs (Yellow-White Core -> Orange -> Crimson-Magenta!)
    for (const note of notes) {
      const x = timeToScreenX(note.start);
      const bw = Math.max(12, (note.end - note.start) * pxPerSecond);
      if (x + bw < KEYBOARD_WIDTH - 6 || x > w + 6) continue;

      const cy = midiToScreenY(note.targetMidi);
      const gainScale = clamp(dbToLinear(note.gainDb), 0.35, 1.5);
      const maxHalfH = Math.max(8, pxPerSemitone * 1.24 * blobScale);
      const isSelected = selectedIds.has(note.id);
      const isHovered = hoveredId === note.id;
      const flatL = flatLeftSet.has(note.id);
      const flatR = flatRightSet.has(note.id);
      const isOutOfScale =
        scaleType !== 'chromatic' &&
        !note.isSibilant &&
        !isBypassed &&
        !isMidiInScale(Math.round(note.targetMidi), keyRoot, scaleType);

      // Unclipped Melodyne-style ghost original blob outline when dragged vertically off origMidi
      if (showOriginalNotes && !isBypassed && !note.isSibilant && Math.abs(note.targetMidi - note.origMidi) > 0.08) {
        const origCy = midiToScreenY(note.origMidi);
        ctx.save();
        traceOrganicBlobPath(ctx, x, bw, origCy, maxHalfH, note.waveformPeaks, gainScale, flatL, flatR);
        ctx.strokeStyle = isClassic ? 'rgba(72, 10, 14, 0.72)' : 'rgba(255, 210, 180, 0.36)';
        ctx.lineWidth = 1.1;
        ctx.stroke();
        ctx.restore();
      }

      ctx.save();
      traceOrganicBlobPath(ctx, x, bw, cy, maxHalfH, note.waveformPeaks, gainScale, flatL, flatR);

      // Subtle Melodyne float shadow on classic light canvas
      if (isClassic) {
        ctx.shadowColor = isOutOfScale
          ? isSelected
            ? 'rgba(25, 45, 130, 0.34)'
            : 'rgba(30, 64, 175, 0.20)'
          : isSelected
            ? 'rgba(80, 10, 40, 0.28)'
            : 'rgba(60, 15, 25, 0.16)';
        ctx.shadowBlur = isSelected ? 10 : 6;
        ctx.shadowOffsetY = isSelected ? 3 : 2;
      }

      const grad = ctx.createLinearGradient(0, cy - maxHalfH, 0, cy + maxHalfH);
      if (isBypassed) {
        grad.addColorStop(0.0, 'rgba(138, 145, 158, 0.25)');
        grad.addColorStop(0.5, 'rgba(195, 200, 210, 0.36)');
        grad.addColorStop(1.0, 'rgba(138, 145, 158, 0.25)');
      } else if (note.isSibilant) {
        grad.addColorStop(0.0, 'rgba(128, 134, 148, 0.68)');
        grad.addColorStop(0.5, 'rgba(218, 222, 230, 0.78)');
        grad.addColorStop(1.0, 'rgba(128, 134, 148, 0.68)');
      } else if (isOutOfScale && isSelected) {
        // Distinct selected OUT-OF-SCALE blob (deep indigo -> cobalt -> electric sky-blue core!)
        const c = (hex: string) => adjustNoteHex(hex, appearance);
        grad.addColorStop(0.0, c('#1e1b5e'));
        grad.addColorStop(0.2, c('#3137a8'));
        grad.addColorStop(0.42, c('#2d76d8'));
        grad.addColorStop(0.5, c('#72d5ff'));
        grad.addColorStop(0.58, c('#2d76d8'));
        grad.addColorStop(0.8, c('#3137a8'));
        grad.addColorStop(1.0, c('#1e1b5e'));
      } else if (isOutOfScale) {
        // Distinct unselected OUT-OF-SCALE blob (cool royal-indigo -> azure -> icy cyan core!)
        const c = (hex: string) => adjustNoteHex(hex, appearance);
        grad.addColorStop(0.0, c('#2a2f78'));
        grad.addColorStop(0.2, c('#3c5ec2'));
        grad.addColorStop(0.38, c('#53a2eb'));
        grad.addColorStop(0.48, c('#c7efff'));
        grad.addColorStop(0.5, c('#e8f9ff'));
        grad.addColorStop(0.52, c('#c7efff'));
        grad.addColorStop(0.62, c('#53a2eb'));
        grad.addColorStop(0.8, c('#3c5ec2'));
        grad.addColorStop(1.0, c('#2a2f78'));
      } else if (isSelected) {
        // Exact Melodyne selected blob gradient (deep magenta -> crimson-ruby -> warm coral core!)
        const c = (hex: string) => adjustNoteHex(hex, appearance);
        grad.addColorStop(0.0, c('#72084d'));
        grad.addColorStop(0.18, c('#b4125f'));
        grad.addColorStop(0.38, c('#df4840'));
        grad.addColorStop(0.5, c('#f06f3e'));
        grad.addColorStop(0.62, c('#df4840'));
        grad.addColorStop(0.82, c('#b4125f'));
        grad.addColorStop(1.0, c('#72084d'));
      } else {
        // Exact Melodyne classic unselected blob gradient (magenta edge -> orange -> glowing pale yellow-white core!)
        const c = (hex: string) => adjustNoteHex(hex, appearance);
        grad.addColorStop(0.0, c('#8f135c'));
        grad.addColorStop(0.2, c('#cc2a5c'));
        grad.addColorStop(0.36, c('#ee783d'));
        grad.addColorStop(0.47, c('#ffe896'));
        grad.addColorStop(0.5, c('#fffadf'));
        grad.addColorStop(0.53, c('#ffe896'));
        grad.addColorStop(0.64, c('#ee783d'));
        grad.addColorStop(0.8, c('#cc2a5c'));
        grad.addColorStop(1.0, c('#8f135c'));
      }

      ctx.fillStyle = grad;
      ctx.fill();

      // Clear shadow before interior details
      ctx.shadowColor = 'transparent';
      ctx.shadowBlur = 0;
      ctx.shadowOffsetY = 0;

      // Clip interior for subtle formant bar, hover tint & inner harmonic texture
      ctx.save();
      ctx.clip();

      if (isHovered && !isSelected) {
        ctx.fillStyle = 'rgba(255, 255, 255, 0.08)';
        ctx.fillRect(x, cy - maxHalfH, bw, maxHalfH * 2);
      }

      // (Unedited reference curve moved outside clip region below so overshoots remain visible!)

      // Formant shift resonance bar when modified
      if (Math.abs(note.formantShift) >= 0.08) {
        const fy = cy - clamp(note.formantShift / 12, -1, 1) * (maxHalfH * 0.7);
        ctx.strokeStyle = 'rgba(255, 240, 130, 0.92)';
        ctx.lineWidth = 2;
        ctx.setLineDash([5, 3]);
        ctx.beginPath();
        ctx.moveTo(x + 2, fy);
        ctx.lineTo(x + bw - 2, fy);
        ctx.stroke();
        ctx.setLineDash([]);
      }

      // Diagonal Melodyne 5 Sibilance Hatching for unvoiced breath/consonant blobs
      if (note.isSibilant || tool === 'sibilant') {
        ctx.save();
        ctx.strokeStyle = note.isSibilant
          ? isClassic
            ? 'rgba(55, 62, 74, 0.42)'
            : 'rgba(220, 226, 236, 0.35)'
          : 'rgba(255, 255, 255, 0.14)';
        ctx.lineWidth = 1;
        const step = 6;
        for (let hx = x - maxHalfH; hx < x + bw + maxHalfH; hx += step) {
          ctx.beginPath();
          ctx.moveTo(hx, cy + maxHalfH);
          ctx.lineTo(hx + maxHalfH * 1.4, cy - maxHalfH);
          ctx.stroke();
        }
        ctx.restore();
      }

      // Attack Speed wedge marker (Melodyne 5 signature!)
      const atkPct = note.attackPct ?? 100;
      if (tool === 'attack' || Math.abs(atkPct - 100) >= 8) {
        const atkW = clamp((200 - atkPct) / 200, 0.08, 0.45) * Math.min(48, bw * 0.65);
        ctx.fillStyle = isClassic ? 'rgba(255,255,255,0.62)' : 'rgba(255,235,170,0.45)';
        ctx.beginPath();
        ctx.moveTo(x, cy - maxHalfH * 0.55);
        ctx.lineTo(x + atkW, cy);
        ctx.lineTo(x, cy + maxHalfH * 0.55);
        ctx.closePath();
        ctx.fill();
      }

      // Vertical fade handles on ends when Fade tool or Timing edge hovered
      if (tool === 'fade' || note.transitionMs > 30) {
        const fadeW = Math.min(bw * 0.35, (note.transitionMs / 1000) * pxPerSecond);
        ctx.fillStyle = isClassic ? 'rgba(255,255,255,0.28)' : 'rgba(0,0,0,0.28)';
        ctx.fillRect(x, cy - maxHalfH, fadeW, maxHalfH * 2);
        ctx.fillRect(x + bw - fadeW, cy - maxHalfH, fadeW, maxHalfH * 2);
      }

      ctx.restore();

      // Crisp Melodyne edge outline on selected blob / out-of-scale blobs / sliced vertical seams
      ctx.strokeStyle = isOutOfScale
        ? isSelected
          ? '#0f172a'
          : isClassic
            ? 'rgba(30, 58, 138, 0.72)'
            : 'rgba(125, 211, 252, 0.68)'
        : isSelected
          ? '#3b0711'
          : isClassic
            ? 'rgba(110, 12, 58, 0.42)'
            : 'rgba(255, 190, 130, 0.38)';
      ctx.lineWidth = isSelected ? 1.55 : isOutOfScale ? 1.15 : 0.85;
      ctx.stroke();

      // Extra sharp vertical cut line on shared note boundaries
      if (flatL) {
        ctx.strokeStyle = isOutOfScale
          ? '#1e3a8a'
          : isSelected
            ? '#2e050c'
            : 'rgba(120, 14, 52, 0.65)';
        ctx.lineWidth = 1.4;
        ctx.beginPath();
        ctx.moveTo(x, cy - maxHalfH * 0.56);
        ctx.lineTo(x, cy + maxHalfH * 0.56);
        ctx.stroke();
      }
      ctx.restore();
    }

    // 5. Draw Glowing Golden-Yellow Pitch Transition Arcs between adjacent notes (Pitch tool only!)
    if (tool === 'pitch') {
      for (let i = 0; i < sorted.length - 1; i++) {
        const a = sorted[i];
        const b = sorted[i + 1];
        if (b.start - a.end > 0.28) continue;

        const { ax, ay, bx, by, c1x, c2x } = getTransitionArcGeometry(a, b);
        const isTransHovered = hoveredTransitionId === b.id;

        // Soft warm outer orange glow (brighter when hovered with Pitch tool!)
        ctx.save();
        ctx.strokeStyle = isBypassed
          ? 'rgba(120, 165, 220, 0.4)'
          : isTransHovered
            ? 'rgba(255, 200, 50, 0.92)'
            : 'rgba(255, 165, 36, 0.55)';
        ctx.lineWidth = isTransHovered ? 8.5 : 5.5;
        ctx.lineCap = 'round';
        ctx.beginPath();
        ctx.moveTo(ax, ay);
        ctx.bezierCurveTo(c1x, ay, c2x, by, bx, by);
        ctx.stroke();

        // Crisp glowing yellow inner filament
        ctx.strokeStyle = isBypassed ? '#8ec0f0' : isTransHovered ? '#fff9c4' : '#ffea4a';
        ctx.lineWidth = isTransHovered ? 2.6 : 2.0;
        ctx.beginPath();
        ctx.moveTo(ax, ay);
        ctx.bezierCurveTo(c1x, ay, c2x, by, bx, by);
        ctx.stroke();

        // Subtle glowing anchor dots inside blob edges (highlighted on hover like Melodyne!)
        ctx.fillStyle = isBypassed
          ? 'rgba(142,192,240,0.55)'
          : isTransHovered
            ? '#fff3a1'
            : 'rgba(255, 210, 75, 0.48)';
        ctx.beginPath();
        ctx.arc(ax, ay, isTransHovered ? 5.2 : 4.2, 0, Math.PI * 2);
        ctx.arc(bx, by, isTransHovered ? 5.2 : 4.2, 0, Math.PI * 2);
        ctx.fill();
        if (isTransHovered) {
          ctx.strokeStyle = '#6b3a00';
          ctx.lineWidth = 1.1;
          ctx.stroke();
        }
        ctx.restore();
      }
    }

    // 6. Draw Iconic Melodyne Dark-Crimson Pitch Curve WITH crisp White Halo (UNCLIPPED so scoops/overshoots escape the blob!)
    if (sorted.length > 0) {
      // Optional faint unclipped original pitch curve when drift/modulation/customCurve is edited
      for (const note of sorted) {
        if (isBypassed) continue;
        const isDraftNote = draftCurve?.noteId === note.id;
        const hasCurveEdit = isDraftNote || (note.customCurve && note.customCurve.length >= 2);
        const hasDriftModEdit = selectedIds.has(note.id) && Math.abs(note.driftPct - 100) + Math.abs(note.modulationPct - 100) > 2;
        if (!hasCurveEdit && !hasDriftModEdit) continue;
        const x = timeToScreenX(note.start);
        const bw = Math.max(12, (note.end - note.start) * pxPerSecond);
        if (x + bw < KEYBOARD_WIDTH - 40 || x > w + 40) continue;
        const refSamples = Math.max(24, Math.min(320, Math.max(note.contour.length * 2, Math.ceil(bw / 1.5))));
        ctx.save();
        ctx.lineJoin = 'round';
        ctx.lineCap = 'round';
        ctx.strokeStyle = isClassic ? 'rgba(62, 8, 12, 0.42)' : 'rgba(255, 220, 195, 0.30)';
        ctx.lineWidth = 1.1;
        ctx.beginPath();
        for (let i = 0; i <= refSamples; i++) {
          const tNorm = i / refSamples;
          const px = x + tNorm * bw;
          const refMidi = evaluateDisplayedMidi(
            { ...note, targetMidi: note.targetMidi, driftPct: 100, modulationPct: 100, customCurve: undefined, vibrato: undefined },
            tNorm
          );
          const py = midiToScreenY(refMidi);
          if (i === 0) ctx.moveTo(px, py);
          else ctx.lineTo(px, py);
        }
        ctx.stroke();
        ctx.restore();
      }

      const drawSingleCurvePath = () => {
        ctx.beginPath();
        let started = false;
        for (let idx = 0; idx < sorted.length; idx++) {
          const note = sorted[idx];
          const x = timeToScreenX(note.start);
          const bw = Math.max(12, (note.end - note.start) * pxPerSecond);
          if (x + bw < KEYBOARD_WIDTH - 40 || x > w + 40) {
            started = false;
            continue;
          }
          const contourLen = note.contour ? note.contour.length : 0;
          const samplesCount = Math.max(24, Math.min(360, Math.max(contourLen * 2, Math.ceil(bw / 1.4))));
          const prev = idx > 0 ? sorted[idx - 1] : null;
          const next = idx < sorted.length - 1 ? sorted[idx + 1] : null;
          const connected = prev && note.start - prev.end <= 0.16 && Math.abs(note.targetMidi - prev.targetMidi) <= 14;

          for (let i = 0; i <= samplesCount; i++) {
            const tNorm = i / samplesCount;
            const px = x + tNorm * bw;
            const dispMidi = isBypassed
              ? evaluateDisplayedMidi(
                  { ...note, targetMidi: note.origMidi, driftPct: 100, modulationPct: 100, transitionSmoothPct: 0, customCurve: undefined, vibrato: undefined },
                  tNorm,
                  prev,
                  next
                )
              : evaluateDisplayedMidi(note, tNorm, prev, next);
            const py = midiToScreenY(dispMidi);
            if (!started || (i === 0 && !connected)) {
              ctx.moveTo(px, py);
              started = true;
            } else {
              ctx.lineTo(px, py);
            }
          }
        }
      };

      ctx.save();
      ctx.lineJoin = 'round';
      ctx.lineCap = 'round';

      // Razor-sharp pale cream-white outer halo (matches Melodyne reference screenshot!)
      drawSingleCurvePath();
      ctx.strokeStyle = isClassic ? 'rgba(255, 255, 255, 0.90)' : 'rgba(255, 232, 200, 0.48)';
      ctx.lineWidth = isClassic ? 3.2 : 3.3;
      ctx.stroke();

      // Deep rust-crimson Melodyne pitch curve core
      drawSingleCurvePath();
      ctx.strokeStyle = isBypassed
        ? '#2f65a3'
        : adjustNoteHex(isClassic ? '#8c1804' : '#d63315', appearance);
      ctx.lineWidth = isClassic ? 1.65 : 1.75;
      ctx.stroke();
      ctx.restore();
    }

    // 6B. Tail Vibrato onset bracket when note has synthesized tail vibrato
    for (const note of notes) {
      if (
        note.vibrato?.enabled &&
        note.vibrato.depthCents > 0 &&
        !note.customCurve &&
        (hoveredId === note.id || selectedIds.has(note.id) || tool === 'modulation' || tool === 'draw')
      ) {
        const x = timeToScreenX(note.start);
        const bw = Math.max(12, (note.end - note.start) * pxPerSecond);
        const cy = midiToScreenY(note.targetMidi);
        const onsetX = x + (clamp(note.vibrato.onsetPct, 0, 95) / 100) * bw;
        ctx.save();
        ctx.strokeStyle = isClassic ? 'rgba(255, 224, 102, 0.9)' : 'rgba(255, 210, 80, 0.85)';
        ctx.lineWidth = 1.25;
        ctx.setLineDash([3, 2]);
        ctx.beginPath();
        ctx.moveTo(onsetX, cy - pxPerSemitone * 0.9);
        ctx.lineTo(onsetX, cy + pxPerSemitone * 0.9);
        ctx.stroke();
        ctx.setLineDash([]);
        ctx.restore();
      }
    }

    // 6C. Vovious-style White Pitch Line + Hollow Circle Nodes (○) for customCurve / draftCurve
    for (const note of notes) {
      const isDraft = draftCurve && draftCurve.noteId === note.id;
      const isFreehand = freehandStroke && freehandStroke.noteId === note.id;
      const activeNodes = isDraft ? draftCurve.nodes : note.customCurve;
      if ((!activeNodes || activeNodes.length < 2) && !isFreehand) continue;

      const x = timeToScreenX(note.start);
      const bw = Math.max(12, (note.end - note.start) * pxPerSecond);

      if (isFreehand && freehandStroke.pts.length >= 2) {
        ctx.save();
        ctx.lineJoin = 'round';
        ctx.lineCap = 'round';
        ctx.strokeStyle = 'rgba(0,0,0,0.45)';
        ctx.lineWidth = 4.2;
        ctx.beginPath();
        freehandStroke.pts.forEach((pt, idx) => {
          const px = x + pt.t * bw;
          const py = midiToScreenY(note.targetMidi + pt.offset);
          if (idx === 0) ctx.moveTo(px, py);
          else ctx.lineTo(px, py);
        });
        ctx.stroke();

        ctx.strokeStyle = '#ffffff';
        ctx.lineWidth = 2.0;
        ctx.stroke();
        ctx.restore();
        continue;
      }

      if (!activeNodes || activeNodes.length < 2) continue;

      const showNodes = tool === 'draw' || isDraft || selectedIds.has(note.id);
      const tFirst = activeNodes[0].t;
      const tLast = activeNodes[activeNodes.length - 1].t;
      const spanPx = Math.max(12, (tLast - tFirst) * bw);
      const curveSteps = Math.max(20, Math.min(260, Math.ceil(spanPx / 2.2)));
      ctx.save();
      ctx.lineJoin = 'round';
      ctx.lineCap = 'round';

      // Smooth cosine-interpolated Vovious pitch curve (matches audio rendering 1-to-1!)
      ctx.beginPath();
      for (let s = 0; s <= curveSteps; s++) {
        const u = s / curveSteps;
        const t = tFirst + u * (tLast - tFirst);
        const off = evaluateCustomCurveOffset(activeNodes, t) ?? activeNodes[0].offset;
        const px = x + t * bw;
        const py = midiToScreenY(note.targetMidi + off);
        if (s === 0) ctx.moveTo(px, py);
        else ctx.lineTo(px, py);
      }
      ctx.strokeStyle = isClassic ? 'rgba(28, 12, 24, 0.55)' : 'rgba(0, 0, 0, 0.55)';
      ctx.lineWidth = 4.0;
      ctx.stroke();

      // Crisp pure white Vovious line
      ctx.strokeStyle = '#ffffff';
      ctx.lineWidth = 2.0;
      ctx.stroke();

      // Hollow white circle nodes (○) at anchors/peaks/troughs
      if (showNodes) {
        activeNodes.forEach((pt, idx) => {
          const px = x + pt.t * bw;
          const py = midiToScreenY(note.targetMidi + pt.offset);
          const isHov = hoveredNode?.noteId === note.id && hoveredNode.index === idx;
          ctx.beginPath();
          ctx.arc(px, py, isHov ? 6.5 : 5.4, 0, Math.PI * 2);
          ctx.fillStyle = isHov ? 'rgba(230, 126, 50, 0.55)' : isClassic ? 'rgba(30, 10, 25, 0.36)' : 'rgba(20, 20, 26, 0.45)';
          ctx.fill();
          ctx.strokeStyle = isHov ? '#ffd166' : '#ffffff';
          ctx.lineWidth = isHov ? 2.2 : 1.75;
          ctx.stroke();
        });
        // Subtle ghost anchor dot on hovered segment to indicate click-to-insert
        if (tool === 'draw' && hoveredCurveInsert?.noteId === note.id && !hoveredNode) {
          ctx.beginPath();
          ctx.arc(hoveredCurveInsert.x, hoveredCurveInsert.y, 4.6, 0, Math.PI * 2);
          ctx.fillStyle = 'rgba(255, 209, 102, 0.32)';
          ctx.fill();
          ctx.setLineDash([2, 2]);
          ctx.strokeStyle = '#ffd166';
          ctx.lineWidth = 1.5;
          ctx.stroke();
          ctx.setLineDash([]);
        }
      }
      ctx.restore();
    }

    // Live world-space freehand brush line (supports drawing outside notes & across multiple notes!)
    if (worldStroke && worldStroke.length >= 2) {
      ctx.save();
      ctx.lineJoin = 'round';
      ctx.lineCap = 'round';
      ctx.beginPath();
      worldStroke.forEach((pt, idx) => {
        const px = timeToScreenX(pt.time);
        const py = midiToScreenY(pt.midi);
        if (idx === 0) ctx.moveTo(px, py);
        else ctx.lineTo(px, py);
      });
      ctx.strokeStyle = 'rgba(0, 0, 0, 0.5)';
      ctx.lineWidth = 4.2;
      ctx.stroke();
      ctx.strokeStyle = '#ffffff';
      ctx.lineWidth = 2.2;
      ctx.stroke();
      ctx.restore();
    }

    // Split (Cut) tool crisp vertical cut guide line OR Merge ("Gộp") highlight on existing adjacent seam
    if (tool === 'split' && hoverMergeSeam) {
      const sx = hoverMergeSeam.x;
      const bandTop = Math.max(RULER_HEIGHT + 4, hoverMergeSeam.yMid - Math.max(24, pxPerSemitone * 1.35));
      const bandBot = Math.min(h - 4, hoverMergeSeam.yMid + Math.max(24, pxPerSemitone * 1.35));
      ctx.save();
      ctx.fillStyle = 'rgba(16, 185, 129, 0.22)';
      ctx.fillRect(sx - 9, bandTop, 18, bandBot - bandTop);
      ctx.strokeStyle = '#10b981';
      ctx.lineWidth = 2;
      ctx.setLineDash([4, 3]);
      ctx.beginPath();
      ctx.moveTo(sx, bandTop);
      ctx.lineTo(sx, bandBot);
      ctx.stroke();
      ctx.setLineDash([]);
      const badgeW = 36;
      const badgeH = 18;
      const bx = sx - badgeW * 0.5;
      const by = Math.max(RULER_HEIGHT + 4, bandTop - badgeH - 2);
      ctx.fillStyle = '#059669';
      ctx.fillRect(bx, by, badgeW, badgeH);
      ctx.font = '600 10px "Inter", sans-serif';
      ctx.fillStyle = '#ffffff';
      ctx.textAlign = 'center';
      ctx.textBaseline = 'middle';
      ctx.fillText('Gộp', sx, by + badgeH * 0.5 + 0.5);
      ctx.textAlign = 'start';
      ctx.textBaseline = 'alphabetic';
      ctx.restore();
    } else {
      for (const note of notes) {
        if (tool === 'split' && hoverSplitPos && hoverSplitPos.noteId === note.id) {
          const rowCenter = midiToScreenY(Math.round(note.targetMidi));
          const cutExt = Math.max(11, pxPerSemitone * 0.62);
          const yTopCut = rowCenter - pxPerSemitone * 0.5 - cutExt;
          const yBotCut = rowCenter + pxPerSemitone * 0.5 + cutExt;
          const sx = hoverSplitPos.x;
          ctx.save();
          ctx.strokeStyle = isClassic ? '#1e2228' : '#ffffff';
          ctx.lineWidth = 1.4;
          ctx.beginPath();
          ctx.moveTo(sx, yTopCut);
          ctx.lineTo(sx, yBotCut);
          ctx.stroke();
          ctx.fillStyle = '#e67e32';
          ctx.beginPath();
          ctx.moveTo(sx, yTopCut + 4.5);
          ctx.lineTo(sx - 3.6, yTopCut);
          ctx.lineTo(sx + 3.6, yTopCut);
          ctx.closePath();
          ctx.fill();
          ctx.beginPath();
          ctx.moveTo(sx, yBotCut - 4.5);
          ctx.lineTo(sx - 3.6, yBotCut);
          ctx.lineTo(sx + 3.6, yBotCut);
          ctx.closePath();
          ctx.fill();
          ctx.restore();
        }
      }
    }

    // Marquee selection box
    const drag = dragRef.current;
    if (drag && drag.kind === 'marquee') {
      const mx = Math.min(drag.startX, drag.pointerX);
      const my = Math.min(drag.startY, drag.pointerY);
      const mw = Math.abs(drag.pointerX - drag.startX);
      const mh = Math.abs(drag.pointerY - drag.startY);
      ctx.save();
      ctx.fillStyle = isClassic ? 'rgba(180, 22, 85, 0.10)' : 'rgba(230, 126, 50, 0.14)';
      ctx.strokeStyle = isClassic ? 'rgba(145, 16, 68, 0.72)' : 'rgba(230, 126, 50, 0.8)';
      ctx.lineWidth = 1;
      ctx.fillRect(mx, my, mw, mh);
      ctx.strokeRect(mx, my, mw, mh);
      ctx.restore();
    }

    // Clean Zoom tool: no crosshair lines, dot, or overlay while dragging.

    // Playhead line
    const phX = timeToScreenX(playheadTime);
    if (phX >= KEYBOARD_WIDTH && phX <= w) {
      ctx.save();
      ctx.strokeStyle = isPlaying ? (isClassic ? '#b81d4e' : '#f8f9fb') : '#e67e32';
      ctx.lineWidth = 1.6;
      ctx.beginPath();
      ctx.moveTo(Math.floor(phX) + 0.5, RULER_HEIGHT);
      ctx.lineTo(Math.floor(phX) + 0.5, h);
      ctx.stroke();
      ctx.restore();
    }

    ctx.restore(); // end grid clip

    // 7. Top Timeline Ruler (Bar.Beat + Seconds + Optional Cycle Loop Bar)
    ctx.fillStyle = isClassic ? '#d2d4d9' : '#1a1c21';
    ctx.fillRect(KEYBOARD_WIDTH, 0, w - KEYBOARD_WIDTH, RULER_HEIGHT);
    ctx.strokeStyle = isClassic ? '#9fa4ae' : '#2a2e37';
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(KEYBOARD_WIDTH, RULER_HEIGHT - 0.5);
    ctx.lineTo(w, RULER_HEIGHT - 0.5);
    ctx.stroke();

    ctx.save();
    ctx.beginPath();
    ctx.rect(KEYBOARD_WIDTH, 0, w - KEYBOARD_WIDTH, RULER_HEIGHT);
    ctx.clip();

    // Subtle yellow-amber Cycle Loop Bar
    if (loopRange && loopRange[1] > loopRange[0]) {
      const lx1 = timeToScreenX(loopRange[0]);
      const lx2 = timeToScreenX(loopRange[1]);
      ctx.fillStyle = isClassic ? 'rgba(230, 126, 50, 0.28)' : 'rgba(230, 126, 50, 0.22)';
      ctx.fillRect(lx1, 0, Math.max(4, lx2 - lx1), 8);
      ctx.fillStyle = '#e67e32';
      ctx.fillRect(lx1, 0, 3, 10);
      ctx.fillRect(lx2 - 3, 0, 3, 10);
    }

    const beatSecRuler = 60 / Math.max(40, bpm);
    const barStartIdx = Math.max(0, Math.floor(screenXToTime(KEYBOARD_WIDTH) / beatSecRuler));
    const barEndIdx = Math.ceil(screenXToTime(w) / beatSecRuler);
    ctx.font = '500 10.5px "Inter", sans-serif';
    for (let bi = barStartIdx; bi <= barEndIdx; bi++) {
      const t = bi * beatSecRuler;
      const rx = timeToScreenX(t);
      if (rx < KEYBOARD_WIDTH) continue;
      const isBar = bi % 4 === 0;
      const barNum = Math.floor(bi / 4) + 1;
      const beatInBar = (bi % 4) + 1;

      ctx.strokeStyle = isClassic
        ? isBar
          ? '#7f8490'
          : '#adb2bc'
        : isBar
          ? '#565d6c'
          : '#2f3540';
      ctx.beginPath();
      ctx.moveTo(Math.floor(rx) + 0.5, isBar ? 0 : RULER_HEIGHT - 8);
      ctx.lineTo(Math.floor(rx) + 0.5, RULER_HEIGHT);
      ctx.stroke();

      if (isBar || pxPerSecond >= 180) {
        ctx.fillStyle = isClassic ? (isBar ? '#1f2329' : '#636a78') : (isBar ? '#e6e8ec' : '#737b8c');
        ctx.fillText(isBar ? `${barNum}` : `${barNum}.${beatInBar}`, rx + 4, 15);
      }
      if (isBar && pxPerSecond >= 110) {
        ctx.font = '400 9px "JetBrains Mono", monospace';
        ctx.fillStyle = isClassic ? '#6e7584' : '#687080';
        ctx.fillText(`${t.toFixed(1)}s`, rx + 4, 27);
        ctx.font = '500 10.5px "Inter", sans-serif';
      }
    }

    if (phX >= KEYBOARD_WIDTH - 6 && phX <= w + 6) {
      ctx.fillStyle = isPlaying ? (isClassic ? '#b81d4e' : '#f8f9fb') : '#e67e32';
      ctx.beginPath();
      ctx.moveTo(phX - 6, 4);
      ctx.lineTo(phX + 6, 4);
      ctx.lineTo(phX + 6, 13);
      ctx.lineTo(phX, 20);
      ctx.lineTo(phX - 6, 13);
      ctx.closePath();
      ctx.fill();
    }
    ctx.restore();

    // 8. Left 3-Column Melodyne Studio Ruler: [440 tuning] | [Key/Scale boxed rows] | [𝄞 octave]
    const col1X = 0;
    const col2X = COL_TUNING_WIDTH;
    const col3X = COL_TUNING_WIDTH + COL_SCALE_WIDTH;
    const shortScaleName = SCALE_DEFINITIONS[scaleType].label.split(' (')[0];

    ctx.fillStyle = isClassic ? '#cfd2d7' : '#181a1f';
    ctx.fillRect(0, RULER_HEIGHT, KEYBOARD_WIDTH, h - RULER_HEIGHT);

    // Clip below top header so scrolled rows never overlap headers
    ctx.save();
    ctx.beginPath();
    ctx.rect(0, RULER_HEIGHT, KEYBOARD_WIDTH, h - RULER_HEIGHT);
    ctx.clip();

    for (let midi = MIDI_MIN; midi <= MIDI_MAX; midi++) {
      const yTop = RULER_HEIGHT + (MIDI_MAX - midi) * pxPerSemitone - scrollTop;
      if (yTop + pxPerSemitone < RULER_HEIGHT || yTop > h) continue;
      const pc = ((midi % 12) + 12) % 12;
      const octave = Math.floor(midi / 12) - 1;
      const inScale = isMidiInScale(midi, keyRoot, scaleType);
      const isRoot = scaleType !== 'chromatic' && pc === keyRoot;
      const isBlack = BLACK_KEY_CLASSES.has(pc);
      const rowMidY = yTop + pxPerSemitone * 0.5;

      // Column 1: 440 tuning strip with horizontal mini bar per semitone
      ctx.fillStyle = isClassic ? '#e4e6ea' : '#17191e';
      ctx.fillRect(col1X, yTop, COL_TUNING_WIDTH, pxPerSemitone);
      if (pxPerSemitone >= 10) {
        const barW = isRoot ? 14 : 11;
        const barH = Math.max(2, Math.min(3, pxPerSemitone * 0.14));
        ctx.strokeStyle = isClassic
          ? isRoot
            ? '#2e3239'
            : '#8d929d'
          : isRoot
            ? '#e67e32'
            : '#4d5463';
        ctx.lineWidth = isRoot ? 1.3 : 1;
        ctx.fillStyle = isClassic ? (isRoot ? '#ffffff' : '#f2f3f5') : '#232730';
        ctx.fillRect(col1X + (COL_TUNING_WIDTH - barW) * 0.5, rowMidY - barH * 0.5, barW, barH);
        ctx.strokeRect(col1X + (COL_TUNING_WIDTH - barW) * 0.5, rowMidY - barH * 0.5, barW, barH);
        if (isRoot) {
          ctx.beginPath();
          ctx.arc(col1X + COL_TUNING_WIDTH * 0.5 + 3.5, rowMidY, 2.2, 0, Math.PI * 2);
          ctx.fillStyle = isClassic ? '#e4e6ea' : '#17191e';
          ctx.fill();
          ctx.stroke();
        }
      }

      // Column 2: Key/Scale boxed note row
      ctx.fillStyle = isClassic ? '#d2d5da' : '#14161a';
      ctx.fillRect(col2X, yTop, COL_SCALE_WIDTH, pxPerSemitone);

      const boxPadX = 3;
      const boxPadY = pxPerSemitone >= 18 ? 1.5 : 0.75;
      const bx = col2X + boxPadX;
      const by = yTop + boxPadY;
      const bw = COL_SCALE_WIDTH - boxPadX * 2;
      const bh = Math.max(6, pxPerSemitone - boxPadY * 2);

      if (isRoot) {
        ctx.fillStyle = isClassic ? '#f9fafb' : '#2a2e38';
      } else if (scaleType !== 'chromatic' ? inScale : !isBlack) {
        ctx.fillStyle = isClassic ? '#eaecf0' : '#1f232b';
      } else {
        ctx.fillStyle = isClassic ? '#d6d9df' : '#16181e';
      }
      ctx.fillRect(bx, by, bw, bh);

      ctx.strokeStyle = isRoot
        ? isClassic
          ? '#262930'
          : '#e67e32'
        : isClassic
          ? '#a9aeb8'
          : '#2c313c';
      ctx.lineWidth = isRoot ? 1.2 : 0.8;
      ctx.strokeRect(Math.floor(bx) + 0.5, Math.floor(by) + 0.5, Math.round(bw) - 1, Math.round(bh) - 1);

      if (pxPerSemitone >= 14) {
        const noteText = isRoot ? `${NOTE_NAMES[pc]} ${shortScaleName}` : NOTE_NAMES[pc];
        ctx.font = isRoot ? '600 10px "Inter", sans-serif' : '500 9.5px "Inter", sans-serif';
        ctx.fillStyle = isClassic
          ? isRoot
            ? '#121418'
            : inScale
              ? '#434853'
              : '#757b87'
          : isRoot
            ? '#ffffff'
            : inScale
              ? '#b4bac6'
              : '#5c6372';
        ctx.textAlign = 'center';
        ctx.textBaseline = 'middle';
        ctx.fillText(noteText, bx + bw * 0.5 - 4, rowMidY + 0.5, bw - 16);

        // Subtle Melodyne up/down stepper arrows on right side of every scale row
        const arrowX = bx + bw - 8;
        ctx.fillStyle = isClassic ? (isRoot ? '#585e6a' : '#969ba6') : '#5d6473';
        ctx.beginPath();
        ctx.moveTo(arrowX, rowMidY - 3.6);
        ctx.lineTo(arrowX - 2.3, rowMidY - 0.9);
        ctx.lineTo(arrowX + 2.3, rowMidY - 0.9);
        ctx.closePath();
        ctx.fill();

        ctx.beginPath();
        ctx.moveTo(arrowX, rowMidY + 3.6);
        ctx.lineTo(arrowX - 2.3, rowMidY + 0.9);
        ctx.lineTo(arrowX + 2.3, rowMidY + 0.9);
        ctx.closePath();
        ctx.fill();
        ctx.textAlign = 'start';
        ctx.textBaseline = 'alphabetic';
      }

      // Column 3: Treble Clef / Octave Number column
      ctx.fillStyle = isClassic ? (isRoot ? '#f1f2f5' : '#e6e8ec') : isRoot ? '#1d2027' : '#16181d';
      ctx.fillRect(col3X, yTop, COL_CLEF_WIDTH, pxPerSemitone);

      if ((isRoot || (scaleType === 'chromatic' && pc === 0)) && pxPerSemitone >= 13) {
        ctx.font = '600 10px "JetBrains Mono", monospace';
        ctx.fillStyle = isClassic ? '#2c3038' : '#d2d7e2';
        ctx.textAlign = 'center';
        ctx.textBaseline = 'middle';
        ctx.fillText(`${octave}`, col3X + COL_CLEF_WIDTH * 0.5, rowMidY + 0.5);
        ctx.textAlign = 'start';
        ctx.textBaseline = 'alphabetic';
      }

      // Horizontal dividers across tuning & clef columns
      ctx.strokeStyle = isClassic ? '#bec2cb' : '#262a33';
      ctx.lineWidth = 1;
      ctx.beginPath();
      ctx.moveTo(col1X, Math.floor(yTop) + 0.5);
      ctx.lineTo(col2X, Math.floor(yTop) + 0.5);
      ctx.moveTo(col3X, Math.floor(yTop) + 0.5);
      ctx.lineTo(KEYBOARD_WIDTH, Math.floor(yTop) + 0.5);
      ctx.stroke();
    }

    ctx.restore(); // end left ruler rows clip

    // Vertical column borders inside the 3-column ruler
    ctx.strokeStyle = isClassic ? '#9fa4ae' : '#2f3440';
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(col2X - 0.5, 0);
    ctx.lineTo(col2X - 0.5, h);
    ctx.moveTo(col3X - 0.5, 0);
    ctx.lineTo(col3X - 0.5, h);
    ctx.moveTo(KEYBOARD_WIDTH - 0.5, 0);
    ctx.lineTo(KEYBOARD_WIDTH - 0.5, h);
    ctx.stroke();

    // Top-left 3-column header cells (matching Melodyne Studio header!)
    ctx.fillStyle = isClassic ? '#d9dce1' : '#1b1e24';
    ctx.fillRect(0, 0, KEYBOARD_WIDTH - 1, RULER_HEIGHT - 1);

    // Header cell dividers
    ctx.strokeStyle = isClassic ? '#9fa4ae' : '#2f3440';
    ctx.beginPath();
    ctx.moveTo(col2X - 0.5, 0);
    ctx.lineTo(col2X - 0.5, RULER_HEIGHT);
    ctx.moveTo(col3X - 0.5, 0);
    ctx.lineTo(col3X - 0.5, RULER_HEIGHT);
    ctx.moveTo(col2X, Math.floor(RULER_HEIGHT * 0.5) + 0.5);
    ctx.lineTo(col3X, Math.floor(RULER_HEIGHT * 0.5) + 0.5);
    ctx.moveTo(0, RULER_HEIGHT - 0.5);
    ctx.lineTo(KEYBOARD_WIDTH, RULER_HEIGHT - 0.5);
    ctx.stroke();

    // Col 1 Header: mini tuning bar glyph + "440"
    ctx.fillStyle = isClassic ? '#23262d' : '#c8ced9';
    ctx.fillRect(8, 5, 1.5, 8);
    ctx.fillRect(11.5, 7, 1.5, 6);
    ctx.font = '600 8px "JetBrains Mono", monospace';
    ctx.textAlign = 'center';
    ctx.fillText('440', col1X + COL_TUNING_WIDTH * 0.5, 25);

    // Col 2 Header: "Key/Scale" stacked over active scale name
    ctx.font = '600 9px "Inter", sans-serif';
    ctx.fillStyle = isClassic ? '#1d2026' : '#e0e4ec';
    ctx.fillText('Key/Scale', col2X + COL_SCALE_WIDTH * 0.5, 11.5);
    ctx.font = '500 9px "Inter", sans-serif';
    ctx.fillStyle = isClassic ? '#373c46' : '#9aa1b0';
    ctx.fillText(shortScaleName, col2X + COL_SCALE_WIDTH * 0.5, 26.5, COL_SCALE_WIDTH - 8);

    // Col 3 Header: Treble Clef glyph 𝄞
    ctx.font = '400 18px "Georgia", serif';
    ctx.fillStyle = isClassic ? '#1c1f24' : '#e0e4ec';
    ctx.fillText('𝄞', col3X + COL_CLEF_WIDTH * 0.5, 22.5);
    ctx.textAlign = 'start';

    ctx.restore();
  }, [
    blobScale,
    bpm,
    draftCurve,
    duration,
    freehandStroke,
    globalPeaks,
    getTransitionArcGeometry,
    hoverMergeSeam,
    hoverSplitPos,
    hoveredId,
    hoveredNode,
    hoveredCurveInsert,
    hoveredTransitionId,
    isBypassed,
    appearance,
    isClassic,
    isPlaying,
    keyRoot,
    loopRange,
    midiToScreenY,
    notes,
    playheadTime,
    pxPerSecond,
    pxPerSemitone,
    scaleType,
    screenXToTime,
    scrollLeft,
    scrollTop,
    selectedIds,
    showOriginalNotes,
    timeGrid,
    timeToScreenX,
    tool,
    viewport.height,
    viewport.width,
  ]);

  // Pointer Down
  const handlePointerDown = (e: React.PointerEvent<HTMLCanvasElement>) => {
    // Open Melodyne floating tool palette IMMEDIATELY on right-button press (no wait for contextmenu!)
    if (e.button === 2) {
      e.preventDefault();
      onOpenContextPalette(e.clientX, e.clientY);
      return;
    }

    const rect = e.currentTarget.getBoundingClientRect();
    const x = e.clientX - rect.left;
    const y = e.clientY - rect.top;
    e.currentTarget.setPointerCapture(e.pointerId);

    // Cubase-style middle-mouse drag panning from ANY tool with closed grabbing-hand cursor
    if (e.button === 1) {
      e.preventDefault();
      setIsGrabbing(true);
      dragRef.current = {
        kind: 'pan',
        startX: x,
        startY: y,
        pointerX: x,
        pointerY: y,
        startScrollLeft: scrollLeft,
        startScrollTop: scrollTop,
        initialNotes: new Map(),
        primaryId: null,
        fineMode: false,
        lastAuditionMidi: null,
        hasMutated: false,
      };
      return;
    }

    if (tool === 'zoom' && x >= KEYBOARD_WIDTH && y >= RULER_HEIGHT) {
      const anchorTime = Math.max(0, screenXToTime(x));
      const anchorMidi = screenYToMidi(y);
      dragRef.current = {
        kind: 'zoom-drag',
        startX: x,
        startY: y,
        pointerX: x,
        pointerY: y,
        startScrollLeft: scrollLeft,
        startScrollTop: scrollTop,
        initialNotes: new Map(),
        primaryId: null,
        fineMode: false,
        lastAuditionMidi: null,
        hasMutated: false,
        startPxPerSec: pxPerSecond,
        startPxPerSemi: pxPerSemitone,
        anchorTime,
        anchorMidi,
        altDown: e.altKey,
      };
      return;
    }

    if (tool === 'pan') {
      setIsGrabbing(true);
      dragRef.current = {
        kind: 'pan',
        startX: x,
        startY: y,
        pointerX: x,
        pointerY: y,
        startScrollLeft: scrollLeft,
        startScrollTop: scrollTop,
        initialNotes: new Map(),
        primaryId: null,
        fineMode: false,
        lastAuditionMidi: null,
        hasMutated: false,
      };
      return;
    }

    // Piano rail click -> audition
    if (x < KEYBOARD_WIDTH && y > RULER_HEIGHT) {
      const midi = Math.round(screenYToMidi(y));
      onAuditionMidi(clamp(midi, MIDI_MIN, MIDI_MAX));
      return;
    }

    // Ruler click -> scrub playhead
    if (y <= RULER_HEIGHT && x >= KEYBOARD_WIDTH) {
      const t = clamp(screenXToTime(x), 0, Math.max(duration, 0.5));
      onSeek(t);
      dragRef.current = {
        kind: 'scrub',
        startX: x,
        startY: y,
        pointerX: x,
        pointerY: y,
        startScrollLeft: scrollLeft,
        startScrollTop: scrollTop,
        initialNotes: new Map(),
        primaryId: null,
        fineMode: e.shiftKey || e.altKey,
        lastAuditionMidi: null,
        hasMutated: false,
      };
      return;
    }

    // Check Vovious curve node hit first when in draw mode (or when draftCurve is active)
    const nodeHit = findCurveNodeAt(x, y);
    if (nodeHit) {
      if (draftCurve && draftCurve.noteId !== nodeHit.note.id) {
        commitDraftCurve();
      }
      const baseNodes =
        draftCurve && draftCurve.noteId === nodeHit.note.id
          ? [...draftCurve.nodes]
          : nodeHit.note.customCurve
            ? [...nodeHit.note.customCurve]
            : [];
      setDraftCurve({ noteId: nodeHit.note.id, nodes: baseNodes });
      onSelectNotes(new Set([nodeHit.note.id]));
      dragRef.current = {
        kind: 'drag-curve-node',
        startX: x,
        startY: y,
        pointerX: x,
        pointerY: y,
        startScrollLeft: scrollLeft,
        startScrollTop: scrollTop,
        initialNotes: new Map([[nodeHit.note.id, { ...nodeHit.note }]]),
        primaryId: nodeHit.note.id,
        fineMode: e.altKey,
        lastAuditionMidi: null,
        hasMutated: false,
        nodeIndex: nodeHit.index,
        nodeStartOffset: baseNodes[nodeHit.index]?.offset ?? 0,
      };
      return;
    }

    // Check Vovious curve segment hit in draw mode -> insert new anchor node & immediately drag it!
    if (tool === 'draw') {
      const segHit = findCurveSegmentAt(x, y);
      if (segHit) {
        if (draftCurve && draftCurve.noteId !== segHit.note.id) {
          commitDraftCurve();
        }
        const nextNodes = [...segHit.baseNodes];
        const newNode: CustomCurveNode = {
          t: Number(clamp(segHit.t, 0, 1).toFixed(4)),
          offset: Number(clamp(segHit.offset, -6, 6).toFixed(3)),
        };
        nextNodes.splice(segHit.insertIndex, 0, newNode);
        setDraftCurve({ noteId: segHit.note.id, nodes: nextNodes });
        onSelectNotes(new Set([segHit.note.id]));
        setHoveredCurveInsert(null);
        dragRef.current = {
          kind: 'drag-curve-node',
          startX: x,
          startY: y,
          pointerX: x,
          pointerY: y,
          startScrollLeft: scrollLeft,
          startScrollTop: scrollTop,
          initialNotes: new Map([[segHit.note.id, { ...segHit.note }]]),
          primaryId: segHit.note.id,
          fineMode: e.altKey,
          lastAuditionMidi: null,
          hasMutated: true,
          nodeIndex: segHit.insertIndex,
          nodeStartOffset: newNode.offset,
        };
        return;
      }
    }

    // Melodyne Pitch Transition Tool: drag yellow transition line between two notes to soften/tighten glide!
    if (tool === 'pitch') {
      const transHit = hitTestTransitionArc(x, y);
      if (transHit) {
        onSelectNotes(new Set([transHit.leftNote.id, transHit.rightNote.id]));
        dragRef.current = {
          kind: 'transition-smooth',
          startX: x,
          startY: y,
          pointerX: x,
          pointerY: y,
          startScrollLeft: scrollLeft,
          startScrollTop: scrollTop,
          initialNotes: new Map([[transHit.rightNote.id, { ...transHit.rightNote }]]),
          primaryId: transHit.rightNote.id,
          fineMode: e.altKey,
          lastAuditionMidi: null,
          hasMutated: false,
        };
        return;
      }
    }

    // Split tool requires double-click to cut or merge (single click only selects).
    const hit = hitTestNote(x, y);

    if (hit) {
      const { note, edge } = hit;
      if (tool === 'split') {
        onSelectNotes(new Set([note.id]));
        return;
      }

      if (tool === 'draw') {
        // Auto-commit unsaved draft on a different note before starting a new stroke
        if (draftCurve && draftCurve.noteId !== note.id) {
          commitDraftCurve();
        }
        // Start pending Vovious stroke: short-click adds anchor point, vertical drag bends anchor, horizontal drag draws freehand curve!
        onSelectNotes(new Set([note.id]));
        const bw = Math.max(12, (note.end - note.start) * pxPerSecond);
        const nx1 = timeToScreenX(note.start);
        const t = clamp((x - nx1) / bw, 0, 1);
        let rawMidi = screenYToMidi(y);
        if (e.shiftKey) {
          rawMidi = snapToScale ? snapMidiToScale(rawMidi, keyRoot, scaleType) : Math.round(rawMidi);
        }
        const offset = clamp(rawMidi - note.targetMidi, -6, 6);
        const startPt: CustomCurveNode = { t, offset: Number(offset.toFixed(3)) };
        freehandPtsRef.current = [startPt];
        setFreehandStroke({ noteId: note.id, pts: [startPt] });
        dragRef.current = {
          kind: 'draw-freehand',
          startX: x,
          startY: y,
          pointerX: x,
          pointerY: y,
          startScrollLeft: scrollLeft,
          startScrollTop: scrollTop,
          initialNotes: new Map([[note.id, { ...note }]]),
          primaryId: note.id,
          fineMode: e.altKey,
          lastAuditionMidi: null,
          hasMutated: false,
          drawPendingAnchor: true,
        };
        return;
      }

      let nextSelection = new Set(selectedIds);
      if (e.shiftKey || e.metaKey || e.ctrlKey) {
        if (nextSelection.has(note.id)) nextSelection.delete(note.id);
        else nextSelection.add(note.id);
      } else if (!nextSelection.has(note.id)) {
        nextSelection = new Set([note.id]);
      }
      onSelectNotes(nextSelection);

      const snapshotMap = new Map<string, PitchNote>();
      for (const n of notes) {
        if (nextSelection.has(n.id)) snapshotMap.set(n.id, { ...n });
      }

      let kind: DragKind = 'move-pitch';
      if (tool === 'formant') kind = 'formant';
      else if (tool === 'amplitude') kind = 'amplitude';
      else if (tool === 'sibilant') kind = 'sibilant';
      else if (tool === 'attack') kind = 'attack';
      else if (tool === 'modulation') kind = 'modulation';
      else if (tool === 'drift') kind = 'drift';
      else if (tool === 'fade') kind = 'fade';
      else if (tool === 'pitch') kind = edge === 'right' ? 'modulation' : 'move-pitch';
      else if (tool === 'timing') kind = edge === 'left' ? 'resize-left' : edge === 'right' ? 'resize-right' : 'move-time';
      else kind = edge === 'left' ? 'resize-left' : edge === 'right' ? 'resize-right' : 'move-pitch';

      let neighborSnapshots: Map<string, PitchNote> | undefined;
      if (
        nextSelection.size === 1 &&
        (kind === 'move-time' || kind === 'resize-left' || kind === 'resize-right')
      ) {
        const sorted = [...notes].sort((a, b) => a.start - b.start);
        const sIdx = sorted.findIndex((n) => n.id === note.id);
        neighborSnapshots = new Map<string, PitchNote>();
        if (sIdx > 0) neighborSnapshots.set(sorted[sIdx - 1].id, { ...sorted[sIdx - 1] });
        if (sIdx >= 0 && sIdx + 1 < sorted.length) {
          neighborSnapshots.set(sorted[sIdx + 1].id, { ...sorted[sIdx + 1] });
        }
      }

      onStartHoldAudition(Math.round(note.targetMidi));

      dragRef.current = {
        kind,
        startX: x,
        startY: y,
        pointerX: x,
        pointerY: y,
        startScrollLeft: scrollLeft,
        startScrollTop: scrollTop,
        initialNotes: snapshotMap,
        primaryId: note.id,
        fineMode: e.altKey,
        lastAuditionMidi: Math.round(note.targetMidi),
        hasMutated: false,
        neighborSnapshots,
      };
      return;
    }

    if (tool === 'draw') {
      // Allow drawing freely anywhere on canvas — inside OR outside notes & across multiple notes!
      const startPt = {
        time: Math.max(0, screenXToTime(x)),
        midi: clamp(screenYToMidi(y), MIDI_MIN, MIDI_MAX),
      };
      worldStrokeRef.current = [startPt];
      setWorldStroke([startPt]);
      dragRef.current = {
        kind: 'draw-freehand',
        startX: x,
        startY: y,
        pointerX: x,
        pointerY: y,
        startScrollLeft: scrollLeft,
        startScrollTop: scrollTop,
        initialNotes: new Map(),
        primaryId: null,
        fineMode: e.altKey,
        lastAuditionMidi: null,
        hasMutated: true,
      };
      return;
    }

    if (!e.shiftKey) onSelectNotes(new Set());
    dragRef.current = {
      kind: 'marquee',
      startX: x,
      startY: y,
      pointerX: x,
      pointerY: y,
      startScrollLeft: scrollLeft,
      startScrollTop: scrollTop,
      initialNotes: new Map(),
      primaryId: null,
      fineMode: false,
      lastAuditionMidi: null,
      hasMutated: false,
    };
  };

  // Pointer Move
  const handlePointerMove = (e: React.PointerEvent<HTMLCanvasElement>) => {
    const rect = e.currentTarget.getBoundingClientRect();
    const x = e.clientX - rect.left;
    const y = e.clientY - rect.top;
    setPointerPos({ x, y });

    const drag = dragRef.current;

    if (!drag) {
      const nHit = findCurveNodeAt(x, y);
      if (nHit) {
        setHoveredNode({ noteId: nHit.note.id, index: nHit.index });
        setHoveredCurveInsert(null);
      } else {
        setHoveredNode(null);
        const segHit = tool === 'draw' ? findCurveSegmentAt(x, y) : null;
        if (segHit) {
          setHoveredCurveInsert({
            noteId: segHit.note.id,
            t: segHit.t,
            offset: segHit.offset,
            x: segHit.px,
            y: segHit.py,
          });
        } else {
          setHoveredCurveInsert(null);
        }
      }
      if (tool === 'pitch') {
        const transHit = hitTestTransitionArc(x, y);
        setHoveredTransitionId(transHit ? transHit.rightNote.id : null);
      } else {
        setHoveredTransitionId(null);
      }
      if (tool === 'split') {
        const seam = findAdjacentSeamAt(x, y);
        setHoverMergeSeam(seam);
        if (seam) {
          setHoverSplitPos(null);
          setHoveredId(null);
          return;
        }
      } else {
        setHoverMergeSeam(null);
      }
      const hit = hitTestNote(x, y);
      setHoveredId(hit ? hit.note.id : null);
      if (tool === 'split' && hit) setHoverSplitPos({ noteId: hit.note.id, x });
      else setHoverSplitPos(null);
      return;
    }

    drag.pointerX = x;
    drag.pointerY = y;
    const dx = x - drag.startX;
    const dy = y - drag.startY;
    const fine = e.altKey || drag.fineMode;

    if (drag.kind === 'draw-freehand') {
      if (drag.primaryId) {
        const note = drag.initialNotes.get(drag.primaryId);
        if (note && drag.drawPendingAnchor) {
          if (Math.abs(dx) < 8 && Math.abs(dy) >= 5 && freehandPtsRef.current.length >= 1) {
            // Vertical drag on a note -> create/update anchor node and bend it smoothly (true Vovious behavior!)
            const startPt = freehandPtsRef.current[0];
            const ct = clamp(startPt.t, 0.02, 0.98);
            const co = clamp(startPt.offset, -6, 6);
            const existing =
              draftCurve?.noteId === note.id ? [...draftCurve.nodes] : note.customCurve ? [...note.customCurve] : null;
            let nextNodes: CustomCurveNode[];
            let anchorIdx: number;
            if (existing && existing.length >= 2) {
              nextNodes = [...existing];
              const nearIdx = nextNodes.findIndex((nd) => Math.abs(nd.t - ct) < 0.015);
              if (nearIdx >= 0) {
                anchorIdx = nearIdx;
                nextNodes[nearIdx] = { ...nextNodes[nearIdx], offset: Number(co.toFixed(3)) };
              } else {
                anchorIdx = nextNodes.length;
                for (let i = 0; i < nextNodes.length; i++) {
                  if (nextNodes[i].t > ct) {
                    anchorIdx = i;
                    break;
                  }
                }
                nextNodes.splice(anchorIdx, 0, { t: Number(ct.toFixed(4)), offset: Number(co.toFixed(3)) });
              }
            } else {
              const startOff = Number(clamp(evaluateDisplayedMidi({ ...note, customCurve: undefined }, 0) - note.targetMidi, -6, 6).toFixed(3));
              const endOff = Number(clamp(evaluateDisplayedMidi({ ...note, customCurve: undefined }, 1) - note.targetMidi, -6, 6).toFixed(3));
              nextNodes = [
                { t: 0, offset: startOff },
                { t: Number(ct.toFixed(4)), offset: Number(co.toFixed(3)) },
                { t: 1, offset: endOff },
              ];
              anchorIdx = 1;
            }
            freehandPtsRef.current = [];
            setFreehandStroke(null);
            drag.kind = 'drag-curve-node';
            drag.nodeIndex = anchorIdx;
            drag.nodeStartOffset = co;
            drag.drawPendingAnchor = false;
            drag.hasMutated = true;

            let nextOff: number;
            if (fine) {
              nextOff = clamp(co + (-(y - drag.startY) / pxPerSemitone) * 0.25, -6, 6);
            } else {
              let rawMidi = screenYToMidi(y);
              if (e.shiftKey) {
                rawMidi = snapToScale ? snapMidiToScale(rawMidi, keyRoot, scaleType) : Math.round(rawMidi);
              }
              nextOff = clamp(rawMidi - note.targetMidi, -6, 6);
            }
            nextNodes[anchorIdx] = { ...nextNodes[anchorIdx], offset: Number(nextOff.toFixed(3)) };
            setDraftCurve({ noteId: note.id, nodes: nextNodes });
            const absMidi = note.targetMidi + nextOff;
            setDragLabel({
              x: x + 16,
              y: y - 20,
              text: `${midiToNoteName(absMidi)} (${nextOff >= 0 ? '+' : ''}${Math.round(nextOff * 100)}¢)${fine ? ' [Fine]' : e.shiftKey ? ' [Snap]' : ''}`,
            });
            return;
          }
          if (Math.abs(dx) < 8 && Math.abs(dy) < 5) {
            return;
          }
          drag.drawPendingAnchor = false;
          drag.hasMutated = true;
        }
        if (note) {
          const bw = Math.max(12, (note.end - note.start) * pxPerSecond);
          const nx1 = timeToScreenX(note.start);
          const t = clamp((x - nx1) / bw, 0, 1);
          let rawMidi = screenYToMidi(y);
          if (e.shiftKey) {
            rawMidi = snapToScale ? snapMidiToScale(rawMidi, keyRoot, scaleType) : Math.round(rawMidi);
          }
          const offset = clamp(rawMidi - note.targetMidi, -6, 6);
          const pts = [...freehandPtsRef.current, { t, offset: Number(offset.toFixed(3)) }];
          freehandPtsRef.current = pts;
          setFreehandStroke({ noteId: note.id, pts });
          const absMidi = note.targetMidi + offset;
          setDragLabel({
            x: x + 16,
            y: y - 20,
            text: `${midiToNoteName(absMidi)} (${offset >= 0 ? '+' : ''}${Math.round(offset * 100)}¢)${e.shiftKey ? ' [Snap]' : ''}`,
          });
        }
      } else {
        let nextMidi = clamp(screenYToMidi(y), MIDI_MIN, MIDI_MAX);
        if (e.shiftKey) {
          nextMidi = snapToScale ? snapMidiToScale(nextMidi, keyRoot, scaleType) : Math.round(nextMidi);
        }
        const nextPt = {
          time: Math.max(0, screenXToTime(x)),
          midi: nextMidi,
        };
        const pts = [...worldStrokeRef.current, nextPt];
        worldStrokeRef.current = pts;
        setWorldStroke(pts);
        setDragLabel({
          x: x + 16,
          y: y - 20,
          text: `${midiToNoteName(nextPt.midi)}${e.shiftKey ? ' [Snap]' : ''}`,
        });
      }
      return;
    }

    if (drag.kind === 'drag-curve-node' && drag.primaryId && drag.nodeIndex !== undefined) {
      const note = drag.initialNotes.get(drag.primaryId);
      if (note) {
        const bw = Math.max(12, (note.end - note.start) * pxPerSecond);
        const nx1 = timeToScreenX(note.start);
        const tRaw = clamp((x - nx1) / bw, 0, 1);
        let offset: number;
        if (fine && drag.nodeStartOffset !== undefined) {
          const deltaSemi = -(y - drag.startY) / pxPerSemitone;
          offset = clamp(drag.nodeStartOffset + deltaSemi * 0.25, -6, 6);
        } else {
          let rawMidi = screenYToMidi(y);
          if (e.shiftKey) {
            rawMidi = snapToScale ? snapMidiToScale(rawMidi, keyRoot, scaleType) : Math.round(rawMidi);
          }
          offset = clamp(rawMidi - note.targetMidi, -6, 6);
        }
        setDraftCurve((prev) => {
          if (!prev || prev.noteId !== note.id) return prev;
          const nextNodes = prev.nodes.map((pt, i) => {
            if (i !== drag.nodeIndex) return pt;
            const minT = i > 0 ? prev.nodes[i - 1].t + 0.01 : 0;
            const maxT = i < prev.nodes.length - 1 ? prev.nodes[i + 1].t - 0.01 : 1;
            return {
              t: clamp(tRaw, minT, maxT),
              offset: Number(offset.toFixed(3)),
            };
          });
          return { noteId: prev.noteId, nodes: nextNodes };
        });
        drag.hasMutated = true;
        const absMidi = note.targetMidi + offset;
        setDragLabel({
          x: x + 16,
          y: y - 20,
          text: `${midiToNoteName(absMidi)} (${offset >= 0 ? '+' : ''}${Math.round(offset * 100)}¢)${fine ? ' [Fine]' : e.shiftKey ? ' [Snap]' : ''}`,
        });
      }
      return;
    }

    if (drag.kind === 'pan') {
      setScrollLeft(clamp(drag.startScrollLeft - dx, 0, Math.max(0, totalWidth - (viewport.width - KEYBOARD_WIDTH))));
      setScrollTop(clamp(drag.startScrollTop - dy, 0, Math.max(0, totalHeight - (viewport.height - RULER_HEIGHT))));
      return;
    }

    if (drag.kind === 'zoom-drag') {
      const initSec = drag.startPxPerSec ?? pxPerSecond;
      const initSemi = drag.startPxPerSemi ?? pxPerSemitone;
      const anchorT = drag.anchorTime ?? Math.max(0, screenXToTime(drag.startX));
      const anchorM = drag.anchorMidi ?? screenYToMidi(drag.startY);
      // Right drag zooms IN, left drag zooms OUT (matches Melodyne expectation)
      const nextPxSec = clamp(initSec * Math.exp(dx * 0.008), 60, 700);
      const nextPxSemi = clamp(initSemi * Math.exp(-dy * 0.008), 12, 56);
      if (Math.hypot(dx, dy) >= 4) {
        drag.hasMutated = true;
        onZoomChange(nextPxSec, nextPxSemi);
        const nextTotalW = Math.max(viewport.width - KEYBOARD_WIDTH, Math.ceil((duration + 1.0) * nextPxSec));
        const nextTotalH = NUM_SEMITONES * nextPxSemi;
        const nextScrollL = clamp(
          anchorT * nextPxSec - (drag.startX - KEYBOARD_WIDTH),
          0,
          Math.max(0, nextTotalW - (viewport.width - KEYBOARD_WIDTH))
        );
        const nextScrollT = clamp(
          (MIDI_MAX - anchorM + 0.5) * nextPxSemi - (drag.startY - RULER_HEIGHT),
          0,
          Math.max(0, nextTotalH - (viewport.height - RULER_HEIGHT))
        );
        setScrollLeft(nextScrollL);
        setScrollTop(nextScrollT);
      }
      return;
    }

    if (drag.kind === 'scrub') {
      onSeek(clamp(screenXToTime(x), 0, Math.max(duration, 0.5)));
      return;
    }

    if (drag.kind === 'marquee') {
      const minX = Math.min(drag.startX, x);
      const maxX = Math.max(drag.startX, x);
      const minY = Math.min(drag.startY, y);
      const maxY = Math.max(drag.startY, y);
      const next = new Set<string>();
      for (const n of notes) {
        const nx1 = timeToScreenX(n.start);
        const nx2 = timeToScreenX(n.end);
        const ny = midiToScreenY(n.targetMidi);
        if (nx2 >= minX && nx1 <= maxX && ny >= minY && ny <= maxY) next.add(n.id);
      }
      onSelectNotes(next);
      return;
    }

    let updated: PitchNote[];
    if (drag.kind === 'move-time' && drag.primaryId && drag.initialNotes.size === 1) {
      const initPrimary = drag.initialNotes.get(drag.primaryId);
      if (initPrimary) {
        const dt = dx / pxPerSecond;
        const step = getGridStepSeconds(bpm, timeGrid);
        const minDur = 0.05;
        const len = Math.max(minDur, initPrimary.end - initPrimary.start);
        const snappedStart = fine
          ? initPrimary.start + dt
          : Math.round((initPrimary.start + dt) / (step * 0.5)) * (step * 0.5);

        const sorted = [...notes].sort((a, b) => a.start - b.start);
        const sIdx = sorted.findIndex((n) => n.id === drag.primaryId);
        const prevNote = sIdx > 0 ? sorted[sIdx - 1] : null;
        const nextNote = sIdx >= 0 && sIdx + 1 < sorted.length ? sorted[sIdx + 1] : null;
        const prevOrig = prevNote
          ? (drag.neighborSnapshots?.get(prevNote.id) ?? drag.initialNotes.get(prevNote.id) ?? prevNote)
          : null;
        const nextOrig = nextNote
          ? (drag.neighborSnapshots?.get(nextNote.id) ?? drag.initialNotes.get(nextNote.id) ?? nextNote)
          : null;

        const minStart = prevOrig ? prevOrig.start + minDur : 0;
        const maxStart = nextOrig ? Math.max(minStart, nextOrig.end - minDur - len) : Infinity;
        const nextStart = clamp(snappedStart, minStart, maxStart);
        const nextEnd = nextStart + len;
        drag.hasMutated = true;

        updated = notes.map((note) => {
          if (note.id === drag.primaryId) {
            return { ...note, start: nextStart, end: nextEnd };
          }
          // Push/compress ONLY the immediately adjacent left neighbor's end and restore on pull-back
          if (prevNote && note.id === prevNote.id) {
            const basePrevEnd = prevOrig ? prevOrig.end : note.end;
            return { ...note, end: nextStart < basePrevEnd ? nextStart : basePrevEnd };
          }
          // Push/compress ONLY the immediately adjacent right neighbor's start and restore on pull-back
          if (nextNote && note.id === nextNote.id) {
            const baseNextStart = nextOrig ? nextOrig.start : note.start;
            return { ...note, start: nextEnd > baseNextStart ? nextEnd : baseNextStart };
          }
          return note;
        });
      } else {
        updated = notes;
      }
    } else if (
      (drag.kind === 'resize-left' || drag.kind === 'resize-right') &&
      drag.primaryId &&
      drag.initialNotes.size === 1
    ) {
      const initPrimary = drag.initialNotes.get(drag.primaryId);
      if (initPrimary) {
        const dt = dx / pxPerSecond;
        const minDur = 0.05;
        const sorted = [...notes].sort((a, b) => a.start - b.start);
        const sIdx = sorted.findIndex((n) => n.id === drag.primaryId);
        const prevNote = sIdx > 0 ? sorted[sIdx - 1] : null;
        const nextNote = sIdx >= 0 && sIdx + 1 < sorted.length ? sorted[sIdx + 1] : null;
        const prevOrig = prevNote
          ? (drag.neighborSnapshots?.get(prevNote.id) ?? drag.initialNotes.get(prevNote.id) ?? prevNote)
          : null;
        const nextOrig = nextNote
          ? (drag.neighborSnapshots?.get(nextNote.id) ?? drag.initialNotes.get(nextNote.id) ?? nextNote)
          : null;
        drag.hasMutated = true;

        if (drag.kind === 'resize-left') {
          const minStart = prevOrig ? prevOrig.start + minDur : 0;
          const nextStart = clamp(initPrimary.start + dt, minStart, initPrimary.end - minDur);
          updated = notes.map((note) => {
            if (note.id === drag.primaryId) return { ...note, start: nextStart };
            if (prevNote && note.id === prevNote.id) {
              const basePrevEnd = prevOrig ? prevOrig.end : note.end;
              return { ...note, end: nextStart < basePrevEnd ? nextStart : basePrevEnd };
            }
            return note;
          });
        } else {
          const maxEnd = nextOrig ? Math.max(initPrimary.start + minDur, nextOrig.end - minDur) : Infinity;
          const nextEnd = clamp(initPrimary.end + dt, initPrimary.start + minDur, maxEnd);
          updated = notes.map((note) => {
            if (note.id === drag.primaryId) return { ...note, end: nextEnd };
            if (nextNote && note.id === nextNote.id) {
              const baseNextStart = nextOrig ? nextOrig.start : note.start;
              return { ...note, start: nextEnd > baseNextStart ? nextEnd : baseNextStart };
            }
            return note;
          });
        }
      } else {
        updated = notes;
      }
    } else {
      updated = notes.map((note) => {
        const init = drag.initialNotes.get(note.id);
        if (!init) return note;

        if (drag.kind === 'move-pitch') {
          const deltaSemi = -dy / pxPerSemitone;
          const rawMidi = clamp(init.targetMidi + deltaSemi, MIDI_MIN, MIDI_MAX);
          // Alt held = free continuous micro-pitch; Scale Lock ON = snap to scale; OFF = chromatic semitones
          const targetMidi = e.altKey
            ? rawMidi
            : snapToScale
              ? snapMidiToScale(rawMidi, keyRoot, scaleType)
              : Math.round(rawMidi);
          drag.hasMutated = true;
          return { ...note, targetMidi };
        }

        if (drag.kind === 'move-time') {
          const dt = dx / pxPerSecond;
          const step = getGridStepSeconds(bpm, timeGrid);
          const snappedStart = fine ? init.start + dt : Math.round((init.start + dt) / (step * 0.5)) * (step * 0.5);
          const len = init.end - init.start;
          const nextStart = Math.max(0, snappedStart);
          drag.hasMutated = true;
          return { ...note, start: nextStart, end: nextStart + len };
        }

        if (drag.kind === 'resize-left') {
          const dt = dx / pxPerSecond;
          const nextStart = clamp(init.start + dt, 0, init.end - 0.06);
          drag.hasMutated = true;
          return { ...note, start: nextStart };
        }

        if (drag.kind === 'resize-right') {
          const dt = dx / pxPerSecond;
          const nextEnd = Math.max(init.start + 0.06, init.end + dt);
          drag.hasMutated = true;
          return { ...note, end: nextEnd };
        }

        if (drag.kind === 'modulation') {
          drag.hasMutated = true;
          return { ...note, modulationPct: clamp(Math.round(init.modulationPct - dy * 1.4), 0, 220) };
        }

        if (drag.kind === 'drift') {
          drag.hasMutated = true;
          return { ...note, driftPct: clamp(Math.round(init.driftPct - dy * 1.2), 0, 150) };
        }

        if (drag.kind === 'formant') {
          drag.hasMutated = true;
          return { ...note, formantShift: Math.round(clamp(init.formantShift - dy / 14, -12, 12) * 10) / 10 };
        }

        if (drag.kind === 'amplitude' || drag.kind === 'sibilant') {
          if (drag.kind === 'sibilant' && !note.isSibilant) return note;
          drag.hasMutated = true;
          return { ...note, gainDb: Math.round(clamp(init.gainDb - dy / 10, -18, 12) * 10) / 10 };
        }

        if (drag.kind === 'attack') {
          drag.hasMutated = true;
          const baseAtk = init.attackPct ?? 100;
          const nextAtk = clamp(Math.round(baseAtk - dy * 1.1), 10, 200);
          const mappedTrans = clamp(Math.round(48 - (nextAtk / 200) * 42), 4, 65);
          return { ...note, attackPct: nextAtk, transitionMs: mappedTrans };
        }

        if (drag.kind === 'fade') {
          drag.hasMutated = true;
          return { ...note, transitionMs: clamp(Math.round(init.transitionMs + dx * 0.5), 4, 80) };
        }

        if (drag.kind === 'transition-smooth') {
          drag.hasMutated = true;
          const basePct = init.transitionSmoothPct ?? 20;
          const nextPct = clamp(Math.round(basePct + dy * 1.15 - dx * 0.25), 0, 100);
          const mappedMs = Math.round(6 + (nextPct / 100) * 86);
          return { ...note, transitionSmoothPct: nextPct, transitionMs: mappedMs };
        }

        return note;
      });
    }

    if (drag.primaryId) {
      const p = updated.find((n) => n.id === drag.primaryId);
      if (p) {
        if (drag.kind === 'move-pitch') {
          const rounded = Math.round(p.targetMidi);
          if (rounded !== drag.lastAuditionMidi) {
            drag.lastAuditionMidi = rounded;
            onUpdateHoldAudition(rounded);
          }
          setDragLabel({
            x: x + 16,
            y: y - 20,
            text: `${midiToNoteName(p.targetMidi)} ${formatCents(getCentsDeviation(p.targetMidi))}`,
          });
        } else if (drag.kind === 'transition-smooth') {
          const pct = p.transitionSmoothPct ?? 20;
          const desc = pct <= 12 ? 'Gắt' : pct >= 82 ? 'Mềm mượt' : 'Tự nhiên';
          setDragLabel({
            x: x + 16,
            y: y - 22,
            text: `Chuyển nốt: ${pct}% (${desc} · ${p.transitionMs}ms)`,
          });
        } else if (drag.kind === 'modulation') {
          setDragLabel({ x: x + 16, y: y - 20, text: `Vibrato ${p.modulationPct}%` });
        } else if (drag.kind === 'drift') {
          setDragLabel({ x: x + 16, y: y - 20, text: `Drift ${p.driftPct}%` });
        } else if (drag.kind === 'formant') {
          setDragLabel({ x: x + 16, y: y - 20, text: `Formant ${p.formantShift >= 0 ? '+' : ''}${p.formantShift.toFixed(1)} st` });
        } else if (drag.kind === 'amplitude' || drag.kind === 'sibilant') {
          setDragLabel({ x: x + 16, y: y - 20, text: `${drag.kind === 'sibilant' ? 'Sibilant' : 'Gain'} ${formatDb(p.gainDb)}` });
        } else if (drag.kind === 'attack') {
          setDragLabel({ x: x + 16, y: y - 20, text: `Attack ${p.attackPct ?? 100}%` });
        } else if (drag.kind === 'fade') {
          setDragLabel({ x: x + 16, y: y - 20, text: `Transition ${p.transitionMs} ms` });
        } else if (drag.kind === 'move-time' || drag.kind === 'resize-left' || drag.kind === 'resize-right') {
          setDragLabel({ x: x + 16, y: y - 20, text: `${(p.end - p.start).toFixed(2)}s` });
        }
      }
    }

    onNotesChange(updated, false);
  };

  const handlePointerUp = () => {
    onStopHoldAudition();
    const drag = dragRef.current;
    if (drag && drag.kind === 'draw-freehand') {
      const uneditedOffsetAt = (n: PitchNote, tNorm: number) =>
        clamp(evaluateDisplayedMidi({ ...n, customCurve: undefined }, tNorm) - n.targetMidi, -6, 6);

      if (drag.primaryId) {
        const note = drag.initialNotes.get(drag.primaryId);
        if (note && drag.drawPendingAnchor && freehandPtsRef.current.length >= 1) {
          // Short-click on note in Draw mode -> Vovious anchor point preserving unedited contour endpoints!
          const clickPt = freehandPtsRef.current[0];
          const ct = clamp(clickPt.t, 0.02, 0.98);
          const co = clamp(clickPt.offset, -6, 6);
          const existing = draftCurve?.noteId === note.id ? [...draftCurve.nodes] : note.customCurve ? [...note.customCurve] : null;
          if (existing && existing.length >= 2) {
            const nextNodes = [...existing];
            const nearIdx = nextNodes.findIndex((nd) => Math.abs(nd.t - ct) < 0.015);
            if (nearIdx >= 0) {
              nextNodes[nearIdx] = { ...nextNodes[nearIdx], offset: Number(co.toFixed(3)) };
            } else {
              let insIdx = nextNodes.length;
              for (let i = 0; i < nextNodes.length; i++) {
                if (nextNodes[i].t > ct) {
                  insIdx = i;
                  break;
                }
              }
              nextNodes.splice(insIdx, 0, { t: Number(ct.toFixed(4)), offset: Number(co.toFixed(3)) });
            }
            setDraftCurve({ noteId: note.id, nodes: nextNodes });
          } else {
            const startOff = Number(uneditedOffsetAt(note, 0).toFixed(3));
            const endOff = Number(uneditedOffsetAt(note, 1).toFixed(3));
            setDraftCurve({
              noteId: note.id,
              nodes: [
                { t: 0, offset: startOff },
                { t: Number(ct.toFixed(4)), offset: Number(co.toFixed(3)) },
                { t: 1, offset: endOff },
              ],
            });
          }
        } else {
          const simplified = simplifyFreehandCurveToNodes(freehandPtsRef.current);
          if (note && simplified.length >= 2) {
            // Smooth entry/exit boundary blend when stroke starts or ends inside the note
            const blended = [...simplified];
            if (blended[0].t > 0.05) {
              const entryT = clamp(blended[0].t - 0.04, 0, blended[0].t - 0.01);
              blended.unshift({ t: Number(entryT.toFixed(4)), offset: Number(uneditedOffsetAt(note, entryT).toFixed(3)) });
            }
            if (blended[blended.length - 1].t < 0.95) {
              const exitT = clamp(blended[blended.length - 1].t + 0.04, blended[blended.length - 1].t + 0.01, 1);
              blended.push({ t: Number(exitT.toFixed(4)), offset: Number(uneditedOffsetAt(note, exitT).toFixed(3)) });
            }
            setDraftCurve({ noteId: drag.primaryId, nodes: blended });
          } else if (simplified.length >= 2) {
            setDraftCurve({ noteId: drag.primaryId, nodes: simplified });
          }
        }
        freehandPtsRef.current = [];
        setFreehandStroke(null);
      } else if (worldStrokeRef.current.length >= 2) {
        const sorted = [...worldStrokeRef.current].sort((a, b) => a.time - b.time);
        const minT = sorted[0].time;
        const maxT = sorted[sorted.length - 1].time;
        const sampleMidiAt = (ts: number) => {
          if (ts <= sorted[0].time) return sorted[0].midi;
          if (ts >= sorted[sorted.length - 1].time) return sorted[sorted.length - 1].midi;
          for (let k = 0; k < sorted.length - 1; k++) {
            if (ts >= sorted[k].time && ts <= sorted[k + 1].time) {
              const frac = (ts - sorted[k].time) / Math.max(1e-6, sorted[k + 1].time - sorted[k].time);
              return sorted[k].midi + (sorted[k + 1].midi - sorted[k].midi) * frac;
            }
          }
          return sorted[sorted.length - 1].midi;
        };
        const touched: Array<{ noteId: string; curve: CustomCurveNode[] }> = [];
        for (const n of notes) {
          if (maxT < n.start || minT > n.end) continue;
          const ovStart = Math.max(n.start, minT);
          const ovEnd = Math.min(n.end, maxT);
          if (ovEnd - ovStart < 0.008) continue;
          const len = Math.max(0.01, n.end - n.start);
          const rawCurve: CustomCurveNode[] = [];
          const steps = Math.max(8, Math.min(64, Math.floor((ovEnd - ovStart) / 0.01) + 2));
          for (let s = 0; s < steps; s++) {
            const ts = ovStart + ((ovEnd - ovStart) * s) / (steps - 1);
            rawCurve.push({
              t: clamp((ts - n.start) / len, 0, 1),
              offset: clamp(sampleMidiAt(ts) - n.targetMidi, -6, 6),
            });
          }
          const curve = simplifyFreehandCurveToNodes(rawCurve);
          if (curve.length >= 2) {
            if (curve[0].t > 0.05) {
              const entryT = clamp(curve[0].t - 0.04, 0, curve[0].t - 0.01);
              curve.unshift({ t: Number(entryT.toFixed(4)), offset: Number(uneditedOffsetAt(n, entryT).toFixed(3)) });
            }
            if (curve[curve.length - 1].t < 0.95) {
              const exitT = clamp(curve[curve.length - 1].t + 0.04, curve[curve.length - 1].t + 0.01, 1);
              curve.push({ t: Number(exitT.toFixed(4)), offset: Number(uneditedOffsetAt(n, exitT).toFixed(3)) });
            }
            touched.push({ noteId: n.id, curve });
          }
        }
        if (touched.length === 1) {
          setDraftCurve({ noteId: touched[0].noteId, nodes: touched[0].curve });
        } else if (touched.length > 1) {
          const map = new Map(touched.map((item) => [item.noteId, item.curve]));
          const updated = notes.map((n) => (map.has(n.id) ? { ...n, customCurve: map.get(n.id) } : n));
          onNotesChange(updated, true, 'Vẽ đường cao độ (Vovious)');
        }
        worldStrokeRef.current = [];
        setWorldStroke(null);
      } else {
        worldStrokeRef.current = [];
        setWorldStroke(null);
      }
      dragRef.current = null;
      setDragLabel(null);
      return;
    }
    if (drag && drag.kind === 'drag-curve-node') {
      // Keep draft open so user can keep dragging nodes and hit ✓ or ✕
      dragRef.current = null;
      setDragLabel(null);
      return;
    }
    if (drag && drag.kind === 'zoom-drag') {
      if (!drag.hasMutated) {
        const factor = drag.altDown ? 0.78 : 1.28;
        const initSec = drag.startPxPerSec ?? pxPerSecond;
        const initSemi = drag.startPxPerSemi ?? pxPerSemitone;
        const anchorT = drag.anchorTime ?? Math.max(0, screenXToTime(drag.startX));
        const anchorM = drag.anchorMidi ?? screenYToMidi(drag.startY);
        const nextPxSec = clamp(initSec * factor, 60, 700);
        const nextPxSemi = clamp(initSemi * (drag.altDown ? 0.9 : 1.1), 12, 56);
        onZoomChange(nextPxSec, nextPxSemi);
        const nextTotalW = Math.max(viewport.width - KEYBOARD_WIDTH, Math.ceil((duration + 1.0) * nextPxSec));
        const nextTotalH = NUM_SEMITONES * nextPxSemi;
        setScrollLeft(
          clamp(
            anchorT * nextPxSec - (drag.startX - KEYBOARD_WIDTH),
            0,
            Math.max(0, nextTotalW - (viewport.width - KEYBOARD_WIDTH))
          )
        );
        setScrollTop(
          clamp(
            (MIDI_MAX - anchorM + 0.5) * nextPxSemi - (drag.startY - RULER_HEIGHT),
            0,
            Math.max(0, nextTotalH - (viewport.height - RULER_HEIGHT))
          )
        );
      }
      setIsGrabbing(false);
      dragRef.current = null;
      setDragLabel(null);
      return;
    }
    if (isGrabbing) setIsGrabbing(false);
    if (drag && drag.hasMutated) {
      const labelMap: Record<DragKind, string> = {
        'move-pitch': 'Chỉnh cao độ nốt',
        'move-time': 'Dịch thời gian nốt',
        'resize-left': 'Kéo dài đầu nốt',
        'resize-right': 'Kéo dài đuôi nốt',
        modulation: 'Chỉnh vibrato',
        drift: 'Chỉnh pitch drift',
        formant: 'Chỉnh formant',
        amplitude: 'Chỉnh âm lượng nốt',
        sibilant: 'Cân âm gió (Sibilant)',
        attack: 'Chỉnh tốc độ đầu nốt',
        fade: 'Chỉnh chuyển tiếp',
        'draw-freehand': 'Vẽ đường cao độ',
        'drag-curve-node': 'Chỉnh điểm cao độ',
        'transition-smooth': 'Làm mềm chuyển nốt',
        pan: '',
        'zoom-drag': '',
        marquee: '',
        scrub: '',
      };
      onNotesChange(notes, true, labelMap[drag.kind]);
    }
    dragRef.current = null;
    setDragLabel(null);
  };

  const handleDoubleClick = (e: React.MouseEvent<HTMLCanvasElement>) => {
    const rect = e.currentTarget.getBoundingClientRect();
    const x = e.clientX - rect.left;
    const y = e.clientY - rect.top;

    // Double-click in Zoom tool resets/fits view nicely
    if (tool === 'zoom' && x >= KEYBOARD_WIDTH && y >= RULER_HEIGHT) {
      const fitPxSec =
        notes.length > 0
          ? clamp((viewport.width - KEYBOARD_WIDTH - 40) / Math.max(2.0, duration), 80, 320)
          : 210;
      const fitPxSemi = 24;
      onZoomChange(fitPxSec, fitPxSemi);
      setScrollLeft(0);
      if (notes.length > 0) {
        const avgMidi = notes.reduce((acc, n) => acc + n.origMidi, 0) / notes.length;
        const nextTotalH = NUM_SEMITONES * fitPxSemi;
        setScrollTop(
          clamp(
            (MIDI_MAX - avgMidi) * fitPxSemi - (viewport.height - RULER_HEIGHT) * 0.5,
            0,
            Math.max(0, nextTotalH - (viewport.height - RULER_HEIGHT))
          )
        );
      }
      return;
    }

    if (tool === 'split') {
      const seamHit = findAdjacentSeamAt(x, y);
      if (seamHit) {
        onMergeNotes(seamHit.leftId, seamHit.rightId);
        return;
      }
      const splitHit = hitTestNote(x, y);
      if (splitHit) {
        onSplitNote(splitHit.note.id, screenXToTime(x));
        return;
      }
      return;
    }

    // Double-click a yellow transition arc to reset glide smoothness to calm natural default (20%)
    if (tool === 'pitch') {
      const transHit = hitTestTransitionArc(x, y);
      if (transHit) {
        const updated = notes.map((n) =>
          n.id === transHit.rightNote.id ? { ...n, transitionSmoothPct: 20, transitionMs: 18 } : n
        );
        onNotesChange(updated, true, 'Khôi phục chuyển nốt mặc định (20%)');
        return;
      }
    }

    // Double-click a hollow circle node in Draw mode to remove it (clears curve if <= 2 remain)
    const nodeHit = findCurveNodeAt(x, y);
    if (nodeHit) {
      const baseNodes =
        draftCurve && draftCurve.noteId === nodeHit.note.id
          ? [...draftCurve.nodes]
          : nodeHit.note.customCurve
            ? [...nodeHit.note.customCurve]
            : [];
      if (baseNodes.length > 2) {
        baseNodes.splice(nodeHit.index, 1);
        setDraftCurve({ noteId: nodeHit.note.id, nodes: baseNodes });
      } else {
        clearNoteCurve(nodeHit.note.id);
      }
      return;
    }

    // In Draw tool: double-clicking a curve segment inserts an anchor node and never accidentally snaps targetMidi to scale
    if (tool === 'draw') {
      const segHit = findCurveSegmentAt(x, y);
      if (segHit) {
        if (draftCurve && draftCurve.noteId !== segHit.note.id) {
          commitDraftCurve();
        }
        const nextNodes = [...segHit.baseNodes];
        const nearIdx = nextNodes.findIndex((nd) => Math.abs(nd.t - segHit.t) < 0.015);
        if (nearIdx >= 0) {
          nextNodes[nearIdx] = { ...nextNodes[nearIdx], offset: Number(clamp(segHit.offset, -6, 6).toFixed(3)) };
        } else {
          nextNodes.splice(segHit.insertIndex, 0, {
            t: Number(clamp(segHit.t, 0, 1).toFixed(4)),
            offset: Number(clamp(segHit.offset, -6, 6).toFixed(3)),
          });
        }
        setDraftCurve({ noteId: segHit.note.id, nodes: nextNodes });
        onSelectNotes(new Set([segHit.note.id]));
        setHoveredCurveInsert(null);
      }
      return;
    }

    const hit = hitTestNote(x, y);
    if (!hit) {
      if (x >= KEYBOARD_WIDTH && y >= RULER_HEIGHT && onDoubleClickEmpty) {
        onDoubleClickEmpty(Math.max(0, screenXToTime(x)));
      }
      return;
    }
    const target = snapToScale
      ? snapMidiToScale(hit.note.targetMidi, keyRoot, scaleType)
      : Math.round(hit.note.targetMidi);
    const updated = notes.map((n) => (n.id === hit.note.id ? { ...n, targetMidi: target } : n));
    onNotesChange(updated, true, 'Căn giữa cao độ');
    onAuditionMidi(target);
  };

  const handleWheelNative = useCallback((e: WheelEvent) => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    if (e.ctrlKey || e.metaKey) {
      e.preventDefault();
      const rect = canvas.getBoundingClientRect();
      const mx = Math.max(KEYBOARD_WIDTH, e.clientX - rect.left);
      const my = Math.max(RULER_HEIGHT, e.clientY - rect.top);
      const anchorT = Math.max(0, screenXToTime(mx));
      const anchorM = screenYToMidi(my);
      if (e.altKey) {
        const nextPxSemi = clamp(pxPerSemitone * (e.deltaY < 0 ? 1.12 : 0.89), 12, 56);
        onZoomChange(pxPerSecond, nextPxSemi);
        const nextTotalH = NUM_SEMITONES * nextPxSemi;
        setScrollTop(
          clamp(
            (MIDI_MAX - anchorM + 0.5) * nextPxSemi - (my - RULER_HEIGHT),
            0,
            Math.max(0, nextTotalH - (viewport.height - RULER_HEIGHT))
          )
        );
      } else {
        const nextPxSec = clamp(pxPerSecond * (e.deltaY < 0 ? 1.12 : 0.89), 60, 700);
        onZoomChange(nextPxSec, pxPerSemitone);
        const nextTotalW = Math.max(viewport.width - KEYBOARD_WIDTH, Math.ceil((duration + 1.0) * nextPxSec));
        setScrollLeft(
          clamp(
            anchorT * nextPxSec - (mx - KEYBOARD_WIDTH),
            0,
            Math.max(0, nextTotalW - (viewport.width - KEYBOARD_WIDTH))
          )
        );
      }
      return;
    }
    if (e.shiftKey) {
      setScrollLeft((prev) => clamp(prev + e.deltaY, 0, Math.max(0, totalWidth - (viewport.width - KEYBOARD_WIDTH))));
    } else {
      setScrollLeft((prev) => clamp(prev + e.deltaX, 0, Math.max(0, totalWidth - (viewport.width - KEYBOARD_WIDTH))));
      setScrollTop((prev) => clamp(prev + e.deltaY, 0, Math.max(0, totalHeight - (viewport.height - RULER_HEIGHT))));
    }
  }, [duration, onZoomChange, pxPerSecond, pxPerSemitone, screenXToTime, screenYToMidi, totalHeight, totalWidth, viewport.height, viewport.width]);

  const wheelHandlerRef = useRef(handleWheelNative);
  wheelHandlerRef.current = handleWheelNative;

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    const listener = (e: WheelEvent) => wheelHandlerRef.current(e);
    canvas.addEventListener('wheel', listener, { passive: false });
    return () => canvas.removeEventListener('wheel', listener);
  }, []);

  const resetFitView = useCallback(() => {
    const fitPxSec =
      notes.length > 0
        ? clamp((viewport.width - KEYBOARD_WIDTH - 40) / Math.max(2.0, duration), 80, 320)
        : 210;
    const fitPxSemi = 24;
    onZoomChange(fitPxSec, fitPxSemi);
    setScrollLeft(0);
    if (notes.length > 0) {
      const avgMidi = notes.reduce((acc, n) => acc + n.origMidi, 0) / notes.length;
      const nextTotalH = NUM_SEMITONES * fitPxSemi;
      setScrollTop(
        clamp(
          (MIDI_MAX - avgMidi) * fitPxSemi - (viewport.height - RULER_HEIGHT) * 0.5,
          0,
          Math.max(0, nextTotalH - (viewport.height - RULER_HEIGHT))
        )
      );
    }
  }, [duration, notes, onZoomChange, viewport.height, viewport.width]);

  const blobKnobFrac = clamp((blobScale - 0.4) / (2.4 - 0.4), 0, 1);

  const showTransitionCursor =
    pointerPos !== null &&
    tool === 'pitch' &&
    (hoveredTransitionId !== null || (dragRef.current && dragRef.current.kind === 'transition-smooth'));

  const showPitchBlobCursor =
    !showTransitionCursor &&
    hoveredId !== null &&
    pointerPos !== null &&
    (tool === 'pitch' || (dragRef.current && dragRef.current.kind === 'move-pitch'));

  const canvasCursor = isGrabbing
    ? 'grabbing'
    : showPitchBlobCursor || showTransitionCursor
      ? 'none'
      : tool === 'split' && hoverMergeSeam
        ? 'pointer'
        : hoveredNode
          ? 'ns-resize'
          : tool === 'draw' && hoveredCurveInsert
            ? 'crosshair'
            : getToolCursorCss(tool);

  return (
    <div
      ref={containerRef}
      className={`relative flex-1 min-h-0 min-w-0 select-none overflow-hidden ${
        isClassic ? 'bg-[#f5f6f8]' : 'bg-[#131417]'
      }`}
    >
      <canvas
        ref={canvasRef}
        style={{ width: viewport.width, height: viewport.height, cursor: canvasCursor }}
        className="block touch-none"
        onPointerDown={handlePointerDown}
        onPointerMove={handlePointerMove}
        onPointerUp={handlePointerUp}
        onPointerCancel={handlePointerUp}
        onPointerLeave={() => setPointerPos(null)}
        onDoubleClick={handleDoubleClick}
        onAuxClick={(e) => {
          if (e.button === 1) e.preventDefault();
        }}
        onContextMenu={(e) => {
          e.preventDefault();
        }}
      />

      {/* Authentic Melodyne Bottom-Right Vertical Blob Height Rail + 2-Axis Corner Zoom Grip */}
      <div
        className={`absolute bottom-0 right-0 z-20 flex flex-col items-center border-l ${
          isClassic
            ? 'border-[#9fa4ae] bg-[#cfd2d7]'
            : 'border-[#2a2e37] bg-[#1a1c21]'
        }`}
        style={{ width: 20, height: 108 }}
      >
        {/* Wavy 3-line + diamond icon */}
        <div
          className="flex h-6 w-full items-center justify-center cursor-ns-resize"
          title="Độ cao nốt (kéo lên/xuống, nháy đúp để đặt lại)"
          onDoubleClick={(e) => {
            e.stopPropagation();
            setBlobScale(1.0);
          }}
        >
          <svg width="14" height="14" viewBox="0 0 16 16" fill="none">
            <path
              d="M2.5 4.2C4.3 2.5 5.8 5.9 7.8 4.2C9.5 2.7 11.2 4.2 13.5 4.2"
              stroke={isClassic ? '#5e636d' : '#9aa1b0'}
              strokeWidth="1.25"
              strokeLinecap="round"
            />
            <path
              d="M2.5 7.4C4.3 5.7 5.8 9.1 7.8 7.4C9.5 5.9 11.2 7.4 13.5 7.4"
              stroke={isClassic ? '#5e636d' : '#9aa1b0'}
              strokeWidth="1.25"
              strokeLinecap="round"
            />
            <path
              d="M2.5 10.6C4.3 8.9 5.8 12.3 7.8 10.6C9.5 9.1 11.2 10.6 13.5 10.6"
              stroke={isClassic ? '#5e636d' : '#9aa1b0'}
              strokeWidth="1.25"
              strokeLinecap="round"
            />
            <path
              d="M4.6 8.3L7.1 10.8L4.6 13.3L2.1 10.8Z"
              fill={isClassic ? '#5e636d' : '#d8dde7'}
            />
          </svg>
        </div>

        {/* Vertical Blob Height Slider Track + Solid Round Knob */}
        <div
          className="relative flex flex-1 w-full items-center justify-center cursor-ns-resize touch-none"
          title={`Độ cao nốt: ${Math.round(blobScale * 100)}% (nháy đúp để đặt lại)`}
          onPointerDown={(e) => {
            e.stopPropagation();
            e.currentTarget.setPointerCapture(e.pointerId);
            const rect = e.currentTarget.getBoundingClientRect();
            const relY = clamp((e.clientY - rect.top - 6) / Math.max(1, rect.height - 12), 0, 1);
            const nextScale = clamp(0.4 + (1 - relY) * 2.0, 0.4, 2.4);
            setBlobScale(nextScale);
            blobSliderDragRef.current = { startY: e.clientY, initScale: nextScale };
          }}
          onPointerMove={(e) => {
            if (!blobSliderDragRef.current) return;
            e.stopPropagation();
            const rect = e.currentTarget.getBoundingClientRect();
            const relY = clamp((e.clientY - rect.top - 6) / Math.max(1, rect.height - 12), 0, 1);
            const nextScale = clamp(0.4 + (1 - relY) * 2.0, 0.4, 2.4);
            setBlobScale(nextScale);
          }}
          onPointerUp={(e) => {
            if (!blobSliderDragRef.current) return;
            e.stopPropagation();
            blobSliderDragRef.current = null;
          }}
          onPointerCancel={() => {
            blobSliderDragRef.current = null;
          }}
          onDoubleClick={(e) => {
            e.stopPropagation();
            setBlobScale(1.0);
          }}
        >
          <div
            className="absolute w-[1.5px] rounded-full"
            style={{
              top: 6,
              bottom: 6,
              backgroundColor: isClassic ? '#6f747e' : '#5f6778',
            }}
          />
          <div
            className="absolute left-1/2 -translate-x-1/2 -translate-y-1/2 rounded-full transition-transform"
            style={{
              width: 9,
              height: 9,
              top: `calc(6px + (100% - 12px) * ${1 - blobKnobFrac})`,
              backgroundColor: isClassic ? '#14171c' : '#f0f3f8',
              boxShadow: isClassic ? '0 0 0 1px rgba(255,255,255,0.4)' : '0 0 0 1px rgba(0,0,0,0.45)',
            }}
          />
        </div>

        {/* Bottom-right Corner 2-Axis Zoom Grip (◄ | ▼ ►) */}
        <div
          className={`flex h-5 w-full items-center justify-center border-t cursor-move touch-none ${
            isClassic
              ? 'border-[#9fa4ae] bg-[#c7cbd1] hover:bg-[#bcc1c9]'
              : 'border-[#2a2e37] bg-[#16181d] hover:bg-[#232730]'
          }`}
          title="Zoom ngang/dọc (kéo để phóng to/thu nhỏ, nháy đúp để vừa khung)"
          onPointerDown={(e) => {
            e.stopPropagation();
            e.currentTarget.setPointerCapture(e.pointerId);
            const midX = KEYBOARD_WIDTH + (viewport.width - KEYBOARD_WIDTH) * 0.5;
            const midY = RULER_HEIGHT + (viewport.height - RULER_HEIGHT) * 0.5;
            cornerDragRef.current = {
              startX: e.clientX,
              startY: e.clientY,
              initPxSec: pxPerSecond,
              initPxSemi: pxPerSemitone,
              centerTime: Math.max(0, screenXToTime(midX)),
              centerMidi: screenYToMidi(midY),
            };
          }}
          onPointerMove={(e) => {
            const cd = cornerDragRef.current;
            if (!cd) return;
            e.stopPropagation();
            const dx = e.clientX - cd.startX;
            const dy = e.clientY - cd.startY;
            const nextPxSec = clamp(cd.initPxSec * Math.exp(dx * 0.008), 60, 700);
            const nextPxSemi = clamp(cd.initPxSemi * Math.exp(-dy * 0.008), 12, 56);
            onZoomChange(nextPxSec, nextPxSemi);
            const nextTotalW = Math.max(viewport.width - KEYBOARD_WIDTH, Math.ceil((duration + 1.0) * nextPxSec));
            const nextTotalH = NUM_SEMITONES * nextPxSemi;
            setScrollLeft(
              clamp(
                cd.centerTime * nextPxSec - (viewport.width - KEYBOARD_WIDTH) * 0.5,
                0,
                Math.max(0, nextTotalW - (viewport.width - KEYBOARD_WIDTH))
              )
            );
            setScrollTop(
              clamp(
                (MIDI_MAX - cd.centerMidi + 0.5) * nextPxSemi - (viewport.height - RULER_HEIGHT) * 0.5,
                0,
                Math.max(0, nextTotalH - (viewport.height - RULER_HEIGHT))
              )
            );
          }}
          onPointerUp={(e) => {
            if (!cornerDragRef.current) return;
            e.stopPropagation();
            cornerDragRef.current = null;
          }}
          onPointerCancel={() => {
            cornerDragRef.current = null;
          }}
          onDoubleClick={(e) => {
            e.stopPropagation();
            resetFitView();
          }}
        >
          <svg width="16" height="16" viewBox="0 0 18 18" fill="none">
            {/* Vertical stem with crisp white outline */}
            <path d="M9 6.5V15" stroke={isClassic ? '#fff' : '#000'} strokeWidth="3.2" strokeLinecap="round" />
            <path d="M9 6.5V15" stroke={isClassic ? '#111' : '#e6eaf2'} strokeWidth="1.6" strokeLinecap="round" />
            {/* Top downward triangle */}
            <path d="M5.5 3.2H12.5L9 7.2L5.5 3.2Z" fill={isClassic ? '#111' : '#e6eaf2'} stroke={isClassic ? '#fff' : '#000'} strokeWidth="0.9" />
            {/* Left arrow */}
            <path d="M5.2 6.8L1.8 9.8L5.2 12.8V6.8Z" fill={isClassic ? '#111' : '#e6eaf2'} stroke={isClassic ? '#fff' : '#000'} strokeWidth="0.8" />
            {/* Right arrow */}
            <path d="M12.8 6.8L16.2 9.8L12.8 12.8V6.8Z" fill={isClassic ? '#111' : '#e6eaf2'} stroke={isClassic ? '#fff' : '#000'} strokeWidth="0.8" />
          </svg>
        </div>
      </div>

      {/* Authentic Melodyne Pitch-Blob Cursor Icon */}
      {showPitchBlobCursor && pointerPos && (
        <div
          className="pointer-events-none absolute z-30 -translate-x-1/2 -translate-y-1/2"
          style={{ left: pointerPos.x, top: pointerPos.y }}
        >
          <svg width="20" height="28" viewBox="0 0 20 28" fill="none">
            <path d="M10 1L6 6H14L10 1Z" fill="#000" stroke="#fff" strokeWidth="1.2" />
            <path d="M10 27L6 22H14L10 27Z" fill="#000" stroke="#fff" strokeWidth="1.2" />
            <rect x="4" y="10" width="12" height="8" rx="4" fill="#fff" stroke="#000" strokeWidth="1.8" />
            <line x1="10" y1="6" x2="10" y2="10" stroke="#000" strokeWidth="2" />
            <line x1="10" y1="18" x2="10" y2="22" stroke="#000" strokeWidth="2" />
          </svg>
        </div>
      )}

      {/* Authentic Melodyne Pitch Transition Tool Cursor (S-curve + two dots + vertical smooth arrows) */}
      {showTransitionCursor && pointerPos && (
        <div
          className="pointer-events-none absolute z-30 -translate-x-1/2 -translate-y-1/2"
          style={{ left: pointerPos.x, top: pointerPos.y }}
        >
          <svg width="28" height="28" viewBox="0 0 28 28" fill="none">
            <path d="M14 2L10.5 6.5H17.5L14 2Z" fill="#000" stroke="#fff" strokeWidth="1" />
            <path d="M14 26L10.5 21.5H17.5L14 26Z" fill="#000" stroke="#fff" strokeWidth="1" />
            <path
              d="M4.5 18C9 18 11 10 14 14C17 18 19 10 23.5 10"
              stroke="#fff"
              strokeWidth="4"
              strokeLinecap="round"
            />
            <path
              d="M4.5 18C9 18 11 10 14 14C17 18 19 10 23.5 10"
              stroke="#000"
              strokeWidth="1.9"
              strokeLinecap="round"
            />
            <circle cx="4.8" cy="18" r="2.2" fill="#ffea4a" stroke="#000" strokeWidth="1.2" />
            <circle cx="23.2" cy="10" r="2.2" fill="#ffea4a" stroke="#000" strokeWidth="1.2" />
          </svg>
        </div>
      )}

      {/* Floating Vovious [ ✕ | ✓ ] confirm/cancel bar for drawn pitch line */}
      {draftCurve && (() => {
        const dn = notes.find((n) => n.id === draftCurve.noteId);
        if (!dn) return null;
        const bw = Math.max(12, (dn.end - dn.start) * pxPerSecond);
        const nx1 = timeToScreenX(dn.start);
        const lastX = draftCurve.nodes.length > 0 ? nx1 + draftCurve.nodes[draftCurve.nodes.length - 1].t * bw : timeToScreenX(dn.end);
        let minY = midiToScreenY(dn.targetMidi);
        for (const nd of draftCurve.nodes) {
          minY = Math.min(minY, midiToScreenY(dn.targetMidi + nd.offset));
        }
        const rightX = clamp(lastX - 14, KEYBOARD_WIDTH + 8, viewport.width - 78);
        const topY = clamp(minY - 40, RULER_HEIGHT + 8, viewport.height - 60);
        return (
          <div
            className="absolute z-30 flex items-center rounded-[3px] border border-[#23252c] bg-[#3a3c42]/95 shadow-xl overflow-hidden"
            style={{ left: rightX, top: topY }}
          >
            <button
              type="button"
              onClick={cancelDraftCurve}
              title="Hủy đường vẽ (Esc)"
              className="w-7 h-7 flex items-center justify-center text-[#f2f4f7] hover:bg-[#b91c1c] hover:text-white transition-colors"
            >
              <svg width="13" height="13" viewBox="0 0 14 14" stroke="currentColor" strokeWidth="2" strokeLinecap="round">
                <line x1="3" y1="3" x2="11" y2="11" />
                <line x1="11" y1="3" x2="3" y2="11" />
              </svg>
            </button>
            <button
              type="button"
              onClick={commitDraftCurve}
              title="Xác nhận đường vẽ (Enter)"
              className="w-7 h-7 flex items-center justify-center border-l border-[#23252c] text-[#f2f4f7] hover:bg-[#1f9d55] hover:text-white transition-colors"
            >
              <svg width="13" height="13" viewBox="0 0 14 14" fill="none" stroke="currentColor" strokeWidth="2.1" strokeLinecap="round" strokeLinejoin="round">
                <polyline points="2.5,7.5 5.6,10.6 11.5,3.5" />
              </svg>
            </button>
          </div>
        );
      })()}

      {dragLabel && (
        <div
          className="pointer-events-none absolute z-20 rounded border border-[#3a3f4b] bg-[#1a1c21]/95 px-2 py-0.5 font-mono text-[11px] font-medium text-[#f5f7fa] tabular-nums shadow-lg"
          style={{ left: Math.min(viewport.width - 130, dragLabel.x), top: Math.max(8, dragLabel.y) }}
        >
          {dragLabel.text}
        </div>
      )}

      {notes.length === 0 && (
        <div className="pointer-events-none absolute inset-0 flex flex-col items-center justify-center pl-32 text-center">
          <p className={`text-sm font-medium ${isClassic ? 'text-[#4a505d]' : 'text-[#9aa1b0]'}`}>
            Chưa có nốt nào được nhận diện
          </p>
          <p className={`mt-1 text-xs ${isClassic ? 'text-[#737a87]' : 'text-[#697080]'}`}>
            Nhập file WAV/MP3 từ máy tính, thu trực tiếp qua micro, hoặc tải bản thu mẫu.
          </p>
        </div>
      )}
    </div>
  );
};
