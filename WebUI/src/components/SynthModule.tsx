import type { ReactNode } from 'react';

export type ModuleTone = 'pink' | 'lime' | 'cyan';

export interface SynthModuleProps
{
  title: string;
  tag: string;
  tone?: ModuleTone;
  children: ReactNode;
}

/** Flat teal hardware module shell with a shared title strip. */
export function SynthModule ({ title, tag, tone = 'cyan', children }: SynthModuleProps)
{
  return (
    <section className="module">
      <header className="module-head">
        <span className={`module-dot ${tone}`} aria-hidden="true" />
        <h3 className="module-title">{title}</h3>
        <span className="module-tag">{tag}</span>
      </header>
      <div className="module-body">
        {children}
      </div>
    </section>
  );
}
