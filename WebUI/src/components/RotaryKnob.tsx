import {
  forwardRef,
  useCallback,
  useEffect,
  useImperativeHandle,
  useRef,
  useState,
  type KeyboardEvent,
  type PointerEvent,
} from 'react';
import { clamp01, formatPercent, type OnParameterChange, type ParameterId } from '../parameters';
import { useReportParamTouch } from './ParameterFocus';
import knobSpriteUrl from '../assets/blender/knob_64.png';

const START_ANGLE = -135;
const SWEEP = 270;
const LED_SEGMENTS = 21;
const KNOB_FRAME_COUNT = 64;
const KNOB_FRAME_SIZE = 76;
const TAU = Math.PI * 2;
const DRAG_SENSITIVITY = 0.0045;
const FINE_DRAG_SENSITIVITY = 0.0008;
const TOUCH_REPORT_INTERVAL_MS = 80;

type Rgb = [number, number, number];

const AMBER: Rgb = [245, 158, 11];
const CORAL: Rgb = [251, 113, 133];

function mixColor (a: Rgb, b: Rgb, t: number): Rgb
{
  const clamped = Math.max (0, Math.min (1, t));
  return [
    Math.round (a[0] + (b[0] - a[0]) * clamped),
    Math.round (a[1] + (b[1] - a[1]) * clamped),
    Math.round (a[2] + (b[2] - a[2]) * clamped),
  ];
}

function rgba (color: Rgb, alpha: number): string
{
  return `rgba(${color[0]}, ${color[1]}, ${color[2]}, ${alpha.toFixed (3)})`;
}

function rgb (color: Rgb): string
{
  return `rgb(${color[0]}, ${color[1]}, ${color[2]})`;
}

interface KnobGeometry
{
  cssW: number;
  cssH: number;
  dpr: number;
  pixelW: number;
  pixelH: number;
  s: number;
  cx: number;
  cy: number;
  ledRadius: number;
  ledWidth: number;
}

function measureGeometry (cssW: number, cssH: number, dpr: number): KnobGeometry
{
  const s = Math.min (cssW, cssH);
  return {
    cssW,
    cssH,
    dpr,
    pixelW: Math.max (1, Math.round (cssW * dpr)),
    pixelH: Math.max (1, Math.round (cssH * dpr)),
    s,
    cx: cssW * 0.5,
    cy: cssH * 0.5,
    ledRadius: s * 0.405,
    ledWidth: Math.max (2.6, s * 0.052),
  };
}

export interface RotaryKnobProps
{
  paramId: ParameterId;
  label: string;
  sublabel?: string;
  value: number;
  resetValue: number;
  onChange: OnParameterChange;
  formatValue?: (value: number) => string;
  compact?: boolean;
}

export interface RotaryKnobHandle
{
  /** Push an externally-sourced value (preset load, linked master dial, keyboard). */
  setExternalValue: (value: number) => void;
}

/**
 * Nord-style segmented LED encoder using a CSS background sprite for the
 * knurled titanium cap and cached 2D canvases for the LED ring.
 *
 * Performance design for WebKitGTK (Intel Broadwell):
 *  - the knurled cap is the compact 64-frame 76px EEVEE sprite; frame changes
 *    only mutate `style.backgroundPositionY` in exact 76px steps on a layer
 *    with `will-change: background-position`;
 *  - the static bezel plate and unlit LED track are painted once on resize;
 *  - the lit LED arc is cached offscreen and blitted only when the lit segment
 *    index changes (no canvas work for unchanged frames);
 *  - pointer movement updates local refs only; bridge writes are coalesced to
 *    one per requestAnimationFrame and React state commits on pointer-up;
 *  - readouts and ARIA attributes update imperatively through refs.
 */
export const RotaryKnob = forwardRef<RotaryKnobHandle, RotaryKnobProps> (function RotaryKnob ({
  paramId,
  label,
  sublabel,
  value,
  resetValue,
  onChange,
  formatValue = formatPercent,
  compact = false,
}, ref)
{
  const reportTouch = useReportParamTouch ();
  const controlRef = useRef<HTMLDivElement | null> (null);
  const baseCanvasRef = useRef<HTMLCanvasElement | null> (null);
  const ledCanvasRef = useRef<HTMLCanvasElement | null> (null);
  const ledCacheRef = useRef<HTMLCanvasElement | null> (null);
  const spriteRef = useRef<HTMLDivElement | null> (null);
  const readoutRef = useRef<HTMLSpanElement | null> (null);

  const initialValue = clamp01 (value);
  const targetRef = useRef (initialValue);
  const displayRef = useRef (initialValue);
  const propValueRef = useRef (initialValue);
  const dragRef = useRef<{ pointerId: number; lastY: number; lastValue: number } | null> (null);
  const draggingRef = useRef (false);
  const pendingBridgeRef = useRef<number | null> (null);
  const lastSentRef = useRef<number | null> (null);
  const lastReportRef = useRef (0);
  const rafRef = useRef<number | null> (null);
  const lastFrameRef = useRef (0);
  const geometryRef = useRef<KnobGeometry | null> (null);
  const litCacheKeyRef = useRef ('');
  const lastLitBlitRef = useRef (-1);
  const lastSpriteFrameRef = useRef (-1);

  // Only toggled on pointer-down/up (never during pointermove).
  const [dragging, setDragging] = useState (false);

  const formatRef = useRef (formatValue);
  formatRef.current = formatValue;
  const onChangeRef = useRef (onChange);
  onChangeRef.current = onChange;
  const paramIdRef = useRef (paramId);
  paramIdRef.current = paramId;

  const reportValue = useCallback ((next: number) =>
  {
    const clamped = clamp01 (next);
    reportTouch ({
      paramId,
      label,
      value: clamped,
      formatted: formatRef.current (clamped),
    });
  }, [label, paramId, reportTouch]);

  const reportValueRef = useRef (reportValue);
  reportValueRef.current = reportValue;

  const updateReadout = useCallback ((val: number) =>
  {
    const formatted = formatRef.current (clamp01 (val));
    const readout = readoutRef.current;
    if (readout && readout.textContent !== formatted)
      readout.textContent = formatted;

    const control = controlRef.current;
    if (control)
    {
      const now = String (Math.round (clamp01 (val) * 100));
      if (control.getAttribute ('aria-valuenow') !== now)
        control.setAttribute ('aria-valuenow', now);
      if (control.getAttribute ('aria-valuetext') !== formatted)
        control.setAttribute ('aria-valuetext', formatted);
    }
  }, []);

  const paintBase = useCallback (() =>
  {
    const canvas = baseCanvasRef.current;
    const geo = geometryRef.current;
    if (! canvas || ! geo)
      return;

    if (canvas.width !== geo.pixelW || canvas.height !== geo.pixelH)
    {
      canvas.width = geo.pixelW;
      canvas.height = geo.pixelH;
    }

    const ctx = canvas.getContext ('2d');
    if (! ctx)
      return;

    const {
      dpr, s, cx, cy, ledRadius, ledWidth,
    } = geo;

    ctx.setTransform (1, 0, 0, 1, 0, 0);
    ctx.clearRect (0, 0, geo.pixelW, geo.pixelH);
    ctx.scale (dpr, dpr);

    // Recessed smoked bezel plate behind the LED ring.
    const plate = ctx.createRadialGradient (cx, cy, s * 0.2, cx, cy, s * 0.48);
    plate.addColorStop (0, 'rgba(0, 0, 0, 0.0)');
    plate.addColorStop (0.72, 'rgba(0, 0, 0, 0.34)');
    plate.addColorStop (1, 'rgba(0, 0, 0, 0.0)');
    ctx.fillStyle = plate;
    ctx.beginPath ();
    ctx.arc (cx, cy, s * 0.48, 0, TAU);
    ctx.fill ();

    // --- Unlit smoked-lens LED track (static) -------------------------------
    const segmentHalfAngle = (SWEEP / (LED_SEGMENTS - 1)) * (Math.PI / 180) * 0.27;
    ctx.lineCap = 'round';
    for (let i = 0; i < LED_SEGMENTS; i++)
    {
      const deg = START_ANGLE + (SWEEP * i) / (LED_SEGMENTS - 1);
      const rad = ((deg - 90) * Math.PI) / 180;

      ctx.beginPath ();
      ctx.arc (cx, cy, ledRadius, rad - segmentHalfAngle, rad + segmentHalfAngle);
      ctx.strokeStyle = '#1e2229';
      ctx.lineWidth = ledWidth;
      ctx.stroke ();

      // Narrow smoked-lens glint on unlit segments.
      ctx.beginPath ();
      ctx.arc (cx, cy, ledRadius + ledWidth * 0.16, rad - segmentHalfAngle * 0.6, rad + segmentHalfAngle * 0.6);
      ctx.strokeStyle = 'rgba(255, 255, 255, 0.035)';
      ctx.lineWidth = Math.max (0.7, ledWidth * 0.16);
      ctx.stroke ();
    }
  }, []);

  const paintLedCache = useCallback ((litIndex: number) =>
  {
    const cache = ledCacheRef.current;
    const geo = geometryRef.current;
    if (! cache || ! geo)
      return;

    if (cache.width !== geo.pixelW || cache.height !== geo.pixelH)
    {
      cache.width = geo.pixelW;
      cache.height = geo.pixelH;
    }

    const cacheKey = `${geo.pixelW}x${geo.pixelH}:${litIndex}`;
    if (litCacheKeyRef.current === cacheKey)
      return;
    litCacheKeyRef.current = cacheKey;

    const ctx = cache.getContext ('2d');
    if (! ctx)
      return;

    const { dpr, cx, cy, ledRadius, ledWidth } = geo;
    const segmentHalfAngle = (SWEEP / (LED_SEGMENTS - 1)) * (Math.PI / 180) * 0.27;

    ctx.setTransform (1, 0, 0, 1, 0, 0);
    ctx.clearRect (0, 0, geo.pixelW, geo.pixelH);
    ctx.scale (dpr, dpr);
    ctx.lineCap = 'round';

    for (let i = 0; i <= litIndex && i < LED_SEGMENTS; i++)
    {
      const deg = START_ANGLE + (SWEEP * i) / (LED_SEGMENTS - 1);
      const rad = ((deg - 90) * Math.PI) / 180;
      const t = i / (LED_SEGMENTS - 1);
      const color = mixColor (AMBER, CORAL, Math.pow (t, 2.15));

      // Soft outer glow built from layered strokes instead of shadowBlur.
      ctx.beginPath ();
      ctx.arc (cx, cy, ledRadius, rad - segmentHalfAngle, rad + segmentHalfAngle);
      ctx.strokeStyle = rgba (color, 0.24);
      ctx.lineWidth = ledWidth * 2.15;
      ctx.stroke ();

      // Saturated smoked-lens core.
      ctx.beginPath ();
      ctx.arc (cx, cy, ledRadius, rad - segmentHalfAngle, rad + segmentHalfAngle);
      ctx.strokeStyle = rgb (color);
      ctx.lineWidth = ledWidth;
      ctx.stroke ();

      // Hot core inside the lit lens.
      ctx.beginPath ();
      ctx.arc (cx, cy, ledRadius, rad - segmentHalfAngle, rad + segmentHalfAngle);
      ctx.strokeStyle = rgba (mixColor (color, [255, 248, 232], 0.42), 0.9);
      ctx.lineWidth = ledWidth * 0.42;
      ctx.stroke ();
    }
  }, []);

  const renderValue = useCallback ((rawValue: number) =>
  {
    const val = clamp01 (rawValue);

    // CSS background sprite: snap to exact integer multiples of 76px.
    const frame = Math.max (
      0,
      Math.min (KNOB_FRAME_COUNT - 1, Math.round (val * (KNOB_FRAME_COUNT - 1))));
    const sprite = spriteRef.current;
    if (sprite && lastSpriteFrameRef.current !== frame)
    {
      lastSpriteFrameRef.current = frame;
      sprite.style.backgroundPositionY = `${-frame * KNOB_FRAME_SIZE}px`;
    }

    // Lit LED arc: only repaint/blit when the lit segment index changes.
    const geo = geometryRef.current;
    const ledCanvas = ledCanvasRef.current;
    if (geo && ledCanvas)
    {
      if (ledCanvas.width !== geo.pixelW || ledCanvas.height !== geo.pixelH)
      {
        ledCanvas.width = geo.pixelW;
        ledCanvas.height = geo.pixelH;
        lastLitBlitRef.current = -1;
      }

      const litIndex = Math.round (val * (LED_SEGMENTS - 1));
      if (litIndex >= 0 && litIndex !== lastLitBlitRef.current)
      {
        if (! ledCacheRef.current)
          ledCacheRef.current = document.createElement ('canvas');
        paintLedCache (litIndex);
        const cache = ledCacheRef.current;
        const ctx = ledCanvas.getContext ('2d');
        if (cache && ctx)
        {
          ctx.setTransform (1, 0, 0, 1, 0, 0);
          ctx.clearRect (0, 0, geo.pixelW, geo.pixelH);
          ctx.drawImage (cache, 0, 0);
          lastLitBlitRef.current = litIndex;
        }
      }
    }

    updateReadout (val);
  }, [paintLedCache, updateReadout]);

  const drawRef = useRef (renderValue);
  drawRef.current = renderValue;

  // Preload/decode the CSS background sprite, then repaint the initial state.
  useEffect (() =>
  {
    const img = new Image ();
    img.decoding = 'async';
    let cancelled = false;

    const handleLoad = () =>
    {
      if (cancelled)
        return;
      if (ledCacheRef.current === null)
        ledCacheRef.current = document.createElement ('canvas');
      drawRef.current (displayRef.current);
    };

    img.addEventListener ('load', handleLoad);
    img.src = knobSpriteUrl;
    if (img.complete && img.naturalWidth > 0)
      handleLoad ();

    return () =>
    {
      cancelled = true;
      img.removeEventListener ('load', handleLoad);
    };
  }, []);
  const paintBaseRef = useRef (paintBase);
  paintBaseRef.current = paintBase;

  // Stable self-referential loop used for multi-frame animation.
  const tickRef = useRef<(now: number) => void> (() => {});
  tickRef.current = (now: number) =>
  {
    rafRef.current = null;
    const last = lastFrameRef.current;
    const dt = last > 0 ? Math.min (0.05, Math.max (0.001, (now - last) / 1000)) : 1 / 60;
    lastFrameRef.current = now;

    const pending = pendingBridgeRef.current;
    if (pending !== null)
    {
      pendingBridgeRef.current = null;
      if (lastSentRef.current === null || Math.abs (lastSentRef.current - pending) > 1e-6)
      {
        lastSentRef.current = pending;
        onChangeRef.current (paramIdRef.current, pending);
      }
    }

    const target = targetRef.current;
    let display = displayRef.current;
    const damping = draggingRef.current ? 30 : 16;
    const alpha = 1 - Math.exp (-dt * damping);
    display += (target - display) * alpha;
    if (Math.abs (target - display) < 0.0004)
      display = target;
    displayRef.current = display;

    drawRef.current (display);

    if (draggingRef.current && now - lastReportRef.current >= TOUCH_REPORT_INTERVAL_MS)
    {
      lastReportRef.current = now;
      reportValueRef.current (target);
    }

    const settling = Math.abs (target - display) > 0.0001;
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

  const setExternalValue = useCallback ((next: number) =>
  {
    const clamped = clamp01 (next);
    if (draggingRef.current)
      return;

    if (Math.abs (clamped - targetRef.current) < 0.0005)
    {
      lastSentRef.current = clamped;
      return;
    }

    lastSentRef.current = clamped;
    targetRef.current = clamped;
    schedule ();
  }, [schedule]);

  const setExternalValueRef = useRef (setExternalValue);
  setExternalValueRef.current = setExternalValue;

  useImperativeHandle (ref, () => ({
    setExternalValue: (next: number) => setExternalValueRef.current (next),
  }), []);

  const queueTarget = useCallback ((next: number, reportNow: boolean) =>
  {
    const clamped = clamp01 (next);
    targetRef.current = clamped;
    pendingBridgeRef.current = clamped;
    if (reportNow)
    {
      lastReportRef.current = performance.now ();
      reportValueRef.current (clamped);
    }
    schedule ();
  }, [schedule]);

  const queueTargetRef = useRef (queueTarget);
  queueTargetRef.current = queueTarget;

  // React prop sync for direct (non-imperative) consumers.
  useEffect (() =>
  {
    const val = clamp01 (value);
    if (Math.abs (val - propValueRef.current) < 1e-6)
      return;
    propValueRef.current = val;
    setExternalValueRef.current (val);
  }, [value]);

  // Resize / DPR tracking: repaint cached base plate only when dimensions change.
  useEffect (() =>
  {
    const control = controlRef.current;
    const baseCanvas = baseCanvasRef.current;
    const ledCanvas = ledCanvasRef.current;
    if (! control || ! baseCanvas || ! ledCanvas)
      return;

    if (! ledCacheRef.current)
      ledCacheRef.current = document.createElement ('canvas');

    const handleResize = () =>
    {
      const cssW = control.clientWidth || (compact ? 68 : 96);
      const cssH = control.clientHeight || (compact ? 68 : 96);
      const dpr = Math.max (1, window.devicePixelRatio || 1);
      const geo = measureGeometry (cssW, cssH, dpr);
      const prev = geometryRef.current;

      if (prev
        && prev.cssW === geo.cssW
        && prev.cssH === geo.cssH
        && prev.dpr === geo.dpr)
        return;

      geometryRef.current = geo;
      litCacheKeyRef.current = '';
      lastLitBlitRef.current = -1;
      paintBaseRef.current ();
      drawRef.current (displayRef.current);
    };

    handleResize ();

    let observer: ResizeObserver | null = null;
    if (typeof ResizeObserver !== 'undefined')
    {
      observer = new ResizeObserver (handleResize);
      observer.observe (control);
    }
    window.addEventListener ('resize', handleResize);

    return () =>
    {
      observer?.disconnect ();
      window.removeEventListener ('resize', handleResize);
    };
  }, [compact]);

  useEffect (() => () =>
  {
    if (rafRef.current !== null)
      cancelAnimationFrame (rafRef.current);
    rafRef.current = null;
  }, []);

  const commitWheel = useCallback ((next: number) =>
  {
    queueTargetRef.current (next, true);
  }, []);

  // Native non-passive wheel listener so preventDefault works in WebKitGTK.
  useEffect (() =>
  {
    const element = controlRef.current;
    if (! element)
      return;

    const handleWheel = (event: WheelEvent) =>
    {
      if (event.deltaY === 0)
        return;
      event.preventDefault ();
      const step = event.shiftKey ? 0.002 : 0.01;
      const current = targetRef.current;
      commitWheel (clamp01 (current + (event.deltaY < 0 ? step : -step)));
    };

    element.addEventListener ('wheel', handleWheel, { passive: false });
    return () => element.removeEventListener ('wheel', handleWheel);
  }, [commitWheel]);

  const onPointerDown = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (event.button !== 0)
      return;

    event.preventDefault ();
    event.currentTarget.focus ();
    event.currentTarget.setPointerCapture (event.pointerId);
    dragRef.current = {
      pointerId: event.pointerId,
      lastY: event.clientY,
      lastValue: targetRef.current,
    };
    draggingRef.current = true;
    setDragging (true);
    lastReportRef.current = performance.now ();
    reportValueRef.current (targetRef.current);
  };

  const onPointerMove = (event: PointerEvent<HTMLDivElement>) =>
  {
    const drag = dragRef.current;
    if (! drag || drag.pointerId !== event.pointerId)
      return;

    const deltaY = drag.lastY - event.clientY;
    drag.lastY = event.clientY;
    if (deltaY === 0)
      return;

    const sensitivity = event.shiftKey ? FINE_DRAG_SENSITIVITY : DRAG_SENSITIVITY;
    drag.lastValue = clamp01 (drag.lastValue + deltaY * sensitivity);
    targetRef.current = drag.lastValue;
    pendingBridgeRef.current = drag.lastValue;
    schedule ();
  };

  const flushPendingBridge = useCallback (() =>
  {
    const pending = pendingBridgeRef.current;
    if (pending === null)
      return;
    pendingBridgeRef.current = null;
    if (lastSentRef.current === null || Math.abs (lastSentRef.current - pending) > 1e-6)
    {
      lastSentRef.current = pending;
      onChangeRef.current (paramIdRef.current, pending);
    }
  }, []);

  const endDrag = (event: PointerEvent<HTMLDivElement>) =>
  {
    const drag = dragRef.current;
    if (! drag || drag.pointerId !== event.pointerId)
      return;

    dragRef.current = null;
    draggingRef.current = false;
    setDragging (false);
    if (event.currentTarget.hasPointerCapture (event.pointerId))
      event.currentTarget.releasePointerCapture (event.pointerId);

    flushPendingBridge ();
    reportValueRef.current (targetRef.current);
    schedule ();
  };

  const onKeyDown = (event: KeyboardEvent<HTMLDivElement>) =>
  {
    const step = event.shiftKey ? 0.002 : 0.01;
    const current = targetRef.current;
    let next: number;

    switch (event.key)
    {
      case 'ArrowUp':
      case 'ArrowRight':
        next = current + step;
        break;
      case 'ArrowDown':
      case 'ArrowLeft':
        next = current - step;
        break;
      case 'PageUp':
        next = current + 0.1;
        break;
      case 'PageDown':
        next = current - 0.1;
        break;
      case 'Home':
        next = 0;
        break;
      case 'End':
        next = 1;
        break;
      default:
        return;
    }

    event.preventDefault ();
    queueTarget (next, true);
  };

  // Render from the displayed value so a state-driven re-render (e.g. the
  // dragging class toggle on pointer-up) never snaps the readout/ARIA ahead of
  // the damped needle while it settles toward the target.
  const currentReadout = displayRef.current;
  const readout = formatValue (clamp01 (currentReadout));

  return (
    <div
      className={`rotary-knob${compact ? ' compact' : ''}${dragging ? ' dragging' : ''}`}
      data-param={paramId}
    >
      <div className="rotary-knob-label">
        <span className="rotary-knob-name">{label}</span>
        {sublabel && <span className="rotary-knob-sub">{sublabel}</span>}
      </div>

      <div
        ref={controlRef}
        className="rotary-knob-control"
        role="slider"
        tabIndex={0}
        aria-label={sublabel ? `${label} ${sublabel}` : label}
        aria-valuemin={0}
        aria-valuemax={100}
        aria-valuenow={Math.round (currentReadout * 100)}
        aria-valuetext={readout}
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={endDrag}
        onPointerCancel={endDrag}
        onLostPointerCapture={endDrag}
        onKeyDown={onKeyDown}
        onFocus={() => reportValueRef.current (targetRef.current)}
        onDoubleClick={() => queueTarget (resetValue, true)}
      >
        <canvas ref={baseCanvasRef} className="rotary-knob-base" aria-hidden="true" />
        <div ref={spriteRef} className="rotary-knob-sprite" aria-hidden="true" />
        <canvas ref={ledCanvasRef} className="rotary-knob-canvas" aria-hidden="true" />
      </div>

      <div className="rotary-knob-readout">
        <span ref={readoutRef}>{readout}</span>
      </div>
    </div>
  );
});
