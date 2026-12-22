import React, { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import { generateDemoVocalBuffer, getDemoMetadata } from './audio/demoSynth';
import {
  analyzeAudioBuffer,
  extractMonoChannel,
  recomputeNoteSlice,
} from './audio/pitchDetector';
import {
  bakeVibratoToCurveNodes,
  encodeAudioBufferToWav,
  playReferenceTone,
  renderEditedAudioBuffer,
  startSustainedReferenceTone,
  SustainedToneHandle,
} from './audio/renderer';
import { FloatingToolPalette } from './components/FloatingToolPalette';
import { MelodyneMenuBar } from './components/MelodyneMenuBar';
import { PitchCanvas } from './components/PitchCanvas';
import { PWAInstallButton } from './components/PWAInstallButton';
import { MelodyneToolbar } from './components/TopBar';
import { AppearanceModal } from './components/AppearanceModal';
import { VstExportModal } from './components/VstExportModal';
import {
  AlgorithmMode,
  CanvasTheme,
  DemoStyle,
  HistorySnapshot,
  PitchNote,
  ScaleType,
  TimeGrid,
  ToolMode,
  VibratoParams,
} from './types/pitch';
import {
  DEFAULT_TOOL_SHORTCUTS,
  loadToolShortcuts,
  saveToolShortcuts,
  TOOL_SHORTCUT_META,
  ToolShortcutMap,
} from './types/shortcuts';
import {
  AppearancePreset,
  AppearanceSettings,
  DEFAULT_APPEARANCE,
} from './utils/appearance';
import {
  clamp,
  detectKeyAndScale,
  getGridStepSeconds,
  isMidiInScale,
  MIDI_MAX,
  MIDI_MIN,
  NOTE_NAMES,
  SCALE_DEFINITIONS,
  snapMidiToScale,
} from './utils/musicTheory';

const PREFS_STORAGE_KEY = 'toneblob_studio_prefs_v1';

interface SavedPrefs {
  bpm: number;
  keyRoot: number;
  scaleType: ScaleType;
  snapToScale: boolean;
  timeGrid: TimeGrid;
  pxPerSecond: number;
  pxPerSemitone: number;
  canvasTheme: CanvasTheme;
  appearance: AppearanceSettings;
  noteAuditionEnabled: boolean;
  showOriginalNotes: boolean;
  tool: ToolMode;
  showTrackList: boolean;
}

function loadPrefs(): Partial<SavedPrefs> {
  try {
    const raw = localStorage.getItem(PREFS_STORAGE_KEY);
    if (!raw) return {};
    return JSON.parse(raw) as Partial<SavedPrefs>;
  } catch {
    return {};
  }
}

export default function App() {
  const initialPrefs = useMemo(() => loadPrefs(), []);

  // Audio & DSP State
  const audioCtxRef = useRef<AudioContext | null>(null);
  const sourceBufferRef = useRef<AudioBuffer | null>(null);
  const sourceMonoRef = useRef<Float32Array | null>(null);
  const renderedBufferRef = useRef<AudioBuffer | null>(null);
  const renderedDirtyRef = useRef<boolean>(true);
  const playbackSourceRef = useRef<AudioBufferSourceNode | null>(null);
  const playbackStartCtxTimeRef = useRef<number>(0);
  const playbackOffsetSecRef = useRef<number>(0);
  const rafRef = useRef<number | null>(null);
  const mediaRecorderRef = useRef<MediaRecorder | null>(null);
  const recordedChunksRef = useRef<Blob[]>([]);
  const fileInputRef = useRef<HTMLInputElement | null>(null);

  const [trackName, setTrackName] = useState('Pop Lead (Mẫu offline)');
  const [trackLoadSeq, setTrackLoadSeq] = useState(0);
  const [duration, setDuration] = useState(5.2);
  const [globalPeaks, setGlobalPeaks] = useState<number[]>([]);
  const [notes, setNotes] = useState<PitchNote[]>([]);
  const [selectedIds, setSelectedIds] = useState<Set<string>>(new Set());

  // Undo / Redo History
  const [history, setHistory] = useState<HistorySnapshot[]>([]);
  const [historyIdx, setHistoryIdx] = useState<number>(-1);
  const historyIdxRef = useRef<number>(-1);

  // Editor Controls
  const [tool, setTool] = useState<ToolMode>(initialPrefs.tool ?? 'pitch');
  const [algorithm, setAlgorithm] = useState<AlgorithmMode>('melodic');
  const [canvasTheme, setCanvasTheme] = useState<CanvasTheme>(initialPrefs.canvasTheme ?? 'classic');
  const [contextPalette, setContextPalette] = useState<{ x: number; y: number } | null>(null);
  const [keyRoot, setKeyRoot] = useState<number>(initialPrefs.keyRoot ?? 0);
  const [scaleType, setScaleType] = useState<ScaleType>(initialPrefs.scaleType ?? 'major');
  const [snapToScale, setSnapToScale] = useState<boolean>(initialPrefs.snapToScale ?? true);
  const [bpm, setBpm] = useState<number>(initialPrefs.bpm ?? 112);
  const [timeGrid, setTimeGrid] = useState<TimeGrid>(initialPrefs.timeGrid ?? '1/8');
  const [pxPerSecond, setPxPerSecond] = useState<number>(initialPrefs.pxPerSecond ?? 210);
  const [pxPerSemitone, setPxPerSemitone] = useState<number>(initialPrefs.pxPerSemitone ?? 24);
  const [noteAuditionEnabled, setNoteAuditionEnabled] = useState<boolean>(
    initialPrefs.noteAuditionEnabled ?? true
  );
  const [showOriginalNotes, setShowOriginalNotes] = useState<boolean>(
    initialPrefs.showOriginalNotes ?? true
  );
  const [isSolo, setIsSolo] = useState<boolean>(false);
  const [toolShortcuts, setToolShortcuts] = useState<ToolShortcutMap>(() => loadToolShortcuts());
  const holdAuditionTimerRef = useRef<number | null>(null);
  const holdAuditionHandleRef = useRef<SustainedToneHandle | null>(null);

  const handleToolShortcutsChange = useCallback((next: ToolShortcutMap) => {
    setToolShortcuts(next);
    saveToolShortcuts(next);
  }, []);

  // Transport State
  const [playheadTime, setPlayheadTime] = useState<number>(0);
  const [isPlaying, setIsPlaying] = useState<boolean>(false);
  const [isLooping, setIsLooping] = useState<boolean>(false);
  const [isBypassed, setIsBypassed] = useState<boolean>(false);
  const [isRecording, setIsRecording] = useState<boolean>(false);
  const [isAnalyzing, setIsAnalyzing] = useState<boolean>(false);
  const [isExporting, setIsExporting] = useState<boolean>(false);
  const [isDraggingFile, setIsDraggingFile] = useState<boolean>(false);
  const [showTrackList, setShowTrackList] = useState<boolean>(initialPrefs.showTrackList ?? true);
  const [vstModalOpen, setVstModalOpen] = useState<boolean>(false);
  const [appearanceModalOpen, setAppearanceModalOpen] = useState<boolean>(false);
  const [appearance, setAppearance] = useState<AppearanceSettings>(() => ({
    ...DEFAULT_APPEARANCE,
    ...(initialPrefs.appearance ?? {}),
  }));
  const [notice, setNotice] = useState<string | null>(null);

  const showNotice = useCallback((msg: string) => {
    setNotice(msg);
    setTimeout(() => {
      setNotice((prev) => (prev === msg ? null : prev));
    }, 2800);
  }, []);

  const ensureAudioContext = useCallback(() => {
    if (!audioCtxRef.current) {
      const AC =
        window.AudioContext ||
        (window as unknown as { webkitAudioContext: typeof AudioContext }).webkitAudioContext;
      audioCtxRef.current = new AC();
    }
    if (audioCtxRef.current.state === 'suspended') {
      audioCtxRef.current.resume().catch(() => {});
    }
    return audioCtxRef.current;
  }, []);

  // Persist lightweight studio prefs offline
  useEffect(() => {
    try {
      const payload: SavedPrefs = {
        bpm,
        keyRoot,
        scaleType,
        snapToScale,
        timeGrid,
        pxPerSecond,
        pxPerSemitone,
        canvasTheme,
        appearance,
        noteAuditionEnabled,
        showOriginalNotes,
        tool,
        showTrackList,
      };
      localStorage.setItem(PREFS_STORAGE_KEY, JSON.stringify(payload));
    } catch {
      // Ignore storage quota errors
    }
  }, [
    appearance,
    bpm,
    canvasTheme,
    keyRoot,
    noteAuditionEnabled,
    pxPerSecond,
    pxPerSemitone,
    scaleType,
    showOriginalNotes,
    showTrackList,
    snapToScale,
    timeGrid,
    tool,
  ]);

  const cancelActiveRecording = useCallback(() => {
    const rec = mediaRecorderRef.current;
    if (rec && rec.state !== 'inactive') {
      rec.onstop = () => {
        rec.stream.getTracks().forEach((t) => t.stop());
      };
      try {
        rec.stop();
      } catch {
        rec.stream.getTracks().forEach((t) => t.stop());
      }
      mediaRecorderRef.current = null;
      setIsRecording(false);
    }
  }, []);

  const stopPlayback = useCallback(() => {
    if (rafRef.current !== null) {
      cancelAnimationFrame(rafRef.current);
      rafRef.current = null;
    }
    if (playbackSourceRef.current) {
      try {
        playbackSourceRef.current.onended = null;
        playbackSourceRef.current.stop();
        playbackSourceRef.current.disconnect();
      } catch {
        // Already stopped
      }
      playbackSourceRef.current = null;
    }
    setIsPlaying(false);
  }, []);

  const loadAudioBuffer = useCallback(
    (buffer: AudioBuffer, name: string, metaBpm?: number, metaKey?: number, metaScale?: ScaleType) => {
      stopPlayback();
      setIsAnalyzing(true);
      sourceBufferRef.current = buffer;
      sourceMonoRef.current = extractMonoChannel(buffer);
      renderedBufferRef.current = null;
      renderedDirtyRef.current = true;

      // Run YIN pitch analysis off the click paint frame so UI remains snappy
      setTimeout(() => {
        const result = analyzeAudioBuffer(buffer);
        setTrackName(name);
        setDuration(result.duration);
        setGlobalPeaks(result.peaks);
        setNotes(result.notes);
        setSelectedIds(new Set());
        setTrackLoadSeq((seq) => seq + 1);
        setHistory([
          {
            notes: result.notes.map((n) => ({
              ...n,
              customCurve: n.customCurve ? n.customCurve.map((p) => ({ ...p })) : undefined,
            })),
            label: 'Bản gốc',
          },
        ]);
        historyIdxRef.current = 0;
        setHistoryIdx(0);
        setPlayheadTime(0);
        if (metaBpm) setBpm(metaBpm);
        if (metaKey !== undefined) setKeyRoot(metaKey);
        if (metaScale) setScaleType(metaScale);
        if (metaKey === undefined && metaScale === undefined && result.notes.length > 0) {
          const detected = detectKeyAndScale(result.notes);
          setKeyRoot(detected.keyRoot);
          setScaleType(detected.scaleType);
          const scaleShort = SCALE_DEFINITIONS[detected.scaleType].label.split(' (')[0];
          setIsAnalyzing(false);
          showNotice(`Đã nhận diện ${result.notes.length} nốt · Tone ${NOTE_NAMES[detected.keyRoot]} ${scaleShort}`);
          return;
        }
        setIsAnalyzing(false);
        showNotice(`Đã nhận diện ${result.notes.length} nốt offline`);
      }, 20);
    },
    [showNotice, stopPlayback]
  );

  // Boot with realistic offline synthesized demo vocal take (analyzed via real YIN!)
  const bootedRef = useRef(false);
  useEffect(() => {
    if (bootedRef.current) return;
    bootedRef.current = true;
    const offlineCtx = new OfflineAudioContext(1, 44100 * 6, 44100);
    const demoBuf = generateDemoVocalBuffer(offlineCtx, 'pop');
    const meta = getDemoMetadata('pop');
    loadAudioBuffer(demoBuf, 'Pop Lead (Mẫu offline)', meta.bpm, meta.keyRoot, meta.scale);
  }, [loadAudioBuffer]);

  const handleLoadDemo = useCallback(
    (style: DemoStyle) => {
      cancelActiveRecording();
      const ctx = ensureAudioContext();
      const buf = generateDemoVocalBuffer(ctx, style);
      const meta = getDemoMetadata(style);
      const label =
        style === 'pop'
          ? 'Pop Lead (Mẫu offline)'
          : style === 'ballad'
            ? 'Ballad Phrase (Mẫu offline)'
            : 'R&B Run (Mẫu offline)';
      loadAudioBuffer(buf, label, meta.bpm, meta.keyRoot, meta.scale);
    },
    [cancelActiveRecording, ensureAudioContext, loadAudioBuffer]
  );

  const cloneNotesForHistory = (list: PitchNote[]): PitchNote[] =>
    list.map((n) => ({
      ...n,
      customCurve: n.customCurve ? n.customCurve.map((p) => ({ ...p })) : undefined,
    }));

  const handleNotesChange = useCallback(
    (nextNotes: PitchNote[], commitHistory = true, label = 'Chỉnh sửa nốt') => {
      setNotes(nextNotes);
      renderedDirtyRef.current = true;
      if (commitHistory) {
        const cloned = cloneNotesForHistory(nextNotes);
        const baseIdx = Math.max(-1, historyIdxRef.current);
        const nextIdx = Math.min(39, baseIdx + 1);
        historyIdxRef.current = nextIdx;
        setHistoryIdx(nextIdx);
        setHistory((prev) => {
          const sliced = prev.slice(0, Math.min(prev.length, baseIdx + 1));
          return [...sliced, { notes: cloned, label }].slice(-40);
        });
      }
    },
    []
  );

  const handleUndo = useCallback(() => {
    const curIdx = historyIdxRef.current;
    if (curIdx <= 0) return;
    const nextIdx = curIdx - 1;
    const snap = history[nextIdx];
    if (!snap) return;
    historyIdxRef.current = nextIdx;
    setHistoryIdx(nextIdx);
    setNotes(cloneNotesForHistory(snap.notes));
    renderedDirtyRef.current = true;
  }, [history]);

  const handleRedo = useCallback(() => {
    const curIdx = historyIdxRef.current;
    if (curIdx >= history.length - 1) return;
    const nextIdx = curIdx + 1;
    const snap = history[nextIdx];
    if (!snap) return;
    historyIdxRef.current = nextIdx;
    setHistoryIdx(nextIdx);
    setNotes(cloneNotesForHistory(snap.notes));
    renderedDirtyRef.current = true;
  }, [history]);

  const getPlaybackBuffer = useCallback(
    (ctx: AudioContext): AudioBuffer | null => {
      const src = sourceBufferRef.current;
      if (!src) return null;
      if (isBypassed) return src;
      if (renderedDirtyRef.current || !renderedBufferRef.current) {
        renderedBufferRef.current = renderEditedAudioBuffer(ctx, src, notes);
        renderedDirtyRef.current = false;
      }
      return renderedBufferRef.current;
    },
    [isBypassed, notes]
  );

  const startBufferPlayback = useCallback(
    (ctx: AudioContext, buf: AudioBuffer, offsetSec: number) => {
      stopPlayback();

      const safeOffset = clamp(offsetSec, 0, Math.max(0, buf.duration - 0.02));
      const srcNode = ctx.createBufferSource();
      srcNode.buffer = buf;
      srcNode.loop = isLooping;
      srcNode.connect(ctx.destination);

      playbackSourceRef.current = srcNode;
      playbackStartCtxTimeRef.current = ctx.currentTime;
      playbackOffsetSecRef.current = safeOffset;
      setIsPlaying(true);

      srcNode.onended = () => {
        if (playbackSourceRef.current === srcNode && !isLooping) {
          stopPlayback();
          setPlayheadTime(0);
        }
      };

      srcNode.start(0, safeOffset);

      const tick = () => {
        if (!playbackSourceRef.current || !audioCtxRef.current) return;
        const elapsed = audioCtxRef.current.currentTime - playbackStartCtxTimeRef.current;
        let current = playbackOffsetSecRef.current + elapsed;
        if (isLooping && buf.duration > 0) {
          current = current % buf.duration;
        }
        setPlayheadTime(Math.min(buf.duration, current));
        rafRef.current = requestAnimationFrame(tick);
      };
      rafRef.current = requestAnimationFrame(tick);
    },
    [isLooping, stopPlayback]
  );

  const startPlaybackFrom = useCallback(
    (offsetSec: number) => {
      const ctx = ensureAudioContext();
      const buf = getPlaybackBuffer(ctx);
      if (!buf) return;
      startBufferPlayback(ctx, buf, offsetSec);
    },
    [ensureAudioContext, getPlaybackBuffer, startBufferPlayback]
  );

  const handleTogglePlay = useCallback(() => {
    if (isPlaying) {
      stopPlayback();
    } else {
      startPlaybackFrom(playheadTime >= duration - 0.05 ? 0 : playheadTime);
    }
  }, [duration, isPlaying, playheadTime, startPlaybackFrom, stopPlayback]);

  // Seamlessly switch A/B bypass using the exact live audio clock position
  const handleSetBypass = useCallback(
    (next: boolean) => {
      if (next === isBypassed) return;
      setIsBypassed(next);
      if (isPlaying) {
        const ctx = ensureAudioContext();
        const src = sourceBufferRef.current;
        if (!src) return;
        let currentT = playbackOffsetSecRef.current + (ctx.currentTime - playbackStartCtxTimeRef.current);
        const buf = next ? src : renderEditedAudioBuffer(ctx, src, notes);
        if (!next) {
          renderedBufferRef.current = buf;
          renderedDirtyRef.current = false;
        }
        if (isLooping && buf.duration > 0) {
          currentT = ((currentT % buf.duration) + buf.duration) % buf.duration;
        }
        startBufferPlayback(ctx, buf, currentT);
      }
    },
    [ensureAudioContext, isBypassed, isLooping, isPlaying, notes, startBufferPlayback]
  );

  const handleSeek = useCallback(
    (time: number) => {
      setPlayheadTime(time);
      if (isPlaying) {
        startPlaybackFrom(time);
      }
    },
    [isPlaying, startPlaybackFrom]
  );

  const handleAuditionMidi = useCallback(
    (midi: number) => {
      if (!noteAuditionEnabled) return;
      const ctx = ensureAudioContext();
      playReferenceTone(ctx, midi, 0.24, 0.14);
    },
    [ensureAudioContext, noteAuditionEnabled]
  );

  const handleStopHoldAudition = useCallback(() => {
    if (holdAuditionTimerRef.current !== null) {
      window.clearTimeout(holdAuditionTimerRef.current);
      holdAuditionTimerRef.current = null;
    }
    if (holdAuditionHandleRef.current) {
      holdAuditionHandleRef.current.stop();
      holdAuditionHandleRef.current = null;
    }
  }, []);

  const handleStartHoldAudition = useCallback(
    (midi: number) => {
      handleStopHoldAudition();
      if (!noteAuditionEnabled) return;
      holdAuditionTimerRef.current = window.setTimeout(() => {
        holdAuditionTimerRef.current = null;
        const ctx = ensureAudioContext();
        holdAuditionHandleRef.current = startSustainedReferenceTone(ctx, midi, 0.15);
      }, 115);
    },
    [ensureAudioContext, handleStopHoldAudition, noteAuditionEnabled]
  );

  const handleUpdateHoldAudition = useCallback((midi: number) => {
    if (holdAuditionHandleRef.current) {
      holdAuditionHandleRef.current.setMidi(midi);
    }
  }, []);

  useEffect(() => {
    return () => {
      if (holdAuditionTimerRef.current !== null) {
        window.clearTimeout(holdAuditionTimerRef.current);
      }
      if (holdAuditionHandleRef.current) {
        holdAuditionHandleRef.current.stop();
      }
      stopPlayback();
      cancelActiveRecording();
    };
  }, [cancelActiveRecording, stopPlayback]);

  const handleAutoDetectKey = useCallback(() => {
    if (notes.length === 0) return;
    const detected = detectKeyAndScale(notes);
    setKeyRoot(detected.keyRoot);
    setScaleType(detected.scaleType);
    const scaleShort = SCALE_DEFINITIONS[detected.scaleType].label.split(' (')[0];
    showNotice(`Tự nhận diện Tone: ${NOTE_NAMES[detected.keyRoot]} ${scaleShort}`);
  }, [notes, showNotice]);

  // Import local audio file offline
  const handleImportFile = useCallback(
    async (file: File) => {
      try {
        cancelActiveRecording();
        setIsAnalyzing(true);
        const ctx = ensureAudioContext();
        const arrayBuf = await file.arrayBuffer();
        const decoded = await ctx.decodeAudioData(arrayBuf);
        loadAudioBuffer(decoded, file.name);
      } catch {
        setIsAnalyzing(false);
        showNotice('Không đọc được file âm thanh này. Hãy thử WAV/MP3/OGG.');
      }
    },
    [cancelActiveRecording, ensureAudioContext, loadAudioBuffer, showNotice]
  );

  // Microphone recording offline
  const handleToggleRecord = useCallback(async () => {
    if (isRecording && mediaRecorderRef.current) {
      mediaRecorderRef.current.stop();
      setIsRecording(false);
      return;
    }

    if (!navigator.mediaDevices || !navigator.mediaDevices.getUserMedia) {
      showNotice('Trình duyệt không hỗ trợ thu âm micro.');
      return;
    }

    try {
      stopPlayback();
      const stream = await navigator.mediaDevices.getUserMedia({ audio: true });
      const recorder = new MediaRecorder(stream);
      recordedChunksRef.current = [];
      mediaRecorderRef.current = recorder;

      recorder.ondataavailable = (ev) => {
        if (ev.data.size > 0) recordedChunksRef.current.push(ev.data);
      };

      recorder.onstop = async () => {
        stream.getTracks().forEach((t) => t.stop());
        const blob = new Blob(recordedChunksRef.current, { type: recorder.mimeType || 'audio/webm' });
        try {
          setIsAnalyzing(true);
          const ctx = ensureAudioContext();
          const decoded = await ctx.decodeAudioData(await blob.arrayBuffer());
          loadAudioBuffer(decoded, `Thu Mic ${new Date().toLocaleTimeString('vi-VN')}`);
        } catch {
          setIsAnalyzing(false);
          showNotice('Không thể giải mã bản thu micro.');
        }
      };

      recorder.start();
      setIsRecording(true);
      showNotice('Đang thu âm... bấm lại nút Thu Mic để hoàn tất');
    } catch {
      showNotice('Cần cấp quyền sử dụng micro để thu âm.');
    }
  }, [ensureAudioContext, isRecording, loadAudioBuffer, showNotice, stopPlayback]);

  // Split Note
  const handleSplitNote = useCallback(
    (noteId: string, timelineTime: number) => {
      const mono = sourceMonoRef.current;
      const srcBuf = sourceBufferRef.current;
      if (!mono || !srcBuf) return;

      const idx = notes.findIndex((n) => n.id === noteId);
      if (idx === -1) return;
      const target = notes[idx];
      if (target.end - target.start < 0.14) {
        showNotice('Nốt quá ngắn để cắt đôi.');
        return;
      }

      const ratio = clamp((timelineTime - target.start) / (target.end - target.start), 0.15, 0.85);
      const splitOrig = target.origStart + (target.origEnd - target.origStart) * ratio;
      const [left, right] = recomputeNoteSlice(target, splitOrig, mono, srcBuf.sampleRate);

      const next = [...notes.slice(0, idx), left, right, ...notes.slice(idx + 1)];
      handleNotesChange(next, true, 'Cắt đôi nốt');
      setSelectedIds(new Set([left.id, right.id]));
    },
    [handleNotesChange, notes, showNotice]
  );

  // Merge two adjacent notes back together (used by Split tool on existing seam)
  const handleMergeNotes = useCallback(
    (leftId: string, rightId: string) => {
      const left = notes.find((n) => n.id === leftId);
      const right = notes.find((n) => n.id === rightId);
      if (!left || !right) return;
      const mergedStart = Math.min(left.start, right.start);
      const mergedEnd = Math.max(left.end, right.end);
      const mergedOrigStart = Math.min(left.origStart, right.origStart);
      const mergedOrigEnd = Math.max(left.origEnd, right.origEnd);
      const durL = Math.max(0.01, left.end - left.start);
      const durR = Math.max(0.01, right.end - right.start);
      const totalDur = durL + durR;
      const weightedMidi = (left.targetMidi * durL + right.targetMidi * durR) / totalDur;
      const weightedOrigMidi = (left.origMidi * durL + right.origMidi * durR) / totalDur;

      const peaks = [...left.waveformPeaks, ...right.waveformPeaks];
      const maxPeaks = 64;
      const resampledPeaks =
        peaks.length <= maxPeaks
          ? peaks
          : Array.from({ length: maxPeaks }, (_, i) => {
              const p = Math.min(peaks.length - 1, Math.floor((i * peaks.length) / maxPeaks));
              return peaks[p];
            });

      const mergedContour = [
        ...left.contour.map((p) => ({
          ...p,
          t: (p.t * durL) / totalDur,
          origDelta: p.origDelta + (left.origMidi - weightedOrigMidi),
        })),
        ...right.contour.map((p) => ({
          ...p,
          t: (durL + p.t * durR) / totalDur,
          origDelta: p.origDelta + (right.origMidi - weightedOrigMidi),
        })),
      ];

      let mergedCustomCurve: PitchNote['customCurve'] = undefined;
      if ((left.customCurve && left.customCurve.length >= 2) || (right.customCurve && right.customCurve.length >= 2)) {
        const combined: Array<{ t: number; offset: number }> = [];
        if (left.customCurve && left.customCurve.length >= 2) {
          for (const nd of left.customCurve) {
            combined.push({
              t: Number(clamp((nd.t * durL) / totalDur, 0, 1).toFixed(4)),
              offset: Number(clamp(nd.offset + (left.targetMidi - weightedMidi), -6, 6).toFixed(3)),
            });
          }
        }
        if (right.customCurve && right.customCurve.length >= 2) {
          for (const nd of right.customCurve) {
            combined.push({
              t: Number(clamp((durL + nd.t * durR) / totalDur, 0, 1).toFixed(4)),
              offset: Number(clamp(nd.offset + (right.targetMidi - weightedMidi), -6, 6).toFixed(3)),
            });
          }
        }
        combined.sort((a, b) => a.t - b.t);
        if (combined.length >= 2) mergedCustomCurve = combined;
      }

      const merged: PitchNote = {
        ...left,
        start: mergedStart,
        end: mergedEnd,
        origStart: mergedOrigStart,
        origEnd: mergedOrigEnd,
        targetMidi: weightedMidi,
        origMidi: weightedOrigMidi,
        waveformPeaks: resampledPeaks,
        contour: mergedContour,
        isSibilant: left.isSibilant && right.isSibilant,
        customCurve: mergedCustomCurve,
      };

      const next = notes
        .filter((n) => n.id !== leftId && n.id !== rightId)
        .concat(merged)
        .sort((a, b) => a.start - b.start);

      handleNotesChange(next, true, 'Gộp 2 nốt');
      setSelectedIds(new Set([merged.id]));
      showNotice('Đã gộp 2 nốt liền kề');
    },
    [handleNotesChange, notes, showNotice]
  );

  // Macro: Correct Pitch (Melodyne signature!)
  const handleApplyPitchMacro = useCallback(
    (centerPct: number, driftPct: number, snap: boolean) => {
      const targetAll = selectedIds.size === 0;
      const updated = notes.map((n) => {
        if (!targetAll && !selectedIds.has(n.id)) return n;
        const ideal = snap
          ? snapMidiToScale(n.origMidi, keyRoot, scaleType)
          : Math.round(n.origMidi);
        const amount = centerPct / 100;
        const nextMidi = n.origMidi + (ideal - n.origMidi) * amount;
        const nextDrift = Math.max(0, Math.round(100 - driftPct));
        return {
          ...n,
          targetMidi: nextMidi,
          driftPct: nextDrift,
        };
      });
      handleNotesChange(updated, true, 'Correct Pitch Macro');
      showNotice(`Đã căn cao độ (${centerPct}%)`);
    },
    [handleNotesChange, keyRoot, notes, scaleType, selectedIds, showNotice]
  );

  // Macro: Quantize Time
  const handleApplyTimeMacro = useCallback(
    (quantizePct: number) => {
      const targetAll = selectedIds.size === 0;
      const step = getGridStepSeconds(bpm, timeGrid);
      const amt = quantizePct / 100;
      const updated = notes.map((n) => {
        if (!targetAll && !selectedIds.has(n.id)) return n;
        const nearest = Math.round(n.origStart / step) * step;
        const len = n.end - n.start;
        const nextStart = Math.max(0, n.origStart + (nearest - n.origStart) * amt);
        return { ...n, start: nextStart, end: nextStart + len };
      });
      handleNotesChange(updated, true, 'Quantize Time Macro');
      showNotice(`Đã căn nhịp ${timeGrid} (${quantizePct}%)`);
    },
    [bpm, handleNotesChange, notes, selectedIds, showNotice, timeGrid]
  );

  // Macro: Melodyne 5 Leveling Macro (independent boost for softer notes & cut for louder notes + sibilant attenuation)
  const handleApplyLevelingMacro = useCallback(
    (softBoostPct: number, loudCutPct: number, sibilantDb: number) => {
      const targetAll = selectedIds.size === 0;
      const targets = notes.filter((n) => (targetAll || selectedIds.has(n.id)) && !n.isSibilant);
      const getNoteRms = (n: PitchNote) => {
        if (n.waveformPeaks.length === 0) return 0.5;
        const sumSq = n.waveformPeaks.reduce((acc, v) => acc + v * v, 0);
        return Math.sqrt(sumSq / n.waveformPeaks.length);
      };

      const avgAmp =
        targets.length > 0
          ? targets.reduce((acc, n) => acc + getNoteRms(n), 0) / targets.length
          : 0.5;

      let boosted = 0;
      let lowered = 0;
      const updated = notes.map((n) => {
        if (!targetAll && !selectedIds.has(n.id)) return n;
        if (n.isSibilant) {
          return { ...n, gainDb: clamp(Math.round(sibilantDb * 10) / 10, -18, 12) };
        }
        const rms = getNoteRms(n);
        if (rms <= 0.01 || avgAmp <= 0.01) return n;
        const dbDiff = 20 * Math.log10(avgAmp / rms); // >0 means note is quieter than average; <0 means note is louder
        let nextGain = 0;
        if (dbDiff > 0) {
          // Soft note -> raise toward target by softBoostPct
          nextGain = dbDiff * (softBoostPct / 100);
          if (softBoostPct > 0 && nextGain > 0.15) boosted++;
        } else {
          // Loud note -> lower toward target by loudCutPct
          nextGain = dbDiff * (loudCutPct / 100);
          if (loudCutPct > 0 && nextGain < -0.15) lowered++;
        }
        return { ...n, gainDb: clamp(Math.round(nextGain * 10) / 10, -14, 12) };
      });
      handleNotesChange(updated, true, 'Leveling Macro (Nâng nhỏ / Hạ lớn)');
      showNotice(`Cân đều: nâng ${boosted} nốt nhỏ (${softBoostPct}%) · hạ ${lowered} nốt lớn (${loudCutPct}%)`);
    },
    [handleNotesChange, notes, selectedIds, showNotice]
  );

  // Apply synthesized tail vibrato to selected notes (or all notes if none selected)
  const handleApplyVibrato = useCallback(
    (params: VibratoParams) => {
      const targetAll = selectedIds.size === 0;
      const updated = notes.map((n) => {
        if (!targetAll && !selectedIds.has(n.id)) return n;
        if (n.isSibilant) return n;
        return {
          ...n,
          vibrato: { ...params },
          // Clear customCurve override so the newly applied tail vibrato is heard immediately
          customCurve: undefined,
        };
      });
      handleNotesChange(
        updated,
        true,
        params.enabled && params.depthCents > 0 ? 'Chỉnh rung cuối chữ (Vibrato)' : 'Tắt rung cuối chữ'
      );
      showNotice(
        params.enabled && params.depthCents > 0
          ? `Đã áp dụng vibrato (${params.depthCents}¢ · bắt đầu ${params.onsetPct}% · ${params.rateHz.toFixed(1)}Hz)`
          : 'Đã tắt vibrato cuối chữ'
      );
    },
    [handleNotesChange, notes, selectedIds, showNotice]
  );

  // Convert synthesized tail vibrato directly into draggable Vovious white circle nodes!
  const handleBakeVibratoToDraw = useCallback(
    (params: VibratoParams) => {
      const targetAll = selectedIds.size === 0;
      let bakedCount = 0;
      const updated = notes.map((n) => {
        if (!targetAll && !selectedIds.has(n.id)) return n;
        if (n.isSibilant) return n;
        const nodes = bakeVibratoToCurveNodes(n, params);
        bakedCount++;
        return {
          ...n,
          vibrato: { ...params, enabled: true },
          customCurve: nodes,
        };
      });
      handleNotesChange(updated, true, 'Chuyển vibrato sang đường vẽ Vovious');
      setTool('draw');
      showNotice(`Đã tạo đường vẽ Vovious cho ${bakedCount} nốt — kéo các chấm tròn trắng để chỉnh`);
    },
    [handleNotesChange, notes, selectedIds, showNotice]
  );

  const handleResetUiSettings = useCallback(() => {
    setCanvasTheme('classic');
    setAppearance({ ...DEFAULT_APPEARANCE });
    setSnapToScale(true);
    setNoteAuditionEnabled(true);
    setShowOriginalNotes(true);
    setShowTrackList(true);
    setPxPerSecond(210);
    setPxPerSemitone(24);
    handleToolShortcutsChange({ ...DEFAULT_TOOL_SHORTCUTS });
    showNotice('Đã đặt lại cài đặt giao diện mặc định');
  }, [handleToolShortcutsChange, showNotice]);

  const handleApplyAppearancePreset = useCallback(
    (preset: AppearancePreset) => {
      setCanvasTheme(preset.theme);
      setAppearance({
        presetId: preset.id,
        ...preset.settings,
      });
    },
    []
  );

  const handleInvertSelection = useCallback(() => {
    setSelectedIds((prev) => new Set(notes.filter((n) => !prev.has(n.id)).map((n) => n.id)));
  }, [notes]);

  const handleSelectOutOfScale = useCallback(() => {
    if (scaleType === 'chromatic') return;
    const ids = notes
      .filter((n) => !n.isSibilant && !isMidiInScale(n.targetMidi, keyRoot, scaleType))
      .map((n) => n.id);
    setSelectedIds(new Set(ids));
    showNotice(`Đã chọn ${ids.length} nốt lệch thang âm`);
  }, [keyRoot, notes, scaleType, showNotice]);

  const handleSelectUnedited = useCallback(() => {
    const ids = notes
      .filter((n) => {
        const edited =
          Math.abs(n.targetMidi - n.origMidi) > 0.05 ||
          Math.abs(n.driftPct - 100) > 0.5 ||
          Math.abs(n.modulationPct - 100) > 0.5 ||
          Math.abs(n.formantShift) > 0.05 ||
          Math.abs(n.gainDb) > 0.05 ||
          Boolean(n.customCurve && n.customCurve.length > 0);
        return !edited;
      })
      .map((n) => n.id);
    setSelectedIds(new Set(ids));
    showNotice(`Đã chọn ${ids.length} nốt chưa chỉnh`);
  }, [notes, showNotice]);

  const handleSnapSelectionToScale = useCallback(() => {
    const targetAll = selectedIds.size === 0;
    const updated = notes.map((n) => {
      if ((!targetAll && !selectedIds.has(n.id)) || n.isSibilant) return n;
      const nextMidi = snapToScale
        ? snapMidiToScale(n.origMidi, keyRoot, scaleType)
        : Math.round(n.origMidi);
      return { ...n, targetMidi: clamp(nextMidi, MIDI_MIN, MIDI_MAX) };
    });
    handleNotesChange(updated, true, 'Căn vào thang âm / nửa cung');
    showNotice(snapToScale ? 'Đã căn nốt vào thang âm' : 'Đã căn nốt về nửa cung gần nhất');
  }, [handleNotesChange, keyRoot, notes, scaleType, selectedIds, showNotice, snapToScale]);

  const handleTransposeNotes = useCallback(
    (semitones: number) => {
      const targetAll = selectedIds.size === 0;
      const updated = notes.map((n) => {
        if ((!targetAll && !selectedIds.has(n.id)) || n.isSibilant) return n;
        return { ...n, targetMidi: clamp(n.targetMidi + semitones, MIDI_MIN, MIDI_MAX) };
      });
      handleNotesChange(updated, true, `Dịch cao độ ${semitones > 0 ? `+${semitones}` : semitones} st`);
      showNotice(`Đã dịch cao độ ${semitones > 0 ? `+${semitones}` : semitones} nửa cung`);
    },
    [handleNotesChange, notes, selectedIds, showNotice]
  );

  const handleFlattenDriftAndVibrato = useCallback(() => {
    const targetAll = selectedIds.size === 0;
    const updated = notes.map((n) =>
      targetAll || selectedIds.has(n.id) ? { ...n, driftPct: 0, modulationPct: 0 } : n
    );
    handleNotesChange(updated, true, 'Làm phẳng Drift & Vibrato (0%)');
    showNotice('Đã làm phẳng Drift & Vibrato về 0%');
  }, [handleNotesChange, notes, selectedIds, showNotice]);

  const handleRestoreNaturalDriftAndVibrato = useCallback(() => {
    const targetAll = selectedIds.size === 0;
    const updated = notes.map((n) =>
      targetAll || selectedIds.has(n.id) ? { ...n, driftPct: 100, modulationPct: 100 } : n
    );
    handleNotesChange(updated, true, 'Khôi phục Drift & Vibrato (100%)');
    showNotice('Đã khôi phục Drift & Vibrato gốc (100%)');
  }, [handleNotesChange, notes, selectedIds, showNotice]);

  const handleSplitAtPlayhead = useCallback(() => {
    const target = notes.find(
      (n) => playheadTime > n.start + 0.04 && playheadTime < n.end - 0.04
    );
    if (!target) {
      showNotice('Hãy đặt kim phát (Playhead) vào giữa nốt cần cắt.');
      return;
    }
    handleSplitNote(target.id, playheadTime);
  }, [handleSplitNote, notes, playheadTime, showNotice]);

  const handleMergeSelectedAdjacent = useCallback(() => {
    if (selectedIds.size < 2) return;
    const ordered = [...notes].sort((a, b) => a.start - b.start);
    const working = [...ordered];
    const nextSelected = new Set<string>();
    let mergedPairs = 0;

    for (let i = working.length - 2; i >= 0; i--) {
      const left = working[i];
      const right = working[i + 1];
      if (!selectedIds.has(left.id) || !selectedIds.has(right.id)) continue;
      if (right.start - left.end > 0.14) continue;

      const durL = Math.max(0.01, left.end - left.start);
      const durR = Math.max(0.01, right.end - right.start);
      const totalDur = durL + durR;
      const weightedMidi = (left.targetMidi * durL + right.targetMidi * durR) / totalDur;
      const weightedOrigMidi = (left.origMidi * durL + right.origMidi * durR) / totalDur;
      const peaks = [...left.waveformPeaks, ...right.waveformPeaks];
      const resampledPeaks =
        peaks.length <= 64
          ? peaks
          : Array.from({ length: 64 }, (_, k) => peaks[Math.min(peaks.length - 1, Math.floor((k * peaks.length) / 64))]);
      const mergedContour = [
        ...left.contour.map((p) => ({
          ...p,
          t: (p.t * durL) / totalDur,
          origDelta: p.origDelta + (left.origMidi - weightedOrigMidi),
        })),
        ...right.contour.map((p) => ({
          ...p,
          t: (durL + p.t * durR) / totalDur,
          origDelta: p.origDelta + (right.origMidi - weightedOrigMidi),
        })),
      ];
      let mergedCustomCurve: PitchNote['customCurve'] = undefined;
      if ((left.customCurve && left.customCurve.length >= 2) || (right.customCurve && right.customCurve.length >= 2)) {
        const combined: Array<{ t: number; offset: number }> = [];
        for (const nd of left.customCurve ?? []) {
          combined.push({
            t: Number(clamp((nd.t * durL) / totalDur, 0, 1).toFixed(4)),
            offset: Number(clamp(nd.offset + (left.targetMidi - weightedMidi), -6, 6).toFixed(3)),
          });
        }
        for (const nd of right.customCurve ?? []) {
          combined.push({
            t: Number(clamp((durL + nd.t * durR) / totalDur, 0, 1).toFixed(4)),
            offset: Number(clamp(nd.offset + (right.targetMidi - weightedMidi), -6, 6).toFixed(3)),
          });
        }
        combined.sort((a, b) => a.t - b.t);
        if (combined.length >= 2) mergedCustomCurve = combined;
      }

      const merged: PitchNote = {
        ...left,
        start: Math.min(left.start, right.start),
        end: Math.max(left.end, right.end),
        origStart: Math.min(left.origStart, right.origStart),
        origEnd: Math.max(left.origEnd, right.origEnd),
        targetMidi: weightedMidi,
        origMidi: weightedOrigMidi,
        waveformPeaks: resampledPeaks,
        contour: mergedContour,
        isSibilant: left.isSibilant && right.isSibilant,
        customCurve: mergedCustomCurve,
      };
      working.splice(i, 2, merged);
      nextSelected.delete(right.id);
      nextSelected.add(merged.id);
      mergedPairs++;
    }

    if (mergedPairs === 0) {
      showNotice('Không có cặp nốt liền kề nào đủ gần để gộp.');
      return;
    }
    handleNotesChange(working, true, `Gộp ${mergedPairs} cặp nốt liền kề`);
    setSelectedIds(nextSelected);
    showNotice(`Đã gộp ${mergedPairs} cặp nốt liền kề`);
  }, [handleNotesChange, notes, selectedIds, showNotice]);

  const handleResetPitchOnly = useCallback(() => {
    const targetAll = selectedIds.size === 0;
    const updated = notes.map((n) =>
      targetAll || selectedIds.has(n.id) ? { ...n, targetMidi: n.origMidi } : n
    );
    handleNotesChange(updated, true, 'Đặt lại cao độ (Pitch)');
    showNotice('Đã đặt lại cao độ về gốc');
  }, [handleNotesChange, notes, selectedIds, showNotice]);

  const handleResetFormantAndLevel = useCallback(() => {
    const targetAll = selectedIds.size === 0;
    const updated = notes.map((n) =>
      targetAll || selectedIds.has(n.id)
        ? { ...n, formantShift: 0, gainDb: 0, attackPct: 100 }
        : n
    );
    handleNotesChange(updated, true, 'Đặt lại Formant & Âm lượng');
    showNotice('Đã đặt lại Formant & Âm lượng về gốc');
  }, [handleNotesChange, notes, selectedIds, showNotice]);

  const handleResetTimingOnly = useCallback(() => {
    const targetAll = selectedIds.size === 0;
    const updated = notes.map((n) =>
      targetAll || selectedIds.has(n.id)
        ? { ...n, start: n.origStart, end: n.origEnd, transitionMs: 22 }
        : n
    );
    handleNotesChange(updated, true, 'Đặt lại thời gian (Timing)');
    showNotice('Đã đặt lại thời gian về gốc');
  }, [handleNotesChange, notes, selectedIds, showNotice]);

  const handleResetExpressionOnly = useCallback(() => {
    const targetAll = selectedIds.size === 0;
    const updated = notes.map((n) =>
      targetAll || selectedIds.has(n.id)
        ? { ...n, driftPct: 100, modulationPct: 100, vibrato: undefined, customCurve: undefined }
        : n
    );
    handleNotesChange(updated, true, 'Đặt lại Drift / Vibrato / Curve');
    showNotice('Đã đặt lại Drift, Vibrato và đường vẽ');
  }, [handleNotesChange, notes, selectedIds, showNotice]);

  const handleResetAll = useCallback(() => {
    const updated = notes.map((n) => ({
      ...n,
      targetMidi: n.origMidi,
      start: n.origStart,
      end: n.origEnd,
      modulationPct: 100,
      driftPct: 100,
      formantShift: 0,
      gainDb: 0,
      attackPct: 100,
      transitionMs: 22,
      vibrato: undefined,
      customCurve: undefined,
    }));
    handleNotesChange(updated, true, 'Khôi phục toàn bộ nốt gốc');
    showNotice('Đã khôi phục tất cả nốt về bản gốc');
  }, [handleNotesChange, notes, showNotice]);

  const handleDeleteSelected = useCallback(() => {
    if (selectedIds.size === 0) return;
    const updated = notes.filter((n) => !selectedIds.has(n.id));
    setSelectedIds(new Set());
    handleNotesChange(updated, true, 'Xóa nốt');
  }, [handleNotesChange, notes, selectedIds]);

  // Export tuned 24-bit WAV offline
  const handleExportWav = useCallback(() => {
    const src = sourceBufferRef.current;
    if (!src) return;
    setIsExporting(true);
    setTimeout(() => {
      try {
        const ctx = ensureAudioContext();
        const buf = renderEditedAudioBuffer(ctx, src, notes);
        renderedBufferRef.current = buf;
        renderedDirtyRef.current = false;
        const wavBlob = encodeAudioBufferToWav(buf, 24);
        const url = URL.createObjectURL(wavBlob);
        const a = document.createElement('a');
        const cleanBase = trackName.replace(/\.[^.]+$/, '').replace(/[^a-zA-Z0-9_-]/g, '_');
        a.href = url;
        a.download = `${cleanBase || 'vocal'}_tuned_24bit.wav`;
        document.body.appendChild(a);
        a.click();
        document.body.removeChild(a);
        setTimeout(() => URL.revokeObjectURL(url), 1000);
        showNotice('Đã xuất file WAV 24-bit offline!');
      } finally {
        setIsExporting(false);
      }
    }, 20);
  }, [ensureAudioContext, notes, showNotice, trackName]);

  // Keyboard shortcuts
  useEffect(() => {
    const onKeyDown = (e: KeyboardEvent) => {
      const target = e.target as HTMLElement | null;
      if (target && (target.tagName === 'INPUT' || target.tagName === 'TEXTAREA' || target.tagName === 'SELECT')) {
        return;
      }

      if (e.code === 'Space') {
        e.preventDefault();
        handleTogglePlay();
      } else if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === 'z' && !e.shiftKey) {
        e.preventDefault();
        handleUndo();
      } else if ((e.metaKey || e.ctrlKey) && (e.key.toLowerCase() === 'y' || (e.shiftKey && e.key.toLowerCase() === 'z'))) {
        e.preventDefault();
        handleRedo();
      } else if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === 'a') {
        e.preventDefault();
        setSelectedIds(new Set(notes.map((n) => n.id)));
      } else if (e.key === 'Delete' || e.key === 'Backspace') {
        if (selectedIds.size > 0) {
          e.preventDefault();
          handleDeleteSelected();
        }
      } else if (!e.ctrlKey && !e.metaKey && !e.altKey) {
        const k = e.key.toLowerCase();
        for (const item of TOOL_SHORTCUT_META) {
          if (toolShortcuts[item.id] === k) {
            setTool(item.id);
            break;
          }
        }
      }
    };

    window.addEventListener('keydown', onKeyDown);
    return () => window.removeEventListener('keydown', onKeyDown);
  }, [handleDeleteSelected, handleRedo, handleTogglePlay, handleUndo, notes, selectedIds.size, toolShortcuts]);

  // Drag & Drop audio file support
  const handleDragOver = (e: React.DragEvent) => {
    e.preventDefault();
    if (!isDraggingFile) setIsDraggingFile(true);
  };
  const handleDragLeave = (e: React.DragEvent) => {
    if (e.currentTarget === e.target) setIsDraggingFile(false);
  };
  const handleDrop = (e: React.DragEvent) => {
    e.preventDefault();
    setIsDraggingFile(false);
    const file = e.dataTransfer.files?.[0];
    if (file && (file.type.startsWith('audio/') || /\.(wav|mp3|ogg|flac|m4a|aac|webm)$/i.test(file.name))) {
      handleImportFile(file);
    }
  };

  const selectedNotes = useMemo(
    () => notes.filter((n) => selectedIds.has(n.id)),
    [notes, selectedIds]
  );

  const isClassic = canvasTheme === 'classic';
  const triggerImportAudio = useCallback(() => {
    fileInputRef.current?.click();
  }, []);

  return (
    <div
      className={`h-screen w-screen flex flex-col overflow-hidden relative ${
        isClassic ? 'bg-[#d0d2d7] text-[#1c1f24]' : 'bg-[#131417] text-[#e6e8ec]'
      }`}
      onDragOver={handleDragOver}
      onDragLeave={handleDragLeave}
      onDrop={handleDrop}
    >
      <input
        ref={fileInputRef}
        type="file"
        accept="audio/*"
        className="hidden"
        onChange={(e) => {
          const f = e.target.files?.[0];
          if (f) handleImportFile(f);
          e.target.value = '';
        }}
      />

      {/* Melodyne Studio Top Menu Strip */}
      <MelodyneMenuBar
        algorithm={algorithm}
        canvasTheme={canvasTheme}
        scaleType={scaleType}
        canUndo={historyIdx > 0}
        canRedo={historyIdx < history.length - 1}
        hasNotes={notes.length > 0}
        selectedCount={selectedIds.size}
        showTrackList={showTrackList}
        showOriginalNotes={showOriginalNotes}
        noteAuditionEnabled={noteAuditionEnabled}
        isSolo={isSolo}
        snapToScale={snapToScale}
        onImportAudio={triggerImportAudio}
        onToggleRecord={handleToggleRecord}
        onLoadDemo={handleLoadDemo}
        onToggleTrackList={() => setShowTrackList((v) => !v)}
        onToggleOriginalNotes={() => setShowOriginalNotes((v) => !v)}
        onToggleNoteAudition={() => setNoteAuditionEnabled((v) => !v)}
        onToggleSolo={() => setIsSolo((v) => !v)}
        onToggleSnapToScale={() => setSnapToScale((v) => !v)}
        onAutoDetectKey={handleAutoDetectKey}
        onResetUiSettings={handleResetUiSettings}
        onUndo={handleUndo}
        onRedo={handleRedo}
        onSelectAll={() => setSelectedIds(new Set(notes.map((n) => n.id)))}
        onSelectNone={() => setSelectedIds(new Set())}
        onInvertSelection={handleInvertSelection}
        onSelectOutOfScale={handleSelectOutOfScale}
        onSelectUnedited={handleSelectUnedited}
        onSnapToScale={handleSnapSelectionToScale}
        onTranspose={handleTransposeNotes}
        onFlattenDriftAndVibrato={handleFlattenDriftAndVibrato}
        onRestoreNaturalDriftAndVibrato={handleRestoreNaturalDriftAndVibrato}
        onSplitAtPlayhead={handleSplitAtPlayhead}
        onMergeSelectedAdjacent={handleMergeSelectedAdjacent}
        onResetPitchOnly={handleResetPitchOnly}
        onResetFormantAndLevel={handleResetFormantAndLevel}
        onResetTimingOnly={handleResetTimingOnly}
        onResetExpressionOnly={handleResetExpressionOnly}
        onResetAll={handleResetAll}
        onDeleteSelected={handleDeleteSelected}
        onAlgorithmChange={(algo) => {
          setAlgorithm(algo);
          showNotice(`Thuật toán: ${algo === 'melodic' ? 'Melodic (Vocal)' : algo === 'percussive' ? 'Percussive' : 'Universal'}`);
        }}
        onToggleTheme={() => setCanvasTheme((t) => (t === 'classic' ? 'dark' : 'classic'))}
        onOpenAppearance={() => setAppearanceModalOpen((v) => !v)}
        onExportWav={handleExportWav}
        onOpenVstExport={() => setVstModalOpen(true)}
        toolShortcuts={toolShortcuts}
      />

      {/* Melodyne Studio Aluminum-Silver Toolbar */}
      <MelodyneToolbar
        tool={tool}
        canvasTheme={canvasTheme}
        showTrackList={showTrackList}
        isPlaying={isPlaying}
        isRecording={isRecording}
        isLooping={isLooping}
        isSolo={isSolo}
        isBypassed={isBypassed}
        keyRoot={keyRoot}
        scaleType={scaleType}
        snapToScale={snapToScale}
        noteAuditionEnabled={noteAuditionEnabled}
        showOriginalNotes={showOriginalNotes}
        bpm={bpm}
        timeGrid={timeGrid}
        selectedNotes={selectedNotes}
        totalNotes={notes.length}
        isExporting={isExporting}
        installButton={<PWAInstallButton />}
        onToolChange={setTool}
        onToggleTrackList={() => setShowTrackList((v) => !v)}
        onTogglePlay={handleTogglePlay}
        onToggleLoop={() => setIsLooping((l) => !l)}
        onToggleSolo={() => setIsSolo((s) => !s)}
        onSetBypass={handleSetBypass}
        onToggleRecord={handleToggleRecord}
        onToggleNoteAudition={() => setNoteAuditionEnabled((v) => !v)}
        onToggleOriginalNotes={() => setShowOriginalNotes((v) => !v)}
        onImportAudio={triggerImportAudio}
        onKeyChange={setKeyRoot}
        onScaleChange={setScaleType}
        onAutoDetectKey={handleAutoDetectKey}
        onSnapToggle={() => setSnapToScale((s) => !s)}
        onBpmChange={setBpm}
        onGridChange={setTimeGrid}
        onApplyPitchMacro={handleApplyPitchMacro}
        onApplyTimeMacro={handleApplyTimeMacro}
        onApplyLevelingMacro={handleApplyLevelingMacro}
        onApplyVibrato={handleApplyVibrato}
        onBakeVibratoToDraw={handleBakeVibratoToDraw}
        onExportWav={handleExportWav}
        onOpenVstExport={() => setVstModalOpen(true)}
        toolShortcuts={toolShortcuts}
        onToolShortcutsChange={handleToolShortcutsChange}
      />

      {/* Main Editor Row: Matte Cool-Gray Track List Rail + Full-Width Pitch Canvas (no Quick Info panel!) */}
      <main className="flex-1 min-h-0 flex overflow-hidden">
        {showTrackList && (
          <aside
            className={`hidden sm:flex w-[164px] shrink-0 flex-col justify-between border-r select-none ${
              isClassic
                ? 'bg-[#c1c3c8] border-[#969aa3] text-[#1c1f24]'
                : 'bg-[#181a1f] border-[#2a2e37] text-[#cfd4de]'
            }`}
          >
            <div className="flex flex-col">
              {/* Active Track Row (exact look of "VOCAL 4" in Melodyne Studio screenshot!) */}
              <div
                className={`h-[32px] px-2 flex items-center justify-between gap-1 border-b ${
                  isClassic
                    ? 'bg-[#c9cbd0] border-[#a5a8b0]'
                    : 'bg-[#1f2229] border-[#2b2f39]'
                }`}
              >
                <span className="text-[11px] font-medium truncate tracking-tight" title={trackName}>
                  {trackName.replace(/\s*\(Mẫu offline\)/i, '').toUpperCase()}
                </span>
                <div className="flex items-center gap-1 shrink-0">
                  <button
                    onClick={() => handleSetBypass(true)}
                    title="Nghe bản gốc (Original Bypass)"
                    className={`w-[18px] h-[18px] flex items-center justify-center rounded-[2px] ${
                      isBypassed ? 'opacity-100' : 'opacity-45 hover:opacity-80'
                    }`}
                  >
                    <svg width="14" height="14" viewBox="0 0 18 18">
                      <ellipse cx="7" cy="11" rx="4" ry="2.2" fill="none" stroke={isClassic ? '#5f646f' : '#9aa1b0'} strokeWidth="1.3" />
                      <ellipse cx="11.5" cy="7" rx="3.4" ry="1.9" fill="none" stroke={isClassic ? '#5f646f' : '#9aa1b0'} strokeWidth="1.1" />
                    </svg>
                  </button>
                  <button
                    onClick={() => handleSetBypass(false)}
                    title="Chỉnh sửa nốt trực tiếp (Tuned)"
                    className={`w-[18px] h-[18px] flex items-center justify-center rounded-[2px] ${
                      !isBypassed ? 'opacity-100' : 'opacity-40 hover:opacity-80'
                    }`}
                  >
                    <svg width="14" height="14" viewBox="0 0 18 18">
                      <ellipse cx="7" cy="11" rx="4.2" ry="2.4" fill="#e67e32" stroke="#8f135c" strokeWidth="1.1" />
                      <ellipse cx="11.5" cy="7" rx="3.6" ry="2.0" fill="#ffd966" stroke="#8f135c" strokeWidth="0.95" />
                    </svg>
                  </button>
                </div>
              </div>
            </div>

            {/* Subtle bottom demo/audio quick switchers inside the rail */}
            <div
              className={`p-2 border-t text-[10.5px] space-y-1 ${
                isClassic ? 'border-[#a7aab2] bg-[#b9bbc0]' : 'border-[#252932] bg-[#15171c]'
              }`}
            >
              <button
                onClick={triggerImportAudio}
                className={`w-full text-left px-2 py-1 rounded-[2px] transition-colors ${
                  isClassic ? 'hover:bg-[#d2d4d9] text-[#22252b]' : 'hover:bg-[#23262e] text-[#cfd4de]'
                }`}
              >
                Mở file Audio...
              </button>
              <button
                onClick={handleToggleRecord}
                className={`w-full text-left px-2 py-1 rounded-[2px] transition-colors ${
                  isRecording
                    ? 'bg-[#b91c1c] text-white'
                    : isClassic
                      ? 'hover:bg-[#d2d4d9] text-[#22252b]'
                      : 'hover:bg-[#23262e] text-[#cfd4de]'
                }`}
              >
                {isRecording ? 'Dừng thu âm' : 'Thu âm Mic'}
              </button>
              <div className="pt-1 flex items-center gap-1">
                {(['pop', 'ballad', 'rnb'] as DemoStyle[]).map((style) => (
                  <button
                    key={style}
                    onClick={() => handleLoadDemo(style)}
                    className={`flex-1 py-0.5 text-[10px] rounded-[2px] border capitalize transition-colors ${
                      isClassic
                        ? 'border-[#9ca0a8] bg-[#cdcfd4] hover:bg-[#dfe1e5] text-[#22252b]'
                        : 'border-[#2d323d] bg-[#1e2128] hover:bg-[#2a2e38] text-[#b4bac6]'
                    }`}
                  >
                    {style}
                  </button>
                ))}
              </div>
            </div>
          </aside>
        )}

        <PitchCanvas
          trackKey={trackLoadSeq}
          notes={notes}
          duration={duration}
          globalPeaks={globalPeaks}
          selectedIds={selectedIds}
          tool={tool}
          canvasTheme={canvasTheme}
          appearance={appearance}
          keyRoot={keyRoot}
          scaleType={scaleType}
          snapToScale={snapToScale}
          bpm={bpm}
          timeGrid={timeGrid}
          pxPerSecond={pxPerSecond}
          pxPerSemitone={pxPerSemitone}
          playheadTime={playheadTime}
          isPlaying={isPlaying}
          isBypassed={isBypassed}
          showOriginalNotes={showOriginalNotes}
          loopRange={isLooping ? [0, duration] : null}
          onSelectNotes={setSelectedIds}
          onNotesChange={handleNotesChange}
          onSplitNote={handleSplitNote}
          onMergeNotes={handleMergeNotes}
          onSeek={handleSeek}
          onAuditionMidi={handleAuditionMidi}
          onStartHoldAudition={handleStartHoldAudition}
          onUpdateHoldAudition={handleUpdateHoldAudition}
          onStopHoldAudition={handleStopHoldAudition}
          onZoomChange={(ps, psm) => {
            setPxPerSecond(ps);
            setPxPerSemitone(psm);
          }}
          onOpenContextPalette={(x, y) => setContextPalette({ x, y })}
          onDoubleClickEmpty={(time) => {
            if (isPlaying) {
              stopPlayback();
            } else {
              setPlayheadTime(time);
              if (time < duration) {
                startPlaybackFrom(Math.max(0, time));
              }
            }
          }}
        />
      </main>

      {contextPalette && (
        <FloatingToolPalette
          x={contextPalette.x}
          y={contextPalette.y}
          activeTool={tool}
          onSelect={setTool}
          onClose={() => setContextPalette(null)}
        />
      )}

      {/* Drag & drop overlay */}
      {isDraggingFile && (
        <div className="pointer-events-none fixed inset-0 z-40 flex items-center justify-center bg-[#131417]/80 border-2 border-dashed border-[#e67e32]">
          <p className="font-display text-lg font-semibold text-white">
            Thả file WAV / MP3 / OGG để phân tích cao độ offline
          </p>
        </div>
      )}

      {/* Subtle transient processing indicator */}
      {isAnalyzing && (
        <div className="fixed bottom-4 left-20 z-30 rounded border border-[#323743] bg-[#1c1f26] px-3 py-1.5 text-xs text-[#e6e8ec] shadow-lg">
          Đang phân tích cao độ bằng YIN offline...
        </div>
      )}

      {/* Subtle toast notice */}
      {notice && !isAnalyzing && (
        <div className="pointer-events-none fixed bottom-4 left-20 z-30 rounded border border-[#323743] bg-[#1c1f26]/95 px-3 py-1.5 text-xs text-[#e6e8ec] shadow-lg">
          {notice}
        </div>
      )}

      <AppearanceModal
        open={appearanceModalOpen}
        canvasTheme={canvasTheme}
        appearance={appearance}
        onChange={setAppearance}
        onApplyPreset={handleApplyAppearancePreset}
        onToggleTheme={() => setCanvasTheme((t) => (t === 'classic' ? 'dark' : 'classic'))}
        onReset={() => {
          setCanvasTheme('classic');
          setAppearance({ ...DEFAULT_APPEARANCE });
        }}
        onClose={() => setAppearanceModalOpen(false)}
      />

      <VstExportModal open={vstModalOpen} onClose={() => setVstModalOpen(false)} />
    </div>
  );
}
