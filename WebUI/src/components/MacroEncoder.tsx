import { formatPercent, type ParameterId } from '../parameters';
import { useEngineParam } from '../useEngineParam';
import { setEngineParam } from '../juceBridge';
import { Encoder } from './Encoder';
import machinedEncoderBlank from '../assets/machined-encoder-blank.svg?url';

interface MacroEncoderProps
{
  paramId: ParameterId;
  label: string;
}

/** One macro encoder from the Figma performance row: label, 70° machined encoder, LED readout. */
export function MacroEncoder ({ paramId, label }: MacroEncoderProps)
{
  const value = useEngineParam (paramId);
  const readout = formatPercent (value);

  return (
    <section className="macro" data-param={paramId}>
      <span className="macro-label">{label}</span>
      <div className="encoder-wrap">
        <Encoder
          paramId={paramId}
          faceSrc={machinedEncoderBlank}
          size={70}
          value={value}
          readout={readout}
          onChange={next => setEngineParam (paramId, next)}
        />
      </div>
      <div className="macro-readout" aria-hidden="true">
        <span className="macro-value">{readout}</span>
      </div>
    </section>
  );
}
