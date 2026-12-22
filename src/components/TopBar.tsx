import React, { useEffect, useRef, useState } from 'react';
import {
  Activity,
  Clock,
  Download,
  Eye,
  EyeOff,
  Keyboard,
  Mic,
  PanelLeft,
  Play,
  Repeat,
  Settings,
  SlidersHorizontal,
  Sparkles,
  Square,
  Upload,
  Volume2,
  VolumeX,
  Waves,
} from 'lucide-react';
import {
  DEFAULT_VIBRATO_PARAMS,
  evaluateTailVibratoOffset,
  VIBRATO_PRESETS,
} from '../audio/renderer';
import { CanvasTheme, PitchNote, ScaleType, TimeGrid, ToolMode, VibratoParams } from '../types/pitch';
import {
  DEFAULT_TOOL_SHORTCUTS,
  formatShortcutKey,
  TOOL_SHORTCUT_META,
  ToolShortcutMap,
} from '../types/shortcuts';
import {
  formatCents,
  getCentsDeviation,
  midiToNoteName,
  NOTE_NAMES,
  SCALE_DEFINITIONS,
} from '../utils/musicTheory';
import { MelodyneToolIcon } from './MelodyneToolIcons';

interface MelodyneToolbarProps {
  tool: ToolMode;
  canvasTheme: CanvasTheme;
  showTrackList: boolean;
  isPlaying: boolean;
  isRecording: boolean;
  isLooping: boolean;
  isSolo: boolean;
  isBypassed: boolean;
  noteAuditionEnabled: boolean;
  showOriginalNotes: boolean;
  keyRoot: number;
  scaleType: ScaleType;
  snapToScale: boolean;
  bpm: number;
  timeGrid: TimeGrid;
  selectedNotes: PitchNote[];
  totalNotes: number;
  isExporting: boolean;
  installButton?: React.ReactNode;
  onToolChange: (tool: ToolMode) => void;
  onToggleTrackList: () => void;
  onTogglePlay: () => void;
  onToggleLoop: () => void;
  onToggleSolo: () => void;
  onSetBypass: (bypassed: boolean) => void;
  onToggleNoteAudition: () => void;
  onToggleOriginalNotes: () => void;
  onToggleRecord: () => void;
  onImportAudio: () => void;
  onKeyChange: (root: number) => void;
  onScaleChange: (scale: ScaleType) => void;
  onAutoDetectKey: () => void;
  onSnapToggle: () => void;
  onBpmChange: (bpm: number) => void;
  onGridChange: (grid: TimeGrid) => void;
  onApplyPitchMacro: (centerPct: number, driftPct: number, snap: boolean) => void;
  onApplyTimeMacro: (quantizePct: number) => void;
  onApplyLevelingMacro: (softBoostPct: number, loudCutPct: number, sibilantDb: number) => void;
  onApplyVibrato: (params: VibratoParams) => void;
  onBakeVibratoToDraw: (params: VibratoParams) => void;
  onExportWav: () => void;
  onOpenVstExport: () => void;
  toolShortcuts: ToolShortcutMap;
  onToolShortcutsChange: (next: ToolShortcutMap) => void;
}

const PRIMARY_TOOLS: Array<{ id: ToolMode; label: string; key: string }> = [
  { id: 'main', label: 'Main Tool', key: '1' },
  { id: 'pitch', label: 'Pitch Tool', key: '2' },
  { id: 'formant', label: 'Formant Tool', key: '3' },
  { id: 'amplitude', label: 'Amplitude Tool', key: '4' },
  { id: 'timing', label: 'Time Tool', key: '5' },
  { id: 'split', label: 'Note Separation', key: '6' },
  { id: 'draw', label: 'Brush Draw', key: '7' },
];

export const MelodyneToolbar: React.FC<MelodyneToolbarProps> = ({
  tool,
  canvasTheme,
  showTrackList,
  isPlaying,
  isRecording,
  isLooping,
  isSolo,
  isBypassed,
  noteAuditionEnabled,
  showOriginalNotes,
  keyRoot,
  scaleType,
  snapToScale,
  bpm,
  timeGrid,
  selectedNotes,
  totalNotes,
  isExporting,
  installButton,
  onToolChange,
  onToggleTrackList,
  onTogglePlay,
  onToggleLoop,
  onToggleSolo,
  onSetBypass,
  onToggleNoteAudition,
  onToggleOriginalNotes,
  onToggleRecord,
  onImportAudio,
  onKeyChange,
  onScaleChange,
  onAutoDetectKey,
  onSnapToggle,
  onBpmChange,
  onGridChange,
  onApplyPitchMacro,
  onApplyTimeMacro,
  onApplyLevelingMacro,
  onApplyVibrato,
  onBakeVibratoToDraw,
  onExportWav,
  onOpenVstExport,
  toolShortcuts,
  onToolShortcutsChange,
}) => {
  const [macroDefaults] = useState(() => {
    try {
      const raw = localStorage.getItem('meluadyne_macro_prefs_v1');
      return raw ? (JSON.parse(raw) as Record<string, unknown>) : {};
    } catch {
      return {};
    }
  });
  const toolbarRef = useRef<HTMLDivElement>(null);
  const [openMacro, setOpenMacro] = useState<'pitch' | 'time' | 'level' | 'vibrato' | 'shortcuts' | null>(null);
  const [capturingTool, setCapturingTool] = useState<ToolMode | null>(null);
  const [bpmDraft, setBpmDraft] = useState<string>(String(bpm));
  const [pitchCenter, setPitchCenter] = useState<number>(typeof macroDefaults.pitchCenter === 'number' ? macroDefaults.pitchCenter : 85);
  const [pitchDrift, setPitchDrift] = useState<number>(typeof macroDefaults.pitchDrift === 'number' ? macroDefaults.pitchDrift : 65);
  const [timeQuant, setTimeQuant] = useState<number>(typeof macroDefaults.timeQuant === 'number' ? macroDefaults.timeQuant : 75);
  const [softBoostPct, setSoftBoostPct] = useState<number>(typeof macroDefaults.softBoostPct === 'number' ? macroDefaults.softBoostPct : 50);
  const [loudCutPct, setLoudCutPct] = useState<number>(typeof macroDefaults.loudCutPct === 'number' ? macroDefaults.loudCutPct : 50);
  const [sibilantDb, setSibilantDb] = useState<number>(typeof macroDefaults.sibilantDb === 'number' ? macroDefaults.sibilantDb : 0);
  const [vibParams, setVibParams] = useState<VibratoParams>(() => {
    const saved = macroDefaults.vibParams;
    if (saved && typeof saved === 'object') {
      return { ...DEFAULT_VIBRATO_PARAMS, ...(saved as Partial<VibratoParams>) };
    }
    return DEFAULT_VIBRATO_PARAMS;
  });

  useEffect(() => {
    try {
      localStorage.setItem(
        'meluadyne_macro_prefs_v1',
        JSON.stringify({
          pitchCenter,
          pitchDrift,
          timeQuant,
          softBoostPct,
          loudCutPct,
          sibilantDb,
          vibParams,
        })
      );
    } catch {
      // Ignore storage quota errors
    }
  }, [loudCutPct, pitchCenter, pitchDrift, sibilantDb, softBoostPct, timeQuant, vibParams]);

  useEffect(() => {
    setBpmDraft(String(bpm));
  }, [bpm]);

  useEffect(() => {
    if (!openMacro) return;
    const onPointerDown = (e: MouseEvent) => {
      if (toolbarRef.current && !toolbarRef.current.contains(e.target as Node)) {
        setCapturingTool(null);
        setOpenMacro(null);
      }
    };
    const onKeyDown = (e: KeyboardEvent) => {
      if (e.key === 'Escape') {
        if (capturingTool) {
          setCapturingTool(null);
        } else {
          setOpenMacro(null);
        }
      }
    };
    window.addEventListener('mousedown', onPointerDown);
    window.addEventListener('keydown', onKeyDown);
    return () => {
      window.removeEventListener('mousedown', onPointerDown);
      window.removeEventListener('keydown', onKeyDown);
    };
  }, [capturingTool, openMacro]);

  const commitBpmDraft = () => {
    const parsed = Number(bpmDraft);
    const clamped = Number.isFinite(parsed) ? Math.max(40, Math.min(240, Math.round(parsed))) : bpm;
    setBpmDraft(String(clamped));
    if (clamped !== bpm) onBpmChange(clamped);
  };

  const isClassic = canvasTheme === 'classic';
  const scopeLabel = selectedNotes.length > 0 ? `${selectedNotes.length} nốt` : `Tất cả (${totalNotes})`;

  const primary = selectedNotes.length > 0 ? selectedNotes[0] : null;
  const avgMidi =
    selectedNotes.length > 0
      ? selectedNotes.reduce((acc, n) => acc + n.targetMidi, 0) / selectedNotes.length
      : 0;
  const avgFormant =
    selectedNotes.length > 0
      ? selectedNotes.reduce((acc, n) => acc + n.formantShift, 0) / selectedNotes.length
      : 0;

  const recessedBoxCls = `h-[24px] rounded-[2px] border text-[11px] font-mono tabular-nums flex items-center justify-center ${
    isClassic
      ? 'border-[#9fa3ab] bg-[#c7cad0] text-[#1f2329]'
      : 'border-[#2d323d] bg-[#14161a] text-[#cfd4de]'
  }`;

  const iconBtnCls = (active: boolean) =>
    `h-[26px] w-[26px] flex items-center justify-center rounded-[2px] border transition-colors ${
      active
        ? 'border-[#98643a] bg-white text-[#c9591d]'
        : isClassic
          ? 'border-[#a7aab2] bg-[#dcdee2] text-[#22252b] hover:bg-[#e8eaee]'
          : 'border-[#2e333e] bg-[#20232a] text-[#cfd4de] hover:bg-[#2a2e38]'
    }`;

  return (
    <div
      ref={toolbarRef}
      className={`relative h-[42px] px-2.5 flex items-center justify-between gap-2 border-b select-none transition-colors ${
        isClassic
          ? 'bg-[#d0d2d7] border-[#a5a8b0] text-[#1c1f24]'
          : 'bg-[#1a1c21] border-[#2a2e37] text-[#e6e8ec]'
      }`}
    >
      {/* Left Cluster: View Toggle + Key/Scale Box + BPM Box */}
      <div className="flex items-center gap-1.5 shrink-0">
        <button
          onClick={onToggleTrackList}
          title="Hiện / Ẩn danh sách Track"
          className={iconBtnCls(showTrackList)}
        >
          <PanelLeft className="w-3.5 h-3.5" />
        </button>

        <button
          onClick={onImportAudio}
          title="Mở file Audio (WAV/MP3/OGG)"
          className={iconBtnCls(false)}
        >
          <Upload className="w-3.5 h-3.5" />
        </button>

        <button
          onClick={onToggleRecord}
          title={isRecording ? 'Dừng thu âm' : 'Thu âm qua micro'}
          className={`h-[26px] w-[26px] flex items-center justify-center rounded-[2px] border transition-colors ${
            isRecording
              ? 'border-[#b91c1c] bg-[#f8d7da] text-[#991b1b]'
              : isClassic
                ? 'border-[#a7aab2] bg-[#dcdee2] text-[#22252b] hover:bg-[#e8eaee]'
                : 'border-[#2e333e] bg-[#20232a] text-[#cfd4de] hover:bg-[#2a2e38]'
          }`}
        >
          <Mic className="w-3.5 h-3.5" />
        </button>

        {/* Key / Scale Box + Auto Detect button */}
        <div
          className={`flex items-center h-[26px] rounded-[2px] border overflow-hidden ${
            isClassic ? 'border-[#9fa3ab] bg-[#dcdde1]' : 'border-[#2f3440] bg-[#14161a]'
          }`}
        >
          <select
            aria-label="Tone chủ đạo"
            value={keyRoot}
            onChange={(e) => onKeyChange(Number(e.target.value))}
            className="h-full bg-transparent pl-2 pr-0.5 text-[11.5px] font-medium focus:outline-none cursor-pointer"
          >
            {NOTE_NAMES.map((name, idx) => (
              <option key={name} value={idx} className="text-black bg-white">
                {name}
              </option>
            ))}
          </select>
          <select
            aria-label="Thang âm"
            value={scaleType}
            onChange={(e) => onScaleChange(e.target.value as ScaleType)}
            className="h-full bg-transparent pr-1.5 text-[11.5px] focus:outline-none cursor-pointer max-w-[82px]"
          >
            {Object.entries(SCALE_DEFINITIONS).map(([k, def]) => (
              <option key={k} value={k} className="text-black bg-white">
                {def.label.split(' (')[0]}
              </option>
            ))}
          </select>
          <button
            onClick={onAutoDetectKey}
            disabled={totalNotes === 0}
            title="Tự nhận diện Tone & Scale từ bài hát (vẫn có thể chỉnh tay)"
            className={`h-full px-1.5 border-l flex items-center gap-0.5 text-[10px] font-semibold transition-colors disabled:opacity-40 ${
              isClassic
                ? 'border-[#a7aab2] bg-[#e6e8ec] text-[#c9591d] hover:bg-white'
                : 'border-[#2f3440] bg-[#1e2128] text-[#f39a54] hover:bg-[#2a2f3a]'
            }`}
          >
            <Sparkles className="w-2.5 h-2.5" />
            <span>Auto</span>
          </button>
        </div>

        {/* BPM + Grid Box (matches "120" in screenshot!) */}
        <div
          className={`hidden md:flex items-center h-[26px] rounded-[2px] border overflow-hidden ${
            isClassic ? 'border-[#9fa3ab] bg-[#c7cad0]' : 'border-[#2f3440] bg-[#14161a]'
          }`}
        >
          <input
            aria-label="BPM"
            type="number"
            min={40}
            max={240}
            value={bpmDraft}
            onChange={(e) => {
              const raw = e.target.value;
              setBpmDraft(raw);
              const parsed = Number(raw);
              if (raw.trim() !== '' && Number.isFinite(parsed) && parsed >= 40 && parsed <= 240) {
                onBpmChange(Math.round(parsed));
              }
            }}
            onBlur={commitBpmDraft}
            onKeyDown={(e) => {
              if (e.key === 'Enter') {
                commitBpmDraft();
                (e.currentTarget as HTMLInputElement).blur();
              } else if (e.key === 'Escape') {
                setBpmDraft(String(bpm));
                (e.currentTarget as HTMLInputElement).blur();
              }
            }}
            className="h-full w-11 bg-transparent text-center font-mono text-[11.5px] tabular-nums focus:outline-none"
          />
          <select
            aria-label="Lưới nhịp"
            value={timeGrid}
            onChange={(e) => onGridChange(e.target.value as TimeGrid)}
            className={`h-full border-l px-1 font-mono text-[10.5px] focus:outline-none cursor-pointer ${
              isClassic ? 'border-[#a7aab2] bg-[#d6d8dd]' : 'border-[#2f3440] bg-[#1b1e24]'
            }`}
          >
            <option value="1/4" className="text-black bg-white">1/4</option>
            <option value="1/8" className="text-black bg-white">1/8</option>
            <option value="1/16" className="text-black bg-white">1/16</option>
            <option value="1/8T" className="text-black bg-white">1/8T</option>
          </select>
        </div>
      </div>

      {/* Center Cluster: 3-Mode Blob Toggle + 6 Classic Tools + 2 Inline Readouts + 3 Macro Icons */}
      <div className="flex items-center gap-2 min-w-0">
        {/* Iconic 3-button Mode Box (Tuned / Original / Scale Snap) */}
        <div
          className={`hidden lg:flex items-center h-[26px] rounded-[2px] border overflow-hidden ${
            isClassic ? 'border-[#9ea2aa] bg-[#e2e3e7]' : 'border-[#2e333e] bg-[#20232a]'
          }`}
        >
          <button
            onClick={() => onSetBypass(false)}
            title="Chỉnh sửa (Tuned)"
            className={`h-full px-2 flex items-center justify-center ${
              !isBypassed ? 'bg-white shadow-[inset_0_0_0_1px_#b56534]' : 'opacity-60 hover:opacity-100'
            }`}
          >
            <svg width="16" height="16" viewBox="0 0 18 18">
              <ellipse cx="7" cy="11" rx="4.5" ry="2.6" fill="#e67e32" stroke="#8f135c" strokeWidth="1.2" />
              <ellipse cx="11.5" cy="7" rx="3.8" ry="2.2" fill="#ffd966" stroke="#8f135c" strokeWidth="1" />
            </svg>
          </button>
          <button
            onClick={() => onSetBypass(true)}
            title="Nghe bản gốc (Original Bypass)"
            className={`h-full px-2 border-l flex items-center justify-center ${
              isClassic ? 'border-[#b6b9c1]' : 'border-[#2f3440]'
            } ${isBypassed ? 'bg-white shadow-[inset_0_0_0_1px_#2f6ca8]' : 'opacity-60 hover:opacity-100'}`}
          >
            <svg width="16" height="16" viewBox="0 0 18 18">
              <ellipse cx="9" cy="9" rx="5.5" ry="3" fill="none" stroke="#5c6370" strokeWidth="1.4" strokeDasharray="2 1.5" />
            </svg>
          </button>
          <button
            onClick={onSnapToggle}
            title={snapToScale ? 'Đang bật Khóa Scale' : 'Đang tắt Khóa Scale'}
            className={`h-full px-2 border-l flex items-center justify-center text-[10px] font-bold ${
              isClassic ? 'border-[#b6b9c1]' : 'border-[#2f3440]'
            } ${snapToScale ? 'bg-[#dff2e8] text-[#1c6b47]' : 'opacity-60 hover:opacity-100'}`}
          >
            #
          </button>
        </div>

        {/* Toggle hold-to-audition sound when pressing notes + explicit label */}
        <button
          onClick={onToggleNoteAudition}
          title={
            noteAuditionEnabled
              ? 'Tiếng khi nhấn nốt: ĐANG BẬT (nhấn giữ nốt để nghe, buông ra tắt ngay)'
              : 'Tiếng khi nhấn nốt: ĐANG TẮT'
          }
          className={`h-[26px] px-1.5 flex items-center gap-1 rounded-[2px] border shrink-0 text-[10.5px] font-medium whitespace-nowrap transition-colors ${
            noteAuditionEnabled
              ? isClassic
                ? 'border-[#b56534] bg-white text-[#c9591d]'
                : 'border-[#e67e32] bg-[#2a231c] text-[#f39a54]'
              : isClassic
                ? 'border-[#a7aab2] bg-[#dcdee2] text-[#6d7380] hover:bg-[#e8eaee]'
                : 'border-[#2e333e] bg-[#20232a] text-[#6c7382] hover:bg-[#2a2e38]'
          }`}
        >
          {noteAuditionEnabled ? (
            <Volume2 className="w-3.5 h-3.5 shrink-0" />
          ) : (
            <VolumeX className="w-3.5 h-3.5 shrink-0" />
          )}
          <span className="hidden lg:inline">Tiếng khi nhấn nốt</span>
        </button>

        {/* Toggle visibility of gray original reference notes */}
        <button
          onClick={onToggleOriginalNotes}
          title={
            showOriginalNotes
              ? 'Hiển thị nốt gốc màu xám: ĐANG BẬT'
              : 'Hiển thị nốt gốc màu xám: ĐANG TẮT'
          }
          className={`h-[26px] px-1.5 flex items-center gap-1 rounded-[2px] border shrink-0 text-[10.5px] font-medium whitespace-nowrap transition-colors ${
            showOriginalNotes
              ? isClassic
                ? 'border-[#6d7482] bg-white text-[#22252b]'
                : 'border-[#6b7385] bg-[#292d36] text-[#e6e8ec]'
              : isClassic
                ? 'border-[#a7aab2] bg-[#dcdee2] text-[#757c8a] hover:bg-[#e8eaee]'
                : 'border-[#2e333e] bg-[#20232a] text-[#6c7382] hover:bg-[#2a2e38]'
          }`}
        >
          {showOriginalNotes ? (
            <Eye className="w-3.5 h-3.5 shrink-0" />
          ) : (
            <EyeOff className="w-3.5 h-3.5 shrink-0" />
          )}
          <span className="hidden 2xl:inline">Nốt gốc</span>
        </button>

        {/* Classic 6-Tool Beveled Melodyne Strip (exact look from screenshot!) */}
        <div
          className={`flex items-center h-[26px] rounded-[2px] border overflow-hidden ${
            isClassic ? 'border-[#8a8e96] bg-[#d8d9dd]' : 'border-[#383d49] bg-[#20232a]'
          }`}
          title="Đè chuột phải trên vùng nốt → kéo tới công cụ → buông ra để chọn!"
        >
          {PRIMARY_TOOLS.map((item, idx) => {
            const active = tool === item.id;
            return (
              <button
                key={item.id}
                onClick={() => onToolChange(item.id)}
                title={`${item.label} (${formatShortcutKey(toolShortcuts[item.id])})`}
                className={`h-full w-[27px] flex items-center justify-center shrink-0 transition-colors ${
                  idx > 0 ? (isClassic ? 'border-l border-[#abafb7]' : 'border-l border-[#343946]') : ''
                } ${
                  active
                    ? isClassic
                      ? 'bg-white text-[#111317] shadow-[inset_0_-2px_0_#e67e32]'
                      : 'bg-[#e67e32] text-[#131417]'
                    : isClassic
                      ? 'bg-gradient-to-b from-[#eff0f2] to-[#cfd1d6] text-[#1a1d22] hover:from-white'
                      : 'text-[#cfd4de] hover:bg-[#2a2e38]'
                }`}
              >
                <MelodyneToolIcon id={item.id} className="w-[15px] h-[15px]" />
              </button>
            );
          })}
        </div>

        {/* Two Recessed Inline Note Readouts (matches "-" "-" boxes in screenshot!) */}
        <div className="hidden xl:flex items-center gap-1.5">
          <div className={`${recessedBoxCls} w-[76px]`} title="Cao độ nốt đang chọn">
            {primary ? `${midiToNoteName(avgMidi)} ${formatCents(getCentsDeviation(avgMidi))}` : '-'}
          </div>
          <div className={`${recessedBoxCls} w-[66px]`} title="Formant nốt đang chọn">
            {primary ? `${avgFormant >= 0 ? '+' : ''}${avgFormant.toFixed(1)}st` : '-'}
          </div>
        </div>

        {/* 3 Classic Macro Buttons + Tail Vibrato Generator */}
        <div className="flex items-center gap-1">
          <button
            onClick={() => setOpenMacro(openMacro === 'pitch' ? null : 'pitch')}
            title="Correct Pitch Macro"
            className={iconBtnCls(openMacro === 'pitch')}
          >
            <SlidersHorizontal className="w-3.5 h-3.5" />
          </button>
          <button
            onClick={() => setOpenMacro(openMacro === 'time' ? null : 'time')}
            title="Quantize Time Macro"
            className={iconBtnCls(openMacro === 'time')}
          >
            <Clock className="w-3.5 h-3.5" />
          </button>
          <button
            onClick={() => setOpenMacro(openMacro === 'level' ? null : 'level')}
            title="Leveling Macro (Melodyne 5)"
            className={iconBtnCls(openMacro === 'level')}
          >
            <Activity className="w-3.5 h-3.5" />
          </button>
          <button
            onClick={() => {
              if (openMacro !== 'vibrato' && selectedNotes[0]?.vibrato) {
                setVibParams(selectedNotes[0].vibrato);
              }
              setOpenMacro(openMacro === 'vibrato' ? null : 'vibrato');
            }}
            title="Bộ chỉnh rung (Vibrato cuối chữ)"
            className={`h-[26px] px-2 flex items-center gap-1 rounded-[2px] border text-[10.5px] font-medium whitespace-nowrap transition-colors ${
              openMacro === 'vibrato'
                ? 'border-[#98643a] bg-white text-[#c9591d]'
                : isClassic
                  ? 'border-[#a7aab2] bg-[#dcdee2] text-[#22252b] hover:bg-[#e8eaee]'
                  : 'border-[#2e333e] bg-[#20232a] text-[#cfd4de] hover:bg-[#2a2e38]'
            }`}
          >
            <Waves className="w-3.5 h-3.5" />
            <span className="hidden 2xl:inline">Vibrato</span>
          </button>
        </div>
      </div>

      {/* Right Cluster: Compact Transport + WAV + Export VST3 */}
      <div className="flex items-center gap-1.5 shrink-0">
        <div
          className={`flex items-center h-[26px] rounded-[2px] border overflow-hidden ${
            isClassic ? 'border-[#9fa3ab] bg-[#e2e4e8]' : 'border-[#2f3440] bg-[#14161a]'
          }`}
        >
          <button
            onClick={onTogglePlay}
            title="Phát / Tạm dừng (Space)"
            className={`h-full px-2 flex items-center gap-1 text-[11px] font-medium whitespace-nowrap ${
              isPlaying
                ? 'bg-[#e67e32] text-white'
                : isClassic
                  ? 'text-[#1c1f24] hover:bg-white'
                  : 'text-[#e6e8ec] hover:bg-[#232730]'
            }`}
          >
            {isPlaying ? <Square className="w-3 h-3 fill-current" /> : <Play className="w-3 h-3 fill-current" />}
          </button>
          <button
            onClick={onToggleLoop}
            title="Lặp lại"
            className={`h-full px-1.5 border-l ${isClassic ? 'border-[#b5b8c0]' : 'border-[#2f3440]'} ${
              isLooping ? 'text-[#c9591d] bg-[#e67e32]/15' : 'opacity-70 hover:opacity-100'
            }`}
          >
            <Repeat className="w-3 h-3" />
          </button>
          <button
            onClick={onToggleSolo}
            title={isSolo ? 'Solo Vocal: ĐANG BẬT (phát riêng giọng hát)' : 'Solo Vocal: ĐANG TẮT (phát chung)'}
            className={`h-full px-2 border-l text-[10.5px] font-bold transition-colors ${
              isClassic ? 'border-[#b5b8c0]' : 'border-[#2f3440]'
            } ${
              isSolo
                ? 'bg-[#e67e32] text-white'
                : isClassic
                  ? 'text-[#3c424d] hover:bg-white'
                  : 'text-[#cfd4de] hover:bg-[#232730]'
            }`}
          >
            S
          </button>
        </div>

        <button
          onClick={onExportWav}
          disabled={isExporting || totalNotes === 0}
          title="Xuất file WAV 24-bit offline"
          className={`h-[26px] hidden sm:flex items-center gap-1 px-2 rounded-[2px] border text-[11px] font-medium whitespace-nowrap disabled:opacity-45 transition-colors ${
            isClassic
              ? 'border-[#9fa3ab] bg-[#e8eaee] text-[#1c1f24] hover:bg-white'
              : 'border-[#2f3440] bg-[#20232a] text-[#e6e8ec] hover:bg-[#2a2e38]'
          }`}
        >
          <Download className="w-3 h-3" />
          <span>WAV</span>
        </button>

        {installButton}

        <button
          onClick={() => {
            setCapturingTool(null);
            setOpenMacro(openMacro === 'shortcuts' ? null : 'shortcuts');
          }}
          title="Cài đặt phím tắt công cụ (Shortcuts)"
          className={iconBtnCls(openMacro === 'shortcuts')}
        >
          <Keyboard className="w-3.5 h-3.5" />
        </button>

        <button
          onClick={onOpenVstExport}
          title="Xuất mã nguồn VST3 cho Cubase (GitHub Actions)"
          className="h-[26px] flex items-center gap-1 px-2.5 rounded-[2px] bg-[#c94127] text-white text-[11px] font-semibold hover:bg-[#b53720] whitespace-nowrap transition-colors"
        >
          <Settings className="w-3 h-3" />
          <span>VST3</span>
        </button>
      </div>

      {/* Macro Popovers */}
      {openMacro === 'pitch' && (
        <div className="absolute left-1/2 -translate-x-1/2 top-full mt-1.5 z-50 w-[290px] rounded-[3px] border border-[#3c414d] bg-[#1e2026] p-4 shadow-2xl space-y-4 text-[#e6e8ec]">
          <div className="flex items-center justify-between">
            <h3 className="text-xs font-semibold text-white">Correct Pitch Macro</h3>
            <span className="text-[11px] font-mono text-[#8b92a1]">{scopeLabel}</span>
          </div>
          <div className="space-y-1">
            <div className="flex justify-between text-xs">
              <span className="text-[#9aa1b0]">Pitch Center</span>
              <span className="font-mono tabular-nums">{pitchCenter}%</span>
            </div>
            <input type="range" min={0} max={100} value={pitchCenter} onChange={(e) => setPitchCenter(Number(e.target.value))} className="studio-slider w-full" />
          </div>
          <div className="space-y-1">
            <div className="flex justify-between text-xs">
              <span className="text-[#9aa1b0]">Pitch Drift</span>
              <span className="font-mono tabular-nums">{pitchDrift}%</span>
            </div>
            <input type="range" min={0} max={100} value={pitchDrift} onChange={(e) => setPitchDrift(Number(e.target.value))} className="studio-slider w-full" />
          </div>
          <div className="flex justify-end gap-2">
            <button onClick={() => setOpenMacro(null)} className="px-3 py-1.5 rounded text-xs text-[#9aa1b0] hover:text-white">Đóng</button>
            <button
              onClick={() => {
                onApplyPitchMacro(pitchCenter, pitchDrift, snapToScale);
                setOpenMacro(null);
              }}
              className="px-3 py-1.5 rounded bg-[#e67e32] text-[#131417] text-xs font-semibold hover:bg-[#f09045]"
            >
              Áp dụng
            </button>
          </div>
        </div>
      )}

      {openMacro === 'time' && (
        <div className="absolute left-1/2 -translate-x-1/2 top-full mt-1.5 z-50 w-[280px] rounded-[3px] border border-[#3c414d] bg-[#1e2026] p-4 shadow-2xl space-y-4 text-[#e6e8ec]">
          <div className="flex items-center justify-between">
            <h3 className="text-xs font-semibold text-white">Quantize Time Macro</h3>
            <span className="text-[11px] font-mono text-[#8b92a1]">{timeGrid} · {scopeLabel}</span>
          </div>
          <div className="space-y-1">
            <div className="flex justify-between text-xs">
              <span className="text-[#9aa1b0]">Intensity</span>
              <span className="font-mono tabular-nums">{timeQuant}%</span>
            </div>
            <input type="range" min={0} max={100} value={timeQuant} onChange={(e) => setTimeQuant(Number(e.target.value))} className="studio-slider w-full" />
          </div>
          <div className="flex justify-end gap-2">
            <button onClick={() => setOpenMacro(null)} className="px-3 py-1.5 rounded text-xs text-[#9aa1b0] hover:text-white">Đóng</button>
            <button
              onClick={() => {
                onApplyTimeMacro(timeQuant);
                setOpenMacro(null);
              }}
              className="px-3 py-1.5 rounded bg-[#e67e32] text-[#131417] text-xs font-semibold hover:bg-[#f09045]"
            >
              Áp dụng
            </button>
          </div>
        </div>
      )}

      {openMacro === 'level' && (
        <div className="absolute left-1/2 -translate-x-1/2 top-full mt-1.5 z-50 w-[310px] rounded-[3px] border border-[#3c414d] bg-[#1e2026] p-4 shadow-2xl space-y-3.5 text-[#e6e8ec]">
          <div className="flex items-center justify-between">
            <h3 className="text-xs font-semibold text-white">Leveling Macro (Cân đều âm lượng)</h3>
            <span className="text-[11px] font-mono text-[#8b92a1]">{scopeLabel}</span>
          </div>
          <div className="space-y-1">
            <div className="flex justify-between text-xs">
              <span className="text-[#9aa1b0]">Nâng nốt nhỏ lớn lên</span>
              <span className="font-mono tabular-nums text-[#7ad3a4]">{softBoostPct}%</span>
            </div>
            <input
              type="range"
              min={0}
              max={100}
              value={softBoostPct}
              onChange={(e) => setSoftBoostPct(Number(e.target.value))}
              className="studio-slider w-full"
            />
          </div>
          <div className="space-y-1">
            <div className="flex justify-between text-xs">
              <span className="text-[#9aa1b0]">Hạ nốt lớn nhỏ lại</span>
              <span className="font-mono tabular-nums text-[#f5a05a]">{loudCutPct}%</span>
            </div>
            <input
              type="range"
              min={0}
              max={100}
              value={loudCutPct}
              onChange={(e) => setLoudCutPct(Number(e.target.value))}
              className="studio-slider w-full"
            />
          </div>
          <div className="space-y-1 pt-1 border-t border-[#2c313d]">
            <div className="flex justify-between text-xs">
              <span className="text-[#9aa1b0]">Âm gió (Sibilant)</span>
              <span className="font-mono tabular-nums">{sibilantDb > 0 ? `+${sibilantDb}` : sibilantDb} dB</span>
            </div>
            <input
              type="range"
              min={-12}
              max={6}
              step={0.5}
              value={sibilantDb}
              onChange={(e) => setSibilantDb(Number(e.target.value))}
              className="studio-slider w-full"
            />
          </div>
          <div className="flex justify-end gap-2">
            <button onClick={() => setOpenMacro(null)} className="px-3 py-1.5 rounded text-xs text-[#9aa1b0] hover:text-white">Đóng</button>
            <button
              onClick={() => {
                onApplyLevelingMacro(softBoostPct, loudCutPct, sibilantDb);
                setOpenMacro(null);
              }}
              className="px-3 py-1.5 rounded bg-[#e67e32] text-[#131417] text-xs font-semibold hover:bg-[#f09045]"
            >
              Áp dụng
            </button>
          </div>
        </div>
      )}
      {openMacro === 'vibrato' && (() => {
        const previewNote = {
          id: selectedNotes[0]?.id ?? 'preview',
          start: 0,
          end: 1.4,
          vibrato: vibParams,
        };
        const pts: string[] = [];
        const samples = 96;
        for (let i = 0; i <= samples; i++) {
          const t = i / samples;
          const off = evaluateTailVibratoOffset(previewNote, t);
          const x = 6 + t * 308;
          const y = 32 - off * 19;
          pts.push(`${i === 0 ? 'M' : 'L'}${x.toFixed(1)},${Math.max(4, Math.min(60, y)).toFixed(1)}`);
        }
        const onsetX = 6 + (vibParams.onsetPct / 100) * 308;

        return (
          <div className="absolute left-1/2 -translate-x-1/2 top-full mt-1.5 z-50 w-[344px] rounded-[3px] border border-[#3c414d] bg-[#1e2026] p-4 shadow-2xl space-y-3 text-[#e6e8ec]">
            <div className="flex items-center justify-between">
              <div className="flex items-center gap-2">
                <Waves className="w-3.5 h-3.5 text-[#e67e32]" />
                <h3 className="text-xs font-semibold text-white">Chỉnh rung cuối chữ (Vibrato)</h3>
              </div>
              <span className="text-[10.5px] font-mono text-[#8b92a1]">{scopeLabel}</span>
            </div>

            {/* Live Vovious-style curve preview */}
            <div className="relative rounded-[2px] border border-[#313643] bg-[#2a2930] overflow-hidden">
              <svg viewBox="0 0 320 64" className="w-full h-[64px] block">
                {/* Horizontal grid */}
                <line x1="0" y1="32" x2="320" y2="32" stroke="rgba(255,255,255,0.12)" strokeWidth="1" />
                <line x1="0" y1="13" x2="320" y2="13" stroke="rgba(255,255,255,0.06)" strokeWidth="1" />
                <line x1="0" y1="51" x2="320" y2="51" stroke="rgba(255,255,255,0.06)" strokeWidth="1" />
                {/* Stylized magenta vocal note blob */}
                <path
                  d="M6,32 C14,22 25,22 60,24 L265,24 C290,24 304,27 314,32 C304,37 290,40 265,40 L60,40 C25,42 14,42 6,32 Z"
                  fill="#b8008d"
                  fillOpacity="0.65"
                />
                {/* Onset delay marker */}
                <line
                  x1={onsetX}
                  y1="4"
                  x2={onsetX}
                  y2="60"
                  stroke="#ffd166"
                  strokeWidth="1"
                  strokeDasharray="3 2"
                />
                <text x={Math.min(268, onsetX + 4)} y="12" fill="#ffd166" fontSize="8.5" fontFamily="monospace">
                  {vibParams.onsetPct}%
                </text>
                {/* Live vibrato pitch line */}
                <path
                  d={pts.join(' ')}
                  fill="none"
                  stroke="#ffffff"
                  strokeWidth="1.8"
                  strokeLinecap="round"
                  strokeLinejoin="round"
                />
              </svg>
            </div>

            {/* Quick vocal vibrato presets */}
            <div className="flex flex-wrap gap-1">
              {VIBRATO_PRESETS.map((preset) => (
                <button
                  key={preset.id}
                  onClick={() => setVibParams(preset.params)}
                  className="px-2 py-1 rounded-[2px] border border-[#3a3f4d] bg-[#262a33] text-[10.5px] text-[#cfd4de] hover:border-[#e67e32] hover:text-white transition-colors"
                >
                  {preset.label}
                </button>
              ))}
            </div>

            {/* Sliders */}
            <div className="space-y-2.5 pt-0.5">
              <div className="space-y-0.5">
                <div className="flex justify-between text-[11px]">
                  <span className="text-[#a4abba]">Cường độ rung (Depth)</span>
                  <span className="font-mono tabular-nums text-white">{vibParams.depthCents}¢</span>
                </div>
                <input
                  type="range"
                  min={0}
                  max={140}
                  value={vibParams.depthCents}
                  onChange={(e) => setVibParams((p) => ({ ...p, enabled: Number(e.target.value) > 0, depthCents: Number(e.target.value) }))}
                  className="studio-slider w-full"
                />
              </div>

              <div className="space-y-0.5">
                <div className="flex justify-between text-[11px]">
                  <span className="text-[#a4abba]">Bắt đầu rung (Onset)</span>
                  <span className="font-mono tabular-nums text-white">{vibParams.onsetPct}%</span>
                </div>
                <input
                  type="range"
                  min={0}
                  max={88}
                  value={vibParams.onsetPct}
                  onChange={(e) => setVibParams((p) => ({ ...p, onsetPct: Number(e.target.value) }))}
                  className="studio-slider w-full"
                />
              </div>

              <div className="space-y-0.5">
                <div className="flex justify-between text-[11px]">
                  <span className="text-[#a4abba]">Nhanh / Chậm (Rate)</span>
                  <span className="font-mono tabular-nums text-white">{vibParams.rateHz.toFixed(1)} Hz</span>
                </div>
                <input
                  type="range"
                  min={2.5}
                  max={9.5}
                  step={0.1}
                  value={vibParams.rateHz}
                  onChange={(e) => setVibParams((p) => ({ ...p, rateHz: Number(e.target.value) }))}
                  className="studio-slider w-full"
                />
              </div>

              <div className="space-y-0.5">
                <div className="flex justify-between text-[11px]">
                  <span className="text-[#a4abba]">Độ tự nhiên (Naturalness)</span>
                  <span className="font-mono tabular-nums text-white">{vibParams.naturalPct}%</span>
                </div>
                <input
                  type="range"
                  min={0}
                  max={100}
                  value={vibParams.naturalPct}
                  onChange={(e) => setVibParams((p) => ({ ...p, naturalPct: Number(e.target.value) }))}
                  className="studio-slider w-full"
                />
              </div>

              <div className="grid grid-cols-2 gap-3">
                <div className="space-y-0.5">
                  <div className="flex justify-between text-[10.5px]">
                    <span className="text-[#a4abba]">Vào mượt</span>
                    <span className="font-mono tabular-nums text-white">{vibParams.fadeInPct}%</span>
                  </div>
                  <input
                    type="range"
                    min={5}
                    max={100}
                    value={vibParams.fadeInPct}
                    onChange={(e) => setVibParams((p) => ({ ...p, fadeInPct: Number(e.target.value) }))}
                    className="studio-slider w-full"
                  />
                </div>
                <div className="space-y-0.5">
                  <div className="flex justify-between text-[10.5px]">
                    <span className="text-[#a4abba]">Lơi đuôi</span>
                    <span className="font-mono tabular-nums text-white">
                      {vibParams.tailDropCents > 0 ? `+${vibParams.tailDropCents}` : vibParams.tailDropCents}¢
                    </span>
                  </div>
                  <input
                    type="range"
                    min={-60}
                    max={40}
                    value={vibParams.tailDropCents}
                    onChange={(e) => setVibParams((p) => ({ ...p, tailDropCents: Number(e.target.value) }))}
                    className="studio-slider w-full"
                  />
                </div>
              </div>
            </div>

            <div className="flex items-center justify-between gap-2 pt-1 border-t border-[#2d323e]">
              <button
                onClick={() => {
                  onBakeVibratoToDraw({ ...vibParams, enabled: true });
                  setOpenMacro(null);
                }}
                className="px-2.5 py-1.5 rounded-[2px] border border-[#495062] bg-[#2a2e38] text-[11px] font-medium text-[#f2f4f7] hover:border-white transition-colors"
                title="Chuyển đường rung thành các nút tròn trắng kiểu Vovious để kéo chỉnh từng nhịp rung"
              >
                Vẽ line (Vovious)
              </button>
              <div className="flex items-center gap-1.5">
                <button
                  onClick={() => setOpenMacro(null)}
                  className="px-2.5 py-1.5 rounded-[2px] text-[11px] text-[#9aa1b0] hover:text-white"
                >
                  Đóng
                </button>
                <button
                  onClick={() => {
                    onApplyVibrato(vibParams);
                    setOpenMacro(null);
                  }}
                  className="px-3 py-1.5 rounded-[2px] bg-[#e67e32] text-[#131417] text-[11px] font-semibold hover:bg-[#f09045]"
                >
                  Áp dụng
                </button>
              </div>
            </div>
          </div>
        );
      })()}
      {openMacro === 'shortcuts' && (
        <div
          className="absolute right-2.5 top-full mt-1.5 z-50 w-[310px] rounded-[3px] border border-[#3c414d] bg-[#1e2026] p-3.5 shadow-2xl space-y-2.5 text-[#e6e8ec]"
          onKeyDown={(e) => {
            if (!capturingTool) return;
            e.preventDefault();
            e.stopPropagation();
            if (e.key === 'Escape') {
              setCapturingTool(null);
              return;
            }
            if (e.key.length === 1 && /^[a-zA-Z0-9]$/.test(e.key)) {
              const pressed = e.key.toLowerCase();
              const prevKey = toolShortcuts[capturingTool];
              const next: ToolShortcutMap = { ...toolShortcuts };
              // Swap key cleanly if already assigned to another tool
              for (const item of TOOL_SHORTCUT_META) {
                if (item.id !== capturingTool && next[item.id] === pressed) {
                  next[item.id] = prevKey;
                }
              }
              next[capturingTool] = pressed;
              onToolShortcutsChange(next);
              setCapturingTool(null);
            }
          }}
        >
          <div className="flex items-center justify-between">
            <h3 className="text-xs font-semibold text-white flex items-center gap-1.5">
              <Keyboard className="w-3.5 h-3.5 text-[#e67e32]" />
              Phím tắt công cụ (Shortcuts)
            </h3>
            <span className="text-[10.5px] text-[#8b92a1]">Bấm ô để gán</span>
          </div>
          <div className="max-h-[310px] overflow-y-auto space-y-1 pr-0.5">
            {TOOL_SHORTCUT_META.map((item) => {
              const isCap = capturingTool === item.id;
              return (
                <div
                  key={item.id}
                  className="flex items-center justify-between rounded-[2px] border border-[#2d323e] bg-[#252831] px-2.5 py-1.5 text-[11px]"
                >
                  <span className="text-[#cfd4de] truncate pr-2">{item.label}</span>
                  <button
                    autoFocus={isCap}
                    onClick={() => setCapturingTool(isCap ? null : item.id)}
                    className={`min-w-[54px] h-[22px] px-2 rounded-[2px] font-mono text-[10.5px] font-semibold transition-colors ${
                      isCap
                        ? 'bg-[#e67e32] text-[#131417] border border-[#f59f56]'
                        : 'bg-[#191b20] text-white border border-[#3e4454] hover:border-[#e67e32]'
                    }`}
                  >
                    {isCap ? 'Phím...' : formatShortcutKey(toolShortcuts[item.id])}
                  </button>
                </div>
              );
            })}
          </div>
          <div className="flex items-center justify-between pt-1.5 border-t border-[#2d323e]">
            <button
              onClick={() => {
                onToolShortcutsChange({ ...DEFAULT_TOOL_SHORTCUTS });
                setCapturingTool(null);
              }}
              className="px-2.5 py-1 rounded-[2px] border border-[#444a5a] bg-[#282c36] text-[10.5px] text-[#cfd4de] hover:border-white"
            >
              Mặc định
            </button>
            <button
              onClick={() => {
                setCapturingTool(null);
                setOpenMacro(null);
              }}
              className="px-3 py-1 rounded-[2px] bg-[#e67e32] text-[#131417] text-[11px] font-semibold hover:bg-[#f09045]"
            >
              Đóng
            </button>
          </div>
        </div>
      )}
    </div>
  );
};
