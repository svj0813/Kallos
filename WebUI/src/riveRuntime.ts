// Keep the Rive Canvas WASM runtime inside the bundle so the plugin WebView
// does not need network access to unpkg at runtime.
import { RuntimeLoader } from '@rive-app/react-canvas';
import riveWasmUrl from '@rive-app/canvas/rive.wasm?url';

RuntimeLoader.setWasmUrl (riveWasmUrl);
