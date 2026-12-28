import { lazy, Suspense, useCallback, useEffect, useRef, useState, type KeyboardEvent } from 'react';
import orbitalSignature from './assets/orbital-signature.svg';
import { MorphOrb } from './components/MorphOrb';
import { PresetBrowserView } from './components/PresetBrowserView';
import { RotaryKnob } from './components/RotaryKnob';
import { StageView } from './components/StageView';
import { TiltPanel } from './components/TiltPanel';
import { getEngineParam, setEngineParam, subscribeEngineParam } from './juceBridge';
import { LITE_UI } from './uiMode';
import {
  clamp01,
  DEFAULT_PARAMETERS,
  formatDecay,
  formatGain,
  formatPercent,
  PARAMETER_IDS,
  type OnParameterChange,
  type ParameterId,
  type ParameterValues,
} from './parameters';

type TabId = 'synth' | 'stage' | 'presets' | 'setlist' | 'settings';

interface TabDefinition
{
  id: TabId;
  label: string;
}

const TABS: TabDefinition[] = [
  { id: 'synth', label: 'Main Synth' },
  { id: 'stage', label: 'Stage / Performance' },
  { id: 'presets', label: 'Preset Browser' },
  { id: 'setlist', label: 'Setlist Manager' },
  { id: 'settings', label: 'Settings' },
];

const MotionTabPill = lazy (() => import ('./components/MotionTabPill'));
const MotionPage = lazy (() => import ('./components/MotionPage'));

interface KnobConfig
{
  paramId: ParameterId;
  label: string;
  formatValue: (value: number) => string;
}

const LEFT_KNOBS: KnobConfig[] = [
  { paramId: PARAMETER_IDS.wavetablePosition, label: 'Wavetable Position', formatValue: formatPercent },
  { paramId: PARAMETER_IDS.shimmerMix, label: 'Shimmer Mix', formatValue: formatPercent },
];

const RIGHT_KNOBS: KnobConfig[] = [
  { paramId: PARAMETER_IDS.reverbDecay, label: 'Reverb Decay', formatValue: formatDecay },
  { paramId: PARAMETER_IDS.outputGain, label: 'Output Gain', formatValue: formatGain },
];

interface MainSynthViewProps
{
  parameters: ParameterValues;
  onParameterChange: OnParameterChange;
}

function MainSynthView ({ parameters, onParameterChange }: MainSynthViewProps)
{
  const renderKnob = (config: KnobConfig) => (
    <RotaryKnob
      key={config.paramId}
      paramId={config.paramId}
      label={config.label}
      value={parameters[config.paramId]}
      resetValue={DEFAULT_PARAMETERS[config.paramId]}
      formatValue={config.formatValue}
      onChange={onParameterChange}
    />
  );

  return (
    <TiltPanel className="synth-panel" maxTilt={4}>
      <header className="panel-header">
        <div>
          <p className="panel-kicker">01 / ENGINE</p>
          <h2 className="panel-title">Main Synth</h2>
        </div>
        <p className="panel-note">Wavetable morph engine</p>
      </header>

      <p className="panel-instruction">Drag a knob or the orb. All changes go through onParameterChange.</p>

      <div className="synth-layout">
        <div className="knob-column left" aria-label="Tone controls">
          {LEFT_KNOBS.map (renderKnob)}
        </div>

        <MorphOrb
          morphX={parameters[PARAMETER_IDS.morphX]}
          morphY={parameters[PARAMETER_IDS.morphY]}
          onChange={onParameterChange}
        />

        <div className="knob-column right" aria-label="Space and output controls">
          {RIGHT_KNOBS.map (renderKnob)}
        </div>
      </div>
    </TiltPanel>
  );
}

interface PlaceholderViewProps
{
  kicker: string;
  title: string;
  note: string;
  description: string;
}

function PlaceholderView ({ kicker, title, note, description }: PlaceholderViewProps)
{
  return (
    <TiltPanel className="placeholder-panel" maxTilt={3}>
      <header className="panel-header">
        <div>
          <p className="panel-kicker">{kicker}</p>
          <h2 className="panel-title">{title}</h2>
        </div>
        <p className="panel-note">{note}</p>
      </header>

      <div className="placeholder-body">
        <div className="placeholder-well">
          <span className="placeholder-badge">SHELL PLACEHOLDER</span>
          <p className="placeholder-text">{description}</p>
        </div>
      </div>
    </TiltPanel>
  );
}

const PLACEHOLDER_VIEWS: Record<Exclude<TabId, 'synth' | 'stage' | 'presets'>, Omit<PlaceholderViewProps, 'kicker'>> = {
  setlist: {
    title: 'Setlist Manager',
    note: '04 / SETS',
    description: 'Setlist ordering and song switching will appear here. Playback state will stay on the native side.',
  },
  settings: {
    title: 'Settings',
    note: '05 / SYSTEM',
    description: 'Audio, MIDI and interface settings will appear here. Native audio settings will open from the JUCE WebView bridge.',
  },
};

function App ()
{
  const [activeTab, setActiveTab] = useState<TabId> ('synth');
  const [parameters, setParameters] = useState<ParameterValues> (() =>
  {
    const initial = {} as ParameterValues;
    for (const paramId of Object.values (PARAMETER_IDS))
      initial[paramId] = getEngineParam (paramId, DEFAULT_PARAMETERS[paramId]);
    return initial;
  });
  const tabRefs = useRef<Array<HTMLButtonElement | null>> ([]);

  // Subscribe to incoming C++ WebSliderRelay updates (presets, DAW automation, MIDI CC).
  // JuceSliderState.handleEvent updates local state and notifies subscribers without
  // re-emitting valueChanged to C++, preventing feedback loops.
  useEffect (() =>
  {
    const unsubs = Object.values (PARAMETER_IDS).map (paramId =>
      subscribeEngineParam (paramId, value =>
      {
        const normalised = clamp01 (value);
        setParameters (previous => (previous[paramId] === normalised ? previous : { ...previous, [paramId]: normalised }));
      }));
    return () => { unsubs.forEach (unsub => unsub()); };
  }, []);

  // Single parameter sink for the whole UI.
  const onParameterChange = useCallback<OnParameterChange> ((paramId, value) =>
  {
    const normalised = clamp01 (value);
    setParameters (previous => (previous[paramId] === normalised ? previous : { ...previous, [paramId]: normalised }));
    setEngineParam (paramId, normalised);
  }, []);

  const selectTab = (index: number) =>
  {
    const tab = TABS[index];
    if (! tab)
      return;
    setActiveTab (tab.id);
    tabRefs.current[index]?.focus();
  };

  const onTabKeyDown = (event: KeyboardEvent<HTMLButtonElement>, index: number) =>
  {
    const lastIndex = TABS.length - 1;
    let nextIndex: number | null = null;

    switch (event.key)
    {
      case 'ArrowRight':
        nextIndex = index >= lastIndex ? 0 : index + 1;
        break;
      case 'ArrowLeft':
        nextIndex = index <= 0 ? lastIndex : index - 1;
        break;
      case 'Home':
        nextIndex = 0;
        break;
      case 'End':
        nextIndex = lastIndex;
        break;
      default:
        return;
    }

    event.preventDefault();
    selectTab (nextIndex);
  };

  const pageContent = activeTab === 'synth'
    ? (
      <MainSynthView
        parameters={parameters}
        onParameterChange={onParameterChange}
      />
    )
    : activeTab === 'stage'
      ? (
        <StageView
          parameters={parameters}
          onParameterChange={onParameterChange}
        />
      )
      : activeTab === 'presets'
        ? (
          <PresetBrowserView onParameterChange={onParameterChange} />
        )
        : (
          <PlaceholderView
            kicker={`0${TABS.findIndex (tab => tab.id === activeTab) + 1} / VIEW`}
            {...PLACEHOLDER_VIEWS[activeTab]}
          />
        );
  const pageId = `panel-${activeTab}`;
  const tabId = `tab-${activeTab}`;

  return (
    <div className={`app${LITE_UI ? ' lite' : ''}`} data-ui-mode={LITE_UI ? 'lite' : 'full'}>
      <header className="top-bar">
        <div className="brand">
          <img className="brand-logo" src={orbitalSignature} alt="" draggable={false} />
          <div className="brand-text">
            <h1 className="brand-title">KALLOS</h1>
            <p className="brand-subtitle">AMBIENT SCORING ENGINE</p>
          </div>
        </div>

        <nav className="tab-bar" role="tablist" aria-label="Kallos views">
          {TABS.map ((tab, index) =>
          {
            const active = tab.id === activeTab;
            return (
              <button
                key={tab.id}
                ref={node => { tabRefs.current[index] = node; }}
                id={`tab-${tab.id}`}
                type="button"
                role="tab"
                className={`tab-button${active ? ' active' : ''}`}
                aria-selected={active}
                aria-controls={`panel-${tab.id}`}
                tabIndex={active ? 0 : -1}
                onClick={() => setActiveTab (tab.id)}
                onKeyDown={event => onTabKeyDown (event, index)}
              >
                {active && (LITE_UI
                  ? <span className="tab-pill" />
                  : (
                    <Suspense fallback={<span className="tab-pill" />}>
                      <MotionTabPill />
                    </Suspense>
                  ))}
                <span className="tab-label">{tab.label}</span>
              </button>
            );
          })}
        </nav>
      </header>

      <main className="stage">
        {LITE_UI
          ? (
            <section
              key={activeTab}
              id={pageId}
              role="tabpanel"
              aria-labelledby={tabId}
              className="page"
            >
              {pageContent}
            </section>
          )
          : (
            <Suspense
              fallback={(
                <section
                  id={pageId}
                  role="tabpanel"
                  aria-labelledby={tabId}
                  className="page"
                >
                  {pageContent}
                </section>
              )}
            >
              <MotionPage pageKey={activeTab} id={pageId} labelledBy={tabId}>
                {pageContent}
              </MotionPage>
            </Suspense>
          )}
      </main>
    </div>
  );
}

export { App };
export default App;
