import { useId, useMemo } from 'react';
import { PARAMETER_IDS } from '../parameters';
import { useEngineParam } from '../useEngineParam';

const W = 240;
const H = 88;

type Point = readonly [number, number];

function clamp (value: number, min: number, max: number): number
{
  return Math.min (max, Math.max (min, value));
}

function pathFromPoints (points: Point[], closeToBottom = false): string
{
  if (points.length === 0)
    return '';
  let d = `M ${points[0]![0].toFixed (2)} ${points[0]![1].toFixed (2)}`;
  for (let i = 1; i < points.length; i++)
    d += ` L ${points[i]![0].toFixed (2)} ${points[i]![1].toFixed (2)}`;
  if (closeToBottom)
  {
    const last = points[points.length - 1]!;
    const first = points[0]!;
    d += ` L ${last[0].toFixed (2)} ${H} L ${first[0].toFixed (2)} ${H} Z`;
  }
  return d;
}

export type ScopeVariant = 'wave' | 'filter' | 'space' | 'color';

function WaveScope ()
{
  const uid = useId ();
  const position = useEngineParam (PARAMETER_IDS.wavetablePosition);
  const morphX = useEngineParam (PARAMETER_IDS.morphX);
  const morphY = useEngineParam (PARAMETER_IDS.morphY);
  const shimmer = useEngineParam (PARAMETER_IDS.shimmerMix);

  const paths = useMemo (() =>
  {
    const samples = 64;
    const mid = H * 0.5;
    const upper: Point[] = [];
    const lower: Point[] = [];
    const ghost: Point[] = [];

    for (let i = 0; i < samples; i++)
    {
      const t = i / (samples - 1);
      const x = t * W;
      const p = t * Math.PI * 4;

      const core = Math.sin (p * (0.65 + position * 0.55) + morphX * 1.8)
        * 0.66
        + Math.sin (p * (1.2 + position * 0.8) + shimmer * 2.4 + 0.7)
          * (0.2 + position * 0.34)
        + Math.sin (p * 2.4 + morphY * 2.6) * 0.12;

      const envelope = 0.68 + 0.32 * Math.abs (Math.sin (t * Math.PI * 2 + 0.5 + morphY));
      const centre = mid + core * 22 * envelope * (0.7 + morphY * 0.3);
      const ribbon = 4.2 + Math.abs (core) * 7 + shimmer * 3.4;

      upper.push ([x, clamp (centre - ribbon, 4, H - 4)]);
      lower.push ([x, clamp (centre + ribbon, 4, H - 4)]);

      const ghostWave = Math.sin (t * Math.PI * 6 + position * 4.2)
        * (1 - position * 0.4)
        + Math.sin (t * Math.PI * 10 + morphX * 3.1) * 0.28;
      ghost.push ([x, mid - ghostWave * 17 * (0.55 + ephemeralShimmer (shimmer))]);
    }

    const ribbonPath = `${pathFromPoints (upper)} ${pathFromPoints ([...lower].reverse ()).replace (/^M/, 'L')} Z`;
    return {
      ribbonPath,
      upperPath: pathFromPoints (upper),
      lowerPath: pathFromPoints (lower),
      ghostPath: pathFromPoints (ghost),
    };
  }, [morphX, morphY, position, shimmer]);

  return (
    <div className="scope scope-wave" aria-hidden="true">
      <svg viewBox={`0 0 ${W} ${H}`} preserveAspectRatio="none">
        <defs>
          <linearGradient id={`scope-wave-fill${uid}`} x1="0" y1="0" x2="0" y2="1">
            <stop offset="0" stopColor="#df6c9f" stopOpacity="0.68" />
            <stop offset="0.55" stopColor="#c94f87" stopOpacity="0.34" />
            <stop offset="1" stopColor="#7f2a52" stopOpacity="0.08" />
          </linearGradient>
        </defs>
        <path className="scope-line ghost" d={paths.ghostPath} fill="none" vectorEffect="non-scaling-stroke" />
        <path className="scope-fill wave" d={paths.ribbonPath} fill={`url(#scope-wave-fill${uid})`} />
        <path className="scope-line pink" d={paths.upperPath} fill="none" vectorEffect="non-scaling-stroke" />
        <path className="scope-line pink soft" d={paths.lowerPath} fill="none" vectorEffect="non-scaling-stroke" />
      </svg>
      <span className="scope-sweep" />
    </div>
  );
}

function ephemeralShimmer (shimmer: number): number
{
  return 0.55 + shimmer * 0.45;
}

function FilterScope ()
{
  const uid = useId ();
  const timbre = useEngineParam (PARAMETER_IDS.timbre);
  const damp = useEngineParam (PARAMETER_IDS.damp);
  const air = useEngineParam (PARAMETER_IDS.air);

  const data = useMemo (() =>
  {
    const cutoff = 0.14 + timbre * 0.62;
    const resonance = 0.22 + (1 - damp) * 0.58;
    const points: Point[] = [];
    const samples = 52;

    for (let i = 0; i < samples; i++)
    {
      const xNorm = i / (samples - 1);
      let magnitude = 1 / (1 + Math.exp ((xNorm - cutoff) * 18));
      magnitude += resonance * Math.exp (-Math.pow ((xNorm - cutoff) / 0.048, 2));
      const shelf = Math.max (0, (xNorm - 0.72) / 0.28);
      magnitude += air * 0.2 * shelf * shelf;
      magnitude = clamp (magnitude, 0, 1.45);
      points.push ([xNorm * W, H - 5 - (magnitude / 1.45) * (H - 14)]);
    }

    return {
      areaPath: pathFromPoints (points, true),
      linePath: pathFromPoints (points),
      cutoffX: cutoff * W,
    };
  }, [air, damp, timbre]);

  return (
    <div className="scope scope-filter" aria-hidden="true">
      <svg viewBox={`0 0 ${W} ${H}`} preserveAspectRatio="none">
        <defs>
          <linearGradient id={`scope-filter-fill${uid}`} x1="0" y1="0" x2="0" y2="1">
            <stop offset="0" stopColor="#a6d56f" stopOpacity="0.55" />
            <stop offset="0.6" stopColor="#6ea36e" stopOpacity="0.22" />
            <stop offset="1" stopColor="#245761" stopOpacity="0.04" />
          </linearGradient>
        </defs>
        <path className="scope-fill lime" d={data.areaPath} fill={`url(#scope-filter-fill${uid})`} />
        <path className="scope-line lime" d={data.linePath} fill="none" vectorEffect="non-scaling-stroke" />
        <line
          className="scope-marker"
          x1={data.cutoffX.toFixed (2)}
          y1="5"
          x2={data.cutoffX.toFixed (2)}
          y2={H - 4}
          vectorEffect="non-scaling-stroke"
        />
      </svg>
      <span className="scope-sweep" />
    </div>
  );
}

function SpaceScope ()
{
  const uid = useId ();
  const decay = useEngineParam (PARAMETER_IDS.reverbDecay);
  const space = useEngineParam (PARAMETER_IDS.space);
  const damp = useEngineParam (PARAMETER_IDS.damp);

  const data = useMemo (() =>
  {
    const points: Point[] = [];
    const secondary: Point[] = [];
    const samples = 58;
    const falloff = 2.1 + (1 - decay) * 4.6;

    for (let i = 0; i < samples; i++)
    {
      const t = i / (samples - 1);
      let env = Math.exp (-t * falloff) * (0.94 - damp * 0.26);
      env += 0.045 * Math.sin (t * 54 + space * 3.4) * Math.exp (-t * 5.5) * space;
      env = clamp (env, 0, 1.05);
      const y = H - 5 - (env / 1.05) * (H - 14);
      points.push ([t * W, y]);

      const mirror = clamp (
        Math.exp (-t * falloff * 1.5) * (0.55 + space * 0.35) + 0.03 * Math.sin (t * 38),
        0,
        1,
      );
      secondary.push ([t * W, H - 5 - mirror * (H - 22)]);
    }

    return {
      areaPath: pathFromPoints (points, true),
      linePath: pathFromPoints (points),
      secondPath: pathFromPoints (secondary),
    };
  }, [damp, decay, space]);

  return (
    <div className="scope scope-space" aria-hidden="true">
      <svg viewBox={`0 0 ${W} ${H}`} preserveAspectRatio="none">
        <defs>
          <linearGradient id={`scope-space-fill${uid}`} x1="0" y1="0" x2="0" y2="1">
            <stop offset="0" stopColor="#a6d56f" stopOpacity="0.6" />
            <stop offset="0.42" stopColor="#6ca77a" stopOpacity="0.26" />
            <stop offset="1" stopColor="#1e4c58" stopOpacity="0.04" />
          </linearGradient>
        </defs>
        <path className="scope-fill lime" d={data.areaPath} fill={`url(#scope-space-fill${uid})`} />
        <path className="scope-line lime" d={data.linePath} fill="none" vectorEffect="non-scaling-stroke" />
        <path className="scope-line cyan soft" d={data.secondPath} fill="none" vectorEffect="non-scaling-stroke" />
      </svg>
      <span className="scope-sweep slow" />
    </div>
  );
}

function ColorScope ()
{
  const uid = useId ();
  const chorus = useEngineParam (PARAMETER_IDS.chorus);
  const air = useEngineParam (PARAMETER_IDS.air);
  const timbre = useEngineParam (PARAMETER_IDS.timbre);

  const data = useMemo (() =>
  {
    const primary: Point[] = [];
    const secondary: Point[] = [];
    const samples = 58;
    const mid = H * 0.5;

    for (let i = 0; i < samples; i++)
    {
      const t = i / (samples - 1);
      const p = t * Math.PI * 2;
      const a = Math.sin (p * (1.5 + timbre * 1.3) + 0.35)
        + 0.46 * Math.sin (p * (3 + chorus * 3) + 1.15)
        + 0.2 * Math.sin (p * (5 + air * 4) + 2.1);
      const b = Math.sin (p * (2 + chorus * 1.8) + 2.4)
        + 0.34 * Math.cos (p * (4 + air * 3) + 0.4);
      primary.push ([t * W, mid - a * (10 + chorus * 5)]);
      secondary.push ([t * W, mid - b * (8 + air * 5)]);
    }

    return {
      areaPath: pathFromPoints (primary, true),
      primaryPath: pathFromPoints (primary),
      secondaryPath: pathFromPoints (secondary),
      mid,
    };
  }, [air, chorus, timbre]);

  return (
    <div className="scope scope-color" aria-hidden="true">
      <svg viewBox={`0 0 ${W} ${H}`} preserveAspectRatio="none">
        <defs>
          <linearGradient id={`scope-color-fill${uid}`} x1="0" y1="0" x2="0" y2="1">
            <stop offset="0" stopColor="#a6d56f" stopOpacity="0.22" />
            <stop offset="0.7" stopColor="#497f80" stopOpacity="0.08" />
            <stop offset="1" stopColor="#1a4350" stopOpacity="0.01" />
          </linearGradient>
        </defs>
        <line className="scope-zero" x1="0" y1={data.mid} x2={W} y2={data.mid} vectorEffect="non-scaling-stroke" />
        <path className="scope-fill lime" d={data.areaPath} fill={`url(#scope-color-fill${uid})`} />
        <path className="scope-line lime" d={data.primaryPath} fill="none" vectorEffect="non-scaling-stroke" />
        <path className="scope-line cyan" d={data.secondaryPath} fill="none" vectorEffect="non-scaling-stroke" />
      </svg>
      <span className="scope-sweep" />
    </div>
  );
}

export function ScopeDisplay ({ variant }: { variant: ScopeVariant })
{
  switch (variant)
  {
    case 'wave':
      return <WaveScope />;
    case 'filter':
      return <FilterScope />;
    case 'space':
      return <SpaceScope />;
    case 'color':
      return <ColorScope />;
    default:
      return null;
  }
}
