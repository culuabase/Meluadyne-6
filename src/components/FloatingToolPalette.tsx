import React, { useEffect, useRef } from 'react';
import { ToolMode } from '../types/pitch';
import { MELODYNE_TOOLS, MelodyneToolIcon } from './MelodyneToolIcons';

interface FloatingToolPaletteProps {
  x: number;
  y: number;
  activeTool: ToolMode;
  onSelect: (tool: ToolMode) => void;
  onClose: () => void;
}

/**
 * Exact 3-row classic Melodyne right-click hold-drag-release tool palette.
 */
const PALETTE_GRID: Array<Array<ToolMode | null>> = [
  ['main', 'pitch', 'formant', 'amplitude', 'timing', 'split'],
  ['pan', 'modulation', 'draw', 'fade', 'attack', null],
  ['zoom', 'drift', null, 'sibilant', null, null],
];

const HAS_SUB = new Set<ToolMode>(['main', 'pitch', 'amplitude', 'timing', 'split']);
const TOOL_LABEL_MAP = new Map<ToolMode, string>(MELODYNE_TOOLS.map((t) => [t.id, t.label]));

export const FloatingToolPalette: React.FC<FloatingToolPaletteProps> = ({
  x,
  y,
  activeTool,
  onSelect,
  onClose,
}) => {
  const containerRef = useRef<HTMLDivElement>(null);
  const labelRef = useRef<HTMLDivElement>(null);
  const hoveredBtnRef = useRef<HTMLButtonElement | null>(null);
  const hoveredToolRef = useRef<ToolMode | null>(null);
  const draggedRef = useRef(false);
  const startPosRef = useRef({ x, y });

  const onSelectRef = useRef(onSelect);
  const onCloseRef = useRef(onClose);
  onSelectRef.current = onSelect;
  onCloseRef.current = onClose;

  useEffect(() => {
    const clearHighlight = () => {
      if (hoveredBtnRef.current) {
        hoveredBtnRef.current.removeAttribute('data-hovered');
        hoveredBtnRef.current = null;
      }
      hoveredToolRef.current = null;
    };

    const setHighlightFromPoint = (clientX: number, clientY: number) => {
      const el = document.elementFromPoint(clientX, clientY);
      const btn = el ? (el.closest('button[data-tool-id]') as HTMLButtonElement | null) : null;

      if (btn !== hoveredBtnRef.current) {
        if (hoveredBtnRef.current) {
          hoveredBtnRef.current.removeAttribute('data-hovered');
        }
        hoveredBtnRef.current = btn;
        if (btn) {
          btn.setAttribute('data-hovered', 'true');
          const id = btn.getAttribute('data-tool-id') as ToolMode;
          hoveredToolRef.current = id;
          if (labelRef.current) {
            labelRef.current.textContent = TOOL_LABEL_MAP.get(id) ?? id;
          }
        } else {
          hoveredToolRef.current = null;
          if (labelRef.current) {
            labelRef.current.textContent = 'Kéo tới công cụ rồi thả chuột phải';
          }
        }
      }
    };

    setHighlightFromPoint(startPosRef.current.x, startPosRef.current.y);

    const onMove = (e: PointerEvent) => {
      const dx = e.clientX - startPosRef.current.x;
      const dy = e.clientY - startPosRef.current.y;
      if (!draggedRef.current && dx * dx + dy * dy >= 25) {
        draggedRef.current = true;
      }
      setHighlightFromPoint(e.clientX, e.clientY);
    };

    const onUp = (e: PointerEvent) => {
      if (e.button === 2) {
        setHighlightFromPoint(e.clientX, e.clientY);
        const picked = hoveredToolRef.current;
        if (draggedRef.current) {
          if (picked) onSelectRef.current(picked);
        } else {
          // Single quick right-click returns straight to the Main pointer tool
          onSelectRef.current('main');
        }
        onCloseRef.current();
      }
    };

    const onDown = (e: PointerEvent) => {
      if (e.button === 0 && containerRef.current && !containerRef.current.contains(e.target as Node)) {
        onCloseRef.current();
      }
    };

    const onKey = (e: KeyboardEvent) => {
      if (e.key === 'Escape') onCloseRef.current();
    };

    window.addEventListener('pointermove', onMove, { passive: true });
    window.addEventListener('pointerup', onUp);
    window.addEventListener('pointerdown', onDown);
    window.addEventListener('keydown', onKey);
    return () => {
      clearHighlight();
      window.removeEventListener('pointermove', onMove);
      window.removeEventListener('pointerup', onUp);
      window.removeEventListener('pointerdown', onDown);
      window.removeEventListener('keydown', onKey);
    };
  }, []);

  // Align the grid right around the cursor so minimal drag reaches every tool
  const safeLeft = Math.max(8, Math.min(window.innerWidth - 252, x - 20));
  const safeTop = Math.max(36, Math.min(window.innerHeight - 132, y - 20));

  return (
    <div
      ref={containerRef}
      className="fixed z-50 select-none"
      style={{ left: safeLeft, top: safeTop }}
      onContextMenu={(e) => e.preventDefault()}
    >
      {/* Tooltip sits above grid without pushing buttons down */}
      <div
        ref={labelRef}
        className="absolute bottom-full left-0 mb-1 rounded-[2px] border border-[#5f646e] bg-[#181a1f]/95 px-2 py-0.5 text-[11px] font-medium text-[#f5f7fa] shadow-md pointer-events-none whitespace-nowrap"
      >
        Kéo tới công cụ rồi thả chuột phải
      </div>

      <div className="grid grid-cols-6 gap-0 rounded-[2px] shadow-[0_12px_30px_rgba(0,0,0,0.45)]">
        {PALETTE_GRID.flatMap((row, rIdx) =>
          row.map((toolId, cIdx) => {
            if (!toolId) {
              return <div key={`${rIdx}_${cIdx}`} className="w-10 h-10 pointer-events-none" />;
            }
            const meta = MELODYNE_TOOLS.find((t) => t.id === toolId);
            const active = activeTool === toolId;
            return (
              <button
                key={toolId}
                type="button"
                data-tool-id={toolId}
                title={meta ? `${meta.label} (${meta.shortcut})` : toolId}
                onClick={() => {
                  onSelect(toolId);
                  onClose();
                }}
                className={`melodyne-tool-btn relative w-10 h-10 flex items-center justify-center border border-[#747982] -ml-[1px] -mt-[1px] ${
                  active
                    ? 'z-10 bg-white text-[#111317] shadow-[inset_0_0_0_2px_#e67e32]'
                    : 'bg-gradient-to-b from-[#f1f2f4] via-[#e2e4e8] to-[#cacdd3] text-[#17191e]'
                }`}
              >
                <MelodyneToolIcon id={toolId} className="w-[20px] h-[20px] pointer-events-none" />
                {HAS_SUB.has(toolId) && (
                  <span
                    aria-hidden="true"
                    className="pointer-events-none absolute right-[3px] bottom-[3px] w-0 h-0 border-l-[3px] border-l-transparent border-t-[3px] border-t-[#1d2026]"
                  />
                )}
              </button>
            );
          })
        )}
      </div>
    </div>
  );
};
