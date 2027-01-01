import {
  useCallback,
  useRef,
  useState,
  type KeyboardEvent,
  type PointerEvent,
  type WheelEvent,
} from 'react';
import { clamp01, DEFAULT_PARAMETERS, type ParameterId } from '../parameters';
import { setEngineParam } from '../juceBridge';

const START_ANGLE = -135;
const SWEEP = 270;

function polar (radius: number, angleDeg: number, cx: number)
{
  const radians = ((angleDeg - 90) * Math.PI) / 180;
  return { x: cx + radius * Math.cos (radians), y: cx + radius * Math.sin (radians) };
}

function arcPath (radius: number, startAngle: number, endAngle: number, cx: number): string
{
  const sweep = endAngle - startAngle;
  if (sweep <= 0.05)
    return '';
  const start = polar (radius, startAngle, cx);
  const end = polar (radius, endAngle, cx);
  const largeArc = sweep > 180 ? 1 : 0;
  return `M ${start.x.toFixed (2)} ${start.y.toFixed (2)} A ${radius} ${radius} 0 ${largeArc} 1 ${end.x.toFixed (2)} ${end.y.toFixed (2)}`;
}

interface EncoderProps
{
  paramId: ParameterId;
  faceSrc: string;
  size: number;
  value: number;
  readout: string;
  onChange: (value: number) => void;
}

/** Machined rotary encoder: drag vertically, wheel, arrow keys, double-click to reset. */
export function Encoder ({ paramId, faceSrc, size, value, readout, onChange }: EncoderProps)
{
  const cx = size / 2;
  const normalised = clamp01 (value);
  const angle = START_ANGLE + SWEEP * normalised;
  const arcRadius = cx * 0.78;
  const pointerInner = cx * 0.42;
  const pointerOuter = cx * 0.14;
  const trackArc = arcPath (arcRadius, START_ANGLE, START_ANGLE + SWEEP, cx);
  const valueArc = arcPath (arcRadius, START_ANGLE, angle, cx);
  const dragSensitivity = size <= 32 ? 110 : 150;

  const dragRef = useRef<{ startY: number; startValue: number } | null> (null);
  const [dragging, setDragging] = useState (false);

  const commit = (next: number) => onChange (clamp01 (next));

  const onPointerDown = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (event.button !== 0)
      return;
    event.preventDefault ();
    event.currentTarget.focus ();
    event.currentTarget.setPointerCapture (event.pointerId);
    dragRef.current = { startY: event.clientY, startValue: normalised };
    setDragging (true);
  };

  const onPointerMove = (event: PointerEvent<HTMLDivElement>) =>
  {
    const drag = dragRef.current;
    if (! drag)
      return;
    commit (drag.startValue + (drag.startY - event.clientY) / dragSensitivity * (event.shiftKey ? 0.25 : 1));
  };

  const endDrag = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (! dragRef.current)
      return;
    dragRef.current = null;
    setDragging (false);
    if (event.currentTarget.hasPointerCapture (event.pointerId))
      event.currentTarget.releasePointerCapture (event.pointerId);
  };

  const onWheel = (event: WheelEvent<HTMLDivElement>) =>
  {
    if (event.deltaY === 0)
      return;
    event.preventDefault ();
    const step = event.shiftKey ? 0.002 : 0.01;
    commit (normalised + (event.deltaY < 0 ? step : -step));
  };

  const onKeyDown = (event: KeyboardEvent<HTMLDivElement>) =>
  {
    const step = event.shiftKey ? 0.002 : 0.01;
    let next: number;
    switch (event.key)
    {
      case 'ArrowUp':
      case 'ArrowRight':
        next = normalised + step;
        break;
      case 'ArrowDown':
      case 'ArrowLeft':
        next = normalised - step;
        break;
      case 'PageUp':
        next = normalised + 0.1;
        break;
      case 'PageDown':
        next = normalised - 0.1;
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
    commit (next);
  };

  return (
    <div className="encoder" style={{ width: size, height: size }} data-param={paramId}>
      <img src={faceSrc} className="encoder-face" alt="" aria-hidden="true" />
      <div
        className={`encoder-control${dragging ? ' dragging' : ''}`}
        role="slider"
        tabIndex={0}
        aria-label={readout}
        aria-valuemin={0}
        aria-valuemax={100}
        aria-valuenow={Math.round (normalised * 100)}
        aria-valuetext={readout}
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={endDrag}
        onPointerCancel={endDrag}
        onLostPointerCapture={endDrag}
        onWheel={onWheel}
        onKeyDown={onKeyDown}
        onDoubleClick={() => commit (DEFAULT_PARAMETERS[paramId])}
      >
        <svg className="encoder-svg" viewBox={`0 0 ${size} ${size}`} aria-hidden="true">
          <path className="encoder-track" d={trackArc} fill="none" />
          {valueArc && (
            <path className="encoder-value-arc" d={valueArc} fill="none" />
          )}
          <g
            className="encoder-pointer"
            style={{
              transform: `rotate(${angle.toFixed (2)}deg)`,
              transformOrigin: `${cx}px ${cx}px`,
            }}
          >
            <line x1={cx} y1={cx - pointerInner} x2={cx} y2={cx - pointerOuter} />
          </g>
        </svg>
      </div>
    </div>
  );
}
