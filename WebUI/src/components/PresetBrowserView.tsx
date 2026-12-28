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
import { TiltPanel } from './TiltPanel';

interface PresetBrowserViewProps
{
  onParameterChange: OnParameterChange;
}

const CATEGORY_ORDER = ['FACTORY', 'PRO', 'USER'];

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
  return { '--preset-accent': `rgb(${r}, ${g}, ${b})` } as CSSProperties;
}

function displayPresetName (name: string): string
{
  // Native names are prefixed like "01 // CRYSTAL KALLOS"; the card shows the
  // index in its own column, so keep the title itself clean.
  return name.replace (/^\d+\s*\/\/\s*/, '');
}

export function PresetBrowserView ({ onParameterChange }: PresetBrowserViewProps)
{
  const presets = useHaloTelemetrySelector (telemetry => telemetry.presets);
  const activePreset = useHaloTelemetrySelector (telemetry => telemetry.activePreset);
  const initMode = useHaloTelemetrySelector (telemetry => telemetry.initMode);

  const [query, setQuery] = useState ('');
  const [category, setCategory] = useState ('ALL');

  const categoryFilters = useMemo (() =>
  {
    const counts = new Map<string, number> ();
    for (const preset of presets)
    {
      const key = presetCategory (preset);
      counts.set (key, (counts.get (key) ?? 0) + 1);
    }

    const preferred = CATEGORY_ORDER.filter (key => counts.has (key));
    const extras = Array.from (counts.keys ()).filter (key => ! CATEGORY_ORDER.includes (key));

    return [
      { id: 'ALL', label: 'ALL', count: presets.length },
      ...[...preferred, ...extras].map (id => ({ id, label: id, count: counts.get (id) ?? 0 })),
    ];
  }, [presets]);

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
  const activeLabel = initMode
    ? 'INIT // RAW SAW'
    : (activeEntry?.name ?? `PATCH ${String (activePreset + 1).padStart (2, '0')}`);

  const loadPreset = (index: number) =>
  {
    // Native selectPreset applies the APVTS patch and pushes the resulting
    // WebSliderRelay values back through the bridge parameter sink.
    selectPreset (index);
  };

  const startInitPatch = () =>
  {
    initPreset ();

    // Plain-browser preview has no native APVTS; reset the local parameter
    // contract through the single onParameterChange sink so all views agree.
    if (! isJuceBackendActive ())
    {
      for (const paramId of Object.values (PARAMETER_IDS))
        onParameterChange (paramId, DEFAULT_PARAMETERS[paramId]);
    }
  };

  const clearFilters = () =>
  {
    setQuery ('');
    setCategory ('ALL');
  };

  return (
    <TiltPanel className="preset-panel" maxTilt={3}>
      <header className="panel-header">
        <div>
          <p className="panel-kicker">03 / LIBRARY</p>
          <h2 className="panel-title">Preset Browser</h2>
        </div>
        <p className="panel-note">{presets.length} patches · factory / user</p>
      </header>

      <div className="preset-toolbar">
        <label className="preset-search">
          <span className="preset-search-label">Search</span>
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
            placeholder="Name, pack, or mood…"
            aria-label="Search presets"
            spellCheck={false}
          />
        </label>

        <div className="preset-filters" role="group" aria-label="Preset category filter">
          {categoryFilters.map (filter => (
            <button
              key={filter.id}
              type="button"
              className={`preset-filter${category === filter.id ? ' active' : ''}`}
              aria-pressed={category === filter.id}
              onClick={() => setCategory (filter.id)}
            >
              <span>{filter.label}</span>
              <span className="preset-filter-count">{filter.count}</span>
            </button>
          ))}
        </div>

        <div className="preset-actions">
          <button type="button" className="preset-action" onClick={startInitPatch}>Init</button>
          <button type="button" className="preset-action primary" onClick={() => savePreset ()}>Save As</button>
        </div>
      </div>

      <div className="preset-active-strip" aria-live="polite">
        <span className="preset-active-label">Now loaded</span>
        <span className="preset-active-name">{activeLabel}</span>
        {activeEntry && ! initMode && (
          <span className="preset-active-meta">{activeEntry.pack} · {activeEntry.subtitle}</span>
        )}
      </div>

      <div className="preset-browser-body">
        {filteredPresets.length > 0
          ? (
            <ul className="preset-list" aria-label="Presets">
              {filteredPresets.map (entry =>
              {
                const isActive = ! initMode && entry.index === activePreset;
                const isUser = presetCategory (entry) === 'USER';

                return (
                  <li key={entry.index}>
                    <button
                      type="button"
                      className={`preset-card${isActive ? ' active' : ''}${isUser ? ' user' : ''}`}
                      style={accentStyle (entry.accentArgb)}
                      aria-pressed={isActive}
                      onClick={() => loadPreset (entry.index)}
                    >
                      <span className="preset-card-index">{String (entry.index + 1).padStart (2, '0')}</span>
                      <span className="preset-card-main">
                        <span className="preset-card-name">{displayPresetName (entry.name)}</span>
                        <span className="preset-card-subtitle">{entry.subtitle}</span>
                      </span>
                      <span className="preset-card-meta">
                        <span className="preset-card-category">{entry.category}</span>
                        <span className="preset-card-pack">{entry.pack}</span>
                      </span>
                      {isActive && <span className="preset-card-active">Active</span>}
                    </button>
                  </li>
                );
              })}
            </ul>
          )
          : (
            <div className="preset-empty">
              <span className="preset-empty-badge">No matches</span>
              <p className="preset-empty-text">
                No {category === 'ALL' ? '' : `${category.toLowerCase ()} `}presets match
                {query.trim () ? ` “${query.trim ()}”` : ' this filter'}.
              </p>
              <button type="button" className="preset-action" onClick={clearFilters}>Clear filter</button>
            </div>
          )}
      </div>
    </TiltPanel>
  );
}
