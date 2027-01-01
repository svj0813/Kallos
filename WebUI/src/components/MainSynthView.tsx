import { getEngineParamChoices, setEngineParam } from '../juceBridge';
import {
  formatBipolarPercent,
  formatDecay,
  formatGain,
  formatPercent,
  PARAMETER_IDS,
  STAGE_CHOICES,
  type OnParameterChange,
} from '../parameters';
import { useEngineParam } from '../useEngineParam';
import { HardwareToggle } from './HardwareToggle';
import { OrbitalMorphPad } from './OrbitalMorphPad';
import { ParamKnob } from './ParamKnob';

interface MainSynthViewProps
{
  onChange: OnParameterChange;
}

function PerformanceRockers ()
{
  const droneActive = useEngineParam (PARAMETER_IDS.droneActive) >= 0.5;
  const swellActive = useEngineParam (PARAMETER_IDS.swellActive) >= 0.5;
  const arpMode = useEngineParam (PARAMETER_IDS.arpMode);
  const arpChoices = getEngineParamChoices (PARAMETER_IDS.arpMode, [...STAGE_CHOICES.arpMode]);
  const arpLast = Math.max (1, arpChoices.length - 1);
  const arpOn = Math.round (arpMode * arpLast) > 0;

  return (
    <div className="rockers">
      <span className="rockers-label">PERFORMANCE ROCKERS</span>
      <div className="rockers-row">
        <HardwareToggle
          label="DRONE"
          active={droneActive}
          onToggle={() => setEngineParam (PARAMETER_IDS.droneActive, droneActive ? 0 : 1)}
        />
        <HardwareToggle
          label="SWELL"
          active={swellActive}
          onToggle={() => setEngineParam (PARAMETER_IDS.swellActive, swellActive ? 0 : 1)}
        />
        <HardwareToggle
          label="ARP"
          active={arpOn}
          onToggle={() => setEngineParam (
            PARAMETER_IDS.arpMode,
            arpOn ? 0 : Math.min (1, 2 / arpLast),
          )}
        />
      </div>
    </div>
  );
}

/**
 * Main faceplate: dense three-section Nord / Padshop-style layout.
 * Left engine & morph encoders, centre granular orbital field, right space &
 * modulation encoders with immediate performance rockers.
 */
export function MainSynthView ({ onChange }: MainSynthViewProps)
{
  return (
    <section className="fp-view view-main" aria-label="Main Synth">
      <section className="fp-section fp-engine" aria-label="Engine and morph">
        <header className="fp-section-head">
          <span className="fp-section-index">01</span>
          <h2 className="fp-section-title">ENGINE &amp; MORPH</h2>
        </header>
        <span className="fp-hairline" aria-hidden="true" />

        <div className="encoder-grid">
          <div className="encoder-cell">
            <ParamKnob
              paramId={PARAMETER_IDS.outputGain}
              label="OUTPUT GAIN"
              formatValue={formatGain}
            />
          </div>
          <div className="encoder-cell">
            <ParamKnob
              paramId={PARAMETER_IDS.wavetablePosition}
              label="WAVETABLE POS"
              formatValue={formatPercent}
            />
          </div>
          <div className="encoder-cell">
            <ParamKnob
              paramId={PARAMETER_IDS.timbre}
              label="TIMBRE"
              formatValue={formatBipolarPercent}
            />
          </div>
          <div className="encoder-cell">
            <ParamKnob
              paramId={PARAMETER_IDS.air}
              label="AIR"
              formatValue={formatPercent}
            />
          </div>
        </div>

        <footer className="fp-section-foot">
          <span className="fp-foot-led" aria-hidden="true" />
          <span>WAVETABLE // TIMBRE // AIR</span>
        </footer>
      </section>

      <section className="fp-section fp-orbital" aria-label="Granular orbital field">
        <header className="fp-section-head">
          <span className="fp-section-index">02</span>
          <h2 className="fp-section-title">GRANULAR / ORBITAL FIELD</h2>
          <span className="fp-section-note">XY VECTOR</span>
        </header>
        <span className="fp-hairline" aria-hidden="true" />

        <div className="orbital-center">
          <OrbitalMorphPad onChange={onChange} />
        </div>
      </section>

      <section className="fp-section fp-space" aria-label="Space and modulation">
        <header className="fp-section-head">
          <span className="fp-section-index">03</span>
          <h2 className="fp-section-title">SPACE &amp; MODULATION</h2>
        </header>
        <span className="fp-hairline" aria-hidden="true" />

        <div className="encoder-grid">
          <div className="encoder-cell">
            <ParamKnob
              paramId={PARAMETER_IDS.reverbDecay}
              label="REVERB DECAY"
              formatValue={formatDecay}
            />
          </div>
          <div className="encoder-cell">
            <ParamKnob
              paramId={PARAMETER_IDS.shimmerMix}
              label="SHIMMER MIX"
              formatValue={formatPercent}
            />
          </div>
          <div className="encoder-cell">
            <ParamKnob
              paramId={PARAMETER_IDS.chorus}
              label="CHORUS"
              formatValue={formatPercent}
            />
          </div>
          <div className="encoder-cell">
            <ParamKnob
              paramId={PARAMETER_IDS.damp}
              label="DAMP"
              formatValue={formatPercent}
            />
          </div>
        </div>

        <PerformanceRockers />
      </section>
    </section>
  );
}
