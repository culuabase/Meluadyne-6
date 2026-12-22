import React, { useEffect, useRef, useState } from 'react';
import { AlgorithmMode, CanvasTheme, DemoStyle, ScaleType } from '../types/pitch';
import { formatShortcutKey, ToolShortcutMap } from '../types/shortcuts';

interface MelodyneMenuBarProps {
  algorithm: AlgorithmMode;
  canvasTheme: CanvasTheme;
  scaleType: ScaleType;
  canUndo: boolean;
  canRedo: boolean;
  hasNotes: boolean;
  selectedCount: number;
  showTrackList: boolean;
  showOriginalNotes: boolean;
  noteAuditionEnabled: boolean;
  isSolo: boolean;
  snapToScale: boolean;
  toolShortcuts: ToolShortcutMap;
  onImportAudio: () => void;
  onToggleRecord: () => void;
  onLoadDemo: (style: DemoStyle) => void;
  onToggleTrackList: () => void;
  onToggleOriginalNotes: () => void;
  onToggleNoteAudition: () => void;
  onToggleSolo: () => void;
  onToggleSnapToScale: () => void;
  onAutoDetectKey: () => void;
  onResetUiSettings: () => void;
  onUndo: () => void;
  onRedo: () => void;
  onSelectAll: () => void;
  onSelectNone: () => void;
  onInvertSelection: () => void;
  onSelectOutOfScale: () => void;
  onSelectUnedited: () => void;
  onSnapToScale: () => void;
  onTranspose: (semitones: number) => void;
  onFlattenDriftAndVibrato: () => void;
  onRestoreNaturalDriftAndVibrato: () => void;
  onSplitAtPlayhead: () => void;
  onMergeSelectedAdjacent: () => void;
  onResetPitchOnly: () => void;
  onResetFormantAndLevel: () => void;
  onResetTimingOnly: () => void;
  onResetExpressionOnly: () => void;
  onResetAll: () => void;
  onDeleteSelected: () => void;
  onAlgorithmChange: (algo: AlgorithmMode) => void;
  onToggleTheme: () => void;
  onOpenAppearance: () => void;
  onExportWav: () => void;
  onOpenVstExport: () => void;
}

type MenuKey = 'settings' | 'edit' | 'algorithm' | 'options' | 'help';
type SubMenuKey = 'select' | 'reset' | null;

export const MelodyneMenuBar: React.FC<MelodyneMenuBarProps> = ({
  algorithm,
  canvasTheme,
  scaleType,
  canUndo,
  canRedo,
  hasNotes,
  selectedCount,
  showTrackList,
  showOriginalNotes,
  noteAuditionEnabled,
  isSolo,
  snapToScale,
  toolShortcuts,
  onImportAudio,
  onToggleRecord,
  onLoadDemo,
  onToggleTrackList,
  onToggleOriginalNotes,
  onToggleNoteAudition,
  onToggleSolo,
  onToggleSnapToScale,
  onAutoDetectKey,
  onResetUiSettings,
  onUndo,
  onRedo,
  onSelectAll,
  onSelectNone,
  onInvertSelection,
  onSelectOutOfScale,
  onSelectUnedited,
  onSnapToScale,
  onTranspose,
  onFlattenDriftAndVibrato,
  onRestoreNaturalDriftAndVibrato,
  onSplitAtPlayhead,
  onMergeSelectedAdjacent,
  onResetPitchOnly,
  onResetFormantAndLevel,
  onResetTimingOnly,
  onResetExpressionOnly,
  onResetAll,
  onDeleteSelected,
  onAlgorithmChange,
  onToggleTheme,
  onOpenAppearance,
  onExportWav,
  onOpenVstExport,
}) => {
  const [openMenu, setOpenMenu] = useState<MenuKey | null>(null);
  const [openSub, setOpenSub] = useState<SubMenuKey>(null);
  const barRef = useRef<HTMLDivElement>(null);
  const isClassic = canvasTheme === 'classic';

  useEffect(() => {
    const onDown = (e: MouseEvent) => {
      if (barRef.current && !barRef.current.contains(e.target as Node)) {
        setOpenMenu(null);
        setOpenSub(null);
      }
    };
    const onKey = (e: KeyboardEvent) => {
      if (e.key === 'Escape') {
        setOpenMenu(null);
        setOpenSub(null);
      }
    };
    window.addEventListener('mousedown', onDown);
    window.addEventListener('keydown', onKey);
    return () => {
      window.removeEventListener('mousedown', onDown);
      window.removeEventListener('keydown', onKey);
    };
  }, []);

  const toggleMenu = (key: MenuKey) => {
    setOpenSub(null);
    setOpenMenu((prev) => (prev === key ? null : key));
  };

  const menuBtnCls = (key: MenuKey) =>
    `px-2.5 py-0.5 text-[11.5px] font-medium whitespace-nowrap transition-colors rounded-[2px] ${
      openMenu === key
        ? isClassic
          ? 'bg-[#c7cad0] text-[#111317]'
          : 'bg-[#2a2e38] text-white'
        : isClassic
          ? 'text-[#1c1f24] hover:bg-[#d4d6db]'
          : 'text-[#cfd4de] hover:bg-[#23262e]'
    }`;

  const itemCls =
    'w-full text-left px-3 py-1.5 text-[11.5px] flex items-center justify-between gap-6 whitespace-nowrap transition-colors disabled:opacity-35 disabled:pointer-events-none ' +
    (isClassic
      ? 'text-[#1a1d22] hover:bg-[#e67e32] hover:text-white'
      : 'text-[#e6e8ec] hover:bg-[#e67e32] hover:text-white');

  const panelCls =
    'absolute left-0 top-full mt-[1px] z-50 min-w-[235px] py-1 rounded-[2px] border shadow-xl ' +
    (isClassic
      ? 'bg-[#f4f5f7] border-[#9da1aa]'
      : 'bg-[#1c1f25] border-[#343946]');

  const subPanelCls =
    'absolute left-full top-[-4px] ml-[1px] z-50 min-w-[215px] py-1 rounded-[2px] border shadow-xl ' +
    (isClassic
      ? 'bg-[#f4f5f7] border-[#9da1aa]'
      : 'bg-[#1c1f25] border-[#343946]');

  const sectionCls =
    'px-3 pt-1.5 pb-0.5 text-[10px] font-semibold uppercase tracking-wide ' +
    (isClassic ? 'text-[#6c727f]' : 'text-[#7f8798]');

  const divCls = isClassic ? 'my-1 border-t border-[#d8dbe1]' : 'my-1 border-t border-[#2a2e38]';

  const run = (fn: () => void) => {
    setOpenMenu(null);
    setOpenSub(null);
    fn();
  };

  const checkMark = (on: boolean) => (
    <span className="inline-block w-3.5 text-center font-bold">{on ? '✓' : ''}</span>
  );

  return (
    <div
      ref={barRef}
      className={`h-[26px] flex items-center justify-between px-2 border-b select-none transition-colors ${
        isClassic
          ? 'bg-[#ececef] border-[#b4b7be] text-[#1c1f24]'
          : 'bg-[#181a1f] border-[#2a2e37] text-[#e6e8ec]'
      }`}
    >
      {/* Left: Melodyne & Vovious Studio Menu Items */}
      <div className="flex items-center gap-0.5">
        <div className="relative">
          <button onClick={() => toggleMenu('settings')} className={menuBtnCls('settings')}>
            Settings
          </button>
          {openMenu === 'settings' && (
            <div className={panelCls}>
              <div className={sectionCls}>Hiển thị &amp; Giao diện</div>
              <button className={itemCls} onClick={() => run(onToggleTrackList)}>
                <span className="flex items-center gap-1.5">
                  {checkMark(showTrackList)}
                  <span>Hiện danh sách Track</span>
                </span>
              </button>
              <button className={itemCls} onClick={() => run(onToggleOriginalNotes)}>
                <span className="flex items-center gap-1.5">
                  {checkMark(showOriginalNotes)}
                  <span>Hiện nốt gốc (màu xám)</span>
                </span>
              </button>
              <button className={itemCls} onClick={() => run(onToggleTheme)}>
                <span className="flex items-center gap-1.5">
                  {checkMark(!isClassic)}
                  <span>Giao diện tối (Dark Studio)</span>
                </span>
              </button>
              <button className={itemCls} onClick={() => run(onOpenAppearance)}>
                <span>Màu sắc, Sáng tối &amp; Tương phản...</span>
              </button>

              <div className={divCls} />
              <div className={sectionCls}>Phát lại &amp; Chỉnh sửa</div>
              <button className={itemCls} onClick={() => run(onToggleNoteAudition)}>
                <span className="flex items-center gap-1.5">
                  {checkMark(noteAuditionEnabled)}
                  <span>Nghe thử nốt khi chỉnh</span>
                </span>
              </button>
              <button className={itemCls} onClick={() => run(onToggleSolo)}>
                <span className="flex items-center gap-1.5">
                  {checkMark(isSolo)}
                  <span>Chế độ Solo vocal (S)</span>
                </span>
              </button>
              <button className={itemCls} onClick={() => run(onToggleSnapToScale)}>
                <span className="flex items-center gap-1.5">
                  {checkMark(snapToScale)}
                  <span>Khóa theo thang âm (#)</span>
                </span>
              </button>

              <div className={divCls} />
              <div className={sectionCls}>Âm thanh &amp; Tệp</div>
              <button className={itemCls} disabled={!hasNotes} onClick={() => run(onAutoDetectKey)}>
                <span>Tự nhận diện Key &amp; Scale</span>
              </button>
              <button className={itemCls} onClick={() => run(onImportAudio)}>
                <span>Mở file Audio (WAV/MP3)...</span>
              </button>
              <button className={itemCls} onClick={() => run(onToggleRecord)}>
                <span>Thu âm trực tiếp qua Mic</span>
              </button>
              <button className={itemCls} onClick={() => run(onExportWav)}>
                <span>Xuất WAV 24-bit Offline</span>
              </button>
              <button className={itemCls} onClick={() => run(onOpenVstExport)}>
                <span>Xuất VST3 cho Cubase (GitHub)...</span>
              </button>

              <div className={divCls} />
              <button className={itemCls} onClick={() => run(onResetUiSettings)}>
                <span>Đặt lại cài đặt mặc định</span>
              </button>
            </div>
          )}
        </div>

        <div className="relative">
          <button onClick={() => toggleMenu('edit')} className={menuBtnCls('edit')}>
            Edit
          </button>
          {openMenu === 'edit' && (
            <div className={panelCls}>
              <button className={itemCls} disabled={!canUndo} onClick={() => run(onUndo)}>
                <span>Hoàn tác (Undo)</span>
                <span className="opacity-55 font-mono text-[10px]">Ctrl+Z</span>
              </button>
              <button className={itemCls} disabled={!canRedo} onClick={() => run(onRedo)}>
                <span>Làm lại (Redo)</span>
                <span className="opacity-55 font-mono text-[10px]">Ctrl+Y</span>
              </button>

              <div className={divCls} />
              <div
                className="relative"
                onMouseEnter={() => setOpenSub('select')}
                onMouseLeave={() => setOpenSub((s) => (s === 'select' ? null : s))}
              >
                <button className={itemCls} onClick={() => setOpenSub((s) => (s === 'select' ? null : 'select'))}>
                  <span>Chọn nốt</span>
                  <span className="opacity-65 text-[10px]">▸</span>
                </button>
                {openSub === 'select' && (
                  <div className={subPanelCls}>
                    <button className={itemCls} disabled={!hasNotes} onClick={() => run(onSelectAll)}>
                      <span>Chọn tất cả nốt</span>
                      <span className="opacity-55 font-mono text-[10px]">Ctrl+A</span>
                    </button>
                    <button className={itemCls} disabled={selectedCount === 0} onClick={() => run(onSelectNone)}>
                      <span>Bỏ chọn</span>
                    </button>
                    <button className={itemCls} disabled={!hasNotes} onClick={() => run(onInvertSelection)}>
                      <span>Đảo vùng chọn</span>
                    </button>
                    <button
                      className={itemCls}
                      disabled={!hasNotes || scaleType === 'chromatic'}
                      onClick={() => run(onSelectOutOfScale)}
                    >
                      <span>Chọn nốt lệch thang âm</span>
                    </button>
                    <button className={itemCls} disabled={!hasNotes} onClick={() => run(onSelectUnedited)}>
                      <span>Chọn nốt chưa chỉnh</span>
                    </button>
                  </div>
                )}
              </div>

              <div className={divCls} />
              <button className={itemCls} disabled={!hasNotes} onClick={() => run(onSnapToScale)}>
                <span>Căn vào thang âm / nửa cung</span>
              </button>
              <button className={itemCls} disabled={!hasNotes} onClick={() => run(() => onTranspose(1))}>
                <span>Tăng +1 nửa cung (+1 st)</span>
              </button>
              <button className={itemCls} disabled={!hasNotes} onClick={() => run(() => onTranspose(-1))}>
                <span>Giảm -1 nửa cung (-1 st)</span>
              </button>
              <button className={itemCls} disabled={!hasNotes} onClick={() => run(() => onTranspose(12))}>
                <span>Tăng +1 quãng tám (+12 st)</span>
              </button>
              <button className={itemCls} disabled={!hasNotes} onClick={() => run(() => onTranspose(-12))}>
                <span>Giảm -1 quãng tám (-12 st)</span>
              </button>

              <div className={divCls} />
              <button className={itemCls} disabled={!hasNotes} onClick={() => run(onFlattenDriftAndVibrato)}>
                <span>Làm phẳng Drift &amp; Vibrato (0%)</span>
              </button>
              <button className={itemCls} disabled={!hasNotes} onClick={() => run(onRestoreNaturalDriftAndVibrato)}>
                <span>Khôi phục Drift &amp; Vibrato (100%)</span>
              </button>

              <div className={divCls} />
              <button className={itemCls} disabled={!hasNotes} onClick={() => run(onSplitAtPlayhead)}>
                <span>Cắt nốt tại kim phát (Playhead)</span>
              </button>
              <button
                className={itemCls}
                disabled={selectedCount < 2}
                onClick={() => run(onMergeSelectedAdjacent)}
              >
                <span>Gộp các nốt liền kề đang chọn</span>
              </button>

              <div className={divCls} />
              <div
                className="relative"
                onMouseEnter={() => setOpenSub('reset')}
                onMouseLeave={() => setOpenSub((s) => (s === 'reset' ? null : s))}
              >
                <button className={itemCls} onClick={() => setOpenSub((s) => (s === 'reset' ? null : 'reset'))}>
                  <span>Đặt lại chỉnh sửa</span>
                  <span className="opacity-65 text-[10px]">▸</span>
                </button>
                {openSub === 'reset' && (
                  <div className={subPanelCls}>
                    <button className={itemCls} disabled={!hasNotes} onClick={() => run(onResetPitchOnly)}>
                      <span>Chỉ đặt lại cao độ (Pitch)</span>
                    </button>
                    <button className={itemCls} disabled={!hasNotes} onClick={() => run(onResetFormantAndLevel)}>
                      <span>Chỉ đặt lại Formant &amp; Âm lượng</span>
                    </button>
                    <button className={itemCls} disabled={!hasNotes} onClick={() => run(onResetTimingOnly)}>
                      <span>Chỉ đặt lại thời gian (Timing)</span>
                    </button>
                    <button className={itemCls} disabled={!hasNotes} onClick={() => run(onResetExpressionOnly)}>
                      <span>Chỉ đặt lại Drift / Vibrato / Curve</span>
                    </button>
                    <div className={divCls} />
                    <button className={itemCls} disabled={!hasNotes} onClick={() => run(onResetAll)}>
                      <span>Khôi phục tất cả nốt gốc</span>
                    </button>
                  </div>
                )}
              </div>

              <div className={divCls} />
              <button className={itemCls} disabled={selectedCount === 0} onClick={() => run(onDeleteSelected)}>
                <span>Xóa nốt đang chọn</span>
                <span className="opacity-55 font-mono text-[10px]">Del</span>
              </button>
            </div>
          )}
        </div>

        <div className="relative">
          <button onClick={() => toggleMenu('algorithm')} className={menuBtnCls('algorithm')}>
            Algorithm
          </button>
          {openMenu === 'algorithm' && (
            <div className={panelCls}>
              <button className={itemCls} onClick={() => run(() => onAlgorithmChange('melodic'))}>
                <span className="flex items-center gap-1.5">
                  {checkMark(algorithm === 'melodic')}
                  <span>Melodic (Vocal)</span>
                </span>
              </button>
              <button className={itemCls} onClick={() => run(() => onAlgorithmChange('universal'))}>
                <span className="flex items-center gap-1.5">
                  {checkMark(algorithm === 'universal')}
                  <span>Universal</span>
                </span>
              </button>
              <button className={itemCls} onClick={() => run(() => onAlgorithmChange('percussive'))}>
                <span className="flex items-center gap-1.5">
                  {checkMark(algorithm === 'percussive')}
                  <span>Percussive</span>
                </span>
              </button>
            </div>
          )}
        </div>

        <div className="relative">
          <button onClick={() => toggleMenu('options')} className={menuBtnCls('options')}>
            Options
          </button>
          {openMenu === 'options' && (
            <div className={panelCls}>
              <button className={itemCls} disabled={!hasNotes} onClick={() => run(onAutoDetectKey)}>
                <span>Tự nhận diện Key &amp; Scale</span>
              </button>
              <button className={itemCls} onClick={() => run(onToggleTheme)}>
                <span>{isClassic ? 'Chuyển nền tối (Dark Mode)' : 'Chuyển nền sáng (Melodyne Classic)'}</span>
              </button>
              <button className={itemCls} onClick={() => run(onOpenAppearance)}>
                <span>Màu sắc, Sáng tối &amp; Tương phản...</span>
              </button>
              <div className={divCls} />
              <button className={itemCls} onClick={() => run(() => onLoadDemo('pop'))}>
                <span>Tải mẫu: Pop Lead (C Major)</span>
              </button>
              <button className={itemCls} onClick={() => run(() => onLoadDemo('ballad'))}>
                <span>Tải mẫu: Ballad (A Minor)</span>
              </button>
              <button className={itemCls} onClick={() => run(() => onLoadDemo('rnb'))}>
                <span>Tải mẫu: R&amp;B Run (F Major)</span>
              </button>
            </div>
          )}
        </div>

        <div className="relative">
          <button onClick={() => toggleMenu('help')} className={menuBtnCls('help')}>
            Help
          </button>
          {openMenu === 'help' && (
            <div className={panelCls}>
              <div className="px-3 py-2 text-[11px] leading-relaxed opacity-85 space-y-0.5">
                <p className="font-semibold mb-1">Phím tắt MeLửa-dyne</p>
                <p>Space (tắt Solo): Phát chung nhạc</p>
                <p>Space (bật S): Nghe riêng vocal</p>
                <p>Nhấn đúp vùng trống: Phát / Dừng tại điểm đó</p>
                <p>Công cụ Cắt: Nhấn đúp để cắt hoặc gộp</p>
                <p>Đè chuột phải + kéo: chọn công cụ nhanh</p>
                <p>Alt + kéo: chỉnh mịn cents</p>
                <p>
                  {formatShortcutKey(toolShortcuts.main)}–{formatShortcutKey(toolShortcuts.split)}: công cụ chính  |  {formatShortcutKey(toolShortcuts.draw)}: vẽ line Vovious
                </p>
              </div>
            </div>
          )}
        </div>
      </div>

      {/* Right: Classic MeLửa-dyne studio wordmark — red "Lửa" only + synced version */}
      <div className="flex items-center gap-1 pr-2 whitespace-nowrap shrink-0">
        <span
          className={`font-display text-[12px] font-bold tracking-tight ${
            isClassic ? 'text-[#242830]' : 'text-[#f2f4f7]'
          }`}
        >
          Me<span className={isClassic ? 'text-[#dc2626]' : 'text-[#ef4444]'}>Lửa</span>-dyne
        </span>
        <span
          className={`text-[11px] font-normal ${
            isClassic ? 'text-[#555b66]' : 'text-[#8e96a6]'
          }`}
        >
          studio
        </span>
        <span
          className={`ml-0.5 font-mono text-[9.5px] ${
            isClassic ? 'text-[#727885]' : 'text-[#6b7280]'
          }`}
        >
          v1.2.6
        </span>
      </div>
    </div>
  );
};
