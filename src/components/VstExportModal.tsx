import React, { useEffect, useMemo, useState } from 'react';
import { Check, Copy, Download, X } from 'lucide-react';
import { VstExportConfig } from '../types/pitch';
import {
  downloadJuceVstZip,
  generateJuceVstProjectFiles,
  loadSavedPluginCode,
  loadSavedVstVersion,
} from '../utils/vstExporter';

interface VstExportModalProps {
  open: boolean;
  onClose: () => void;
}

export const VstExportModal: React.FC<VstExportModalProps> = ({ open, onClose }) => {
  const [config, setConfig] = useState<VstExportConfig>(() => ({
    pluginName: 'MeLửa-dyne',
    manufacturer: 'LocalAudio',
    manufacturerCode: 'LocA',
    pluginCode: loadSavedPluginCode(),
    version: loadSavedVstVersion(),
    sampleRateDefault: 48000,
    includeFormant: true,
    includeScaleQuantizer: true,
    includeMidiOut: false,
    includeAraNotes: true,
    enableAra2: true,
    includeGithubWorkflow: true,
  }));

  const [lastExport, setLastExport] = useState<string | null>(null);

  useEffect(() => {
    if (open) {
      setConfig((prev) => ({
        ...prev,
        version: loadSavedVstVersion(),
        pluginCode: loadSavedPluginCode(),
      }));
    }
  }, [open]);

  const files = useMemo(() => generateJuceVstProjectFiles(config), [config]);
  const [activePath, setActivePath] = useState<string>('README_GITHUB_BUILD.md');
  const [copied, setCopied] = useState(false);
  const [downloading, setDownloading] = useState(false);

  if (!open) return null;

  const currentFile = files.find((f) => f.path === activePath) ?? files[0];

  const handleCopy = async () => {
    try {
      await navigator.clipboard.writeText(currentFile.content);
      setCopied(true);
      setTimeout(() => setCopied(false), 1600);
    } catch {
      // Clipboard blocked in restricted contexts
    }
  };

  const handleDownloadZip = async () => {
    setDownloading(true);
    try {
      const result = await downloadJuceVstZip(config);
      setLastExport(
        `Đã xuất: ${result.zipName} (lần sau tự tăng lên v${result.nextVersion} · ID ${result.nextPluginCode})`
      );
      setConfig((prev) => ({
        ...prev,
        version: result.nextVersion,
        pluginCode: result.nextPluginCode,
      }));
    } finally {
      setDownloading(false);
    }
  };

  return (
    <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/70 p-4">
      <div className="w-full max-w-5xl max-h-[88vh] flex flex-col rounded-lg border border-[#323743] bg-[#181a1f] shadow-2xl overflow-hidden">
        {/* Header */}
        <div className="flex items-center justify-between px-5 py-4 border-b border-[#2a2e37] bg-[#1a1c21]">
          <div>
            <h2 className="font-display text-base font-semibold text-[#f5f7fa]">
              Xuất Plugin ARA2 / VST3 cho Cubase (Build sẵn trên GitHub Actions)
            </h2>
            <p className="mt-0.5 text-xs text-[#8b92a1]">
              Tích hợp sẵn JUCE 7.0.12 + Celemony ARA_SDK 2.2.0 + workflow GitHub Actions tự biên dịch file .vst3 cho Windows và macOS.
            </p>
          </div>
          <button
            onClick={onClose}
            aria-label="Đóng"
            className="p-2 rounded text-[#8b92a1] hover:text-white hover:bg-[#262a33] transition-colors"
          >
            <X className="w-4 h-4" />
          </button>
        </div>

        {/* Config Bar */}
        <div className="grid grid-cols-2 sm:grid-cols-7 gap-3 px-5 py-3.5 border-b border-[#2a2e37] bg-[#15171b] items-end">
          <label className="space-y-1 col-span-2 sm:col-span-2">
            <span className="block text-[11px] text-[#8b92a1]">Tên Plugin</span>
            <input
              type="text"
              value={config.pluginName}
              onChange={(e) => setConfig({ ...config, pluginName: e.target.value })}
              className="w-full h-8 rounded border border-[#2d323d] bg-[#1d2026] px-2.5 text-xs text-[#f5f7fa] focus:border-[#e67e32] focus:outline-none"
            />
          </label>
          <label className="space-y-1">
            <span className="block text-[11px] text-[#8b92a1]">Nhà phát triển</span>
            <input
              type="text"
              value={config.manufacturer}
              onChange={(e) => setConfig({ ...config, manufacturer: e.target.value })}
              className="w-full h-8 rounded border border-[#2d323d] bg-[#1d2026] px-2.5 text-xs text-[#f5f7fa] focus:border-[#e67e32] focus:outline-none"
            />
          </label>
          <label className="space-y-1">
            <span className="block text-[11px] text-[#8b92a1]">Phiên bản</span>
            <input
              type="text"
              value={config.version}
              onChange={(e) => setConfig({ ...config, version: e.target.value })}
              className="w-full h-8 rounded border border-[#2d323d] bg-[#1d2026] px-2.5 font-mono text-xs text-[#f5a05a] focus:border-[#e67e32] focus:outline-none"
            />
          </label>
          <label className="space-y-1">
            <span className="block text-[11px] text-[#8b92a1]">Plugin ID</span>
            <input
              type="text"
              maxLength={4}
              value={config.pluginCode}
              onChange={(e) => setConfig({ ...config, pluginCode: e.target.value })}
              className="w-full h-8 rounded border border-[#2d323d] bg-[#1d2026] px-2.5 font-mono text-xs text-[#f5f7fa] focus:border-[#e67e32] focus:outline-none"
            />
          </label>
          <button
            type="button"
            onClick={() => setConfig({ ...config, enableAra2: !config.enableAra2 })}
            className={`h-8 px-2.5 rounded border text-xs font-medium whitespace-nowrap transition-colors ${
              config.enableAra2
                ? 'border-[#e67e32] bg-[#e67e32]/15 text-[#f5a05a]'
                : 'border-[#2d323d] bg-[#1d2026] text-[#9aa1b0] hover:text-white'
            }`}
          >
            {config.enableAra2 ? 'Chế độ: ARA2' : 'Chế độ: VST3 FX'}
          </button>
          <button
            type="button"
            onClick={() => setConfig({ ...config, includeGithubWorkflow: !config.includeGithubWorkflow })}
            className={`h-8 px-2.5 rounded border text-xs font-medium whitespace-nowrap transition-colors ${
              config.includeGithubWorkflow
                ? 'border-[#3da376]/70 bg-[#3da376]/15 text-[#77d4a8]'
                : 'border-[#2d323d] bg-[#1d2026] text-[#9aa1b0] hover:text-white'
            }`}
          >
            {config.includeGithubWorkflow ? 'GitHub CI: Bật' : 'GitHub CI: Tắt'}
          </button>
        </div>

        {/* File Tree & Code Preview */}
        <div className="flex flex-1 min-h-0 flex-col sm:flex-row">
          <div className="w-full sm:w-64 shrink-0 border-b sm:border-b-0 sm:border-r border-[#2a2e37] bg-[#16181c] overflow-y-auto py-2">
            {files.map((file) => {
              const active = file.path === currentFile.path;
              return (
                <button
                  key={file.path}
                  onClick={() => setActivePath(file.path)}
                  className={`w-full px-3.5 py-2 text-left font-mono text-[11px] truncate transition-colors ${
                    active
                      ? 'bg-[#e67e32]/15 text-[#f5a05a] font-medium'
                      : 'text-[#9aa1b0] hover:text-white hover:bg-[#20232a]'
                  }`}
                >
                  {file.path}
                </button>
              );
            })}
          </div>

          <div className="flex-1 min-w-0 flex flex-col bg-[#111215]">
            <div className="flex items-center justify-between px-4 py-2 border-b border-[#252932]">
              <span className="font-mono text-xs text-[#cfd4de]">{currentFile.path}</span>
              <button
                onClick={handleCopy}
                className="flex items-center gap-1.5 px-2.5 py-1 rounded border border-[#2e3340] bg-[#1b1e24] text-[11px] text-[#cfd4de] hover:text-white transition-colors"
              >
                {copied ? <Check className="w-3 h-3 text-[#5cc295]" /> : <Copy className="w-3 h-3" />}
                <span>{copied ? 'Đã sao chép' : 'Sao chép'}</span>
              </button>
            </div>
            <pre className="flex-1 overflow-auto p-4 font-mono text-[11.5px] leading-relaxed text-[#cfd6e4] whitespace-pre">
              {currentFile.content}
            </pre>
          </div>
        </div>

        {/* Footer */}
        <div className="flex flex-wrap items-center justify-between gap-3 px-5 py-3.5 border-t border-[#2a2e37] bg-[#1a1c21]">
          <p className="text-xs text-[#8b92a1]">
            {lastExport
              ? lastExport
              : `Gồm ${files.length} file · sẽ xuất v${config.version} với tên thư mục kèm phiên bản & thời gian để không bị trùng.`}
          </p>
          <div className="flex items-center gap-2">
            <button
              onClick={onClose}
              className="px-4 py-2 rounded text-xs font-medium text-[#9aa1b0] hover:text-white transition-colors"
            >
              Đóng
            </button>
            <button
              onClick={handleDownloadZip}
              disabled={downloading}
              className="flex items-center gap-2 px-4 py-2 rounded bg-[#e67e32] text-[#131417] text-xs font-semibold hover:bg-[#f09045] disabled:opacity-50 transition-colors"
            >
              <Download className="w-3.5 h-3.5" />
              <span>{downloading ? 'Đang đóng gói...' : 'Tải project ARA2 + GitHub (.zip)'}</span>
            </button>
          </div>
        </div>
      </div>
    </div>
  );
};
