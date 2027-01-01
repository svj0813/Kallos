import { createContext, useContext } from 'react';
import type { ParameterId } from '../parameters';

export interface ParamTouchInfo
{
  paramId: ParameterId;
  label: string;
  value: number;
  formatted: string;
}

export type ReportParamTouch = (info: ParamTouchInfo) => void;

/**
 * Stable callback context used by controls to report the last touched
 * parameter to the top OLED display readout without re-rendering the whole
 * faceplate on every drag frame.
 */
export const ParameterTouchContext = createContext<ReportParamTouch> (() => {});

export function useReportParamTouch (): ReportParamTouch
{
  return useContext (ParameterTouchContext);
}
