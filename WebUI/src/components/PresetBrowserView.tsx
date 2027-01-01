import { useMemo, useState, type CSSProperties } from 'react';
import {
  initPreset,
  isJuceBackendActive,
  savePreset,
  selectPreset,
  useHaloTelemetrySelector,
} from '../juceBridge';
import {
  DEFAULT_PARAMETERS,
  PARAMETER_IDS,
  type OnParameterChange,
} from '../parameters';

interface PresetBrowserViewProps
{
  onParameterChange: OnParameterChange;
}

function presetCategory (entry: { category: string; pack: string }): string
{
  return (entry.category || entry.pack || 'FACTORY').trim ().toUpperCase ();
}

function accentStyle (argb: number): CSSProperties
{
  const value = argb >>> 0;
  const r = (value >> 16) & 0xff;
  const g = (value >> 8) & 0xff;
  const b = value & 0xff;
  return {
    '--preset-accent': `rgb(${r}, ${g}, ${b})`,
    '--preset-accent-soft': `rgba(${r}, ${g}, ${b}, 0.14)`,
    '--preset-accent-line': `rgba(${r}, ${g}, ${b}, 0.55)`,
  } as CSSProperties;
}

function displayPresetName (name: string): string
{
  return name.replace (/^\d+\s*\/\/\s*/, '');
}

export function PresetBrowserView ({ onParameterChange }: PresetBrowserViewProps)
{
  const presets = useHaloTelemetrySelector (telemetry => telemetry.presets);
  const activePreset = useHaloTelemetrySelector (telemetry => telemetry.activePreset);
  const initMode = useHaloTelemetrySelector (telemetry => telemetry.initMode);

  const [query, setQuery] = useState ('');
  const [category, setCategory] = useState ('ALL');

  const filteredPresets = useMemo (() =>
  {
    const needle = query.trim ().toLowerCase ();

    return presets.filter (entry =>
    {
      if (category !== 'ALL' && presetCategory (entry) !== category)
        return false;
      if (! needle)
        return true;

      const haystack = `${entry.name} ${entry.category} ${entry.pack} ${entry.subtitle}`.toLowerCase ();
      return haystack.includes (needle);
    });
  }, [presets, query, category]);

  const activeEntry = initMode
    ? undefined
    : presets.find (preset => preset.index === activePreset);
  const activeNumber = String (activePreset + 1).padStart (2, '0');
  const activeLabel = initMode
    ? 'INIT // INIT PATCH'
    : (activeEntry?.name ?? `${activeNumber} // PATCH`);
  const activeBadge = initMode
    ? 'INIT'
    : (activeEntry ? presetCategory (activeEntry) : 'FACTORY');

  const loadPreset = (index: number) =>
  {
    selectPreset (index);
  };

  const startInitPatch = () =>
  {
    initPreset ();
    setCategory ('ALL');

    if (! isJuceBackendActive ())
    {
      for (const paramId of Object.values (PARAMETER_IDS))
        onParameterChange (paramId, DEFAULT_PARAMETERS[paramId]);
    }
  };

  return (
    <section className="view view-presets fp-page" aria-label="Preset Browser">
      <header className="fp-view-bar">
        <div className="fp-view-title-group">
          <span className="fp-view-kicker">03 // PATCH LIBRARY</span>
          <h2 className="fp-view-title">PRESET BROWSER</h2>
        </div>
        <span className="fp-view-note">{presets.length} PATCHES // INSTANT RECALL</span>
      </header>

      <div className="fp-section preset-shell">
        <div className="preset-toolbar">
          <label className="preset-search">
            <span className="preset-search-glyph" aria-hidden="true" />
            <input
              className="preset-search-input"
              type="search"
              value={query}
              onChange={event => setQuery (event.target.value)}
              onKeyDown={event =>
              {
                if (event.key === 'Escape')
                  setQuery ('');
              }}
              placeholder="Search presets, packs, moods..."
              aria-label="Search presets"
              spellCheck={false}
            />
          </label>

          <div className="preset-pills" role="group" aria-label="Preset filters">
            <button
              type="button"
              className={`preset-pill${category === 'ALL' ? ' active' : ''}`}
              aria-pressed={category === 'ALL'}
              onClick={() => setCategory ('ALL')}
            >
              ALL
            </button>
            <button
              type="button"
              className={`preset-pill${category === 'FACTORY' ? ' active' : ''}`}
              aria-pressed={category === 'FACTORY'}
              onClick={() => setCategory ('FACTORY')}
            >
              FACTORY
            </button>
            <button
              type="button"
              className={`preset-pill${category === 'USER' ? ' active' : ''}`}
              aria-pressed={category === 'USER'}
              onClick={() => setCategory ('USER')}
            >
              USER
            </button>
            <span className="preset-pill-divider" aria-hidden="true" />
            <button
              type="button"
              className="preset-pill action"
              onClick={startInitPatch}
            >
              INIT
            </button>
            <button
              type="button"
              className="preset-pill action amber"
              onClick={() => savePreset ()}
            >
              SAVE AS
            </button>
          </div>
        </div>

        <div className="preset-active-strip" aria-live="polite">
          <span className="preset-active-led" aria-hidden="true" />
          <div className="preset-active-info">
            <span className="preset-active-kicker">Active Preset</span>
            <span className="preset-active-name">{activeLabel}</span>
          </div>
          <span className="preset-badge category">{activeBadge}</span>
          <span className="preset-badge loaded">LOADED</span>
        </div>

        <div className="preset-grid-scroll no-scrollbar">
          {filteredPresets.length > 0
            ? (
              <div className="preset-grid" role="list" aria-label="Presets">
                {filteredPresets.map (entry =>
                {
                  const isActive = ! initMode && entry.index === activePreset;
                  return (
                    <button
                      key={entry.index}
                      type="button"
                      role="listitem"
                      className={`preset-card${isActive ? ' active' : ''}`}
                      style={accentStyle (entry.accentArgb)}
                      aria-pressed={isActive}
                      onClick={() => loadPreset (entry.index)}
                    >
                      <span className="preset-card-rail" aria-hidden="true" />
                      <span className="preset-card-index">
                        {String (entry.index + 1).padStart (2, '0')}
                      </span>
                      <span className="preset-card-main">
                        <span className="preset-card-name">{displayPresetName (entry.name)}</span>
                        <span className="preset-card-subtitle">{entry.subtitle}</span>
                      </span>
                      <span className="preset-card-meta">
                        <span className="preset-card-pack">{entry.pack}</span>
                        <span className={`preset-card-state${isActive ? ' active' : ''}`}>
                          {isActive ? 'LOADED' : entry.category}
                        </span>
                      </span>
                    </button>
                  );
                })}
              </div>
            )
            : (
              <div className="preset-empty">
                <span className="preset-empty-badge">NO MATCHES</span>
                <p className="preset-empty-text">
                  No {category === 'ALL' ? '' : `${category.toLowerCase ()} `}presets match
                  {query.trim () ? ` "${query.trim ()}"` : ' this filter'}.
                </p>
                <button
                  type="button"
                  className="preset-pill"
                  onClick={() =>
                  {
                    setQuery ('');
                    setCategory ('ALL');
                  }}
                >
                  CLEAR FILTER
                </button>
              </div>
            )}
        </div>
      </div>
    </section>
  );
}
