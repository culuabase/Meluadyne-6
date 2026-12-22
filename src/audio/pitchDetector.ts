import { AudioAnalysisResult, PitchContourPoint, PitchNote } from '../types/pitch';
import { freqToMidi, MIDI_MAX, MIDI_MIN } from '../utils/musicTheory';

interface FramePitch {
  time: number;
  freq: number;
  midi: number;
  rms: number;
  confidence: number;
  zcr: number;
}

/**
 * Downmix any AudioBuffer to a mono Float32Array.
 */
export function extractMonoChannel(buffer: AudioBuffer): Float32Array {
  const { numberOfChannels, length } = buffer;
  if (numberOfChannels === 1) {
    return new Float32Array(buffer.getChannelData(0));
  }
  const mono = new Float32Array(length);
  for (let ch = 0; ch < numberOfChannels; ch++) {
    const data = buffer.getChannelData(ch);
    for (let i = 0; i < length; i++) {
      mono[i] += data[i];
    }
  }
  const inv = 1 / numberOfChannels;
  for (let i = 0; i < length; i++) {
    mono[i] *= inv;
  }
  return mono;
}

/**
 * Real YIN pitch estimation for a single frame (zero external dependencies).
 */
function detectYinPitch(
  samples: Float32Array,
  startOffset: number,
  windowSize: number,
  sampleRate: number,
  minFreq = 75,
  maxFreq = 1050,
  threshold = 0.16
): { freq: number; confidence: number } {
  const minLag = Math.max(2, Math.floor(sampleRate / maxFreq));
  const maxLag = Math.min(Math.floor(windowSize / 2) - 1, Math.floor(sampleRate / minFreq));
  if (maxLag <= minLag) return { freq: 0, confidence: 0 };

  const diff = new Float32Array(maxLag + 1);
  const cmndf = new Float32Array(maxLag + 1);
  cmndf[0] = 1;

  // Step 1: Squared difference function (decimated lightly for speed at high sample rates)
  const stride = sampleRate > 32000 ? 2 : 1;
  let runningSum = 0;
  for (let tau = 1; tau <= maxLag; tau++) {
    let sum = 0;
    const limit = windowSize - tau;
    for (let i = 0; i < limit; i += stride) {
      const idx = startOffset + i;
      const d = samples[idx] - samples[idx + tau];
      sum += d * d;
    }
    diff[tau] = sum;
    runningSum += sum;
    cmndf[tau] = runningSum > 1e-12 ? (sum * tau) / runningSum : 1;
  }

  // Step 2: Absolute threshold search for first local dip below threshold
  let tauEstimate = -1;
  let globalMinTau = minLag;
  let globalMinVal = cmndf[minLag];

  for (let tau = minLag; tau <= maxLag; tau++) {
    if (cmndf[tau] < globalMinVal) {
      globalMinVal = cmndf[tau];
      globalMinTau = tau;
    }
    if (cmndf[tau] < threshold) {
      while (tau + 1 <= maxLag && cmndf[tau + 1] < cmndf[tau]) {
        tau++;
      }
      tauEstimate = tau;
      break;
    }
  }

  if (tauEstimate === -1) {
    if (globalMinVal < 0.34) {
      tauEstimate = globalMinTau;
    } else {
      return { freq: 0, confidence: Math.max(0, 1 - globalMinVal) };
    }
  }

  // Step 3: Parabolic interpolation for sub-sample frequency precision
  let refinedTau = tauEstimate;
  if (tauEstimate > 0 && tauEstimate < maxLag) {
    const s0 = cmndf[tauEstimate - 1];
    const s1 = cmndf[tauEstimate];
    const s2 = cmndf[tauEstimate + 1];
    const denom = 2 * (2 * s1 - s2 - s0);
    if (Math.abs(denom) > 1e-8) {
      refinedTau = tauEstimate + (s2 - s0) / denom;
    }
  }

  const freq = refinedTau > 0 ? sampleRate / refinedTau : 0;
  const confidence = Math.max(0, Math.min(1, 1 - cmndf[tauEstimate]));
  return { freq, confidence };
}

function median(values: number[]): number {
  if (values.length === 0) return 0;
  const sorted = [...values].sort((a, b) => a - b);
  const mid = Math.floor(sorted.length / 2);
  return sorted.length % 2 === 0 ? (sorted[mid - 1] + sorted[mid]) / 2 : sorted[mid];
}

function buildWaveformPeaks(
  samples: Float32Array,
  sampleRate: number,
  startSec: number,
  endSec: number,
  buckets: number
): number[] {
  const startIdx = Math.max(0, Math.floor(startSec * sampleRate));
  const endIdx = Math.min(samples.length, Math.floor(endSec * sampleRate));
  const len = Math.max(1, endIdx - startIdx);
  const peaks: number[] = new Array(buckets);
  const step = len / buckets;

  for (let b = 0; b < buckets; b++) {
    const bStart = startIdx + Math.floor(b * step);
    const bEnd = Math.min(endIdx, startIdx + Math.ceil((b + 1) * step));
    let maxAbs = 0;
    for (let i = bStart; i < bEnd; i++) {
      const v = Math.abs(samples[i]);
      if (v > maxAbs) maxAbs = v;
    }
    peaks[b] = maxAbs;
  }
  return peaks;
}

/**
 * Computes PitchNote contour + waveform peaks for any note slice (also used when splitting a note).
 */
export function recomputeNoteSlice(
  sourceNote: PitchNote,
  splitOrigTime: number,
  _samples: Float32Array,
  _sampleRate: number
): [PitchNote, PitchNote] {
  const ratio =
    (splitOrigTime - sourceNote.origStart) / Math.max(0.001, sourceNote.origEnd - sourceNote.origStart);
  const clampedRatio = Math.max(0.08, Math.min(0.92, ratio));
  const clampedOrigSplit =
    sourceNote.origStart + (sourceNote.origEnd - sourceNote.origStart) * clampedRatio;
  const splitTimelineTime = sourceNote.start + (sourceNote.end - sourceNote.start) * clampedRatio;

  const sampleContourAt = (t: number): { origDelta: number; amp: number } => {
    const c = sourceNote.contour;
    if (!c || c.length === 0) return { origDelta: 0, amp: 0.6 };
    if (t <= c[0].t) return { origDelta: c[0].origDelta, amp: c[0].amp };
    if (t >= c[c.length - 1].t) {
      return { origDelta: c[c.length - 1].origDelta, amp: c[c.length - 1].amp };
    }
    for (let i = 0; i + 1 < c.length; i++) {
      if (t >= c[i].t && t <= c[i + 1].t) {
        const frac = (t - c[i].t) / Math.max(1e-6, c[i + 1].t - c[i].t);
        return {
          origDelta: c[i].origDelta + (c[i + 1].origDelta - c[i].origDelta) * frac,
          amp: c[i].amp + (c[i + 1].amp - c[i].amp) * frac,
        };
      }
    }
    return { origDelta: c[c.length - 1].origDelta, amp: c[c.length - 1].amp };
  };

  const slicePeaks = (tStart: number, tEnd: number, buckets: number): number[] => {
    const src = sourceNote.waveformPeaks;
    if (!src || src.length === 0) return new Array(buckets).fill(0.6);
    if (src.length === 1) return new Array(buckets).fill(src[0]);
    const out: number[] = new Array(buckets);
    for (let b = 0; b < buckets; b++) {
      const u = buckets > 1 ? b / (buckets - 1) : 0;
      const t = tStart + (tEnd - tStart) * u;
      const fIdx = Math.max(0, Math.min(src.length - 1, t * (src.length - 1)));
      const i0 = Math.floor(fIdx);
      const i1 = Math.min(src.length - 1, i0 + 1);
      const frac = fIdx - i0;
      out[b] = src[i0] * (1 - frac) + src[i1] * frac;
    }
    return out;
  };

  const boundaryPt = sampleContourAt(clampedRatio);

  const makeHalf = (isLeft: boolean): PitchNote => {
    const origStart = isLeft ? sourceNote.origStart : clampedOrigSplit;
    const origEnd = isLeft ? clampedOrigSplit : sourceNote.origEnd;
    const start = isLeft ? sourceNote.start : splitTimelineTime;
    const end = isLeft ? splitTimelineTime : sourceNote.end;
    const span = isLeft ? clampedRatio : 1 - clampedRatio;

    const rawFiltered = sourceNote.contour
      .filter((pt) => (isLeft ? pt.t < clampedRatio : pt.t > clampedRatio))
      .map((pt) => ({
        t: isLeft ? pt.t / span : (pt.t - clampedRatio) / span,
        origDelta: pt.origDelta,
        amp: pt.amp,
      }));

    if (isLeft) {
      rawFiltered.push({ t: 1, origDelta: boundaryPt.origDelta, amp: boundaryPt.amp });
    } else {
      rawFiltered.unshift({ t: 0, origDelta: boundaryPt.origDelta, amp: boundaryPt.amp });
    }

    const avgDelta =
      rawFiltered.length > 0
        ? rawFiltered.reduce((acc, p) => acc + p.origDelta, 0) / rawFiltered.length
        : 0;

    const origMidi = sourceNote.origMidi + avgDelta;
    const normalizedContour: PitchContourPoint[] =
      rawFiltered.length >= 2
        ? rawFiltered.map((p) => ({
            t: p.t,
            origDelta: Math.max(-6.0, Math.min(6.0, p.origDelta - avgDelta)),
            amp: p.amp,
          }))
        : [
            { t: 0, origDelta: 0, amp: 0.6 },
            { t: 1, origDelta: 0, amp: 0.6 },
          ];

    const buckets = Math.max(16, Math.min(72, Math.round((end - start) * 70)));
    const waveformPeaks = isLeft
      ? slicePeaks(0, clampedRatio, buckets)
      : slicePeaks(clampedRatio, 1, buckets);

    let customCurve = undefined;
    if (sourceNote.customCurve && sourceNote.customCurve.length >= 2) {
      const sorted = [...sourceNote.customCurve].sort((a, b) => a.t - b.t);
      const t0 = isLeft ? 0 : clampedRatio;
      const t1 = isLeft ? clampedRatio : 1;
      const cSpan = Math.max(0.01, t1 - t0);
      const evalCos = (tNorm: number): number | null => {
        if (tNorm < sorted[0].t || tNorm > sorted[sorted.length - 1].t) return null;
        for (let i = 0; i < sorted.length - 1; i++) {
          const a = sorted[i];
          const b = sorted[i + 1];
          if (tNorm >= a.t && tNorm <= b.t) {
            const u = (tNorm - a.t) / Math.max(1e-5, b.t - a.t);
            const s = 0.5 - 0.5 * Math.cos(u * Math.PI);
            return a.offset + (b.offset - a.offset) * s;
          }
        }
        return sorted[sorted.length - 1].offset;
      };
      const sliced: Array<{ t: number; offset: number }> = [];
      const b0 = evalCos(t0);
      const b1 = evalCos(t1);
      if (b0 !== null) {
        sliced.push({ t: 0, offset: Number(Math.max(-6, Math.min(6, b0 - avgDelta)).toFixed(3)) });
      }
      for (const nd of sorted) {
        if (nd.t <= t0 + 0.005 || nd.t >= t1 - 0.005) continue;
        const nt = Math.max(0, Math.min(1, (nd.t - t0) / cSpan));
        sliced.push({
          t: Number(nt.toFixed(4)),
          offset: Number(Math.max(-6, Math.min(6, nd.offset - avgDelta)).toFixed(3)),
        });
      }
      if (b1 !== null) {
        sliced.push({ t: 1, offset: Number(Math.max(-6, Math.min(6, b1 - avgDelta)).toFixed(3)) });
      }
      if (sliced.length >= 2) customCurve = sliced;
    }

    return {
      ...sourceNote,
      id: `${sourceNote.id}_${isLeft ? 'a' : 'b'}_${Math.floor(Math.random() * 10000)}`,
      origStart,
      origEnd,
      start,
      end,
      origMidi,
      targetMidi: sourceNote.targetMidi + avgDelta,
      contour: normalizedContour,
      waveformPeaks,
      customCurve,
    };
  };

  return [makeHalf(true), makeHalf(false)];
}

/**
 * Full offline monophonic vocal analysis producing Melodyne-style note blobs.
 */
export function analyzeAudioBuffer(buffer: AudioBuffer): AudioAnalysisResult {
  const mono = extractMonoChannel(buffer);
  const sampleRate = buffer.sampleRate;
  const duration = buffer.duration;

  const hopSize = Math.round(sampleRate * 0.005); // 5ms hop for crisp Melodyne micro-detail
  const windowSize = Math.min(2048, Math.pow(2, Math.ceil(Math.log2(sampleRate * 0.028))));

  const frames: FramePitch[] = [];
  let maxRms = 0;

  for (let offset = 0; offset + windowSize < mono.length; offset += hopSize) {
    let sumSq = 0;
    let zcrCount = 0;
    let prev = mono[offset];
    for (let i = 0; i < windowSize; i++) {
      const s = mono[offset + i];
      sumSq += s * s;
      if ((s >= 0 && prev < 0) || (s < 0 && prev >= 0)) zcrCount++;
      prev = s;
    }
    const rms = Math.sqrt(sumSq / windowSize);
    if (rms > maxRms) maxRms = rms;
    frames.push({
      time: (offset + windowSize * 0.5) / sampleRate,
      freq: 0,
      midi: 0,
      rms,
      confidence: 0,
      zcr: zcrCount / windowSize,
    });
  }

  const rmsThreshold = Math.max(0.0004, maxRms * 0.008);

  for (let i = 0; i < frames.length; i++) {
    const f = frames[i];
    if (f.rms < rmsThreshold * 0.75) continue;
    const offset = i * hopSize;
    const res = detectYinPitch(mono, offset, windowSize, sampleRate, 72, 1050, 0.24);
    if (res.freq >= 72 && res.freq <= 1050 && res.confidence > 0.32) {
      const midi = freqToMidi(res.freq);
      if (midi >= MIDI_MIN - 2 && midi <= MIDI_MAX + 2) {
        f.freq = res.freq;
        f.midi = midi;
        f.confidence = res.confidence;
      }
    }
  }

  // Median-smooth ONLY true octave flips & extreme single-frame glitches (never erase real scoops/overshoots!)
  const smoothedMidi = frames.map((f) => f.midi);
  for (let i = 2; i < frames.length - 2; i++) {
    if (frames[i].midi === 0) continue;
    const neighbors: number[] = [];
    for (let k = -3; k <= 3; k++) {
      if (k === 0) continue;
      const idx = i + k;
      if (idx >= 0 && idx < frames.length && frames[idx].midi > 0) {
        neighbors.push(frames[idx].midi);
      }
    }
    if (neighbors.length >= 3) {
      const med = median(neighbors);
      const diff = frames[i].midi - med;
      if (diff > 8.5 && Math.abs(diff - 12) < 2.6) {
        smoothedMidi[i] = frames[i].midi - 12;
      } else if (diff < -8.5 && Math.abs(diff + 12) < 2.6) {
        smoothedMidi[i] = frames[i].midi + 12;
      } else if (Math.abs(diff) > 6.5) {
        smoothedMidi[i] = med;
      }
    }
  }

  for (let i = 0; i < frames.length; i++) {
    frames[i].midi = smoothedMidi[i];
  }

  // Segment contiguous voiced frames into discrete Note Blobs
  const rawSegments: FramePitch[][] = [];
  let current: FramePitch[] = [];
  let gapFrames = 0;
  let jumpConfirm = 0;

  const commitSegment = () => {
    if (current.length >= 4) {
      rawSegments.push(current);
    }
    current = [];
    gapFrames = 0;
    jumpConfirm = 0;
  };

  for (let i = 0; i < frames.length; i++) {
    const f = frames[i];
    if (f.midi > 0 && f.rms >= rmsThreshold * 0.75) {
      if (current.length === 0) {
        current.push(f);
        gapFrames = 0;
        jumpConfirm = 0;
      } else {
        // Compute recent median pitch to split sustained legato note jumps (preserve short vocal scoops/overshoots!)
        const tail = current.slice(-14).map((x) => x.midi);
        const recentPitch = median(tail);
        const pitchJump = Math.abs(f.midi - recentPitch);

        if (pitchJump > 0.92 && current.length >= 12) {
          jumpConfirm++;
          if (jumpConfirm >= 4) {
            // Keep the last frames with the new note so the attack transition curve stays intact
            const carry = current.splice(Math.max(0, current.length - 3));
            commitSegment();
            current = [...carry, f];
            jumpConfirm = 0;
          } else {
            current.push(f);
          }
        } else {
          jumpConfirm = 0;
          current.push(f);
          gapFrames = 0;
        }
      }
    } else if (current.length > 0) {
      gapFrames++;
      if (gapFrames > 16) {
        commitSegment();
      }
    }
  }
  commitSegment();

  // Convert raw segments into rich Melodyne PitchNote blobs
  const notes: PitchNote[] = rawSegments.map((seg, idx) => {
    // Use middle 70% to compute stable pitch center (ignoring attack scoop)
    const trimStart = Math.min(seg.length - 1, Math.floor(seg.length * 0.12));
    const trimEnd = Math.max(trimStart + 1, Math.floor(seg.length * 0.92));
    const stableMidis = seg.slice(trimStart, trimEnd).map((s) => s.midi);
    const origMidi = median(stableMidis);

    const origStart = Math.max(0, seg[0].time - 0.015);
    const origEnd = Math.min(duration, seg[seg.length - 1].time + 0.02);
    const avgZcr = seg.reduce((acc, s) => acc + s.zcr, 0) / seg.length;
    const isSibilant = avgZcr > 0.18;

    const maxSegRms = Math.max(0.001, ...seg.map((s) => s.rms));

    // High-resolution unclipped pitch contour (up to 240 points per note, ±6st so scoops/overshoots escape the blob like Melodyne!)
    const contourStep = Math.max(1, Math.floor(seg.length / 240));
    const rawDeltas: number[] = [];
    const rawIndices: number[] = [];
    for (let i = 0; i < seg.length; i += contourStep) {
      rawIndices.push(i);
      rawDeltas.push(Math.max(-6.0, Math.min(6.0, seg[i].midi - origMidi)));
    }
    if (rawIndices.length > 0 && rawIndices[rawIndices.length - 1] < seg.length - 1) {
      rawIndices.push(seg.length - 1);
      rawDeltas.push(Math.max(-6.0, Math.min(6.0, seg[seg.length - 1].midi - origMidi)));
    }

    // Light single-pass 3-tap denoising (0.12 / 0.76 / 0.12) keeps ALL micro-vibrato & sharp peaks crisp!
    const contour: PitchContourPoint[] = rawIndices.map((segIdx, k) => {
      const p0 = rawDeltas[Math.max(0, k - 1)];
      const p1 = rawDeltas[k];
      const p2 = rawDeltas[Math.min(rawDeltas.length - 1, k + 1)];
      const delta = p0 * 0.12 + p1 * 0.76 + p2 * 0.12;
      const t = seg.length > 1 ? segIdx / (seg.length - 1) : 0;
      return {
        t,
        origDelta: Math.max(-6.0, Math.min(6.0, delta)),
        amp: Math.min(1, seg[segIdx].rms / maxSegRms),
      };
    });

    const buckets = Math.max(20, Math.min(72, Math.round((origEnd - origStart) * 70)));
    const waveformPeaks = buildWaveformPeaks(mono, sampleRate, origStart, origEnd, buckets);

    // Normalize waveform peaks slightly so visual amplitude stays clear
    let notePeakMax = 0;
    for (const p of waveformPeaks) if (p > notePeakMax) notePeakMax = p;
    const normalizedPeaks =
      notePeakMax > 0.001 ? waveformPeaks.map((p) => p / Math.max(notePeakMax, maxRms * 0.6)) : waveformPeaks;

    return {
      id: `note_${idx + 1}_${Math.round(origStart * 1000)}`,
      origStart,
      origEnd,
      start: origStart,
      end: origEnd,
      origMidi,
      targetMidi: origMidi, // Start unedited — user snaps/drags like Melodyne!
      modulationPct: 100,
      driftPct: 100,
      formantShift: 0,
      gainDb: 0,
      transitionMs: 18,
      transitionSmoothPct: 20,
      isSibilant,
      contour,
      waveformPeaks: normalizedPeaks,
    };
  });

  // Keep ONLY genuine voiced note blobs — never draw gray striped blobs over quiet/silent waveform tails!
  notes.sort((a, b) => a.start - b.start);

  // Stitch only genuinely connected syllables (<= 90ms) so quiet pauses stay clean
  for (let i = 0; i + 1 < notes.length; i++) {
    const a = notes[i];
    const b = notes[i + 1];
    const gap = b.start - a.end;
    if (gap <= 0.09) {
      const minSeam = a.start + 0.015;
      const maxSeam = Math.max(minSeam, b.end - 0.015);
      const seam = Math.max(minSeam, Math.min(maxSeam, (a.end + b.start) * 0.5));
      a.end = seam;
      a.origEnd = seam;
      b.start = seam;
      b.origStart = seam;
    }
  }

  // Compute global timeline waveform peaks for background reference strip
  const globalPeaks = buildWaveformPeaks(mono, sampleRate, 0, duration, 480);

  return {
    notes,
    duration,
    sampleRate,
    peaks: globalPeaks,
  };
}
