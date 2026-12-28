import { RotaryKnob } from './RotaryKnob';
import { TiltPanel } from './TiltPanel';
import { getEngineParamChoices } from '../juceBridge';
import { LITE_UI } from '../uiMode';
import {
  DEFAULT_PARAMETERS,
  PARAMETER_IDS,
  STAGE_CHOICES,
  formatPercent,
  formatStrumMs,
  type OnParameterChange,
  type ParameterId,
  type ParameterValues,
} from '../parameters';

interface StageViewProps
{
  parameters: ParameterValues;
  onParameterChange: OnParameterChange;
}

interface StageChoiceProps
{
  paramId: ParameterId;
  label: string;
  value: number;
  choices: readonly string[];
  onChange: OnParameterChange;
}

function StageChoice ({ paramId, label, value, choices, onChange }: StageChoiceProps)
{
  const fallback = [...choices];
  const labels = getEngineParamChoices (paramId, fallback);
  const last = Math.max (0, labels.length - 1);
  const index = Math.round (Math.min (1, Math.max (0, value)) * last);
  const id = `stage-choice-${paramId}`;

  const select = (next: number) =>
  {
    const clamped = Math.max (0, Math.min (last, next));
    onChange (paramId, last > 0 ? clamped / last : 0);
  };

  return (
    <div className="stage-field">
      <label className="stage-field-label" htmlFor={LITE_UI ? id : undefined}>
        {label}
      </label>
      {LITE_UI
        ? (
          <select
            id={id}
            className="stage-select"
            value={index}
            onChange={event => select (Number (event.target.value))}
          >
            {labels.map ((choice, choiceIndex) => (
              <option key={choice} value={choiceIndex}>{choice}</option>
            ))}
          </select>
        )
        : (
          <div className="stage-segmented" role="radiogroup" aria-label={label}>
            {labels.map ((choice, choiceIndex) => (
              <button
                key={choice}
                type="button"
                role="radio"
                aria-checked={choiceIndex === index}
                className={`stage-segment${choiceIndex === index ? ' active' : ''}`}
                onClick={() => select (choiceIndex)}
              >
                {choice}
              </button>
            ))}
          </div>
        )}
    </div>
  );
}

interface StageToggleProps
{
  paramId: ParameterId;
  label: string;
  value: number;
  onChange: OnParameterChange;
}

function StageToggle ({ paramId, label, value, onChange }: StageToggleProps)
{
  const active = value >= 0.5;
  return (
    <button
      type="button"
      role="switch"
      aria-checked={active}
      className={`stage-toggle${active ? ' active' : ''}`}
      onClick={() => onChange (paramId, active ? 0 : 1)}
    >
      <span className="stage-toggle-indicator" aria-hidden="true" />
      <span className="stage-toggle-label">{label}</span>
      <span className="stage-toggle-state">{active ? 'ON' : 'OFF'}</span>
    </button>
  );
}

export function StageView ({ parameters, onParameterChange }: StageViewProps)
{
  const octaveLabels = STAGE_CHOICES.droneOctave;

  return (
    <TiltPanel className="stage-panel" maxTilt={3}>
      <header className="panel-header">
        <div>
          <p className="panel-kicker">02 / LIVE</p>
          <h2 className="panel-title">Stage / Performance</h2>
        </div>
        <p className="panel-note">Drone and arpeggiator</p>
      </header>

      <div className="stage-layout">
        <section className="stage-group" aria-label="Drone controls">
          <h3 className="stage-group-title">Drone</h3>
          <div className="stage-row">
            <RotaryKnob
              paramId={PARAMETER_IDS.droneLevel}
              label="Drone Level"
              value={parameters[PARAMETER_IDS.droneLevel]}
              resetValue={DEFAULT_PARAMETERS[PARAMETER_IDS.droneLevel]}
              formatValue={formatPercent}
              onChange={onParameterChange}
            />
            <RotaryKnob
              paramId={PARAMETER_IDS.droneOctave}
              label="Drone Octave"
              value={parameters[PARAMETER_IDS.droneOctave]}
              resetValue={DEFAULT_PARAMETERS[PARAMETER_IDS.droneOctave]}
              formatValue={value =>
                octaveLabels[Math.round (Math.min (1, Math.max (0, value)) * (octaveLabels.length - 1))] ?? 'LOW'}
              onChange={onParameterChange}
            />
          </div>
          <StageChoice
            paramId={PARAMETER_IDS.droneKey}
            label="Drone Key"
            value={parameters[PARAMETER_IDS.droneKey]}
            choices={STAGE_CHOICES.droneKey}
            onChange={onParameterChange}
          />
          <div className="stage-toggle-row">
            <StageToggle
              paramId={PARAMETER_IDS.droneActive}
              label="Drone Active"
              value={parameters[PARAMETER_IDS.droneActive]}
              onChange={onParameterChange}
            />
            <StageToggle
              paramId={PARAMETER_IDS.swellActive}
              label="Swell Active"
              value={parameters[PARAMETER_IDS.swellActive]}
              onChange={onParameterChange}
            />
          </div>
        </section>

        <section className="stage-group" aria-label="Arpeggiator controls">
          <h3 className="stage-group-title">Arpeggiator</h3>
          <div className="stage-row">
            <RotaryKnob
              paramId={PARAMETER_IDS.arpStrumMs}
              label="Arp Strum"
              value={parameters[PARAMETER_IDS.arpStrumMs]}
              resetValue={DEFAULT_PARAMETERS[PARAMETER_IDS.arpStrumMs]}
              formatValue={formatStrumMs}
              onChange={onParameterChange}
            />
          </div>
          <StageChoice
            paramId={PARAMETER_IDS.arpMode}
            label="Arp Mode"
            value={parameters[PARAMETER_IDS.arpMode]}
            choices={STAGE_CHOICES.arpMode}
            onChange={onParameterChange}
          />
          <StageChoice
            paramId={PARAMETER_IDS.arpRate}
            label="Arp Rate"
            value={parameters[PARAMETER_IDS.arpRate]}
            choices={STAGE_CHOICES.arpRate}
            onChange={onParameterChange}
          />
          <StageChoice
            paramId={PARAMETER_IDS.arpVoicing}
            label="Arp Voicing"
            value={parameters[PARAMETER_IDS.arpVoicing]}
            choices={STAGE_CHOICES.arpVoicing}
            onChange={onParameterChange}
          />
        </section>
      </div>
    </TiltPanel>
  );
}
