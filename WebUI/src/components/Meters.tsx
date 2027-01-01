import { useHaloTelemetrySelector } from '../juceBridge';

const SEGMENTS = 14;

function clamp01 (value: number): number
{
  return Math.min (1, Math.max (0, value));
}

function Meter ({ label, level }: { label: 'L' | 'R'; level: number })
{
  const lit = Math.max (0, Math.min (SEGMENTS, Math.round (clamp01 (level) * SEGMENTS)));
  return (
    <div className="meter" aria-hidden="true">
      <span className="meter-label">{label}</span>
      <div className="meter-segments">
        {Array.from ({ length: SEGMENTS }).map ((_, index) => (
          <span key={index} className={`meter-segment${index < lit ? ' lit' : ''}`} />
        ))}
      </div>
    </div>
  );
}

/** Output peak meters (read-only telemetry display, no parameter binding). */
export function Meters ()
{
  const left = useHaloTelemetrySelector (telemetry => telemetry.outputRmsL);
  const right = useHaloTelemetrySelector (telemetry => telemetry.outputRmsR);
  return (
    <div className="meters" aria-label="Output meters">
      <Meter label="L" level={left} />
      <Meter label="R" level={right} />
    </div>
  );
}
