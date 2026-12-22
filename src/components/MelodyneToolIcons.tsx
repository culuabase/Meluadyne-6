import React from 'react';
import { ToolMode } from '../types/pitch';

export const MELODYNE_TOOLS: Array<{
  id: ToolMode;
  label: string;
  shortcut: string;
  group: 'nav' | 'pitch' | 'formant' | 'amp' | 'time' | 'split';
}> = [
  { id: 'main', label: 'Main Tool (Chính)', shortcut: '1', group: 'nav' },
  { id: 'pitch', label: 'Pitch Tool (Cao độ)', shortcut: '2', group: 'pitch' },
  { id: 'formant', label: 'Formant Tool (Âm sắc)', shortcut: '3', group: 'formant' },
  { id: 'amplitude', label: 'Amplitude Tool (Âm lượng)', shortcut: '4', group: 'amp' },
  { id: 'timing', label: 'Time Tool (Nhịp)', shortcut: '5', group: 'time' },
  { id: 'split', label: 'Note Separation (Cắt nốt)', shortcut: '6', group: 'split' },
  { id: 'pan', label: 'Scroll / Hand (Kéo vùng)', shortcut: 'H', group: 'nav' },
  { id: 'modulation', label: 'Pitch Modulation (Vibrato)', shortcut: 'M', group: 'pitch' },
  { id: 'fade', label: 'Fade Tool (Chuyển tiếp)', shortcut: 'F', group: 'amp' },
  { id: 'attack', label: 'Attack Speed (Tốc độ đầu nốt)', shortcut: 'A', group: 'time' },
  { id: 'zoom', label: 'Zoom Tool (Phóng to / thu nhỏ)', shortcut: 'Z', group: 'nav' },
  { id: 'drift', label: 'Pitch Drift (Độ trôi cao độ)', shortcut: 'D', group: 'pitch' },
  { id: 'sibilant', label: 'Sibilant Balance (Cân âm gió)', shortcut: 'S', group: 'amp' },
  { id: 'draw', label: 'Brush Draw (Cọ vẽ cao độ)', shortcut: '7', group: 'pitch' },
];

export function MelodyneToolIcon({ id, className }: { id: ToolMode; className?: string }) {
  const props = {
    className: className ?? 'w-[18px] h-[18px]',
    viewBox: '0 0 24 24',
    fill: 'none',
    stroke: 'currentColor',
    strokeWidth: 1.85,
    strokeLinecap: 'round' as const,
    strokeLinejoin: 'round' as const,
  };

  switch (id) {
    case 'main':
      return (
        <svg {...props}>
          <path d="M6.5 3.5L17.5 12.8L12.3 13.7L15 19.6L12.4 20.7L9.8 14.8L6.5 18V3.5Z" fill="currentColor" stroke="none" />
        </svg>
      );
    case 'pitch':
      return (
        <svg {...props}>
          <path d="M12 3V7.5M9.5 5.6L12 3L14.5 5.6" />
          <path d="M12 21V16.5M9.5 18.4L12 21L14.5 18.4" />
          <ellipse cx="12" cy="12" rx="4.4" ry="2.5" strokeWidth={1.9} />
        </svg>
      );
    case 'modulation':
      return (
        <svg {...props}>
          <path d="M12 3V21M9.6 5.4L12 3L14.4 5.4M9.6 18.6L12 21L14.4 18.6" />
          <path d="M4.2 13C6.2 7.5 8.5 16.5 12 12C15.5 7.5 17.8 16.5 19.8 11" />
        </svg>
      );
    case 'drift':
      return (
        <svg {...props}>
          <path d="M4 15.2C6.8 15.2 8.8 9.2 12.2 9.2C15.6 9.2 17.4 14.8 20 14.8" />
          <path d="M6.2 4.5V10.5M4.4 8.7L6.2 10.5L8 8.7" />
          <path d="M17.8 19.5V13.5M16 15.3L17.8 13.5L19.6 15.3" />
        </svg>
      );
    case 'draw':
      return (
        <svg {...props}>
          <path d="M15.6 4.0L20.0 8.4L11.0 17.4L3.5 20.5L6.6 13.0L15.6 4.0Z" fill="currentColor" fillOpacity={0.16} />
          <path d="M15.6 4.0C16.8 2.8 18.8 2.8 20.0 4.0C21.2 5.2 21.2 7.2 20.0 8.4" />
          <path d="M13.8 5.8L18.2 10.2" />
          <path d="M6.6 13.0L11.0 17.4" />
          <path d="M5.2 16.4L3.5 20.5L7.6 18.8Z" fill="currentColor" stroke="none" />
          <path d="M10.8 20.8C13.6 18.2 16.6 22.6 20.6 19.2" strokeWidth={1.65} />
        </svg>
      );
    case 'formant':
      return (
        <svg {...props}>
          <path d="M3 18.5H21" strokeWidth={2} />
          <path d="M5.5 18.5V9.5M8.8 18.5V13M12 18.5V6.5M15.2 18.5V11.5M18.5 18.5V15" strokeWidth={2} />
        </svg>
      );
    case 'amplitude':
      return (
        <svg {...props}>
          <path d="M5 4H19M5 20H19" strokeWidth={2} />
          <path d="M12 7.5V16.5M9 10.2L12 7.5L15 10.2M9 13.8L12 16.5L15 13.8" />
        </svg>
      );
    case 'fade':
      return (
        <svg {...props}>
          <path d="M3.5 18.5H20.5" />
          <path d="M5.5 18.5L9.5 7H14.5L18.5 18.5" fill="currentColor" fillOpacity={0.14} />
          <line x1="12" y1="7" x2="12" y2="18.5" />
        </svg>
      );
    case 'sibilant':
      return (
        <svg {...props}>
          <path d="M5 4V20" strokeDasharray="2 2" />
          <path d="M11 4V20" />
          <path d="M14.5 9V15M17.5 6.5V17.5M20.5 10.5V13.5" />
          <path d="M7.5 12H10" />
        </svg>
      );
    case 'timing':
      return (
        <svg {...props}>
          <circle cx="12" cy="12" r="2.3" fill="currentColor" stroke="none" />
          <path d="M3.5 12H9.2M6 9.2L3.5 12L6 14.8" />
          <path d="M20.5 12H14.8M18 9.2L20.5 12L18 14.8" />
        </svg>
      );
    case 'attack':
      return (
        <svg {...props}>
          <circle cx="12" cy="12" r="2.2" fill="currentColor" stroke="none" />
          <path d="M12 4V20M9.8 6L12 4L14.2 6M9.8 18L12 20L14.2 18" />
          <path d="M4 12H20M6 9.8L4 12L6 14.2M18 9.8L20 12L18 14.2" />
        </svg>
      );
    case 'split':
      return (
        <svg {...props}>
          <path d="M12 4V20" strokeWidth={1.6} strokeDasharray="2.5 2.5" />
          <path d="M3.5 12H9M6.2 9.6L9 12L6.2 14.4" />
          <path d="M20.5 12H15M17.8 9.6L15 12L17.8 14.4" />
        </svg>
      );
    case 'pan':
      return (
        <svg {...props}>
          <path d="M8.5 12V6.2C8.5 5.4 9.1 4.8 9.9 4.8S11.3 5.4 11.3 6.2V11" />
          <path d="M11.3 11V5C11.3 4.2 11.9 3.6 12.7 3.6S14.1 4.2 14.1 5V11" />
          <path d="M14.1 11V6.3C14.1 5.5 14.7 4.9 15.5 4.9S16.9 5.5 16.9 6.3V13.6C16.9 17.2 14.8 20 11.8 20C9.1 20 7.2 18.2 6.1 15.6L4.6 12.2C4.2 11.4 4.8 10.6 5.6 10.6C6.3 10.6 6.8 11 7.1 11.6L8.5 13.5" />
        </svg>
      );
    case 'zoom':
      return (
        <svg {...props}>
          <circle cx="10.5" cy="10.5" r="5.5" />
          <path d="M14.8 14.8L20 20" strokeWidth={2.2} />
        </svg>
      );
  }
}
