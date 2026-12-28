import type { PointerEvent, ReactNode } from 'react';
import { motion, useMotionValue, useSpring } from 'motion/react';

interface AnimatedTiltPanelProps
{
  children: ReactNode;
  className?: string;
  maxTilt?: number;
  perspective?: number;
}

const SPRING = { stiffness: 160, damping: 20, mass: 0.5 };

/**
 * Panel shell with a pointer-driven perspective tilt. The rotation springs
 * back to flat when the pointer leaves the panel.
 */
export default function AnimatedTiltPanel ({
  children,
  className = '',
  maxTilt = 4,
  perspective = 1100,
}: AnimatedTiltPanelProps)
{
  const rawX = useMotionValue (0);
  const rawY = useMotionValue (0);
  const rotateX = useSpring (rawX, SPRING);
  const rotateY = useSpring (rawY, SPRING);

  const handlePointerMove = (event: PointerEvent<HTMLDivElement>) =>
  {
    if (event.pointerType === 'touch')
      return;

    const rect = event.currentTarget.getBoundingClientRect();
    if (rect.width <= 0 || rect.height <= 0)
      return;

    const nx = (event.clientX - rect.left) / rect.width - 0.5;
    const ny = (event.clientY - rect.top) / rect.height - 0.5;

    rawY.set (nx * maxTilt * 2);
    rawX.set (-ny * maxTilt * 2);
  };

  const resetTilt = () =>
  {
    rawX.set (0);
    rawY.set (0);
  };

  return (
    <motion.div
      className={`tilt-panel ${className}`}
      style={{
        rotateX,
        rotateY,
        transformPerspective: perspective,
        transformStyle: 'preserve-3d',
      }}
      onPointerMove={handlePointerMove}
      onPointerLeave={resetTilt}
      onPointerCancel={resetTilt}
    >
      {children}
    </motion.div>
  );
}
