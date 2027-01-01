import {
  useCallback,
  useEffect,
  useRef,
  type KeyboardEvent,
  type PointerEvent,
} from 'react';
import {
  clamp01,
  DEFAULT_PARAMETERS,
  formatUnit,
  PARAMETER_IDS,
  type OnParameterChange,
} from '../parameters';
import {
  getEngineParam,
  getHaloTelemetry,
  subscribeEngineParam,
} from '../juceBridge';
import { useReportParamTouch } from './ParameterFocus';
import orbitalBackdropUrl from '../assets/blender/bg_orbital_36.png';

const TAU = Math.PI * 2;
const TOUCH_REPORT_INTERVAL_MS = 80;
const ORBITAL_FRAME_COUNT = 36;
const ORBITAL_FRAME_W = 360;
const ORBITAL_FRAME_H = 220;
const MAX_DRAW_FPS = 30;

// Bakes a radial reticle glow sprite once at mount so the animation loop can
// blit it with drawImage instead of allocating gradients every frame.
function makeGlowSprite (
  size: number,
  paint: (ctx: CanvasRenderingContext2D, size: number) => void,
): HTMLCanvasElement
{
  const sprite = document.createElement ('canvas');
  sprite.width = size;
  sprite.height = size;
  const spriteCtx = sprite.getContext ('2d');
  if (spriteCtx)
    paint (spriteCtx, size);
  return sprite;
}

interface OrbitalMorphPadProps
{
  onChange: OnParameterChange;
}

/**
 * Cosmic XY performance field rendered on a single hardware-composited canvas.
 *
 * Performance design for WebKitGTK:
 *  - the seamless 36-frame 360x220 cosmic backdrop sprite (bg_orbital_36.png)
 *    fills the canvas beneath a DPR-exact cached coordinate grid;
 *  - the canvas redraws at a 24-30fps cadence modulated by activeVoices + XY,
 *    with the backdrop frame advancing smoothly along its 360-degree loop;
 *  - pointer movement writes only local refs and commits bridge updates at
 *    most once per requestAnimationFrame (coalescing all pointer events);
 *  - display X/Y ease toward the target with exponential damping at 60fps for
 *    the OLED footer readout, while the canvas itself paints at <=30fps;
 *  - the amber target reticle is drawn with seeded constants and no per-frame
 *    allocations.
 */
export function OrbitalMorphPad ({ onChange }: OrbitalMorphPadProps)
{
  const initialX = clamp01 (getEngineParam (PARAMETER_IDS.morphX, DEFAULT_PARAMETERS[PARAMETER_IDS.morphX]));
  const initialY = clamp01 (getEngineParam (PARAMETER_IDS.morphY, DEFAULT_PARAMETERS[PARAMETER_IDS.morphY]));
  const reportTouch = useReportParamTouch ();

  const stageRef = useRef<HTMLDivElement | null> (null);
  const canvasRef = useRef<HTMLCanvasElement | null> (null);
  const footXRef = useRef<HTMLSpanElement | null> (null);
  const footYRef = useRef<HTMLSpanElement | null> (null);

  const targetRef = useRef ({ x: initialX, y: initialY });
  const lastSentRef = useRef ({ x: initialX, y: initialY });
  const dragPointerRef = useRef<number | null> (null);
  const draggingRef = useRef (false);
  const dirtyRef = useRef (false);
  const rectRef = useRef ({ left: 0, top: 0, width: 0, height: 0 });
  const lastReportRef = useRef (0);
  const lastFootRef = useRef ({ x: '', y: '' });

  const onChangeRef = useRef (onChange);
  onChangeRef.current = onChange;
  const reportTouchRef = useRef (reportTouch);
  reportTouchRef.current = reportTouch;

  const reportOrbit = useCallback ((x: number, y: number) =>
  {
    reportTouchRef.current ({
      paramId: PARAMETER_IDS.morphX,
      label: 'ORBITAL X / Y',
      value: x,
      formatted: `X${formatUnit (x)} // Y${formatUnit (y)}`,
    });
  }, []);

  const updateFoot = useCallback ((x: number, y: number) =>
  {
    const xText = formatUnit (x);
    const yText = formatUnit (y);
    const foot = lastFootRef.current;
    if (foot.x !== xText)
    {
      foot.x = xText;
      if (footXRef.current)
        footXRef.current.textContent = xText;
    }
    if (foot.y !== yText)
    {
      foot.y = yText;
      if (footYRef.current)
        footYRef.current.textContent = yText;
    }
  }, []);

  // External engine changes (preset recall, linked controls) flow into the
  // local target refs without triggering React re-renders.
  useEffect (() =>
  {
    const unsubscribeX = subscribeEngineParam (PARAMETER_IDS.morphX, value =>
    {
      if (draggingRef.current)
        return;
      targetRef.current.x = clamp01 (value);
    });
    const unsubscribeY = subscribeEngineParam (PARAMETER_IDS.morphY, value =>
    {
      if (draggingRef.current)
        return;
      targetRef.current.y = clamp01 (value);
    });

    return () =>
    {
      unsubscribeX ();
      unsubscribeY ();
    };
  }, []);

  useEffect (() =>
  {
    const stage = stageRef.current;
    const canvas = canvasRef.current;
    if (! stage || ! canvas)
      return;

    const ctx = canvas.getContext ('2d', { alpha: false });
    if (! ctx)
      return;

    const gridCanvas = document.createElement ('canvas');
    const gridCtx = gridCanvas.getContext ('2d');
    if (! gridCtx)
      return;

    let disposed = false;
    let rafId = 0;
    let onScreen = true;
    let lastCommitTime = 0;
    let lastTouchTime = 0;
    let lastDrawTime = 0;
    const size = { w: 0, h: 0, dpr: 1 };

    // Seamless 36-frame EEVEE cosmic backdrop (360x220 per frame, vertical).
    const backdropImage = new Image ();
    backdropImage.decoding = 'async';
    let backdropReady = false;
    const handleBackdropLoad = () =>
    {
      if (! disposed && backdropImage.naturalWidth > 0)
        backdropReady = true;
    };
    backdropImage.addEventListener ('load', handleBackdropLoad);
    backdropImage.src = orbitalBackdropUrl;
    if (backdropImage.complete && backdropImage.naturalWidth > 0)
      handleBackdropLoad ();

    const reticleGlowSprite = makeGlowSprite (128, (sctx, s) =>
    {
      const c = s * 0.5;
      const grad = sctx.createRadialGradient (c, c, 0, c, c, c);
      grad.addColorStop (0, 'rgba(255, 204, 132, 0.4)');
      grad.addColorStop (0.45, 'rgba(245, 158, 11, 0.16)');
      grad.addColorStop (1, 'rgba(245, 158, 11, 0)');
      sctx.fillStyle = grad;
      sctx.fillRect (0, 0, s, s);
    });

    const paintGrid = () =>
    {
      const { w, h, dpr } = size;
      if (w < 2 || h < 2)
        return;

      const pixelW = gridCanvas.width;
      const pixelH = gridCanvas.height;
      const cx = w * 0.5;
      const cy = h * 0.5;

      gridCtx.setTransform (1, 0, 0, 1, 0, 0);
      gridCtx.clearRect (0, 0, pixelW, pixelH);
      gridCtx.lineWidth = 1;

      const lineX = (cssX: number) => Math.round (cssX * dpr) + 0.5;
      const lineY = (cssY: number) => Math.round (cssY * dpr) + 0.5;
      const minor = 20;
      const major = 80;

      for (let x = 0; x <= w; x += minor)
      {
        const isMajor = Math.round (x) % major === 0;
        gridCtx.strokeStyle = isMajor
          ? 'rgba(104, 168, 255, 0.13)'
          : 'rgba(104, 168, 255, 0.05)';
        gridCtx.beginPath ();
        gridCtx.moveTo (lineX (x), 0);
        gridCtx.lineTo (lineX (x), pixelH);
        gridCtx.stroke ();
      }

      for (let y = 0; y <= h; y += minor)
      {
        const isMajor = Math.round (y) % major === 0;
        gridCtx.strokeStyle = isMajor
          ? 'rgba(104, 168, 255, 0.13)'
          : 'rgba(104, 168, 255, 0.05)';
        gridCtx.beginPath ();
        gridCtx.moveTo (0, lineY (y));
        gridCtx.lineTo (pixelW, lineY (y));
        gridCtx.stroke ();
      }

      // Center crosshair axes.
      gridCtx.strokeStyle = 'rgba(155, 210, 255, 0.22)';
      gridCtx.beginPath ();
      gridCtx.moveTo (0, lineY (cy));
      gridCtx.lineTo (pixelW, lineY (cy));
      gridCtx.moveTo (lineX (cx), 0);
      gridCtx.lineTo (lineX (cx), pixelH);
      gridCtx.stroke ();

      // Precision center mark.
      gridCtx.strokeStyle = 'rgba(190, 228, 255, 0.38)';
      gridCtx.beginPath ();
      gridCtx.moveTo (lineX (cx - 7), lineY (cy));
      gridCtx.lineTo (lineX (cx + 7), lineY (cy));
      gridCtx.moveTo (lineX (cx), lineY (cy - 7));
      gridCtx.lineTo (lineX (cx), lineY (cy + 7));
      gridCtx.stroke ();

      // Edge ruler ticks.
      gridCtx.strokeStyle = 'rgba(140, 190, 248, 0.28)';
      for (let x = 10; x < w; x += 10)
      {
        const tall = x % 50 === 0;
        const tick = Math.round ((tall ? 6 : 3) * dpr);
        gridCtx.beginPath ();
        gridCtx.moveTo (lineX (x), 0);
        gridCtx.lineTo (lineX (x), tick);
        gridCtx.moveTo (lineX (x), pixelH - tick);
        gridCtx.lineTo (lineX (x), pixelH);
        gridCtx.stroke ();
      }
      for (let y = 10; y < h; y += 10)
      {
        const tall = y % 50 === 0;
        const tick = Math.round ((tall ? 6 : 3) * dpr);
        gridCtx.beginPath ();
        gridCtx.moveTo (0, lineY (y));
        gridCtx.lineTo (tick, lineY (y));
        gridCtx.moveTo (pixelW - tick, lineY (y));
        gridCtx.lineTo (pixelW, lineY (y));
        gridCtx.stroke ();
      }

      // Corner framing brackets.
      const bracket = Math.round (13 * dpr);
      const inset = Math.round (7 * dpr);
      gridCtx.strokeStyle = 'rgba(176, 218, 255, 0.44)';
      gridCtx.lineWidth = Math.max (1, Math.round (dpr));
      const corners: Array<[number, number, number, number]> = [
        [inset, inset, 1, 1],
        [pixelW - inset, inset, -1, 1],
        [inset, pixelH - inset, 1, -1],
        [pixelW - inset, pixelH - inset, -1, -1],
      ];
      for (const [bx, by, sx, sy] of corners)
      {
        gridCtx.beginPath ();
        gridCtx.moveTo (bx + sx * bracket + 0.5, by + 0.5);
        gridCtx.lineTo (bx + 0.5, by + 0.5);
        gridCtx.lineTo (bx + 0.5, by + sy * bracket + 0.5);
        gridCtx.stroke ();
      }
    };

    const resize = () =>
    {
      const w = Math.max (1, Math.round (canvas.clientWidth || stage.clientWidth));
      const h = Math.max (1, Math.round (canvas.clientHeight || stage.clientHeight));
      const dpr = Math.max (1, window.devicePixelRatio || 1);

      if (size.w === w && size.h === h && size.dpr === dpr)
        return;

      size.w = w;
      size.h = h;
      size.dpr = dpr;

      const pixelW = Math.round (w * dpr);
      const pixelH = Math.round (h * dpr);
      canvas.width = pixelW;
      canvas.height = pixelH;
      gridCanvas.width = pixelW;
      gridCanvas.height = pixelH;
      paintGrid ();
      lastDrawTime = 0;
    };

    resize ();

    let resizeObserver: ResizeObserver | null = null;
    if (typeof ResizeObserver !== 'undefined')
    {
      resizeObserver = new ResizeObserver (() => resize ());
      resizeObserver.observe (stage);
    }
    window.addEventListener ('resize', resize);

    let intersectionObserver: IntersectionObserver | null = null;
    if (typeof IntersectionObserver !== 'undefined')
    {
      intersectionObserver = new IntersectionObserver (entries =>
      {
        onScreen = entries[0]?.isIntersecting ?? true;
      }, { threshold: 0.04 });
      intersectionObserver.observe (stage);
    }

    const anim = {
      x: targetRef.current.x,
      y: targetRef.current.y,
      time: 0,
      orbitFrame: 0,
      energy: 0.38,
      voices: 6,
      last: performance.now (),
    };

    const drawScene = () =>
    {
      const { w, h, dpr } = size;
      if (w < 2 || h < 2)
        return;

      const cx = w * 0.5;
      const cy = h * 0.5;
      const energy = anim.energy;
      const voiceNorm = clamp01 (anim.voices / 12);
      const ax = anim.x;
      const ay = anim.y;
      const nx = ax * 2 - 1;
      const ny = ay * 2 - 1;

      // --- Seamless 36-frame cosmic backdrop (cover-fit + subtle XY drift) --
      ctx.setTransform (1, 0, 0, 1, 0, 0);
      ctx.globalAlpha = 1;
      ctx.globalCompositeOperation = 'source-over';

      if (backdropReady)
      {
        const frame = Math.floor (anim.orbitFrame) % ORBITAL_FRAME_COUNT;
        const coverScale = Math.max (w / ORBITAL_FRAME_W, h / ORBITAL_FRAME_H);
        const zoom = 1.045 + energy * 0.022 + voiceNorm * 0.012;
        const drawW = ORBITAL_FRAME_W * coverScale * zoom;
        const drawH = ORBITAL_FRAME_H * coverScale * zoom;
        const maxShiftX = Math.max (0, (drawW - w) * 0.5 - 2);
        const maxShiftY = Math.max (0, (drawH - h) * 0.5 - 2);
        const shiftX = Math.max (-maxShiftX, Math.min (maxShiftX, nx * 5));
        const shiftY = Math.max (-maxShiftY, Math.min (maxShiftY, -ny * 5));
        const dx = (w - drawW) * 0.5 + shiftX;
        const dy = (h - drawH) * 0.5 + shiftY;

        ctx.drawImage (
          backdropImage,
          0, frame * ORBITAL_FRAME_H, ORBITAL_FRAME_W, ORBITAL_FRAME_H,
          dx * dpr, dy * dpr, drawW * dpr, drawH * dpr);
      }
      else
      {
        ctx.fillStyle = '#060913';
        ctx.fillRect (0, 0, canvas.width, canvas.height);
      }

      // --- Crisp DPR-exact coordinate grid cache ---------------------------
      ctx.drawImage (gridCanvas, 0, 0);

      // --- Amber XY target reticle ----------------------------------------
      ctx.setTransform (dpr, 0, 0, dpr, 0, 0);

      const pad = 24;
      const tx = pad + ax * (w - pad * 2);
      const ty = pad + (1 - ay) * (h - pad * 2);
      const snap = (v: number) => (Math.round (v * dpr) + 0.5) / dpr;
      const rtx = snap (tx);
      const rty = snap (ty);
      const time = anim.time;

      ctx.save ();
      ctx.strokeStyle = 'rgba(245, 158, 11, 0.24)';
      ctx.lineWidth = 1 / dpr;
      ctx.setLineDash ([2, 4]);
      ctx.beginPath ();
      ctx.moveTo (pad - 12, rty);
      ctx.lineTo (w - pad + 12, rty);
      ctx.moveTo (rtx, pad - 12);
      ctx.lineTo (rtx, h - pad + 12);
      ctx.stroke ();
      ctx.restore ();

      const pulse = 0.82 + Math.sin (time * 3.2) * 0.1;
      const reticleRadius = 27 * pulse;
      ctx.drawImage (
        reticleGlowSprite,
        tx - reticleRadius, ty - reticleRadius,
        reticleRadius * 2, reticleRadius * 2);

      ctx.save ();
      ctx.translate (tx, ty);
      ctx.rotate (time * 0.18);
      ctx.beginPath ();
      ctx.arc (0, 0, 14.5, 0, TAU);
      ctx.strokeStyle = 'rgba(245, 158, 11, 0.52)';
      ctx.lineWidth = 1 / dpr;
      ctx.setLineDash ([3, 3]);
      ctx.stroke ();
      ctx.restore ();

      ctx.beginPath ();
      ctx.arc (tx, ty, 9.4, 0, TAU);
      ctx.strokeStyle = '#f59e0b';
      ctx.lineWidth = 1.6;
      ctx.stroke ();

      ctx.strokeStyle = '#ffd08c';
      ctx.lineWidth = 1.4;
      ctx.beginPath ();
      ctx.moveTo (rtx, ty - 16);
      ctx.lineTo (rtx, ty - 11.5);
      ctx.moveTo (rtx, ty + 11.5);
      ctx.lineTo (rtx, ty + 16);
      ctx.moveTo (tx - 16, rty);
      ctx.lineTo (tx - 11.5, rty);
      ctx.moveTo (tx + 11.5, rty);
      ctx.lineTo (tx + 16, rty);
      ctx.stroke ();

      ctx.fillStyle = '#ffe2b4';
      ctx.beginPath ();
      ctx.arc (tx, ty, 2.4, 0, TAU);
      ctx.fill ();

      ctx.beginPath ();
      ctx.arc (tx, ty, 4.6, 0, TAU);
      ctx.strokeStyle = 'rgba(245, 158, 11, 0.62)';
      ctx.lineWidth = 1;
      ctx.stroke ();
    };

    const commitTargets = (now: number, force: boolean) =>
    {
      const target = targetRef.current;
      const lastSent = lastSentRef.current;
      const changed = Math.abs (target.x - lastSent.x) > 1e-5
        || Math.abs (target.y - lastSent.y) > 1e-5;
      if (! changed)
      {
        dirtyRef.current = false;
        return;
      }
      if (! force && now - lastCommitTime < 12)
        return;

      lastCommitTime = now;
      lastSent.x = target.x;
      lastSent.y = target.y;
      dirtyRef.current = false;
      onChangeRef.current (PARAMETER_IDS.morphX, target.x);
      onChangeRef.current (PARAMETER_IDS.morphY, target.y);
    };

    const frame = (now: number) =>
    {
      if (disposed)
        return;

      rafId = requestAnimationFrame (frame);
      if (! onScreen || document.hidden)
      {
        anim.last = now;
        lastDrawTime = now;
        return;
      }

      const dt = Math.min (0.1, Math.max (0.001, (now - anim.last) / 1000));
      anim.last = now;
      anim.time += dt;

      // Coalesced bridge commit: at most once per animation frame.
      if (dirtyRef.current || draggingRef.current)
        commitTargets (now, false);

      const targetX = clamp01 (targetRef.current.x);
      const targetY = clamp01 (targetRef.current.y);
      const follow = 1 - Math.exp (-dt * (draggingRef.current ? 26 : 14));
      anim.x += (targetX - anim.x) * follow;
      anim.y += (targetY - anim.y) * follow;
      if (Math.abs (targetX - anim.x) < 0.0003)
        anim.x = targetX;
      if (Math.abs (targetY - anim.y) < 0.0003)
        anim.y = targetY;

      updateFoot (anim.x, anim.y);

      if (draggingRef.current && now - lastTouchTime >= TOUCH_REPORT_INTERVAL_MS)
      {
        lastTouchTime = now;
        lastReportRef.current = now;
        reportOrbit (targetX, targetY);
      }

      const telemetry = getHaloTelemetry ();
      const voices = Math.max (0, telemetry.activeVoices);
      anim.voices += (voices - anim.voices) * (1 - Math.exp (-dt * 4));
      const voiceEnergy = clamp01 (voices / 12);
      const rmsEnergy = clamp01 (
        ((Math.max (0, telemetry.outputRmsL) + Math.max (0, telemetry.outputRmsR)) * 0.5) * 2.5);
      const targetEnergy = clamp01 (voiceEnergy * 0.55 + rmsEnergy * 0.45);
      anim.energy += (targetEnergy - anim.energy) * (1 - Math.exp (-dt * 2.8));

      // Throttle canvas rasterisation to <=30fps (WebKitGTK/Intel compositing).
      const minFrameMs = 1000 / MAX_DRAW_FPS;
      if (lastDrawTime > 0 && now - lastDrawTime < minFrameMs - 0.5)
        return;
      const drawDt = lastDrawTime > 0
        ? Math.min (0.1, Math.max (0.001, (now - lastDrawTime) / 1000))
        : dt;
      lastDrawTime = now;

      // Advance the seamless 36-frame backdrop loop (24-30fps modulated by
      // activeVoices + XY offset).
      const xyDrive = clamp01 (
        Math.abs (anim.x - 0.5) * 1.44 + Math.abs (anim.y - 0.5) * 1.0);
      const backdropFps = 24 + voiceEnergy * 4 + xyDrive * 2;
      anim.orbitFrame = (anim.orbitFrame + drawDt * backdropFps) % ORBITAL_FRAME_COUNT;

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
      backdropImage.removeEventListener ('load', handleBackdropLoad);
    };
  }, [reportOrbit, updateFoot]);

  const updateTargetFromClient = (clientX: number, clientY: number) =>
  {
    const rect = rectRef.current;
    if (rect.width <= 0 || rect.height <= 0)
      return;

    const nextX = clamp01 ((clientX - rect.left) / rect.width);
    const nextY = clamp01 (1 - (clientY - rect.top) / rect.height);
    targetRef.current.x = nextX;
    targetRef.current.y = nextY;
    dirtyRef.current = true;
    updateFoot (nextX, nextY);
  };

  const onPointerDown = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (event.button !== 0)
      return;

    event.preventDefault ();
    event.currentTarget.focus ();
    event.currentTarget.setPointerCapture (event.pointerId);
    const rect = event.currentTarget.getBoundingClientRect ();
    rectRef.current = {
      left: rect.left,
      top: rect.top,
      width: rect.width,
      height: rect.height,
    };
    dragPointerRef.current = event.pointerId;
    draggingRef.current = true;
    event.currentTarget.classList.add ('dragging');
    lastReportRef.current = performance.now ();
    updateTargetFromClient (event.clientX, event.clientY);
    reportOrbit (targetRef.current.x, targetRef.current.y);
  };

  const onPointerMove = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (dragPointerRef.current !== event.pointerId)
      return;

    updateTargetFromClient (event.clientX, event.clientY);
    const now = performance.now ();
    if (now - lastReportRef.current >= TOUCH_REPORT_INTERVAL_MS)
    {
      lastReportRef.current = now;
      reportOrbit (targetRef.current.x, targetRef.current.y);
    }
  };

  const endDrag = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (dragPointerRef.current !== event.pointerId)
      return;

    dragPointerRef.current = null;
    draggingRef.current = false;
    event.currentTarget.classList.remove ('dragging');
    if (event.currentTarget.hasPointerCapture (event.pointerId))
      event.currentTarget.releasePointerCapture (event.pointerId);

    const target = targetRef.current;
    const lastSent = lastSentRef.current;
    if (Math.abs (target.x - lastSent.x) > 1e-5 || Math.abs (target.y - lastSent.y) > 1e-5)
    {
      lastSent.x = target.x;
      lastSent.y = target.y;
      onChangeRef.current (PARAMETER_IDS.morphX, target.x);
      onChangeRef.current (PARAMETER_IDS.morphY, target.y);
    }
    dirtyRef.current = false;
    event.currentTarget.setAttribute (
      'aria-valuetext',
      `Harmonic ${formatUnit (target.x)}, Spatial ${formatUnit (target.y)}`);
    reportOrbit (target.x, target.y);
  };

  const onKeyDown = (event: KeyboardEvent<HTMLDivElement>) =>
  {
    const step = event.shiftKey ? 0.005 : 0.02;
    const current = targetRef.current;
    let nextX = current.x;
    let nextY = current.y;

    switch (event.key)
    {
      case 'ArrowLeft':
        nextX = clamp01 (current.x - step);
        break;
      case 'ArrowRight':
        nextX = clamp01 (current.x + step);
        break;
      case 'ArrowUp':
        nextY = clamp01 (current.y + step);
        break;
      case 'ArrowDown':
        nextY = clamp01 (current.y - step);
        break;
      case 'Home':
        nextX = 0.5;
        nextY = 0.5;
        break;
      default:
        return;
    }

    event.preventDefault ();
    targetRef.current.x = nextX;
    targetRef.current.y = nextY;
    dirtyRef.current = true;
    updateFoot (nextX, nextY);
    reportOrbit (nextX, nextY);
    event.currentTarget.setAttribute (
      'aria-valuetext',
      `Harmonic ${formatUnit (nextX)}, Spatial ${formatUnit (nextY)}`);
  };

  return (
    <div className="orbital-shell">
      <div
        ref={stageRef}
        className="orbital-window"
        role="application"
        tabIndex={0}
        aria-label="Granular orbital field. Drag or use arrow keys to set harmonic X and spatial Y morph."
        aria-valuetext={`Harmonic ${formatUnit (initialX)}, Spatial ${formatUnit (initialY)}`}
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={endDrag}
        onPointerCancel={endDrag}
        onLostPointerCapture={endDrag}
        onKeyDown={onKeyDown}
      >
        <canvas ref={canvasRef} className="orbital-canvas" aria-hidden="true" />
        <span className="orbital-glass" aria-hidden="true" />
      </div>

      <div className="orbital-oled-foot" aria-live="off">
        <span className="orbital-foot-axis">
          <span className="orbital-foot-key">X</span>
          <span className="orbital-foot-label">// HARMONIC</span>
          <span ref={footXRef} className="orbital-foot-value">{formatUnit (targetRef.current.x)}</span>
        </span>
        <span className="orbital-foot-divider" aria-hidden="true" />
        <span className="orbital-foot-axis right">
          <span className="orbital-foot-key">Y</span>
          <span className="orbital-foot-label">// SPATIAL</span>
          <span ref={footYRef} className="orbital-foot-value">{formatUnit (targetRef.current.y)}</span>
        </span>
      </div>
    </div>
  );
}
