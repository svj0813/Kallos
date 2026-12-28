import { lazy, Suspense, type ReactNode } from 'react';
import { LITE_UI } from '../uiMode';

export interface TiltPanelProps
{
  children: ReactNode;
  className?: string;
  maxTilt?: number;
  perspective?: number;
}

const AnimatedTiltPanel = lazy (() => import ('./AnimatedTiltPanel'));

function StaticTiltPanel ({ children, className = '' }: TiltPanelProps)
{
  return (
    <div className={`tilt-panel ${className}`}>
      {children}
    </div>
  );
}

/**
 * Panel shell. In lite mode this renders a plain div with no 3D transforms;
 * full mode lazily loads the motion/react pointer tilt implementation.
 */
export function TiltPanel (props: TiltPanelProps)
{
  if (LITE_UI)
    return <StaticTiltPanel {...props} />;

  return (
    <Suspense fallback={<StaticTiltPanel {...props} />}>
      <AnimatedTiltPanel {...props} />
    </Suspense>
  );
}
