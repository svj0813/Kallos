import { ParamKnob } from './ParamKnob';
import { HardwareToggle } from './HardwareToggle';
import { VerticalOctaveFader } from './VerticalOctaveFader';
import { getEngineParamChoices, setEngineParam } from '../juceBridge';
import {
  formatPercent,
  formatStrumMs,
  PARAMETER_IDS,
  STAGE_CHOICES,
  type ParameterId,
} from '../parameters';
import { useEngineParam } from '../useEngineParam';

interface StageChoiceProps
{
  paramId: ParameterId;
  label: string;
  choices: readonly string[];
}

function StageChoice ({ paramId, label, choices }: StageChoiceProps)
{
  const value = useEngineParam (paramId);
  const labels = getEngineParamChoices (paramId, [...choices]);
  const last = Math.max (0, labels.length - 1);
  const index = Math.round (Math.min (1, Math.max (0, value)) * last);
  const id = `stage-choice-${paramId}`;

  const select = (next: number) =>
  {
    const clamped = Math.max (0, Math.min (last, next));
    setEngineParam (paramId, last > 0 ? clamped / last : 0);
  };

  return (
    <div className="stage-field">
      <label className="stage-field-label" htmlFor={id}>{label}</label>
      <div className="stage-select-wrap">
        <select
          id={id}
          className="stage-select"
          value={index}
          onChange={event => select (Number (event.target.value))}
        >
          {labels.map ((choice, choiceIndex) => (
            <option key={`${choice}-${choiceIndex}`} value={choiceIndex}>{choice}</option>
          ))}
        </select>
        <span className="stage-select-chevron" aria-hidden="true">▾</span>
      </div>
    </div>
  );
}

function StageToggle ({ paramId, label }: { paramId: ParameterId; label: string })
{
  const value = useEngineParam (paramId);
  const active = value >= 0.5;

  return (
    <HardwareToggle
      label={label}
      active={active}
      className="stage-toggle"
      onToggle={() => setEngineParam (paramId, active ? 0 : 1)}
    />
  );
}

export function StageView ()
{
  return (
    <section className="view view-stage fp-page" aria-label="Stage / Performance">
      <header className="fp-view-bar">
        <div className="fp-view-title-group">
          <span className="fp-view-kicker">02 // LIVE PERFORMANCE</span>
          <h2 className="fp-view-title">STAGE / PERFORMANCE</h2>
        </div>
        <span className="fp-view-note">DRONE BED + ARPEGGIATOR RELAY // HOST SYNC</span>
      </header>

      <div className="stage-grid">
        <section className="fp-section stage-card drone-card" aria-label="Drone controls">
          <header className="fp-section-head">
            <span className="fp-section-index">A</span>
            <h3 className="fp-section-title">DRONE</h3>
            <span className="fp-section-note">SUB HARMONIC BED</span>
          </header>
          <span className="fp-hairline" aria-hidden="true" />

          <div className="drone-knob-row">
            <div className="stage-knob-cell">
              <ParamKnob
                paramId={PARAMETER_IDS.droneLevel}
                label="DRONE LEVEL"
                formatValue={formatPercent}
              />
            </div>
            <div className="stage-knob-cell stage-fader-cell">
              <VerticalOctaveFader
                paramId={PARAMETER_IDS.droneOctave}
                label="DRONE OCTAVE"
              />
            </div>
          </div>

          <div className="stage-lower-grid">
            <StageChoice
              paramId={PARAMETER_IDS.droneKey}
              label="DRONE KEY"
              choices={STAGE_CHOICES.droneKey}
            />

            <div className="stage-toggle-row">
              <StageToggle paramId={PARAMETER_IDS.droneActive} label="DRONE ACTIVE" />
              <StageToggle paramId={PARAMETER_IDS.swellActive} label="SWELL ACTIVE" />
            </div>
          </div>
        </section>

        <section className="fp-section stage-card arp-card" aria-label="Arpeggiator controls">
          <header className="fp-section-head">
            <span className="fp-section-index">B</span>
            <h3 className="fp-section-title">ARPEGGIATOR</h3>
            <span className="fp-section-note">RHYTHMIC ENGINE</span>
          </header>
          <span className="fp-hairline" aria-hidden="true" />

          <div className="arp-body">
            <div className="arp-knob-col">
              <ParamKnob
                paramId={PARAMETER_IDS.arpStrumMs}
                label="ARP STRUM"
                formatValue={formatStrumMs}
              />
              <div className="arp-knob-foot" aria-hidden="true">
                <span className="arp-foot-led" />
                <span>HOST SYNC</span>
              </div>
            </div>

            <div className="arp-select-col">
              <StageChoice
                paramId={PARAMETER_IDS.arpMode}
                label="ARP MODE"
                choices={STAGE_CHOICES.arpMode}
              />
              <StageChoice
                paramId={PARAMETER_IDS.arpRate}
                label="ARP RATE"
                choices={STAGE_CHOICES.arpRate}
              />
              <StageChoice
                paramId={PARAMETER_IDS.arpVoicing}
                label="ARP VOICING"
                choices={STAGE_CHOICES.arpVoicing}
              />
            </div>
          </div>
        </section>
      </div>
    </section>
  );
}
