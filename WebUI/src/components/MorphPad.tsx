import {
  useCallback,
  useRef,
  useState,
  type KeyboardEvent,
  type PointerEvent,
} from 'react';
import { clamp01, formatUnit, PARAMETER_IDS, type OnParameterChange } from '../parameters';
import { useEngineParam } from '../useEngineParam';
import { setEngineParam } from '../juceBridge';
import crosshairGridBase from '../assets/crosshair-grid-base.svg?url';
import morphPuck from '../assets/morph-puck.svg?url';
import slottedFastener from '../assets/slotted-fastener.svg?url';

const FIELD_W = 516;
const FIELD_H = 276;
const PUCK = 54;

/** Rectangular XY morph field matching the Figma "Architectural morph field". */
export function MorphPad ({ onChange }: { onChange: OnParameterChange })
{
  const x = useEngineParam (PARAMETER_IDS.morphX);
  const y = useEngineParam (PARAMETER_IDS.morphY);

  const nx = clamp01 (x);
  const ny = clamp01 (y);
  const puckX = nx * (FIELD_W - PUCK);
  const puckY = (1 - ny) * (FIELD_H - PUCK);

  const stageRef = useRef<HTMLDivElement | null> (null);
  const [dragging, setDragging] = useState (false);

  const commit = useCallback ((nextX: number, nextY: number) =>
  {
    onChange (PARAMETER_IDS.morphX, clamp01 (nextX));
    onChange (PARAMETER_IDS.morphY, clamp01 (nextY));
  }, [onChange]);

  const updateFromPointer = useCallback ((event: PointerEvent<HTMLElement>) =>
  {
    const stage = stageRef.current;
    if (! stage)
      return;
    const rect = stage.getBoundingClientRect ();
    if (rect.width <= 0 || rect.height <= 0)
      return;
    const lx = clamp01 ((event.clientX - rect.left) / rect.width);
    const ly = clamp01 (1 - (event.clientY - rect.top) / rect.height);
    commit (lx, ly);
  }, [commit]);

  const onPointerDown = (event: PointerEvent<HTMLElement>) =>
  {
    if (event.button !== 0)
      return;
    event.preventDefault ();
    event.currentTarget.focus ();
    event.currentTarget.setPointerCapture (event.pointerId);
    setDragging (true);
    updateFromPointer (event);
  };

  const onPointerMove = (event: PointerEvent<HTMLElement>) =>
  {
    if (! dragging)
      return;
    updateFromPointer (event);
  };

  const endDrag = () => { setDragging (false); };

  const onKeyDown = (event: KeyboardEvent) =>
  {
    const step = event.shiftKey ? 0.005 : 0.02;
    switch (event.key)
    {
      case 'ArrowLeft':
        commit (nx - step, ny);
        break;
      case 'ArrowRight':
        commit (nx + step, ny);
        break;
      case 'ArrowUp':
        commit (nx, ny + step);
        break;
      case 'ArrowDown':
        commit (nx, ny - step);
        break;
      case 'Home':
        commit (0.5, 0.5);
        break;
      default:
        return;
    }
    event.preventDefault ();
  };

  const readoutX = formatUnit (nx);
  const readoutY = formatUnit (ny);

  return (
    <section className="morph-pad" aria-label="XY morph pad">
      <div className="mp-head">
        <span className="mp-index">01</span>
        <h2 className="mp-title">XY MORPH PAD</h2>
      </div>
      <span className="mp-sub">STAGE / LIVE FIELD</span>
      <div className="mp-field-wrap">
        <img src={crosshairGridBase} className="mp-field" alt="" aria-hidden="true" />
        <span className="mp-corner-tag" style={{ left: 3, top: 3 }}>+1</span>
        <span className="mp-corner-tag" style={{ right: 3, top: 3 }}>Y</span>
        <span className="mp-corner-tag" style={{ left: 3, bottom: 3 }}>−1</span>
        <span className="mp-corner-tag" style={{ right: 3, bottom: 3 }}>+1</span>
        <div className="mp-puck-wrap">
          <img
            src={morphPuck}
            className="mp-puck"
            alt=""
            aria-hidden="true"
            style={{ transform: `translate(${puckX.toFixed (2)}px, ${puckY.toFixed (2)}px)` }}
          />
        </div>
        <div className="mp-readout" aria-hidden="true">
          <span className="mp-readout-text">X {readoutX}   Y {readoutY}</span>
        </div>
      </div>
      <div className="mp-axis">
        <span className="mp-axis-label">X // HARMONIC TIMBRE</span>
        <span className="mp-axis-label">Y // SPATIAL DEPTH</span>
      </div>
      <img src={slottedFastener} className="mp-fastener" alt="" aria-hidden="true" />
      <div
        className={`mp-interaction${dragging ? ' dragging' : ''}`}
        ref={stageRef}
        role="application"
        tabIndex={0}
        aria-label="Morph field. Drag or use the arrow keys to set morph X and Y."
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={endDrag}
        onPointerCancel={endDrag}
        onLostPointerCapture={endDrag}
        onKeyDown={onKeyDown}
      />
    </section>
  );
}
