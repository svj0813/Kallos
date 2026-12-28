import { useRef, type KeyboardEvent, type PointerEvent, type WheelEvent } from 'react';
import { clamp01, formatPercent, type OnParameterChange, type ParameterId } from '../parameters';

const START_ANGLE = -135;
const SWEEP = 270;
const CENTER = 50;
const ARC_RADIUS = 38;
const TICK_SEGMENTS = 10;

interface Point
{
  x: number;
  y: number;
}

function polar (radius: number, angleDeg: number): Point
{
  const radians = ((angleDeg - 90) * Math.PI) / 180;
  return {
    x: CENTER + radius * Math.cos (radians),
    y: CENTER + radius * Math.sin (radians),
  };
}

function arcPath (radius: number, startAngle: number, endAngle: number): string
{
  const sweep = endAngle - startAngle;
  if (sweep <= 0.05)
    return '';

  const start = polar (radius, startAngle);
  const end = polar (radius, endAngle);
  const largeArc = sweep > 180 ? 1 : 0;

  return `M ${start.x.toFixed (2)} ${start.y.toFixed (2)} A ${radius} ${radius} 0 ${largeArc} 1 ${end.x.toFixed (2)} ${end.y.toFixed (2)}`;
}

const TICKS = Array.from ({ length: TICK_SEGMENTS + 1 }, (_unused, index) =>
{
  const angle = START_ANGLE + (SWEEP / TICK_SEGMENTS) * index;
  const major = index % 5 === 0;
  return {
    angle,
    major,
    inner: polar (major ? 43.5 : 45.5, angle),
    outer: polar (48, angle),
  };
});

export interface RotaryKnobProps
{
  paramId: ParameterId;
  label: string;
  value: number;
  resetValue: number;
  onChange: OnParameterChange;
  formatValue?: (value: number) => string;
}

/**
 * Vector rotary knob. Drag vertically, use the wheel or arrow keys.
 * Every change is reported through onChange(paramId, normalisedValue).
 */
export function RotaryKnob ({
  paramId,
  label,
  value,
  resetValue,
  onChange,
  formatValue = formatPercent,
}: RotaryKnobProps)
{
  const dragRef = useRef<{ startY: number; startValue: number } | null> (null);
  const normalised = clamp01 (value);
  const angle = START_ANGLE + SWEEP * normalised;
  const readout = formatValue (normalised);
  const arcGradientId = `knob-arc-${paramId}`;
  const capGradientId = `knob-cap-${paramId}`;

  const commit = (next: number) => onChange (paramId, clamp01 (next));

  const onPointerDown = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (event.button !== 0)
      return;
    event.preventDefault();
    event.currentTarget.focus();
    event.currentTarget.setPointerCapture (event.pointerId);
    dragRef.current = { startY: event.clientY, startValue: normalised };
  };

  const onPointerMove = (event: PointerEvent<HTMLDivElement>) =>
  {
    const drag = dragRef.current;
    if (! drag)
      return;

    const delta = (drag.startY - event.clientY) / 180;
    commit (drag.startValue + delta * (event.shiftKey ? 0.25 : 1));
  };

  const endDrag = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (! dragRef.current)
      return;
    dragRef.current = null;
    if (event.currentTarget.hasPointerCapture (event.pointerId))
      event.currentTarget.releasePointerCapture (event.pointerId);
  };

  const onWheel = (event: WheelEvent<HTMLDivElement>) =>
  {
    if (event.deltaY === 0)
      return;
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

    event.preventDefault();
    commit (next);
  };

  const valueArc = arcPath (ARC_RADIUS, START_ANGLE, angle);

  return (
    <div className="rotary-knob" data-param={paramId}>
      <p className="rotary-knob-label">{label}</p>
      <div
        className="rotary-knob-control"
        role="slider"
        tabIndex={0}
        aria-label={label}
        aria-valuemin={0}
        aria-valuemax={100}
        aria-valuenow={Math.round (normalised * 100)}
        aria-valuetext={readout}
        title={`${label}: ${readout} (double-click to reset)`}
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={endDrag}
        onPointerCancel={endDrag}
        onLostPointerCapture={endDrag}
        onWheel={onWheel}
        onKeyDown={onKeyDown}
        onDoubleClick={() => commit (resetValue)}
      >
        <svg className="rotary-knob-svg" viewBox="0 0 100 100" aria-hidden="true">
          <defs>
            <linearGradient id={arcGradientId} x1="0" y1="0" x2="1" y2="1">
              <stop offset="0" stopColor="#a4612e" />
              <stop offset="0.55" stopColor="#e8a84c" />
              <stop offset="1" stopColor="#ffd898" />
            </linearGradient>
            <radialGradient id={capGradientId} cx="0.35" cy="0.28" r="0.85">
              <stop offset="0" stopColor="#3a4149" />
              <stop offset="0.55" stopColor="#1a1f25" />
              <stop offset="1" stopColor="#090c10" />
            </radialGradient>
          </defs>

          {TICKS.map ((tick, index) => (
            <line
              key={index}
              className={`rotary-knob-tick${tick.angle <= angle + 0.1 ? ' lit' : ''}${tick.major ? ' major' : ''}`}
              x1={tick.inner.x.toFixed (2)}
              y1={tick.inner.y.toFixed (2)}
              x2={tick.outer.x.toFixed (2)}
              y2={tick.outer.y.toFixed (2)}
            />
          ))}

          <path
            className="rotary-knob-track"
            d={arcPath (ARC_RADIUS, START_ANGLE, START_ANGLE + SWEEP)}
            fill="none"
          />

          {valueArc && (
            <>
              <path
                className="rotary-knob-arc-glow"
                d={valueArc}
                fill="none"
                stroke={`url(#${arcGradientId})`}
              />
              <path
                className="rotary-knob-arc"
                d={valueArc}
                fill="none"
                stroke={`url(#${arcGradientId})`}
              />
            </>
          )}

          <circle className="rotary-knob-skirt" cx={CENTER} cy={CENTER} r={30.5} />
          <circle className="rotary-knob-cap" cx={CENTER} cy={CENTER} r={28} fill={`url(#${capGradientId})`} />
          <circle className="rotary-knob-bevel" cx={CENTER} cy={CENTER} r={22.5} />

          <g transform={`rotate(${angle.toFixed (2)} ${CENTER} ${CENTER})`}>
            <line className="rotary-knob-pointer" x1={CENTER} y1={30} x2={CENTER} y2={22} />
          </g>
        </svg>
      </div>
      <div className="rotary-knob-readout">
        <span>{readout}</span>
      </div>
    </div>
  );
}
