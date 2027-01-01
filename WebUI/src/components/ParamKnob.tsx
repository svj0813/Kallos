import { useEffect, useRef } from 'react';
import { getEngineParam, setEngineParam, subscribeEngineParam } from '../juceBridge';
import {
  DEFAULT_PARAMETERS,
  formatPercent,
  type OnParameterChange,
  type ParameterId,
} from '../parameters';
import { RotaryKnob, type RotaryKnobHandle } from './RotaryKnob';

const commitParam: OnParameterChange = (paramId, value) => setEngineParam (paramId, value);

export interface ParamKnobProps
{
  paramId: ParameterId;
  label: string;
  sublabel?: string;
  formatValue?: (value: number) => string;
  compact?: boolean;
}

/**
 * Parameter-bound rotary knob.
 *
 * Subscribes directly to the relay via an imperative handle rather than a
 * React state hook, so drag-time engine writes never trigger component
 * re-renders. External changes (presets, linked dials, setlist recall) still
 * flow into the knob's animated target.
 */
export function ParamKnob ({
  paramId,
  label,
  sublabel,
  formatValue = formatPercent,
  compact = false,
}: ParamKnobProps)
{
  const knobRef = useRef<RotaryKnobHandle | null> (null);
  const initialValue = getEngineParam (paramId, DEFAULT_PARAMETERS[paramId]);

  useEffect (() =>
  {
    knobRef.current?.setExternalValue (
      getEngineParam (paramId, DEFAULT_PARAMETERS[paramId]));

    return subscribeEngineParam (paramId, value =>
    {
      knobRef.current?.setExternalValue (value);
    });
  }, [paramId]);

  return (
    <RotaryKnob
      ref={knobRef}
      paramId={paramId}
      label={label}
      sublabel={sublabel}
      value={initialValue}
      resetValue={DEFAULT_PARAMETERS[paramId]}
      formatValue={formatValue}
      onChange={commitParam}
      compact={compact}
    />
  );
}
