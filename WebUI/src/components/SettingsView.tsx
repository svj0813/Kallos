import { memo } from 'react';
import {
  cancelMidiLearn,
  clearMidiCC,
  isJuceBackendActive,
  openAudioSettings,
  savePreset,
  selectPreset,
  setEngineParam,
  startMidiLearn,
  useHaloTelemetrySelector,
} from '../juceBridge';
import {
  DEFAULT_PARAMETERS,
  PARAMETER_IDS,
  formatBipolarPercent,
  formatPercent,
  type ParameterId,
} from '../parameters';
import { ParamKnob } from './ParamKnob';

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
    label: 'TIMBRE',
    relay: 'FILTER ENV',
    formatValue: formatBipolarPercent,
  },
  {
    paramId: PARAMETER_IDS.space,
    label: 'SPACE',
    relay: 'AMBIENCE MIX',
    formatValue: formatPercent,
  },
  {
    paramId: PARAMETER_IDS.chorus,
    label: 'CHORUS',
    relay: 'DETUNE',
    formatValue: formatPercent,
  },
  {
    paramId: PARAMETER_IDS.damp,
    label: 'DAMP',
    relay: 'SPACE DAMP',
    formatValue: formatPercent,
  },
  {
    paramId: PARAMETER_IDS.air,
    label: 'AIR',
    relay: 'AIR NOISE',
    formatValue: formatPercent,
  },
];

//==============================================================================
// Engine Telemetry readout
//
// Subscribes to primitive telemetry slices only, so the bar re-renders when the
// DSP numbers actually change and never pulls the rest of SettingsView into
// telemetry ticks. Values use tabular monospace cells so updates cannot shift.
//==============================================================================

interface TelemetryStatProps
{
  metric: string;
  label: string;
  value: string;
  unit: string;
}

function TelemetryStat ({ metric, label, value, unit }: TelemetryStatProps)
{
  return (
    <div className="settings-telemetry-stat" data-metric={metric}>
      <span className="settings-telemetry-label">{label}</span>
      <span className="settings-telemetry-reading">
        <span className="settings-telemetry-value">{value}</span>
        {unit && <span className="settings-telemetry-unit">{unit}</span>}
      </span>
    </div>
  );
}

const EngineTelemetryCard = memo (function EngineTelemetryCard ()
{
  const dspCpuLoadPercent = useHaloTelemetrySelector (telemetry => telemetry.dspCpuLoadPercent);
  const processBlockUs = useHaloTelemetrySelector (telemetry => telemetry.processBlockUs);
  const deadlineOverrunCount = useHaloTelemetrySelector (telemetry => telemetry.deadlineOverrunCount);
  const activeVoices = useHaloTelemetrySelector (telemetry => telemetry.activeVoices);

  return (
    <section className="fp-section settings-telemetry-card" aria-label="Engine telemetry">
      <div className="settings-telemetry-head">
        <h3 className="settings-telemetry-title">ENGINE TELEMETRY</h3>
        <span className="settings-telemetry-live">
          <span className="telemetry-led" aria-hidden="true" />
          LIVE DSP
        </span>
      </div>
      <div className="settings-telemetry-grid">
        <TelemetryStat
          metric="dspCpuLoadPercent"
          label="DSP CPU LOAD"
          value={dspCpuLoadPercent.toFixed (1)}
          unit="%"
        />
        <TelemetryStat
          metric="processBlockUs"
          label="PROCESS BLOCK"
          value={processBlockUs.toFixed (1)}
          unit="µs"
        />
        <TelemetryStat
          metric="deadlineOverrunCount"
          label="DEADLINE OVERRUNS"
          value={String (deadlineOverrunCount)}
          unit=""
        />
        <TelemetryStat
          metric="activeVoices"
          label="ACTIVE VOICES"
          value={String (activeVoices)}
          unit=""
        />
      </div>
    </section>
  );
});

export function SettingsView ()
{
  const midiBindings = useHaloTelemetrySelector (telemetry => telemetry.midiBindings);
  const activePreset = useHaloTelemetrySelector (telemetry => telemetry.activePreset);
  const learningEntry = midiBindings.find (binding => binding.learning);
  const boundCount = midiBindings.filter (binding => binding.cc >= 0).length;
  const nativeBridge = isJuceBackendActive ();

  const resetToneWithPreset = () =>
  {
    if (! nativeBridge)
    {
      for (const control of TONE_CONTROLS)
        setEngineParam (control.paramId, DEFAULT_PARAMETERS[control.paramId]);
    }
    selectPreset (activePreset);
  };

  return (
    <section className="view view-settings fp-page" aria-label="Settings">
      <header className="fp-view-bar">
        <div className="fp-view-title-group">
          <span className="fp-view-kicker">05 // SYSTEM CONFIGURATION</span>
          <h2 className="fp-view-title">SETTINGS</h2>
        </div>
        <span className="fp-view-note">TONE, AUDIO / MIDI &amp; ENGINE TELEMETRY</span>
      </header>

      <div className="settings-body">
        <section className="fp-section settings-tone-card" aria-label="Tone and space controls">
          <div className="settings-card-head">
            <div className="settings-card-heading">
              <h3 className="settings-card-title">TONE &amp; SPACE</h3>
              <span className="settings-card-note">Live Relays // Saved With Presets</span>
            </div>
            <div className="settings-card-actions">
              <button
                type="button"
                className="hw-action-button"
                onClick={() => savePreset ()}
              >
                SAVE TO USER
              </button>
              <button
                type="button"
                className="hw-action-button ghost"
                onClick={resetToneWithPreset}
              >
                RESET WITH PRESET
              </button>
            </div>
          </div>

          <div className="settings-tone-grid">
            {TONE_CONTROLS.map (control => (
              <div className="settings-tone-cell" key={control.paramId}>
                <ParamKnob
                  compact
                  paramId={control.paramId}
                  label={control.label}
                  sublabel={control.relay}
                  formatValue={control.formatValue}
                />
              </div>
            ))}
          </div>
        </section>

        <div className="settings-mid-grid">
          <section className="fp-section settings-audio-card" aria-label="Audio and MIDI device settings">
            <div className="settings-card-head">
              <div className="settings-card-heading">
                <h3 className="settings-card-title">AUDIO / MIDI</h3>
                <span className="settings-card-note">Host Device Routing</span>
              </div>
              <span className={`settings-host-tag${nativeBridge ? ' native' : ''}`}>
                {nativeBridge ? 'NATIVE HOST' : 'BROWSER PREVIEW'}
              </span>
            </div>

            <dl className="settings-info-grid">
              <div className="settings-info-row">
                <dt>ENGINE</dt>
                <dd>{nativeBridge ? 'Kallos JUCE / WebKitGTK' : 'Kallos Preview Bus'}</dd>
              </div>
              <div className="settings-info-row">
                <dt>FORMAT</dt>
                <dd>48.0 kHz // 256 smp</dd>
              </div>
              <div className="settings-info-row">
                <dt>MIDI INPUT</dt>
                <dd>{nativeBridge ? 'Host Selected Device' : 'Mock CC Listener'}</dd>
              </div>
              <div className="settings-info-row">
                <dt>REPORTING</dt>
                <dd>30 Hz Engine Telemetry</dd>
              </div>
            </dl>

            <p className="settings-card-text">
              Configure audio device, buffer size, sample rate and MIDI input in the native JUCE dialog.
            </p>

            <button
              type="button"
              className="settings-open-button"
              onClick={() => openAudioSettings ()}
            >
              OPEN AUDIO / MIDI SETTINGS
            </button>
          </section>

          <section
            className={`fp-section settings-midi-card${learningEntry ? ' learning' : ''}`}
            aria-label="MIDI Learn mappings"
          >
            <div className="settings-card-head">
              <div className="settings-card-heading">
                <h3 className="settings-card-title">MIDI LEARN MAPPINGS</h3>
                <span className="settings-card-note">
                  {boundCount}/{midiBindings.length} CC Bound
                </span>
              </div>
              <span className={`settings-host-tag${learningEntry ? ' learning' : ''}`}>
                {learningEntry ? 'LEARNING' : 'CC MAP'}
              </span>
            </div>

            <div className="settings-midi-status" aria-live="polite">
              {learningEntry
                ? `Waiting for CC // ${learningEntry.label}`
                : 'Choose LEARN, then move a hardware MIDI CC knob.'}
            </div>

            <div className="settings-midi-scroll no-scrollbar">
              <ul className="settings-midi-list">
                {midiBindings.map (binding => (
                  <li
                    key={binding.paramId}
                    className={`settings-midi-row${binding.learning ? ' learning' : ''}`}
                  >
                    <span className="settings-midi-name">{binding.label}</span>
                    <span className={`settings-midi-cc${binding.cc < 0 ? ' unbound' : ''}`}>
                      {binding.learning
                        ? 'WAITING...'
                        : binding.cc >= 0 ? `CC ${String (binding.cc).padStart (3, '0')}` : 'UNBOUND'}
                    </span>
                    <div className="settings-midi-actions">
                      {binding.learning
                        ? (
                          <button
                            type="button"
                            className="midi-action-button cancel"
                            onClick={() => cancelMidiLearn ()}
                          >
                            CANCEL
                          </button>
                        )
                        : (
                          <button
                            type="button"
                            className="midi-action-button learn"
                            disabled={Boolean (learningEntry)}
                            onClick={() => startMidiLearn (binding.paramId)}
                          >
                            LEARN
                          </button>
                        )}
                      <button
                        type="button"
                        className="midi-action-button clear"
                        disabled={binding.cc < 0 && !binding.learning}
                        onClick={() => clearMidiCC (binding.paramId)}
                      >
                        CLEAR
                      </button>
                    </div>
                  </li>
                ))}
              </ul>
            </div>
          </section>
        </div>

        <EngineTelemetryCard />
      </div>
    </section>
  );
}
