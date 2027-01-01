import { useCallback, useRef, useState } from 'react';
import { selectPreset, useHaloTelemetrySelector } from '../juceBridge';
import spectralOrbit from '../assets/spectral-orbit-phase-plot.svg?url';

const ROW_HEIGHT = 29;

function displayName (name: string): string
{
  return name.replace (/^\d+\s*\/\/\s*/, '');
}

/** Figma preset browser: artwork card, scrollable patch library, bank footer. */
export function PresetBrowser ()
{
  const presets = useHaloTelemetrySelector (telemetry => telemetry.presets);
  const activePreset = useHaloTelemetrySelector (telemetry => telemetry.activePreset);
  const listRef = useRef<HTMLDivElement | null> (null);
  const [topIndex, setTopIndex] = useState (0);

  const onScroll = useCallback (() =>
  {
    const list = listRef.current;
    if (! list)
      return;
    setTopIndex (Math.max (0, Math.min (presets.length - 1, Math.round (list.scrollTop / ROW_HEIGHT))));
  }, [presets.length]);

  const loadPreset = (index: number) => selectPreset (index);

  return (
    <section className="preset-browser">
      <div className="pb-artwork">
        <img src={spectralOrbit} alt="" aria-hidden="true" />
      </div>
      <div className="pb-header">
        <span className="pb-index">{String (topIndex + 1).padStart (2, '0')}</span>
        <h2 className="pb-title">Preset Library</h2>
        <span className="pb-count">{presets.length} PATCHES</span>
      </div>
      <div className="pb-list-wrap no-scrollbar" ref={listRef} onScroll={onScroll}>
        <ul className="pb-list" role="listbox" aria-label="Presets">
          {presets.map (entry =>
          {
            const isActive = entry.index === activePreset;
            return (
              <li key={entry.index}>
                <button
                  type="button"
                  className={`pb-row${isActive ? ' active' : ''}`}
                  role="option"
                  aria-pressed={isActive}
                  aria-selected={isActive}
                  onClick={() => loadPreset (entry.index)}
                >
                  <span className="pb-row-index">{String (entry.index + 1).padStart (2, '0')}</span>
                  <span className="pb-row-name">
                    {displayName (entry.name)}
                  </span>
                  <span className="pb-row-category">{entry.category}</span>
                </button>
              </li>
            );
          })}
        </ul>
      </div>
      <div className="pb-footer">
        <span>BANK A / MIXED COLLECTION</span>
        <span>SCROLL / {presets.length}</span>
      </div>
    </section>
  );
}
