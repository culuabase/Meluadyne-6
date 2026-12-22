import React, { useState } from 'react';
import { Palette, RotateCcw, Sun, Moon, X } from 'lucide-react';
import { CanvasTheme } from '../types/pitch';
import {
  APPEARANCE_PRESETS,
  AppearancePreset,
  AppearanceSettings,
  getHueColorName,
  getNoteHueColorName,
  NOTE_COLOR_SWATCHES,
} from '../utils/appearance';

interface AppearanceModalProps {
  open: boolean;
  canvasTheme: CanvasTheme;
  appearance: AppearanceSettings;
  onChange: (next: AppearanceSettings) => void;
  onApplyPreset: (preset: AppearancePreset) => void;
  onToggleTheme: () => void;
  onReset: () => void;
  onClose: () => void;
}

interface SliderRowProps {
  label: string;
  value: number;
  min: number;
  max: number;
  unit: string;
  suffixText?: string;
  showSign?: boolean;
  isClassic: boolean;
  onChange: (val: number) => void;
}

const SliderRow: React.FC<SliderRowProps> = ({
  label,
  value,
  min,
  max,
  unit,
  suffixText,
  showSign,
  isClassic,
  onChange,
}) => {
  const formatted = `${showSign && value > 0 ? '+' : ''}${Math.round(value)}${unit}${suffixText ? ` · ${suffixText}` : ''}`;
  return (
    <div className="space-y-1">
      <div className="flex items-center justify-between text-[11px]">
        <span className={isClassic ? 'text-[#3c414c]' : 'text-[#b8becb]'}>{label}</span>
        <span className={`font-mono font-semibold ${isClassic ? 'text-[#1c1f24]' : 'text-white'}`}>
          {formatted}
        </span>
      </div>
      <input
        type="range"
        min={min}
        max={max}
        value={Math.round(value)}
        onChange={(e) => onChange(Number(e.target.value))}
        className="w-full h-1.5 rounded-full accent-[#e67e32] cursor-pointer"
      />
    </div>
  );
};

const LANG_KEY = 'meluadyne_appearance_lang';

export const AppearanceModal: React.FC<AppearanceModalProps> = ({
  open,
  canvasTheme,
  appearance,
  onChange,
  onApplyPreset,
  onToggleTheme,
  onReset,
  onClose,
}) => {
  const [lang, setLang] = useState<'vi' | 'en'>(() => {
    try {
      return localStorage.getItem(LANG_KEY) === 'en' ? 'en' : 'vi';
    } catch {
      return 'vi';
    }
  });

  if (!open) return null;
  const isClassic = canvasTheme === 'classic';
  const isVi = lang === 'vi';

  const toggleLang = () => {
    const next = isVi ? 'en' : 'vi';
    setLang(next);
    try {
      localStorage.setItem(LANG_KEY, next);
    } catch {
      // ignore storage errors
    }
  };

  const update = (patch: Partial<AppearanceSettings>) => {
    onChange({
      ...appearance,
      ...patch,
      presetId: 'custom',
    });
  };

  return (
    <div
      className="fixed right-4 top-20 z-50 w-[340px] max-h-[calc(100vh-100px)] overflow-y-auto rounded-[8px] border shadow-2xl select-none transition-colors"
      style={{
        backgroundColor: isClassic ? 'rgba(246, 247, 249, 0.96)' : 'rgba(25, 28, 34, 0.96)',
        borderColor: isClassic ? '#b4b8c2' : '#353a46',
      }}
    >
      {/* Header */}
      <div
        className={`flex items-center justify-between px-3.5 py-2.5 border-b ${
          isClassic ? 'border-[#d6d9e0]' : 'border-[#2c313c]'
        }`}
      >
        <div className="flex items-center gap-2">
          <Palette className="w-4 h-4 text-[#e67e32]" />
          <span className={`text-[12.5px] font-bold ${isClassic ? 'text-[#1c1f24]' : 'text-white'}`}>
            {isVi ? 'Màu sắc, Sáng tối & Tương phản' : 'Appearance & Colors'}
          </span>
        </div>
        <div className="flex items-center gap-1">
          <button
            onClick={toggleLang}
            className={`px-1.5 py-0.5 text-[10px] font-bold rounded border transition-colors ${
              isClassic
                ? 'border-[#c3c7d0] bg-white text-[#1c1f24] hover:border-[#e67e32]'
                : 'border-[#3a404e] bg-[#22262f] text-[#e6e8ec] hover:border-[#e67e32]'
            }`}
            title={isVi ? 'Chuyển sang tiếng Anh' : 'Switch to Vietnamese'}
          >
            {isVi ? 'VI' : 'EN'}
          </button>
          <button
            onClick={onClose}
            className={`p-1 rounded hover:bg-[#e67e32]/20 transition-colors ${
              isClassic ? 'text-[#4b515e]' : 'text-[#a3abb8]'
            }`}
            title={isVi ? 'Đóng' : 'Close'}
          >
            <X className="w-3.5 h-3.5" />
          </button>
        </div>
      </div>

      <div className="p-3.5 space-y-4">
        {/* Presets Grid */}
        <div className="space-y-2">
          <div className="flex items-center justify-between">
            <span
              className={`text-[10.5px] font-semibold uppercase tracking-wide ${
                isClassic ? 'text-[#626875]' : 'text-[#8890a0]'
              }`}
            >
              {isVi ? 'Mẫu màu có sẵn' : 'Presets'}
            </span>
            <button
              onClick={onToggleTheme}
              className={`flex items-center gap-1 px-2 py-0.5 text-[10.5px] font-medium rounded border transition-colors ${
                isClassic
                  ? 'bg-white border-[#c3c7d0] text-[#22262e] hover:border-[#e67e32]'
                  : 'bg-[#22262f] border-[#3a404e] text-[#e0e4ec] hover:border-[#e67e32]'
              }`}
            >
              {isClassic ? <Sun className="w-3 h-3 text-[#d97706]" /> : <Moon className="w-3 h-3 text-[#fbbf24]" />}
              <span>{isClassic ? (isVi ? 'Nền sáng' : 'Light') : isVi ? 'Nền tối' : 'Dark'}</span>
            </button>
          </div>

          <div className="grid grid-cols-2 gap-1.5">
            {APPEARANCE_PRESETS.map((preset) => {
              const active = appearance.presetId === preset.id;
              return (
                <button
                  key={preset.id}
                  onClick={() => onApplyPreset(preset)}
                  className={`flex items-center gap-2 px-2 py-1.5 rounded-[5px] border text-left transition-all ${
                    active
                      ? 'border-[#e67e32] bg-[#e67e32]/15'
                      : isClassic
                        ? 'border-[#cfd3dc] bg-white/80 hover:border-[#9ca3b0]'
                        : 'border-[#313643] bg-[#20242c] hover:border-[#4b5263]'
                  }`}
                >
                  <span
                    className="w-5 h-5 rounded-[3px] shrink-0 border border-black/20 flex items-center justify-center"
                    style={{ backgroundColor: preset.swatchBg }}
                  >
                    <span
                      className="w-2.5 h-2 rounded-[2px]"
                      style={{ backgroundColor: preset.swatchNote }}
                    />
                  </span>
                  <span
                    className={`text-[11px] font-medium truncate ${
                      isClassic ? 'text-[#1e2228]' : 'text-[#e4e7ee]'
                    }`}
                  >
                    {isVi ? preset.label : preset.labelEn}
                  </span>
                </button>
              );
            })}
          </div>
        </div>

        <div className={`border-t ${isClassic ? 'border-[#dcdfe6]' : 'border-[#2c313c]'}`} />

        {/* Background Controls */}
        <div className="space-y-2.5">
          <div
            className={`text-[10.5px] font-semibold uppercase tracking-wide ${
              isClassic ? 'text-[#626875]' : 'text-[#8890a0]'
            }`}
          >
            {isVi ? 'Nền làm việc' : 'Background'}
          </div>
          <SliderRow
            label={isVi ? 'Độ sáng nền' : 'BG Brightness'}
            value={appearance.bgBrightness}
            min={-40}
            max={40}
            unit="%"
            showSign
            isClassic={isClassic}
            onChange={(bgBrightness) => update({ bgBrightness })}
          />
          <SliderRow
            label={isVi ? 'Độ tương phản nền' : 'BG Contrast'}
            value={appearance.bgContrast}
            min={50}
            max={160}
            unit="%"
            isClassic={isClassic}
            onChange={(bgContrast) => update({ bgContrast })}
          />
          <SliderRow
            label={isVi ? 'Màu ám nền' : 'BG Hue Tint'}
            value={appearance.bgHue}
            min={0}
            max={360}
            unit="°"
            suffixText={getHueColorName(appearance.bgHue, lang)}
            isClassic={isClassic}
            onChange={(bgHue) => update({ bgHue })}
          />
          <SliderRow
            label={isVi ? 'Mức độ ám màu nền' : 'BG Tint Strength'}
            value={appearance.bgTint}
            min={0}
            max={100}
            unit="%"
            isClassic={isClassic}
            onChange={(bgTint) => update({ bgTint })}
          />
        </div>

        <div className={`border-t ${isClassic ? 'border-[#dcdfe6]' : 'border-[#2c313c]'}`} />

        {/* Note Controls */}
        <div className="space-y-2.5">
          <div className="flex items-center justify-between">
            <span
              className={`text-[10.5px] font-semibold uppercase tracking-wide ${
                isClassic ? 'text-[#626875]' : 'text-[#8890a0]'
              }`}
            >
              {isVi ? 'Màu sắc nốt' : 'Notes'}
            </span>
            <span className={`text-[10.5px] font-medium ${isClassic ? 'text-[#525866]' : 'text-[#9aa2b1]'}`}>
              {getNoteHueColorName(appearance.noteHue, lang)}
            </span>
          </div>

          <div className="grid grid-cols-6 gap-1">
            {NOTE_COLOR_SWATCHES.map((sw) => {
              const selected = Math.abs(appearance.noteHue - sw.hue) <= 4;
              return (
                <button
                  key={sw.label}
                  onClick={() => update({ noteHue: sw.hue })}
                  title={isVi ? sw.label : sw.labelEn}
                  className="flex flex-col items-center gap-0.5 py-0.5 rounded hover:bg-[#e67e32]/10 transition-colors"
                >
                  <span
                    className={`w-6 h-6 rounded-full border-2 transition-transform hover:scale-110 ${
                      selected ? 'border-white ring-1 ring-[#e67e32] scale-105' : 'border-black/25'
                    }`}
                    style={{ backgroundColor: sw.color }}
                  />
                  <span
                    className={`text-[9.5px] leading-tight truncate max-w-full ${
                      selected
                        ? 'text-[#e67e32] font-bold'
                        : isClassic
                          ? 'text-[#4f5563]'
                          : 'text-[#9aa2b1]'
                    }`}
                  >
                    {isVi ? sw.label : sw.labelEn}
                  </span>
                </button>
              );
            })}
          </div>

          <SliderRow
            label={isVi ? 'Tông màu nốt' : 'Note Hue Shift'}
            value={appearance.noteHue}
            min={-180}
            max={180}
            unit="°"
            suffixText={getNoteHueColorName(appearance.noteHue, lang)}
            showSign
            isClassic={isClassic}
            onChange={(noteHue) => update({ noteHue })}
          />
          <SliderRow
            label={isVi ? 'Độ sáng nốt' : 'Note Brightness'}
            value={appearance.noteBrightness}
            min={60}
            max={140}
            unit="%"
            isClassic={isClassic}
            onChange={(noteBrightness) => update({ noteBrightness })}
          />
          <SliderRow
            label={isVi ? 'Độ tương phản nốt' : 'Note Contrast'}
            value={appearance.noteContrast}
            min={60}
            max={160}
            unit="%"
            isClassic={isClassic}
            onChange={(noteContrast) => update({ noteContrast })}
          />
          <SliderRow
            label={isVi ? 'Độ rực màu nốt' : 'Note Saturation'}
            value={appearance.noteSaturation}
            min={30}
            max={160}
            unit="%"
            isClassic={isClassic}
            onChange={(noteSaturation) => update({ noteSaturation })}
          />
        </div>

        {/* Footer */}
        <div
          className={`flex items-center justify-between pt-2.5 border-t ${
            isClassic ? 'border-[#dcdfe6]' : 'border-[#2c313c]'
          }`}
        >
          <button
            onClick={onReset}
            className={`flex items-center gap-1.5 px-2.5 py-1 text-[11.5px] rounded transition-colors ${
              isClassic
                ? 'text-[#3c414c] hover:bg-black/10'
                : 'text-[#b8becb] hover:bg-white/10'
            }`}
          >
            <RotateCcw className="w-3.5 h-3.5" />
            <span>{isVi ? 'Mặc định' : 'Reset'}</span>
          </button>
          <button
            onClick={onClose}
            className="px-3.5 py-1 text-[11.5px] font-bold rounded bg-[#e67e32] hover:bg-[#f28c3f] text-[#14161c] transition-colors"
          >
            {isVi ? 'Xong' : 'Done'}
          </button>
        </div>
      </div>
    </div>
  );
};
