import { lazy, Suspense, useCallback, useRef, useState, type KeyboardEvent, type PointerEvent } from 'react';
import { clamp01, formatUnit, PARAMETER_IDS, type OnParameterChange } from '../parameters';
import { LITE_UI } from '../uiMode';

export { ORB_ASSET_PATH, ORB_STATE_MACHINE } from '../orbConfig';

const RiveOrb = lazy (() => import ('./RiveOrb'));

interface MorphOrbProps
{
  morphX: number;
  morphY: number;
  onChange: OnParameterChange;
}

/**
 * Central Morph Orb. In full mode lazily renders the Rive state machine
 * OrbMachine from /assets/kallos-orb.riv and feeds its numeric inputs morphX
 * and morphY. In lite mode (the WebKitGTK default), Rive/WASM is never loaded
 * and the vector orb is used directly. Dragging the stage or using the arrow
 * keys sets the morph position.
 */
export function MorphOrb ({ morphX, morphY, onChange }: MorphOrbProps)
{
  const [loaded, setLoaded] = useState (false);
  const [failed, setFailed] = useState (false);
  const stageRef = useRef<HTMLDivElement> (null);
  const dragPointerRef = useRef<number | null> (null);

  const handleLoad = useCallback (() => setLoaded (true), []);
  const handleLoadError = useCallback (() =>
  {
    setFailed (true);
    setLoaded (false);
  }, []);

  const updateFromPointer = (event: PointerEvent<HTMLDivElement>) =>
  {
    const stage = stageRef.current;
    if (! stage)
      return;

    const rect = stage.getBoundingClientRect();
    if (rect.width <= 0 || rect.height <= 0)
      return;

    const x = clamp01 ((event.clientX - rect.left) / rect.width);
    const y = clamp01 (1 - (event.clientY - rect.top) / rect.height);
    onChange (PARAMETER_IDS.morphX, x);
    onChange (PARAMETER_IDS.morphY, y);
  };

  const onPointerDown = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (event.button !== 0)
      return;
    event.preventDefault();
    event.currentTarget.focus();
    event.currentTarget.setPointerCapture (event.pointerId);
    dragPointerRef.current = event.pointerId;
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

    event.preventDefault();
  };

  const coreOffsetX = (morphX - 0.5) * 22;
  const coreOffsetY = (0.5 - morphY) * 22;
  const orbitAngle = morphX * Math.PI * 2 - Math.PI / 2;
  const orbitRadius = 84 + morphY * 14;
  const orbitDotX = 120 + Math.cos (orbitAngle) * orbitRadius;
  const orbitDotY = 120 + Math.sin (orbitAngle) * orbitRadius;
  const riveReady = ! LITE_UI && loaded;
  const statusText = LITE_UI
    ? 'STATIC ORB · LITE'
    : (failed ? 'VECTOR PLACEHOLDER' : (loaded ? 'ORB MACHINE · LIVE' : 'LOADING ORB MACHINE'));
  const statusClass = LITE_UI
    ? ' static'
    : (failed ? ' fallback' : (loaded ? ' live' : ''));

  return (
    <div className="orb-column">
      <p className="orb-heading">MORPH ORB</p>

      <div
        ref={stageRef}
        className={`orb-stage${riveReady ? ' rive-ready' : ''}`}
        role="application"
        tabIndex={0}
        aria-label="Morph orb. Drag or use the arrow keys to set morph X and Y."
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={endDrag}
        onPointerCancel={endDrag}
        onLostPointerCapture={endDrag}
        onKeyDown={onKeyDown}
      >
        <div className="orb-aura" aria-hidden="true" />

        <svg className="orb-fallback" viewBox="0 0 240 240" aria-hidden="true">
          <defs>
            <radialGradient id="orb-core" cx="0.5" cy="0.5" r="0.5">
              <stop offset="0" stopColor="#ffe1ad" stopOpacity="0.95" />
              <stop offset="0.32" stopColor="#e8a84c" stopOpacity="0.8" />
              <stop offset="0.62" stopColor="#5ba4cf" stopOpacity="0.42" />
              <stop offset="1" stopColor="#0b1118" stopOpacity="0" />
            </radialGradient>
            <radialGradient id="orb-body" cx="0.38" cy="0.32" r="0.8">
              <stop offset="0" stopColor="#24313d" />
              <stop offset="0.55" stopColor="#101820" />
              <stop offset="1" stopColor="#06090d" />
            </radialGradient>
          </defs>

          <circle cx="120" cy="120" r="111" className="orb-ring outer" />
          <circle cx="120" cy="120" r="96" className="orb-ring dashed" />
          <circle cx="120" cy="120" r="76" className="orb-ring inner" />

          <g transform={`translate(${coreOffsetX.toFixed (2)} ${coreOffsetY.toFixed (2)})`}>
            <circle cx="120" cy="120" r="62" fill="url(#orb-core)" />
            <circle cx="120" cy="120" r="50" fill="url(#orb-body)" className="orb-core-body" />
            <ellipse cx="104" cy="100" rx="24" ry="14" fill="#ffffff" opacity="0.08" transform="rotate(-28 104 100)" />
            <circle cx="120" cy="120" r="50" className="orb-core-rim" />
          </g>

          <circle cx={orbitDotX.toFixed (2)} cy={orbitDotY.toFixed (2)} r="4.2" className="orb-orbit-dot" />
        </svg>

        {! LITE_UI && ! failed && (
          <Suspense fallback={null}>
            <RiveOrb
              morphX={morphX}
              morphY={morphY}
              onReady={handleLoad}
              onError={handleLoadError}
            />
          </Suspense>
        )}

        <span className={`orb-status${statusClass}`}>{statusText}</span>
      </div>

      <div className="orb-readout" aria-live="off">
        <span className="orb-readout-x">X {formatUnit (morphX)}</span>
        <span className="orb-readout-sep">/</span>
        <span className="orb-readout-y">Y {formatUnit (morphY)}</span>
      </div>
    </div>
  );
}
