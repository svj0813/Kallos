import { useCallback, useEffect, useMemo, useState } from 'react';
import '../riveRuntime';
import { Alignment, Fit, Layout, useRive, useStateMachineInput } from '@rive-app/react-canvas';
import { ORB_ASSET_PATH, ORB_STATE_MACHINE } from '../orbConfig';

const ORB_INPUT_X = 'morphX';
const ORB_INPUT_Y = 'morphY';

interface RiveOrbProps
{
  morphX: number;
  morphY: number;
  onReady: () => void;
  onError: () => void;
}

/**
 * Rive/WASM Morph Orb layer. Loaded lazily only when lite mode is disabled so
 * the WebKitGTK build never parses the runtime or fetches rive.wasm.
 */
export default function RiveOrb ({ morphX, morphY, onReady, onError }: RiveOrbProps)
{
  const [loaded, setLoaded] = useState (false);

  const layout = useMemo (() => new Layout ({ fit: Fit.Contain, alignment: Alignment.Center }), []);
  const handleLoad = useCallback (() =>
  {
    setLoaded (true);
    onReady ();
  }, [onReady]);
  const handleLoadError = useCallback (() =>
  {
    setLoaded (false);
    onError ();
  }, [onError]);

  const riveParams = useMemo (() => ({
    src: ORB_ASSET_PATH,
    stateMachines: ORB_STATE_MACHINE,
    autoplay: true,
    layout,
    onLoad: handleLoad,
    onLoadError: handleLoadError,
  }), [layout, handleLoad, handleLoadError]);

  const { rive, RiveComponent } = useRive (riveParams);
  const morphXInput = useStateMachineInput (rive, ORB_STATE_MACHINE, ORB_INPUT_X);
  const morphYInput = useStateMachineInput (rive, ORB_STATE_MACHINE, ORB_INPUT_Y);

  useEffect (() =>
  {
    if (morphXInput)
      morphXInput.value = morphX;
  }, [morphXInput, morphX]);

  useEffect (() =>
  {
    if (morphYInput)
      morphYInput.value = morphY;
  }, [morphYInput, morphY]);

  return (
    <div className={`orb-rive${loaded ? ' ready' : ''}`}>
      <RiveComponent className="orb-rive-canvas" aria-label="Kallos Morph Orb animation" />
    </div>
  );
}
