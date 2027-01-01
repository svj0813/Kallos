import { ParamKnob } from './ParamKnob';
import { ScopeDisplay } from './ScopeDisplay';
import { SynthModule } from './SynthModule';
import { formatBipolarPercent, formatDecay, formatPercent, PARAMETER_IDS } from '../parameters';

/** ENGINE tab: the four synth modules with scopes, driven by the same relay bindings. */
export function EnginePanel ()
{
  return (
    <section className="engine-panel">
      <SynthModule title="OSC A" tag="Wavetable" tone="pink">
        <ScopeDisplay variant="wave" />
        <div className="engine-knobs">
          <ParamKnob
            paramId={PARAMETER_IDS.wavetablePosition}
            label="MORPH"
            sublabel="WAVETABLE"
            formatValue={formatPercent}
            compact
          />
          <ParamKnob
            paramId={PARAMETER_IDS.shimmerMix}
            label="SHIMMER"
            sublabel="OCTAVE"
            formatValue={formatPercent}
            compact
          />
        </div>
      </SynthModule>

      <SynthModule title="FILTER" tag="LP + Shelf" tone="lime">
        <ScopeDisplay variant="filter" />
        <div className="engine-knobs">
          <ParamKnob
            paramId={PARAMETER_IDS.timbre}
            label="FILTER"
            sublabel="TIMBRE"
            formatValue={formatBipolarPercent}
            compact
          />
          <ParamKnob
            paramId={PARAMETER_IDS.damp}
            label="DAMP"
            sublabel="HF ROLLOFF"
            formatValue={formatPercent}
            compact
          />
        </div>
      </SynthModule>

      <SynthModule title="SPACE" tag="FDN Reverb" tone="lime">
        <ScopeDisplay variant="space" />
        <div className="engine-knobs">
          <ParamKnob
            paramId={PARAMETER_IDS.space}
            label="SPACE"
            sublabel="AMBIENCE"
            formatValue={formatPercent}
            compact
          />
          <ParamKnob
            paramId={PARAMETER_IDS.reverbDecay}
            label="DECAY"
            sublabel="FDN TAIL"
            formatValue={formatDecay}
            compact
          />
        </div>
      </SynthModule>

      <SynthModule title="MOD" tag="Ensemble + Air" tone="cyan">
        <ScopeDisplay variant="color" />
        <div className="engine-knobs">
          <ParamKnob
            paramId={PARAMETER_IDS.chorus}
            label="CHORUS"
            sublabel="DETUNE"
            formatValue={formatPercent}
            compact
          />
          <ParamKnob
            paramId={PARAMETER_IDS.air}
            label="AIR"
            sublabel="ORGANIC"
            formatValue={formatPercent}
            compact
          />
        </div>
      </SynthModule>
    </section>
  );
}
