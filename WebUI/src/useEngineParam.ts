import { useCallback, useSyncExternalStore } from 'react';
import { getEngineParam, subscribeEngineParam } from './juceBridge';
import { DEFAULT_PARAMETERS, type ParameterId } from './parameters';

/**
 * Subscribe a single control to one engine parameter. Using per-parameter
 * external-store subscriptions keeps a knob drag from re-rendering the whole
 * app, which is the main source of WebView input lag on WebKitGTK.
 */
export function useEngineParam (paramId: ParameterId): number
{
  const subscribe = useCallback ((onStoreChange: () => void) =>
    subscribeEngineParam (paramId, () => onStoreChange ()), [paramId]);

  const getSnapshot = useCallback (() =>
    getEngineParam (paramId, DEFAULT_PARAMETERS[paramId]), [paramId]);

  return useSyncExternalStore (subscribe, getSnapshot, getSnapshot);
}
