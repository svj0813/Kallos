import type { ReactNode } from 'react';

export interface TiltPanelProps
{
  children: ReactNode;
  className?: string;
  maxTilt?: number;
  perspective?: number;
}

/**
 * Panel shell. The previous pointer-driven 3D tilt forced a live perspective
 * layer over the whole WebView and was a major source of WebKitGTK lag, so the
 * shell is now a flat composited panel. Page/scope/knob motion lives in CSS.
 */
export function TiltPanel ({ children, className = '' }: TiltPanelProps)
{
  return (
    <div className={`tilt-panel ${className}`}>
      {children}
    </div>
  );
}
