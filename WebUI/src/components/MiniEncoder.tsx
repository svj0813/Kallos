import { formatGain, type ParameterId } from '../parameters';
import { useEngineParam } from '../useEngineParam';
import { setEngineParam } from '../juceBridge';
import { Encoder } from './Encoder';
import masterMiniEncoderBlank from '../assets/master-mini-encoder-blank.svg?url';

interface MiniEncoderProps
{
  paramId: ParameterId;
}

/** Master level mini encoder in the header, reads out in dB. */
export function MiniEncoder ({ paramId }: MiniEncoderProps)
{
  const value = useEngineParam (paramId);
  const readout = formatGain (value);

  return (
    <div className="mini-encoder" data-param={paramId}>
      <Encoder
        paramId={paramId}
        faceSrc={masterMiniEncoderBlank}
        size={32}
        value={value}
        readout={readout}
        onChange={next => setEngineParam (paramId, next)}
      />
    </div>
  );
}
