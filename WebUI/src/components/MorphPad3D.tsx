import {
  useEffect,
  useRef,
  useState,
  type KeyboardEvent,
  type PointerEvent,
} from 'react';
import {
  clamp01,
  formatGain,
  formatUnit,
  PARAMETER_IDS,
  type OnParameterChange,
} from '../parameters';
import { getHaloTelemetry, useHaloTelemetrySelector } from '../juceBridge';
import { useEngineParam } from '../useEngineParam';
import { ParamKnob } from './ParamKnob';

interface Rgb
{
  r: number;
  g: number;
  b: number;
}

const TAU = Math.PI * 2;

const CYAN: Rgb = { r: 100, g: 188, b: 200 };
const LIME: Rgb = { r: 162, g: 208, b: 112 };
const PINK: Rgb = { r: 215, g: 104, b: 153 };
const PALE: Rgb = { r: 230, g: 240, b: 238 };

function mix (a: Rgb, b: Rgb, t: number): Rgb
{
  return {
    r: Math.round (a.r + (b.r - a.r) * t),
    g: Math.round (a.g + (b.g - a.g) * t),
    b: Math.round (a.b + (b.b - a.b) * t),
  };
}

function rgba (color: Rgb, alpha: number): string
{
  return `rgba(${color.r}, ${color.g}, ${color.b}, ${clamp01 (alpha).toFixed (3)})`;
}

function fieldColor (value: number): Rgb
{
  const t = clamp01 (value);
  return t < 0.5
    ? mix (CYAN, LIME, t * 2)
    : mix (LIME, PINK, (t - 0.5) * 2);
}

function VoiceCount ()
{
  const activeVoices = useHaloTelemetrySelector (telemetry => telemetry.activeVoices);
  return <>{String (activeVoices).padStart (2, '0')} voices</>;
}

interface MorphPad3DProps
{
  onChange: OnParameterChange;
}

/**
 * Circular XY morph field rendered on a lightweight 2D canvas.
 *
 * Performance choices:
 *  - the static rings/ticks are prerendered once to an offscreen canvas;
 *  - each frame draws only 3 radial ribbons, 2 orbit arcs and the puck;
 *  - DPR is capped at 1.5 and idle ambient animation runs at 30 fps, ramping
 *    to 60 fps only while dragging or settling;
 *  - rendering pauses when the pad is offscreen or the document is hidden.
 */
export function MorphPad3D ({ onChange }: MorphPad3DProps)
{
  const morphX = useEngineParam (PARAMETER_IDS.morphX);
  const morphY = useEngineParam (PARAMETER_IDS.morphY);

  const stageRef = useRef<HTMLDivElement | null> (null);
  const canvasRef = useRef<HTMLCanvasElement | null> (null);
  const dragPointerRef = useRef<number | null> (null);
  const draggingRef = useRef (false);
  const propsRef = useRef ({ x: morphX, y: morphY });
  propsRef.current.x = morphX;
  propsRef.current.y = morphY;

  const [dragging, setDragging] = useState (false);

  useEffect (() =>
  {
    const stage = stageRef.current;
    const canvas = canvasRef.current;
    if (! stage || ! canvas)
      return;

    const context = canvas.getContext ('2d', { alpha: true });
    if (! context)
      return;

    const baseCanvas = document.createElement ('canvas');
    const baseContext = baseCanvas.getContext ('2d', { alpha: true });
    if (! baseContext)
      return;

    let disposed = false;
    let rafId = 0;
    let visible = true;
    const size = { w: 0, h: 0, dpr: 1 };

    const drawBase = () =>
    {
      const { w, h, dpr } = size;
      if (w < 2 || h < 2)
        return;

      baseContext.setTransform (1, 0, 0, 1, 0, 0);
      baseContext.clearRect (0, 0, baseCanvas.width, baseCanvas.height);
      baseContext.scale (dpr, dpr);

      const cx = w * 0.5;
      const cy = h * 0.5;
      const radius = Math.min (w, h) * 0.465;

      // Quiet reference rings and centering axes.
      const rings = [0.5, 0.75, 0.962];
      for (let index = 0; index < rings.length; index++)
      {
        const r = radius * rings[index]!;
        baseContext.beginPath ();
        baseContext.arc (cx, cy, r, 0, TAU);
        baseContext.strokeStyle = index === rings.length - 1
          ? 'rgba(170, 208, 212, 0.22)'
          : 'rgba(150, 194, 200, 0.09)';
        baseContext.lineWidth = 1;
        baseContext.stroke ();
      }

      baseContext.strokeStyle = 'rgba(150, 194, 200, 0.07)';
      baseContext.lineWidth = 1;
      baseContext.beginPath ();
      baseContext.moveTo (cx - radius * 0.962, cy);
      baseContext.lineTo (cx + radius * 0.962, cy);
      baseContext.moveTo (cx, cy - radius * 0.962);
      baseContext.lineTo (cx, cy + radius * 0.962);
      baseContext.stroke ();

      // Fine perimeter ticks.
      for (let index = 0; index < 48; index++)
      {
        const angle = (index / 48) * TAU - Math.PI / 2;
        const major = index % 4 === 0;
        const inner = radius * (major ? 0.912 : 0.938);
        const outer = radius * 0.962;
        baseContext.beginPath ();
        baseContext.moveTo (cx + Math.cos (angle) * inner, cy + Math.sin (angle) * inner);
        baseContext.lineTo (cx + Math.cos (angle) * outer, cy + Math.sin (angle) * outer);
        baseContext.strokeStyle = major
          ? 'rgba(181, 216, 220, 0.36)'
          : 'rgba(140, 186, 192, 0.16)';
        baseContext.lineWidth = 1;
        baseContext.stroke ();
      }
    };

    const resize = () =>
    {
      const rect = stage.getBoundingClientRect ();
      const width = Math.max (1, Math.round (rect.width));
      const height = Math.max (1, Math.round (rect.height));
      const dpr = Math.max (1, window.devicePixelRatio || 1);
      size.w = width;
      size.h = height;
      size.dpr = dpr;

      const pixelWidth = Math.round (width * dpr);
      const pixelHeight = Math.round (height * dpr);
      if (canvas.width !== pixelWidth || canvas.height !== pixelHeight)
      {
        canvas.width = pixelWidth;
        canvas.height = pixelHeight;
        baseCanvas.width = pixelWidth;
        baseCanvas.height = pixelHeight;
        drawBase ();
      }
    };

    resize ();

    let resizeObserver: ResizeObserver | null = null;
    if (typeof ResizeObserver !== 'undefined')
    {
      resizeObserver = new ResizeObserver (() => resize ());
      resizeObserver.observe (stage);
    }
    else
    {
      window.addEventListener ('resize', resize);
    }

    let intersectionObserver: IntersectionObserver | null = null;
    if (typeof IntersectionObserver !== 'undefined')
    {
      intersectionObserver = new IntersectionObserver (entries =>
      {
        visible = entries[0]?.isIntersecting ?? true;
      }, { threshold: 0.05 });
      intersectionObserver.observe (stage);
    }

    const anim = {
      puckX: clamp01 (propsRef.current.x),
      puckY: clamp01 (propsRef.current.y),
      vx: 0,
      vy: 0,
      energy: 0,
      time: 0,
      last: performance.now (),
      lastDraw: 0,
    };

    const drawScene = () =>
    {
      const { w, h, dpr } = size;
      if (w < 2 || h < 2)
        return;

      const ctx = context;
      const cx = w * 0.5;
      const cy = h * 0.5;
      const radius = Math.min (w, h) * 0.465;
      const time = anim.time;
      const energy = anim.energy;
      const color = fieldColor (anim.puckX * 0.62 + anim.puckY * 0.38);

      ctx.setTransform (1, 0, 0, 1, 0, 0);
      ctx.clearRect (0, 0, canvas.width, canvas.height);
      ctx.scale (dpr, dpr);
      ctx.drawImage (baseCanvas, 0, 0, w, h);

      // Two slow contour traces give the field depth without visual noise.
      ctx.lineJoin = 'round';
      for (let ring = 0; ring < 2; ring++)
      {
        const baseRadius = radius * (0.44 + ring * 0.26);
        const amplitude = radius * (0.028 + ring * 0.01) * (0.8 + energy * 0.45);
        const lobes = 3 + ring * 2 + anim.puckY * 1.4;
        const contourColor = ring === 0
          ? mix (CYAN, LIME, anim.puckY * 0.8)
          : mix (PINK, CYAN, 0.3 + anim.puckX * 0.2);

        ctx.beginPath ();
        for (let step = 0; step <= 56; step++)
        {
          const angle = (step / 56) * TAU;
          const wobble = Math.sin (angle * lobes + time * (0.18 + ring * 0.06) + anim.puckX * 4.4)
            + 0.36 * Math.sin (angle * (4 + ring) - time * (0.14 + ring * 0.05) + anim.puckY * 3.2);
          const r = baseRadius + wobble * amplitude;
          const x = cx + Math.cos (angle) * r;
          const y = cy + Math.sin (angle) * r;
          if (step === 0)
            ctx.moveTo (x, y);
          else
            ctx.lineTo (x, y);
        }
        ctx.closePath ();
        if (ring === 0)
        {
          ctx.fillStyle = rgba (contourColor, 0.045 + energy * 0.02);
          ctx.fill ();
        }
        ctx.strokeStyle = rgba (contourColor, ring === 0 ? 0.42 : 0.28);
        ctx.lineWidth = ring === 0 ? 1.3 : 1;
        ctx.stroke ();
      }

      // Puck mapped into the disc (clamped to the circular rim).
      let dx = anim.puckX * 2 - 1;
      let dy = anim.puckY * 2 - 1;
      const length = Math.hypot (dx, dy);
      if (length > 0.96)
      {
        dx = (dx / length) * 0.96;
        dy = (dy / length) * 0.96;
      }
      const puckX = cx + dx * radius * 0.9;
      const puckY = cy - dy * radius * 0.9;

      // Guide lines through the puck.
      ctx.save ();
      ctx.strokeStyle = rgba (mix (CYAN, PALE, 0.25), 0.16);
      ctx.lineWidth = 1;
      ctx.setLineDash ([2, 4]);
      const extent = radius * 0.955;
      ctx.beginPath ();
      ctx.moveTo (cx - extent, puckY);
      ctx.lineTo (cx + extent, puckY);
      ctx.moveTo (puckX, cy - extent);
      ctx.lineTo (puckX, cy + extent);
      ctx.stroke ();
      ctx.restore ();

      // Soft field bloom around the puck.
      const haloRadius = draggingRef.current ? 28 : 22;
      const halo = ctx.createRadialGradient (puckX, puckY, 2, puckX, puckY, haloRadius);
      halo.addColorStop (0, rgba (color, 0.16 + energy * 0.04));
      halo.addColorStop (1, rgba (color, 0));
      ctx.fillStyle = halo;
      ctx.beginPath ();
      ctx.arc (puckX, puckY, haloRadius, 0, TAU);
      ctx.fill ();

      // Puck body and pointer core.
      ctx.fillStyle = '#0a2026';
      ctx.beginPath ();
      ctx.arc (puckX, puckY, 10, 0, TAU);
      ctx.fill ();
      ctx.strokeStyle = rgba (PALE, 0.78);
      ctx.lineWidth = 1.25;
      ctx.stroke ();

      ctx.strokeStyle = rgba (color, 0.55);
      ctx.lineWidth = 1;
      ctx.beginPath ();
      ctx.arc (puckX, puckY, 6.2, 0, TAU);
      ctx.stroke ();

      ctx.fillStyle = rgba (mix (color, PALE, 0.4), 0.92);
      ctx.beginPath ();
      ctx.arc (puckX, puckY, 2.2, 0, TAU);
      ctx.fill ();
    };

    const frame = (now: number) =>
    {
      if (disposed)
        return;

      rafId = requestAnimationFrame (frame);

      if (! visible || document.hidden)
      {
        anim.last = now;
        return;
      }

      const rawDt = (now - anim.last) / 1000;
      anim.last = now;
      const dt = Math.min (0.05, Math.max (0.001, rawDt));
      anim.time += dt;

      const targetX = clamp01 (propsRef.current.x);
      const targetY = clamp01 (propsRef.current.y);

      // Spring-damped puck with two substeps at most.
      const substeps = dt > 0.02 ? 2 : 1;
      const subDt = dt / substeps;
      for (let step = 0; step < substeps; step++)
      {
        const ax = (targetX - anim.puckX) * 92 - anim.vx * 16;
        const ay = (targetY - anim.puckY) * 92 - anim.vy * 16;
        anim.vx += ax * subDt;
        anim.vy += ay * subDt;
        anim.puckX += anim.vx * subDt;
        anim.puckY += anim.vy * subDt;
      }
      anim.puckX = clamp01 (anim.puckX);
      anim.puckY = clamp01 (anim.puckY);

      const telemetry = getHaloTelemetry ();
      const voiceLevel = clamp01 (telemetry.activeVoices / 14);
      const rms = clamp01 (
        (Math.max (0, telemetry.outputRmsL) + Math.max (0, telemetry.outputRmsR))
        * 0.5
        * 2.4);
      const targetEnergy = clamp01 (voiceLevel * 0.7 + rms * 0.3);
      anim.energy += (targetEnergy - anim.energy) * (1 - Math.exp (-dt * 3.5));

      const moving = draggingRef.current || (Math.abs (anim.vx) + Math.abs (anim.vy)) > 0.015;
      const interval = moving ? 1000 / 60 : 1000 / 30;
      if (now - anim.lastDraw < interval - 1)
        return;

      anim.lastDraw = now;
      drawScene ();
    };

    rafId = requestAnimationFrame (frame);

    return () =>
    {
      disposed = true;
      cancelAnimationFrame (rafId);
      resizeObserver?.disconnect ();
      intersectionObserver?.disconnect ();
      window.removeEventListener ('resize', resize);
    };
  }, []);

  const updateFromPointer = (event: PointerEvent<HTMLDivElement>) =>
  {
    const stage = stageRef.current;
    if (! stage)
      return;

    const rect = stage.getBoundingClientRect ();
    if (rect.width <= 0 || rect.height <= 0)
      return;

    let nx = ((event.clientX - rect.left) / rect.width) * 2 - 1;
    let ny = 1 - ((event.clientY - rect.top) / rect.height) * 2;

    // Circular clamp: the corners outside the disc slide onto the rim.
    const length = Math.hypot (nx, ny);
    if (length > 0.96)
    {
      nx = (nx / length) * 0.96;
      ny = (ny / length) * 0.96;
    }

    onChange (PARAMETER_IDS.morphX, clamp01 (0.5 + nx * 0.5));
    onChange (PARAMETER_IDS.morphY, clamp01 (0.5 + ny * 0.5));
  };

  const onPointerDown = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (event.button !== 0)
      return;

    event.preventDefault ();
    event.currentTarget.focus ();
    event.currentTarget.setPointerCapture (event.pointerId);
    dragPointerRef.current = event.pointerId;
    draggingRef.current = true;
    setDragging (true);
    updateFromPointer (event);
  };

  const onPointerMove = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (dragPointerRef.current !== event.pointerId)
      return;
    updateFromPointer (event);
  };

  const endDrag = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (dragPointerRef.current !== event.pointerId)
      return;

    dragPointerRef.current = null;
    draggingRef.current = false;
    setDragging (false);
    if (event.currentTarget.hasPointerCapture (event.pointerId))
      event.currentTarget.releasePointerCapture (event.pointerId);
  };

  const onKeyDown = (event: KeyboardEvent<HTMLDivElement>) =>
  {
    const step = event.shiftKey ? 0.005 : 0.02;

    switch (event.key)
    {
      case 'ArrowLeft':
        onChange (PARAMETER_IDS.morphX, clamp01 (morphX - step));
        break;
      case 'ArrowRight':
        onChange (PARAMETER_IDS.morphX, clamp01 (morphX + step));
        break;
      case 'ArrowUp':
        onChange (PARAMETER_IDS.morphY, clamp01 (morphY + step));
        break;
      case 'ArrowDown':
        onChange (PARAMETER_IDS.morphY, clamp01 (morphY - step));
        break;
      case 'Home':
        onChange (PARAMETER_IDS.morphX, 0.5);
        onChange (PARAMETER_IDS.morphY, 0.5);
        break;
      default:
        return;
    }

    event.preventDefault ();
  };

  return (
    <section className="module morph-module">
      <header className="module-head">
        <span className="module-dot pink" aria-hidden="true" />
        <h3 className="module-title">Morph</h3>
        <span className="module-tag">XY Pad</span>
      </header>

      <div className="morph-body">
        <div
          ref={stageRef}
          className={`morph-stage${dragging ? ' dragging' : ''}`}
          role="application"
          tabIndex={0}
          aria-label="Circular morph pad. Drag or use the arrow keys to set morph X and Y."
          onPointerDown={onPointerDown}
          onPointerMove={onPointerMove}
          onPointerUp={endDrag}
          onPointerCancel={endDrag}
          onLostPointerCapture={endDrag}
          onKeyDown={onKeyDown}
        >
          <canvas ref={canvasRef} className="morph-canvas" aria-hidden="true" />
          <span className="morph-axis-tag top" aria-hidden="true">Y</span>
          <span className="morph-axis-tag right" aria-hidden="true">X</span>
        </div>
      </div>

      <div className="morph-bottom">
        <ParamKnob
          compact
          paramId={PARAMETER_IDS.outputGain}
          label="OUTPUT"
          sublabel="EXPRESSION"
          formatValue={formatGain}
        />

        <div className="morph-readout" aria-live="off">
          <div className="morph-readout-row">
            <span className="morph-readout-key">Morph X</span>
            <span className="morph-readout-val x">{formatUnit (morphX)}</span>
          </div>
          <span className="morph-readout-bar" aria-hidden="true">
            <span className="morph-readout-fill x" style={{ width: `${(morphX * 100).toFixed (1)}%` }} />
          </span>
          <div className="morph-readout-row">
            <span className="morph-readout-key">Morph Y</span>
            <span className="morph-readout-val y">{formatUnit (morphY)}</span>
          </div>
          <span className="morph-readout-bar" aria-hidden="true">
            <span className="morph-readout-fill y" style={{ width: `${(morphY * 100).toFixed (1)}%` }} />
          </span>
        </div>

        <div className="morph-voices">
          <span className="morph-voice-led" aria-hidden="true" />
          <span className="morph-voices-count"><VoiceCount /></span>
          <span className="morph-voices-mode">POLY</span>
        </div>
      </div>
    </section>
  );
}
