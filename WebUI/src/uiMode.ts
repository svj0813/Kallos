// Central static/lite UI switch for the JUCE WebView (WebKitGTK).
//
// Lite mode bypasses paths that stall WebKitGTK:
//   * TiltPanel 3D transforms and pointer spring tilt
//   * motion/react tab pill and page transitions
//   * Rive / WASM Morph Orb runtime
//
// Resolution order:
//   1. Runtime query string: ?lite=1 / ?static=1 / ?full=1 (or =0 to invert)
//   2. Build-time env: VITE_KALLOS_LITE_UI / VITE_KALLOS_STATIC_UI / VITE_KALLOS_UI_MODE
//   3. Default: lite (safe for WebKitGTK)

function parseFlag (value: string | boolean | null | undefined): boolean | null
{
  if (value === null || value === undefined || value === '')
    return null;

  if (typeof value === 'boolean')
    return value;

  const normalised = value.trim().toLowerCase();
  if (['1', 'true', 'on', 'yes', 'lite', 'static'].includes (normalised))
    return true;
  if (['0', 'false', 'off', 'no', 'full', 'motion'].includes (normalised))
    return false;

  return null;
}

function readQueryFlag (params: URLSearchParams, name: string): boolean | null
{
  if (! params.has (name))
    return null;

  const value = params.get (name);
  return value === null || value === '' ? true : parseFlag (value);
}

function resolveLiteUi (): boolean
{
  if (typeof window !== 'undefined')
  {
    const params = new URLSearchParams (window.location.search);

    const full = readQueryFlag (params, 'full');
    if (full !== null)
      return ! full;

    const lite = readQueryFlag (params, 'lite') ?? readQueryFlag (params, 'static');
    if (lite !== null)
      return lite;
  }

  const env = import.meta.env as Record<string, string | boolean | undefined>;
  const envLite = parseFlag (env.VITE_KALLOS_LITE_UI) ?? parseFlag (env.VITE_KALLOS_STATIC_UI);
  if (envLite !== null)
    return envLite;

  const envMode = parseFlag (env.VITE_KALLOS_UI_MODE);
  if (envMode !== null)
    return envMode;

  return true;
}

export const LITE_UI = resolveLiteUi ();
export const STATIC_UI = LITE_UI;
