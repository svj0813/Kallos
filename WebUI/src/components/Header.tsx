import { useCallback, type KeyboardEvent } from 'react';
import {
  initPreset,
  isJuceBackendActive,
  savePreset,
  useHaloTelemetrySelector,
} from '../juceBridge';
import { formatGain, PARAMETER_IDS } from '../parameters';
import orbitalSignature from '../assets/orbital-signature.svg?url';
import type { ParamTouchInfo } from './ParameterFocus';
import { ParamKnob } from './ParamKnob';

export type ViewId = 'main' | 'stage' | 'presets' | 'setlist' | 'settings';

interface NavItem
{
  id: ViewId;
  label: string;
  panelId: string;
}

const NAV_ITEMS: NavItem[] = [
  { id: 'main', label: 'MAIN', panelId: 'panel-main' },
  { id: 'stage', label: 'STAGE', panelId: 'panel-stage' },
  { id: 'presets', label: 'PRESETS', panelId: 'panel-presets' },
  { id: 'setlist', label: 'SETLIST', panelId: 'panel-setlist' },
  { id: 'settings', label: 'SETTINGS', panelId: 'panel-settings' },
];

const CPU_SEGMENTS = 14;

interface HeaderProps
{
  activeView: ViewId;
  onSelectView: (view: ViewId) => void;
  lastTouch: ParamTouchInfo | null;
}

/**
 * Top hardware display strip: silkscreened Kallos chassis badge, five tactile
 * illuminated section keys, smoked-glass OLED display and master output dial.
 */
export function Header ({ activeView, onSelectView, lastTouch }: HeaderProps)
{
  const presets = useHaloTelemetrySelector (telemetry => telemetry.presets);
  const activePreset = useHaloTelemetrySelector (telemetry => telemetry.activePreset);
  const initMode = useHaloTelemetrySelector (telemetry => telemetry.initMode);
  const activeVoices = useHaloTelemetrySelector (telemetry => telemetry.activeVoices);
  const dspCpuLoadPercent = useHaloTelemetrySelector (telemetry => telemetry.dspCpuLoadPercent);
  const native = isJuceBackendActive ();

  const activeEntry = presets[activePreset];
  const activeName = initMode
    ? 'INIT // INIT PATCH'
    : (activeEntry?.name ?? '01 // CRYSTAL KALLOS');
  const voiceText = String (Math.max (0, Math.round (activeVoices))).padStart (2, '0');
  const cpuPct = Math.max (0, Math.min (100, dspCpuLoadPercent));
  const cpuLit = Math.round ((cpuPct / 100) * CPU_SEGMENTS);

  const onTabKeyDown = useCallback ((event: KeyboardEvent<HTMLButtonElement>, index: number) =>
  {
    const lastIndex = NAV_ITEMS.length - 1;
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

    event.preventDefault ();
    const next = NAV_ITEMS[nextIndex!];
    if (next)
      onSelectView (next.id);
  }, [onSelectView]);

  return (
    <header className="top-strip">
      <div className="strip-left">
        <div className="strip-brand">
          <span className="brand-emblem">
            <img src={orbitalSignature} className="brand-logo" alt="" aria-hidden="true" />
          </span>
          <div className="brand-badge">
            <span className="brand-title">KALLOS</span>
            <span className="brand-subtitle">AMBIENT SCORING SYNTH</span>
          </div>
        </div>

        <nav className="hw-tabs" role="tablist" aria-label="Kallos hardware sections">
          {NAV_ITEMS.map ((item, index) =>
          {
            const selected = activeView === item.id;
            return (
              <button
                key={item.id}
                type="button"
                role="tab"
                id={`tab-${item.id}`}
                aria-selected={selected}
                aria-controls={item.panelId}
                tabIndex={selected ? 0 : -1}
                className={`hw-tab${selected ? ' active' : ''}`}
                onClick={() => onSelectView (item.id)}
                onKeyDown={event => onTabKeyDown (event, index)}
              >
                <span className="hw-tab-led" aria-hidden="true" />
                <span className="hw-tab-label">{item.label}</span>
              </button>
            );
          })}
        </nav>
      </div>

      <div className="oled-window" aria-live="off">
        <span className="oled-sheen" aria-hidden="true" />
        <div className="oled-line oled-line-top">
          <div className="oled-preset-block">
            <span className="oled-micro">ACTIVE PATCH</span>
            <span className="oled-preset-name">{activeName}</span>
          </div>
          <div className="oled-meter-block">
            <span className="oled-voices">VOICES: {voiceText}</span>
            <div className="oled-cpu">
              <span className="oled-cpu-label">CPU</span>
              <span className="oled-cpu-segments" aria-hidden="true">
                {Array.from ({ length: CPU_SEGMENTS }, (_unused, index) => (
                  <span
                    key={index}
                    className={`oled-cpu-seg${index < cpuLit ? ' lit' : ''}${index >= CPU_SEGMENTS - 3 ? ' hot' : ''}`}
                  />
                ))}
              </span>
              <span className="oled-cpu-value">{cpuPct.toFixed (0)}%</span>
            </div>
          </div>
        </div>

        <div className="oled-line oled-line-bottom">
          <span className="oled-touch-tag">PARAM</span>
          <span className="oled-touch-name">{lastTouch ? lastTouch.label : 'TOUCH A CONTROL'}</span>
          <span className="oled-touch-value">{lastTouch ? lastTouch.formatted : '--'}</span>
          <span className="oled-link-tag">{native ? 'HOST LINK' : 'PREVIEW BUS'}</span>
        </div>
      </div>

      <div className="strip-right">
        <div className="strip-actions">
          <button
            type="button"
            className="hw-strip-button"
            onClick={() => initPreset ()}
          >
            INIT
          </button>
          <button
            type="button"
            className="hw-strip-button amber"
            onClick={() => savePreset ()}
          >
            SAVE
          </button>
        </div>
        <div className="strip-master">
          <ParamKnob
            compact
            paramId={PARAMETER_IDS.outputGain}
            label="MASTER"
            formatValue={formatGain}
          />
        </div>
      </div>
    </header>
  );
}
