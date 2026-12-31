import { memo } from 'react';
import {
  cancelMidiLearn,
  clearMidiCC,
  isJuceBackendActive,
  openAudioSettings,
  startMidiLearn,
  useHaloTelemetrySelector,
} from '../juceBridge';
import {
  DEFAULT_PARAMETERS,
  PARAMETER_IDS,
  formatBipolarPercent,
  formatPercent,
  type OnParameterChange,
  type ParameterId,
  type ParameterValues,
} from '../parameters';
import { RotaryKnob } from './RotaryKnob';
import { TiltPanel } from './TiltPanel';

interface SettingsViewProps
{
  parameters: ParameterValues;
  onParameterChange: OnParameterChange;
}

interface ToneControlConfig
{
  paramId: ParameterId;
  label: string;
  relay: string;
  formatValue: (value: number) => string;
}

const TONE_CONTROLS: ToneControlConfig[] = [
  {
    paramId: PARAMETER_IDS.timbre,
    label: 'Timbre',
    relay: 'Filter env',
    formatValue: formatBipolarPercent,
  },
  {
    paramId: PARAMETER_IDS.space,
    label: 'Space',
    relay: 'Ambience mix',
    formatValue: formatPercent,
  },
  {
    paramId: PARAMETER_IDS.chorus,
    label: 'Chorus',
    relay: 'Detune',
    formatValue: formatPercent,
  },
  {
    paramId: PARAMETER_IDS.damp,
    label: 'Damp',
    relay: 'Space damp',
    formatValue: formatPercent,
  },
  {
    paramId: PARAMETER_IDS.air,
    label: 'Air',
    relay: 'Air noise',
    formatValue: formatPercent,
  },
];

//==============================================================================
// Engine Telemetry readout
//
// Subscribes to primitive telemetry slices only, so the card re-renders when
// the DSP numbers actually change and never pulls the rest of SettingsView
// into 30 Hz telemetry ticks. Values are rendered in fixed-width monospace
// cells so updating numbers cannot shift neighbouring layout.
//==============================================================================

interface TelemetryStatProps
{
  label: string;
  value: string;
  unit: string;
}

function TelemetryStat ({ label, value, unit }: TelemetryStatProps)
{
  return (
    <div className="settings-telemetry-stat">
      <span className="settings-telemetry-label">{label}</span>
      <span className="settings-telemetry-value" aria-label={`${label} ${value} ${unit}`}>
        {value}
      </span>
      <span className="settings-telemetry-unit">{unit}</span>
    </div>
  );
}

const EngineTelemetryCard = memo (function EngineTelemetryCard ()
{
  const dspCpu = useHaloTelemetrySelector (telemetry => telemetry.dspCpuLoadPercent);
  const blockUs = useHaloTelemetrySelector (telemetry => telemetry.processBlockUs);
  const overruns = useHaloTelemetrySelector (telemetry => telemetry.deadlineOverrunCount);
  const voices = useHaloTelemetrySelector (telemetry => telemetry.activeVoices);

  return (
    <section className="settings-card settings-telemetry-card" aria-label="Engine telemetry">
      <div className="settings-card-head">
        <h3 className="settings-card-title">Engine Telemetry</h3>
        <span className="settings-card-note">Live DSP readout</span>
      </div>
      <div className="settings-telemetry-grid">
        <TelemetryStat label="DSP CPU" value={dspCpu.toFixed (1)} unit="%" />
        <TelemetryStat label="Block" value={blockUs.toFixed (1)} unit="µs" />
        <TelemetryStat label="Overruns" value={String (overruns)} unit="" />
        <TelemetryStat label="Voices" value={String (voices)} unit="" />
      </div>
    </section>
  );
});

export function SettingsView ({ parameters, onParameterChange }: SettingsViewProps)
{
  const midiBindings = useHaloTelemetrySelector (telemetry => telemetry.midiBindings);
  const learningEntry = midiBindings.find (binding => binding.learning);
  const boundCount = midiBindings.filter (binding => binding.cc >= 0).length;
  const nativeBridge = isJuceBackendActive ();

  return (
    <TiltPanel className="settings-panel" maxTilt={3}>
      <header className="panel-header">
        <div>
          <p className="panel-kicker">05 / SYSTEM</p>
          <h2 className="panel-title">Settings</h2>
        </div>
        <p className="panel-note">Tone &amp; space · audio / MIDI</p>
      </header>

      <section className="settings-card settings-tone-card" aria-label="Tone and space controls">
        <div className="settings-card-head">
          <h3 className="settings-card-title">Tone &amp; Space</h3>
          <span className="settings-card-note">Live relays · saved with presets</span>
        </div>
        <div className="settings-tone-grid">
          {TONE_CONTROLS.map (control => (
            <div className="settings-control" key={control.paramId}>
              <RotaryKnob
                paramId={control.paramId}
                label={control.label}
                value={parameters[control.paramId]}
                resetValue={DEFAULT_PARAMETERS[control.paramId]}
                formatValue={control.formatValue}
                onChange={onParameterChange}
              />
              <span className="settings-control-relay">{control.relay}</span>
            </div>
          ))}
        </div>
      </section>

      <div className="settings-lower">
        <section className="settings-card settings-audio-card" aria-label="Audio and MIDI device settings">
          <div className="settings-card-head">
            <h3 className="settings-card-title">Audio / MIDI</h3>
            <span className={`settings-card-tag${nativeBridge ? '' : ' preview'}`}>
              {nativeBridge ? 'Native host' : 'Browser preview'}
            </span>
          </div>
          <p className="settings-card-text">
            Configure audio device, buffer size, sample rate and MIDI input in the native JUCE settings dialog.
          </p>
          <button type="button" className="settings-open-button" onClick={() => openAudioSettings ()}>
            Open Audio / MIDI Settings
          </button>
          <p className="settings-card-foot">
            Host options are managed by the standalone wrapper and persist between sessions.
          </p>
        </section>

        <section
          className={`settings-card settings-midi-card${learningEntry ? ' learning' : ''}`}
          aria-label="MIDI CC mappings"
        >
          <div className="settings-card-head">
            <h3 className="settings-card-title">MIDI Learn</h3>
            <span className="settings-card-note">
              {boundCount}/{midiBindings.length} bound
            </span>
          </div>
          <div className="settings-midi-status" aria-live="polite">
            {learningEntry
              ? `Waiting for CC · ${learningEntry.label}`
              : 'Choose Learn, then move a hardware MIDI CC knob.'}
          </div>
          <div className="settings-midi-scroll">
            <ul className="settings-midi-list">
              {midiBindings.map (binding => (
                <li
                  key={binding.paramId}
                  className={`settings-midi-row${binding.learning ? ' learning' : ''}`}
                >
                  <span className="settings-midi-name">{binding.label}</span>
                  <span className={`settings-midi-cc${binding.cc < 0 ? ' unbound' : ''}`}>
                    {binding.learning
                      ? 'Waiting…'
                      : binding.cc >= 0 ? `CC ${binding.cc}` : 'Unbound'}
                  </span>
                  <div className="settings-midi-actions">
                    {binding.learning
                      ? (
                        <button
                          type="button"
                          className="settings-midi-button learning"
                          onClick={() => cancelMidiLearn ()}
                        >
                          Cancel
                        </button>
                      )
                      : (
                        <button
                          type="button"
                          className="settings-midi-button"
                          disabled={Boolean (learningEntry)}
                          onClick={() => startMidiLearn (binding.paramId)}
                        >
                          Learn
                        </button>
                      )}
                    <button
                      type="button"
                      className="settings-midi-button clear"
                      disabled={binding.cc < 0 && !binding.learning}
                      onClick={() => clearMidiCC (binding.paramId)}
                    >
                      Clear
                    </button>
                  </div>
                </li>
              ))}
            </ul>
          </div>
        </section>
      </div>

      <EngineTelemetryCard />
    </TiltPanel>
  );
}
