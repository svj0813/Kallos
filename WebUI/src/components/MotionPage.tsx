import type { ReactNode } from 'react';
import { AnimatePresence, MotionConfig, motion } from 'motion/react';

const PAGE_TRANSITION = {
  duration: 0.3,
  ease: [0.22, 1, 0.36, 1] as const,
};

interface MotionPageProps
{
  pageKey: string;
  id: string;
  labelledBy: string;
  children: ReactNode;
}

/** Page container with motion/react 3D transition (full mode only). */
export default function MotionPage ({ pageKey, id, labelledBy, children }: MotionPageProps)
{
  return (
    <MotionConfig reducedMotion="user">
      <AnimatePresence mode="wait" initial={false}>
        <motion.section
          key={pageKey}
          id={id}
          role="tabpanel"
          aria-labelledby={labelledBy}
          className="page"
          style={{ transformPerspective: 1200, transformOrigin: '50% 35%' }}
          initial={{ opacity: 0, y: 16, rotateX: -6, rotateY: 2.5, scale: 0.985 }}
          animate={{ opacity: 1, y: 0, rotateX: 0, rotateY: 0, scale: 1 }}
          exit={{ opacity: 0, y: -10, rotateX: 4, rotateY: -2, scale: 0.99 }}
          transition={PAGE_TRANSITION}
        >
          {children}
        </motion.section>
      </AnimatePresence>
    </MotionConfig>
  );
}
