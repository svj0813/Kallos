import {
  useCallback,
  useEffect,
  useRef,
  type KeyboardEvent,
  type PointerEvent,
} from 'react';
import {
  clamp01,
  type ParameterId,
} from '../parameters';
import {
  getEngineParam,
  setEngineParam,
  subscribeEngineParam,
} from '../juceBridge';
import { useReportParamTouch } from './ParameterFocus';
import faderCapUrl from '../assets/blender/fader_cap.png';

const DETENT_MAX = 4;
const MIN_OCTAVE = -2;
const MAX_OCTAVE = 2;
const TOUCH_REPORT_INTERVAL_MS = 80;

// Top-to-bottom silkscreen order: +2, +1, 0, -1, -2.
const DETENT_LABELS = ['+2', '+1', '0', '-1', '-2'] as const;

function clampIndex (value: number): number
{
  return Math.max (0, Math.min (DETENT_MAX, Math.round (value)));
}

function octaveFromIndex (index: number): number
{
  return index + MIN_OCTAVE;
}

function formatOctave (octave: number): string
{
  if (octave > 0)
    return `+${octave} OCT`;
  return `${octave} OCT`;
}

function indexFromNorm (norm: number): number
{
  return clampIndex (clamp01 (norm) * DETENT_MAX);
}

// Native DRONE_OCTAVE is an AudioParameterInt 0..2 relay; when a 5-detent
// normalised write is echoed back quantised by JUCE, don't snap the UI off
// the detent the user selected. Genuine external changes after the echo window
// (preset recall, host automation) still flow in normally.
function nativeQuantised (norm: number): number
{
  return Math.round (clamp01 (norm) * 2) / 2;
}

interface VerticalOctaveFaderProps
{
  paramId: ParameterId;
  label: string;
  sublabel?: string;
}

interface FaderGeometry
{
  trackHeight: number;
  capHeight: number;
  travel: number;
}

/**
 * Tall vertical stepped octave fader:
 *  - five silkscreened detents (+2, +1, 0, -1, -2);
 *  - machined metallic cap with illuminated indicator;
 *  - click-to-jump, smooth drag with magnetic detent snapping;
 *  - mouse-wheel stepping and full keyboard support;
 *  - rAF-coalesced relay writes + exponential damping for 60fps interaction.
 */
export function VerticalOctaveFader ({ paramId, label, sublabel = 'STEPPED OCTAVE' }: VerticalOctaveFaderProps)
{
  const reportTouch = useReportParamTouch ();
  const initialNorm = clamp01 (getEngineParam (paramId, 0.5));
  const initialIndex = indexFromNorm (initialNorm);
  const initialOctave = octaveFromIndex (initialIndex);
  const initialPill = formatOctave (initialOctave);

  const rootRef = useRef<HTMLDivElement | null> (null);
  const trackRef = useRef<HTMLDivElement | null> (null);
  const capRef = useRef<HTMLDivElement | null> (null);
  const pillRef = useRef<HTMLSpanElement | null> (null);
  const detentLabelRefs = useRef<Array<HTMLSpanElement | null>> ([]);
  const detentNotchRefs = useRef<Array<HTMLSpanElement | null>> ([]);

  const targetIndexRef = useRef (initialIndex);
  const rawNormRef = useRef (initialIndex / DETENT_MAX);
  const visualNormRef = useRef (initialIndex / DETENT_MAX);
  const lastSentRef = useRef<number | null> (null);
  const pendingBridgeRef = useRef<number | null> (null);
  const lastCommitAtRef = useRef (-10000);
  const lastReportRef = useRef (0);
  const draggingRef = useRef (false);
  const dragRef = useRef<{ pointerId: number; top: number; height: number } | null> (null);
  const geometryRef = useRef<FaderGeometry> ({ trackHeight: 230, capHeight: 40, travel: 190 });
  const rafRef = useRef<number | null> (null);
  const lastFrameRef = useRef (0);

  const labelRef = useRef (label);
  labelRef.current = label;
  const paramIdRef = useRef (paramId);
  paramIdRef.current = paramId;
  const reportTouchRef = useRef (reportTouch);
  reportTouchRef.current = reportTouch;

  const reportValue = useCallback ((index: number) =>
  {
    const octave = octaveFromIndex (index);
    reportTouchRef.current ({
      paramId: paramIdRef.current,
      label: labelRef.current,
      value: index / DETENT_MAX,
      formatted: formatOctave (octave),
    });
  }, []);

  const updateDetentDom = useCallback ((index: number) =>
  {
    for (let i = 0; i < DETENT_LABELS.length; i++)
    {
      const active = i === index;
      const labelEl = detentLabelRefs.current[i];
      if (labelEl)
        labelEl.classList.toggle ('active', active);
      const notchEl = detentNotchRefs.current[i];
      if (notchEl)
        notchEl.classList.toggle ('active', active);
    }

    const octave = octaveFromIndex (index);
    const text = formatOctave (octave);
    if (pillRef.current && pillRef.current.textContent !== text)
      pillRef.current.textContent = text;

    const track = trackRef.current;
    if (track)
    {
      track.setAttribute ('aria-valuenow', String (octave));
      track.setAttribute ('aria-valuetext', text);
    }
  }, []);

  const measureGeometry = useCallback (() =>
  {
    const track = trackRef.current;
    if (! track)
      return geometryRef.current;

    const cap = capRef.current;
    const trackHeight = track.clientHeight || 230;
    const capHeight = cap?.offsetHeight || 40;
    const travel = Math.max (1, trackHeight - capHeight);
    geometryRef.current = { trackHeight, capHeight, travel };
    return geometryRef.current;
  }, []);

  const paintCap = useCallback ((norm: number) =>
  {
    const cap = capRef.current;
    if (! cap)
      return;

    const geo = geometryRef.current;
    const y = (1 - clamp01 (norm)) * geo.travel;
    cap.style.transform = `translate3d(-50%, ${y.toFixed (2)}px, 0)`;
  }, []);

  const visualTarget = useCallback (() =>
  {
    const detentNorm = targetIndexRef.current / DETENT_MAX;
    if (! draggingRef.current)
      return detentNorm;

    // Magnetic pull toward the nearest detent, strongest near the detent notch
    // and releasing smoothly at the midpoint between steps.
    const raw = clamp01 (rawNormRef.current);
    const halfStep = 1 / (DETENT_MAX * 2);
    const distance = Math.abs (raw - detentNorm);
    const closeness = clamp01 (1 - distance / halfStep);
    const pull = closeness * closeness * 0.82;
    return raw + (detentNorm - raw) * pull;
  }, []);

  const tickRef = useRef<(now: number) => void> (() => {});
  tickRef.current = (now: number) =>
  {
    rafRef.current = null;
    const last = lastFrameRef.current;
    const dt = last > 0 ? Math.min (0.05, Math.max (0.001, (now - last) / 1000)) : 1 / 60;
    lastFrameRef.current = now;

    // Coalesced bridge write: at most one per animation frame.
    const pending = pendingBridgeRef.current;
    if (pending !== null)
    {
      pendingBridgeRef.current = null;
      if (lastSentRef.current === null || Math.abs (lastSentRef.current - pending) > 1e-6)
      {
        lastSentRef.current = pending;
        lastCommitAtRef.current = performance.now ();
        setEngineParam (paramIdRef.current, pending);
      }
    }

    const target = visualTarget ();
    let visual = visualNormRef.current;
    const damping = draggingRef.current ? 30 : 18;
    const alpha = 1 - Math.exp (-dt * damping);
    visual += (target - visual) * alpha;
    if (Math.abs (target - visual) < 0.0004)
      visual = target;
    visualNormRef.current = visual;
    paintCap (visual);

    if (draggingRef.current && now - lastReportRef.current >= TOUCH_REPORT_INTERVAL_MS)
    {
      lastReportRef.current = now;
      reportValue (targetIndexRef.current);
    }

    const settling = Math.abs (target - visual) > 0.0004;
    if (draggingRef.current || pendingBridgeRef.current !== null || settling)
      rafRef.current = requestAnimationFrame (next => tickRef.current (next));
    else
      lastFrameRef.current = 0;
  };

  const schedule = useCallback (() =>
  {
    if (rafRef.current !== null)
      return;
    if (lastFrameRef.current === 0)
      lastFrameRef.current = performance.now ();
    rafRef.current = requestAnimationFrame (now => tickRef.current (now));
  }, []);

  const flushPendingBridge = useCallback (() =>
  {
    const pending = pendingBridgeRef.current;
    if (pending === null)
      return;
    pendingBridgeRef.current = null;
    if (lastSentRef.current === null || Math.abs (lastSentRef.current - pending) > 1e-6)
    {
      lastSentRef.current = pending;
      lastCommitAtRef.current = performance.now ();
      setEngineParam (paramIdRef.current, pending);
    }
  }, []);

  const setDetentIndex = useCallback ((index: number, updateRaw: boolean, queueEngine: boolean) =>
  {
    const clamped = clampIndex (index);
    const changed = clamped !== targetIndexRef.current;
    targetIndexRef.current = clamped;
    if (updateRaw)
      rawNormRef.current = clamped / DETENT_MAX;

    if (changed)
    {
      updateDetentDom (clamped);
      if (queueEngine)
        pendingBridgeRef.current = clamped / DETENT_MAX;
      reportValue (clamped);
      if (queueEngine)
        schedule ();
    }
    else if (queueEngine)
    {
      schedule ();
    }
  }, [reportValue, schedule, updateDetentDom]);

  const stepOctave = useCallback ((direction: number, queueEngine = true) =>
  {
    const next = Math.max (0, Math.min (DETENT_MAX, targetIndexRef.current + direction));
    if (next === targetIndexRef.current)
      return;
    rawNormRef.current = next / DETENT_MAX;
    setDetentIndex (next, true, queueEngine);
  }, [setDetentIndex]);

  // Mount: paint initial geometry, subscribe to external engine updates,
  // track resize/DPR changes and clean up the rAF loop.
  useEffect (() =>
  {
    const track = trackRef.current;
    if (! track)
      return;

    const applyGeometry = () =>
    {
      measureGeometry ();
      paintCap (visualNormRef.current);
    };

    applyGeometry ();
    updateDetentDom (targetIndexRef.current);

    let observer: ResizeObserver | null = null;
    if (typeof ResizeObserver !== 'undefined')
    {
      observer = new ResizeObserver (applyGeometry);
      observer.observe (track);
    }
    window.addEventListener ('resize', applyGeometry);

    const unsubscribe = subscribeEngineParam (paramId, incoming =>
    {
      if (draggingRef.current)
        return;

      const now = performance.now ();
      const lastSent = lastSentRef.current;
      if (lastSent !== null && now - lastCommitAtRef.current < 160
        && (Math.abs (incoming - lastSent) < 1e-4
          || Math.abs (incoming - nativeQuantised (lastSent)) < 1e-4))
      {
        return;
      }

      const index = indexFromNorm (incoming);
      if (index === targetIndexRef.current)
        return;

      targetIndexRef.current = index;
      rawNormRef.current = index / DETENT_MAX;
      updateDetentDom (index);
      schedule ();
    });

    return () =>
    {
      observer?.disconnect ();
      window.removeEventListener ('resize', applyGeometry);
      unsubscribe ();
      if (rafRef.current !== null)
        cancelAnimationFrame (rafRef.current);
      rafRef.current = null;
    };
  }, [measureGeometry, paintCap, paramId, schedule, updateDetentDom]);

  // Native non-passive wheel listener so stepping prevents page scrolling in
  // WebKitGTK even when the pointer is over the fader track.
  useEffect (() =>
  {
    const track = trackRef.current;
    if (! track)
      return;

    const handleWheel = (event: WheelEvent) =>
    {
      if (event.deltaY === 0)
        return;
      event.preventDefault ();
      stepOctave (event.deltaY < 0 ? 1 : -1);
    };

    track.addEventListener ('wheel', handleWheel, { passive: false });
    return () => track.removeEventListener ('wheel', handleWheel);
  }, [stepOctave]);

  const pointerNormFromClientY = (clientY: number, top: number, height: number) =>
  {
    const capHeight = geometryRef.current.capHeight;
    const travel = Math.max (1, height - capHeight);
    return clamp01 (1 - (clientY - top - capHeight * 0.5) / travel);
  };

  const onPointerDown = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (event.button !== 0)
      return;

    event.preventDefault ();
    const track = event.currentTarget;
    track.focus ();
    track.setPointerCapture (event.pointerId);

    const rect = track.getBoundingClientRect ();
    const geo = measureGeometry ();
    const height = rect.height || geo.trackHeight;
    const pointerNorm = pointerNormFromClientY (event.clientY, rect.top, height);
    const index = indexFromNorm (pointerNorm);

    draggingRef.current = true;
    dragRef.current = {
      pointerId: event.pointerId,
      top: rect.top,
      height,
    };
    rootRef.current?.classList.add ('dragging');

    rawNormRef.current = pointerNorm;
    targetIndexRef.current = -1;
    lastReportRef.current = performance.now ();
    setDetentIndex (index, false, true);
    schedule ();
  };

  const onPointerMove = (event: PointerEvent<HTMLDivElement>) =>
  {
    const drag = dragRef.current;
    if (! drag || drag.pointerId !== event.pointerId)
      return;

    const pointerNorm = pointerNormFromClientY (event.clientY, drag.top, drag.height);
    rawNormRef.current = clamp01 (pointerNorm);
    const index = indexFromNorm (rawNormRef.current);
    if (index !== targetIndexRef.current)
    {
      targetIndexRef.current = index;
      pendingBridgeRef.current = index / DETENT_MAX;
      updateDetentDom (index);
      reportValue (index);
    }
    schedule ();
  };

  const endDrag = (event: PointerEvent<HTMLDivElement>) =>
  {
    const drag = dragRef.current;
    if (! drag || drag.pointerId !== event.pointerId)
      return;

    dragRef.current = null;
    draggingRef.current = false;
    rootRef.current?.classList.remove ('dragging');
    if (event.currentTarget.hasPointerCapture (event.pointerId))
      event.currentTarget.releasePointerCapture (event.pointerId);

    // Magnetic settle onto the nearest detent.
    rawNormRef.current = targetIndexRef.current / DETENT_MAX;
    pendingBridgeRef.current = targetIndexRef.current / DETENT_MAX;
    flushPendingBridge ();
    reportValue (targetIndexRef.current);
    schedule ();
  };

  const onKeyDown = (event: KeyboardEvent<HTMLDivElement>) =>
  {
    let direction = 0;
    switch (event.key)
    {
      case 'ArrowUp':
      case 'ArrowRight':
        direction = 1;
        break;
      case 'ArrowDown':
      case 'ArrowLeft':
        direction = -1;
        break;
      case 'PageUp':
        direction = 1;
        break;
      case 'PageDown':
        direction = -1;
        break;
      case 'Home':
        event.preventDefault ();
        targetIndexRef.current = -1;
        rawNormRef.current = 0;
        setDetentIndex (0, true, true);
        pendingBridgeRef.current = 0;
        reportValue (0);
        schedule ();
        return;
      case 'End':
        event.preventDefault ();
        targetIndexRef.current = -1;
        rawNormRef.current = 1;
        setDetentIndex (DETENT_MAX, true, true);
        pendingBridgeRef.current = 1;
        reportValue (DETENT_MAX);
        schedule ();
        return;
      default:
        return;
    }

    event.preventDefault ();
    stepOctave (direction);
  };

  return (
    <div ref={rootRef} className="octave-fader" data-param={paramId}>
      <div className="octave-fader-head">
        <span className="octave-fader-name">{label}</span>
        <span className="octave-fader-sub">{sublabel}</span>
      </div>

      <div className="octave-fader-body">
        <div className="octave-detent-labels" aria-hidden="true">
          {DETENT_LABELS.map ((detent, order) =>
          {
            const index = DETENT_MAX - order;
            return (
              <span
                key={detent}
                ref={el => { detentLabelRefs.current[index] = el; }}
                className={`octave-detent-label${index === initialIndex ? ' active' : ''}`}
              >
                {detent}
              </span>
            );
          })}
        </div>

        <div
          ref={trackRef}
          className="octave-track"
          role="slider"
          tabIndex={0}
          aria-label={`${label} ${sublabel}`}
          aria-valuemin={MIN_OCTAVE}
          aria-valuemax={MAX_OCTAVE}
          aria-valuenow={initialOctave}
          aria-valuetext={initialPill}
          onPointerDown={onPointerDown}
          onPointerMove={onPointerMove}
          onPointerUp={endDrag}
          onPointerCancel={endDrag}
          onLostPointerCapture={endDrag}
          onKeyDown={onKeyDown}
          onFocus={() => reportValue (targetIndexRef.current)}
        >
          <span className="octave-track-groove" aria-hidden="true" />
          {DETENT_LABELS.map ((detent, order) =>
          {
            const index = DETENT_MAX - order;
            const fraction = index / DETENT_MAX;
            // Cap-centre line: capHeight/2 + (1 - fraction) * (trackHeight - capHeight),
            // with capHeight = 40 and trackHeight = 100% (230px).
            const top = `calc(${(-20 + 40 * fraction).toFixed (2)}px + ${((1 - fraction) * 100).toFixed (2)}%)`;
            return (
              <span
                key={`notch-${detent}`}
                ref={el => { detentNotchRefs.current[index] = el; }}
                className={`octave-detent-notch${index === initialIndex ? ' active' : ''}`}
                style={{ top }}
                aria-hidden="true"
              />
            );
          })}

          <div ref={capRef} className="octave-cap" aria-hidden="true">
            <img className="octave-cap-img" src={faderCapUrl} alt="" draggable={false} />
          </div>
        </div>
      </div>

      <div className="octave-readout-pill">
        <span className="octave-readout-led" aria-hidden="true" />
        <span ref={pillRef} className="octave-readout-text">{initialPill}</span>
      </div>
    </div>
  );
}
