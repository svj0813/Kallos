import { MotionConfig, motion } from 'motion/react';

/** Active-tab pill with motion/react layout animation (full mode only). */
export default function MotionTabPill ()
{
  return (
    <MotionConfig reducedMotion="user">
      <motion.span
        className="tab-pill"
        layoutId="kallos-active-tab"
        transition={{ type: 'spring', stiffness: 420, damping: 34 }}
      />
    </MotionConfig>
  );
}
