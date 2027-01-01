import { useCallback, useMemo, useState } from 'react';
import { Header, type ViewId } from './components/Header';
import { MainSynthView } from './components/MainSynthView';
import { StageView } from './components/StageView';
import { PresetBrowserView } from './components/PresetBrowserView';
import { SetlistManagerView } from './components/SetlistManagerView';
import { SettingsView } from './components/SettingsView';
import {
  ParameterTouchContext,
  type ParamTouchInfo,
} from './components/ParameterFocus';
import { setEngineParam } from './juceBridge';
import { clamp01, formatGain, PARAMETER_IDS, type OnParameterChange } from './parameters';

const PANEL_IDS: Record<ViewId, string> = {
  main: 'panel-main',
  stage: 'panel-stage',
  presets: 'panel-presets',
  setlist: 'panel-setlist',
  settings: 'panel-settings',
};

const VIEW_IDS: ViewId[] = ['main', 'stage', 'presets', 'setlist', 'settings'];

function initialView (): ViewId
{
  if (typeof window === 'undefined')
    return 'main';
  const requested = new URLSearchParams (window.location.search).get ('view');
  return requested && (VIEW_IDS as string[]).includes (requested)
    ? requested as ViewId
    : 'main';
}

const INITIAL_TOUCH: ParamTouchInfo = {
  paramId: PARAMETER_IDS.outputGain,
  label: 'OUTPUT GAIN',
  value: 0.7,
  formatted: formatGain (0.7),
};

function ChassisScrew ({ className }: { className: string })
{
  return (
    <span className={`chassis-screw ${className}`} aria-hidden="true">
      <svg viewBox="0 0 24 24" focusable="false">
        <circle cx="12" cy="12" r="10" fill="#262b32" stroke="#4d545f" strokeWidth="1" />
        <circle cx="12" cy="12" r="8" fill="#14171b" stroke="#08090b" strokeWidth="0.9" />
        <polygon
          points="12,6.4 16.8,9.2 16.8,14.8 12,17.6 7.2,14.8 7.2,9.2"
          fill="#08090b"
          stroke="#3f454f"
          strokeWidth="0.7"
        />
        <circle cx="12" cy="12" r="2.1" fill="#1d2127" stroke="#4b525d" strokeWidth="0.6" />
        <path
          d="M5.2 8.4 A8 8 0 0 1 9.8 4.4"
          stroke="rgba(255,255,255,0.34)"
          strokeWidth="1"
          fill="none"
          strokeLinecap="round"
        />
      </svg>
    </span>
  );
}

export function App ()
{
  const [activeView, setActiveView] = useState<ViewId> (initialView);
  const [lastTouch, setLastTouch] = useState<ParamTouchInfo | null> (INITIAL_TOUCH);

  const reportTouch = useCallback ((info: ParamTouchInfo) =>
  {
    setLastTouch (info);
  }, []);

  // Single parameter sink for the whole UI. Controls subscribe to their own relay
  // values via useEngineParam, so moving one knob only touches that parameter.
  const onParameterChange = useCallback<OnParameterChange> ((paramId, value) =>
  {
    setEngineParam (paramId, clamp01 (value));
  }, []);

  // Keep the active view element reference-stable across OLED touch updates so
  // live readouts only re-render the header, never the whole faceplate.
  const viewContent = useMemo (() =>
  {
    switch (activeView)
    {
      case 'main':
        return <MainSynthView onChange={onParameterChange} />;
      case 'stage':
        return <StageView />;
      case 'presets':
        return <PresetBrowserView onParameterChange={onParameterChange} />;
      case 'setlist':
        return <SetlistManagerView />;
      case 'settings':
        return <SettingsView />;
    }
  }, [activeView, onParameterChange]);

  return (
    <ParameterTouchContext.Provider value={reportTouch}>
      <div className="app" data-ui-mode="full" data-active-view={activeView}>
        <ChassisScrew className="screw-tl" />
        <ChassisScrew className="screw-tr" />
        <ChassisScrew className="screw-bl" />
        <ChassisScrew className="screw-br" />

        <Header
          activeView={activeView}
          onSelectView={setActiveView}
          lastTouch={lastTouch}
        />

        <main
          className="view-shell"
          id={PANEL_IDS[activeView]}
          role="tabpanel"
          aria-labelledby={`tab-${activeView}`}
        >
          {viewContent}
        </main>
      </div>
    </ParameterTouchContext.Provider>
  );
}

export default App;
