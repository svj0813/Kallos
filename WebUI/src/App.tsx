import { useEffect, useMemo, useRef, useState, type CSSProperties, type PointerEvent as ReactPointerEvent } from 'react';
import { createRoot } from 'react-dom/client';
import {
  getComboBoxState,
  getSliderState,
  getToggleState,
  isJuceBackendActive,
  notifyUiReady,
  selectPreset,
  useBridgeValue,
  useHaloTelemetry,
  type ComboBoxProperties,
  type JuceComboBoxState,
  type JuceSliderState,
  type JuceToggleState,
  type SliderProperties,
} from './juceBridge';

const ROTARIES: Array<{ relay: string; label: string; props?: Partial<SliderProperties> }> = [
  { relay: 'DRONE', label: 'DRONE' },
  { relay: 'TIMBRE', label: 'TIMBRE', props: { start: -1, end: 1 } },
  { relay: 'SHIMMER', label: 'SHIMMER' },
  { relay: 'SPACE', label: 'SPACE' },
  { relay: 'SIZE', label: 'SIZE' },
  { relay: 'CHORUS', label: 'CHORUS' },
  { relay: 'DAMP', label: 'DAMP' },
  { relay: 'AIR', label: 'AIR' },
  { relay: 'MASTER_GAIN', label: 'MASTER' },
  { relay: 'MORPH_X', label: 'MORPH X' },
  { relay: 'MORPH_Y', label: 'MORPH Y' },
  { relay: 'ARP_STRUM_MS', label: 'STRUM', props: { start: 0, end: 80, interval: 1 } },
];

const COMBOS: Array<{ relay: string; label: string; props: Partial<ComboBoxProperties> }> = [
  {
    relay: 'ARP_MODE',
    label: 'ARP MODE',
    props: { choices: ['OFF', 'CHORD STRUM', 'UP', 'DOWN', 'UP/DOWN', 'AMBIENT CASCADE'] },
  },
  {
    relay: 'ARP_RATE',
    label: 'RATE',
    props: { choices: ['1/4', '1/8', '1/8D', '1/16'] },
  },
  {
    relay: 'ARP_VOICING',
    label: 'VOICING',
    props: { choices: ['OCTAVES', 'OPEN 5THS', 'SUS2 / ADD9'] },
  },
  {
    relay: 'DRONE_KEY',
    label: 'KEY',
    props: { choices: ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'] },
  },
];

function argbToCss (value: number): string
{
  return `#${(value & 0x00ffffff).toString (16).padStart (6, '0')}`;
}

function formatSliderValue (props: SliderProperties, scaled: number): string
{
  const span = props.end - props.start;
  if (span === 0)
    return '—';
  if (span <= 1.01 && props.start >= -1.01)
  {
    const percent = Math.round (((scaled - props.start) / span) * 100);
    return `${percent}%`;
  }
  return props.interval > 0 ? String (Math.round (scaled)) : scaled.toFixed (1);
}

function Rotary ({ state, label }: { state: JuceSliderState; label: string })
{
  const normalised = useBridgeValue (state);
  const drag = useRef<{ y: number; value: number } | null> (null);
  const props = state.getProperties();
  const scaled = state.getScaledValue();
  const angle = -135 + normalised * 270;

  const onPointerDown = (event: ReactPointerEvent<HTMLDivElement>) =>
  {
    event.currentTarget.setPointerCapture (event.pointerId);
    drag.current = { y: event.clientY, value: state.getNormalisedValue() };
    state.sliderDragStarted();
  };

  const onPointerMove = (event: ReactPointerEvent<HTMLDivElement>) =>
  {
    if (! drag.current)
      return;
    state.setNormalisedValue (drag.current.value + (drag.current.y - event.clientY) / 180);
  };

  const endDrag = () =>
  {
    if (! drag.current)
      return;
    drag.current = null;
    state.sliderDragEnded();
  };

  return (
    <div className="rotary-cell">
      <div
        className="dial"
        role="slider"
        tabIndex={0}
        aria-label={label}
        aria-valuemin={0}
        aria-valuemax={100}
        aria-valuenow={Math.round (normalised * 100)}
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={endDrag}
        onPointerCancel={endDrag}
        onDoubleClick={() => state.setNormalisedValue (0.5)}
        onKeyDown={event =>
        {
          if (event.key === 'ArrowUp' || event.key === 'ArrowRight')
            state.setNormalisedValue (state.getNormalisedValue() + 0.02);
          else if (event.key === 'ArrowDown' || event.key === 'ArrowLeft')
            state.setNormalisedValue (state.getNormalisedValue() - 0.02);
          else if (event.key === 'Home')
            state.setNormalisedValue (0);
          else if (event.key === 'End')
            state.setNormalisedValue (1);
          else
            return;
          event.preventDefault();
        }}
      >
        <div className="dial-inner">
          <div className="dial-pointer" style={{ transform: `rotate(${angle}deg)` }} />
        </div>
      </div>
      <div className="rotary-label">{label}</div>
      <div className="rotary-value">{formatSliderValue (props, scaled)}</div>
    </div>
  );
}

function ComboControl ({ state, label }: { state: JuceComboBoxState; label: string })
{
  const index = useBridgeValue (state);
  const [choices, setChoices] = useState<string[]> (() => state.getChoices());

  useEffect (
    () => state.subscribe (() => setChoices (state.getChoices())),
    [state],
  );

  return (
    <label className="combo-cell">
      <span>{label}</span>
      <select
        value={index}
        onChange={event => state.setChoiceIndex (Number (event.target.value))}
      >
        {choices.map ((choice, i) => <option key={`${choice}-${i}`} value={i}>{choice}</option>)}
      </select>
    </label>
  );
}

function ToggleControl ({ state, label }: { state: JuceToggleState; label: string })
{
  const on = useBridgeValue (state);
  return (
    <button
      type="button"
      className={`toggle-cell ${on ? 'on' : ''}`}
      onClick={() => state.setValue (!on)}
    >
      <span className="toggle-led" />
      {label}
    </button>
  );
}

function MorphPadCanvas ({
  xState,
  yState,
  accent,
}: {
  xState: JuceSliderState;
  yState: JuceSliderState;
  accent: string;
})
{
  const x = useBridgeValue (xState);
  const y = useBridgeValue (yState);
  const ref = useRef<HTMLCanvasElement> (null);
  const dragging = useRef (false);

  useEffect (
    () =>
    {
      const canvas = ref.current;
      const ctx = canvas?.getContext ('2d');
      if (! canvas || ! ctx)
        return;

      const w = canvas.width;
      const h = canvas.height;
      ctx.clearRect (0, 0, w, h);

      const bg = ctx.createLinearGradient (0, 0, w, h);
      bg.addColorStop (0, '#10151b');
      bg.addColorStop (0.55, '#0a0d11');
      bg.addColorStop (1, '#07090c');
      ctx.fillStyle = bg;
      ctx.fillRect (0, 0, w, h);

      ctx.strokeStyle = 'rgba(216, 225, 235, 0.10)';
      ctx.lineWidth = 1;
      for (let i = 1; i < 8; ++i)
      {
        const gx = Math.round ((i / 8) * w) + 0.5;
        const gy = Math.round ((i / 8) * h) + 0.5;
        ctx.beginPath();
        ctx.moveTo (gx, 0);
        ctx.lineTo (gx, h);
        ctx.moveTo (0, gy);
        ctx.lineTo (w, gy);
        ctx.stroke();
      }

      ctx.strokeStyle = 'rgba(216, 225, 235, 0.22)';
      ctx.beginPath();
      ctx.moveTo (0, h / 2);
      ctx.lineTo (w, h / 2);
      ctx.moveTo (w / 2, 0);
      ctx.lineTo (w / 2, h);
      ctx.stroke();

      const px = x * w;
      const py = (1 - y) * h;
      const glow = ctx.createRadialGradient (px, py, 2, px, py, 54);
      glow.addColorStop (0, `${accent}88`);
      glow.addColorStop (1, `${accent}00`);
      ctx.fillStyle = glow;
      ctx.fillRect (px - 56, py - 56, 112, 112);

      ctx.strokeStyle = `${accent}55`;
      ctx.beginPath();
      ctx.moveTo (px, 0);
      ctx.lineTo (px, h);
      ctx.moveTo (0, py);
      ctx.lineTo (w, py);
      ctx.stroke();

      ctx.fillStyle = accent;
      ctx.beginPath();
      ctx.arc (px, py, 7, 0, Math.PI * 2);
      ctx.fill();
      ctx.strokeStyle = '#f7f1e6';
      ctx.lineWidth = 1.5;
      ctx.beginPath();
      ctx.arc (px, py, 10, 0, Math.PI * 2);
      ctx.stroke();

      ctx.fillStyle = 'rgba(216, 225, 235, 0.72)';
      ctx.font = '9px ui-monospace, monospace';
      ctx.fillText ('X // HARMONIC', 9, 15);
      ctx.fillText ('Y // SPATIAL', 9, h - 9);
    },
    [x, y, accent],
  );

  const update = (event: ReactPointerEvent<HTMLCanvasElement>) =>
  {
    const rect = event.currentTarget.getBoundingClientRect();
    xState.setNormalisedValue ((event.clientX - rect.left) / rect.width);
    yState.setNormalisedValue (1 - (event.clientY - rect.top) / rect.height);
  };

  return (
    <canvas
      ref={ref}
      className="morph-canvas"
      width={320}
      height={264}
      onPointerDown={event =>
      {
        dragging.current = true;
        event.currentTarget.setPointerCapture (event.pointerId);
        update (event);
      }}
      onPointerMove={event => { if (dragging.current) update (event); }}
      onPointerUp={() => { dragging.current = false; }}
      onPointerCancel={() => { dragging.current = false; }}
    />
  );
}

function App()
{
  const telemetry = useHaloTelemetry();
  const accent = argbToCss (telemetry.accentArgb);

  const sliders = useMemo (
    () => Object.fromEntries (
      ROTARIES.map (item => [item.relay, getSliderState (item.relay, item.props)]),
    ) as Record<string, JuceSliderState>,
    [],
  );
  const combos = useMemo (
    () => Object.fromEntries (
      COMBOS.map (item => [item.relay, getComboBoxState (item.relay, item.props)]),
    ) as Record<string, JuceComboBoxState>,
    [],
  );
  const toggles = useMemo (
    () => ({
      DRONE_ACTIVE: getToggleState ('DRONE_ACTIVE'),
      SWELL_ACTIVE: getToggleState ('SWELL_ACTIVE'),
    }),
    [],
  );

  useEffect (() => { notifyUiReady(); }, []);

  const live = isJuceBackendActive();
  const style = { '--halo-accent': accent } as CSSProperties;

  return (
    <div className="shell" style={style}>
      <style>{css}</style>

      <header className="topbar">
        <div className="brand">
          <strong>KALLOS</strong>
          <span>WEB STUDIO BRIDGE</span>
        </div>
        <div className="top-meta">
          <span className={`status-dot ${live ? 'live' : 'mock'}`} />
          <span>{live ? 'JUCE RELAYS LIVE' : 'VITE MOCK BRIDGE'}</span>
        </div>
        <div className="telemetry">
          <div className="meter">
            <span>RMS</span>
            <div className="meter-track">
              <div style={{ width: `${Math.min (100, telemetry.outputRms * 140)}%` }} />
            </div>
          </div>
          <div className="voice-count">{telemetry.activeVoices} VOICES</div>
        </div>
      </header>

      <main className="main">
        <section className="panel rotary-panel">
          <div className="panel-title">MACRO / ENGINE</div>
          <div className="rotary-grid">
            {ROTARIES.map (item => (
              <Rotary key={item.relay} state={sliders[item.relay]} label={item.label} />
            ))}
          </div>
        </section>

        <section className="panel center-panel">
          <div className="panel-title">MORPH FIELD</div>
          <MorphPadCanvas xState={sliders.MORPH_X} yState={sliders.MORPH_Y} accent={accent} />
          <div className="arp-strip">
            {COMBOS.map (item => (
              <ComboControl key={item.relay} state={combos[item.relay]} label={item.label} />
            ))}
          </div>
          <div className="toggle-strip">
            <ToggleControl state={toggles.DRONE_ACTIVE} label="DRONE" />
            <ToggleControl state={toggles.SWELL_ACTIVE} label="SWELL" />
            <span className="bridge-hint">DRAG KNOBS · DRAG PAD · PICK PATCH</span>
          </div>
        </section>

        <section className="panel preset-panel">
          <div className="panel-title">PATCHES {telemetry.presetCount}</div>
          <div className="preset-list">
            {telemetry.presets.map (preset => (
              <button
                type="button"
                key={preset.index}
                className={`preset-row ${preset.index === telemetry.activePreset ? 'active' : ''}`}
                onClick={() => selectPreset (preset.index)}
              >
                <span className="preset-number">{String (preset.index + 1).padStart (2, '0')}</span>
                <span className="preset-body">
                  <strong>{preset.name.split ('//')[1]?.trim() ?? preset.name}</strong>
                  <small>{preset.category}</small>
                </span>
              </button>
            ))}
          </div>
        </section>
      </main>

      <footer className="footer">
        <span>HALOENGINE · JUCE 9 WEBVIEW BRIDGE</span>
        <span>ACTIVE PATCH · {telemetry.presets[telemetry.activePreset]?.name ?? 'INIT'}</span>
      </footer>
    </div>
  );
}

const css = `
:root { color-scheme: dark; }
* { box-sizing: border-box; }
html, body, #root { width: 960px; height: 620px; margin: 0; overflow: hidden; }
body { background: #07090c; }
button, select { font: inherit; }

.shell {
  --halo-accent: #e8a84c;
  width: 960px;
  height: 620px;
  display: grid;
  grid-template-rows: 48px 1fr 26px;
  background:
    radial-gradient(circle at 18% 0%, rgba(232,168,76,0.08), transparent 42%),
    linear-gradient(160deg, #14171c 0%, #090b0e 58%, #06080a 100%);
  color: #d8dee7;
  font-family: ui-sans-serif, system-ui, -apple-system, "Segoe UI", sans-serif;
  font-size: 11px;
  overflow: hidden;
}

.topbar {
  display: flex;
  align-items: center;
  gap: 18px;
  padding: 0 14px;
  border-bottom: 1px solid rgba(216,225,235,0.09);
  background: linear-gradient(#1b1e24, #101216);
}
.brand { display: flex; align-items: baseline; gap: 10px; min-width: 210px; }
.brand strong { color: #f3f6fa; font-size: 17px; letter-spacing: 0.22em; }
.brand span, .top-meta, .panel-title, .footer {
  color: #8b96a5; font-size: 9px; letter-spacing: 0.16em; text-transform: uppercase;
}
.top-meta { display: flex; align-items: center; gap: 7px; }
.status-dot { width: 6px; height: 6px; border-radius: 50%; }
.status-dot.live { background: #7fd6a2; box-shadow: 0 0 8px #7fd6a2; }
.status-dot.mock { background: var(--halo-accent); box-shadow: 0 0 8px var(--halo-accent); }
.telemetry { margin-left: auto; display: flex; align-items: center; gap: 18px; }
.meter { display: flex; align-items: center; gap: 8px; }
.meter span { color: #8b96a5; font-size: 9px; letter-spacing: 0.12em; }
.meter-track { width: 160px; height: 5px; border-radius: 3px; background: #050607; overflow: hidden; }
.meter-track div { height: 100%; background: linear-gradient(90deg, var(--halo-accent), #fff2cf); transition: width 90ms linear; }
.voice-count { color: var(--halo-accent); font-family: ui-monospace, monospace; font-size: 10px; }

.main {
  min-height: 0;
  display: grid;
  grid-template-columns: 300px 1fr 248px;
  gap: 10px;
  padding: 10px;
}
.panel {
  min-height: 0;
  border: 1px solid rgba(216,225,235,0.08);
  border-radius: 6px;
  background: linear-gradient(180deg, rgba(27,31,37,0.78), rgba(9,11,14,0.86));
  box-shadow: inset 0 1px rgba(255,255,255,0.04), 0 8px 24px rgba(0,0,0,0.32);
  padding: 9px;
  overflow: hidden;
}
.panel-title { margin-bottom: 8px; }

.rotary-grid { display: grid; grid-template-columns: repeat(3, 1fr); gap: 6px 4px; }
.rotary-cell { display: flex; flex-direction: column; align-items: center; gap: 3px; }
.dial {
  width: 58px; height: 58px; border-radius: 50%; cursor: ns-resize;
  background: radial-gradient(circle at 35% 28%, #333941, #171a1f 58%, #0b0d10 100%);
  border: 1px solid rgba(216,225,235,0.14);
  box-shadow: inset 0 1px 2px rgba(255,255,255,0.12), 0 3px 7px rgba(0,0,0,0.55);
  display: grid; place-items: center; outline: none;
}
.dial:focus-visible { border-color: var(--halo-accent); }
.dial-inner { width: 40px; height: 40px; border-radius: 50%; background: #0c0e12; display: grid; place-items: center; }
.dial-pointer { width: 2px; height: 17px; margin-top: -10px; background: var(--halo-accent); border-radius: 1px; transform-origin: 50% 17px; box-shadow: 0 0 6px var(--halo-accent); }
.rotary-label { color: #c6ced9; font-size: 8px; letter-spacing: 0.1em; }
.rotary-value { color: var(--halo-accent); font-family: ui-monospace, monospace; font-size: 9px; }

.center-panel { display: flex; flex-direction: column; gap: 8px; }
.morph-canvas {
  width: 100%;
  height: 288px;
  display: block;
  border-radius: 4px;
  border: 1px solid rgba(216,225,235,0.12);
  cursor: crosshair;
  touch-action: none;
}
.arp-strip { display: grid; grid-template-columns: 1.7fr 0.8fr 1fr 0.8fr; gap: 6px; }
.combo-cell { display: flex; flex-direction: column; gap: 4px; color: #8b96a5; font-size: 8px; letter-spacing: 0.1em; }
.combo-cell select {
  width: 100%; height: 25px; padding: 0 5px; color: #e6ebf2;
  background: #0b0e12; border: 1px solid rgba(216,225,235,0.14); border-radius: 3px;
  font-size: 9px; outline: none;
}
.combo-cell select:focus { border-color: var(--halo-accent); }
.toggle-strip { display: flex; align-items: center; gap: 7px; }
.toggle-cell {
  display: flex; align-items: center; gap: 6px; height: 25px; padding: 0 9px;
  color: #8b96a5; background: #0b0e12; border: 1px solid rgba(216,225,235,0.12);
  border-radius: 3px; cursor: pointer; font-size: 8px; letter-spacing: 0.12em;
}
.toggle-cell.on { color: #f4eee2; border-color: var(--halo-accent); }
.toggle-led { width: 6px; height: 6px; border-radius: 50%; background: #39404a; }
.toggle-cell.on .toggle-led { background: var(--halo-accent); box-shadow: 0 0 7px var(--halo-accent); }
.bridge-hint { margin-left: auto; color: #55606e; font-size: 8px; letter-spacing: 0.1em; }

.preset-panel { display: flex; flex-direction: column; }
.preset-list { min-height: 0; overflow-y: auto; display: flex; flex-direction: column; gap: 3px; padding-right: 3px; }
.preset-list::-webkit-scrollbar { width: 5px; }
.preset-list::-webkit-scrollbar-thumb { background: #2b313a; border-radius: 3px; }
.preset-row {
  display: flex; align-items: center; gap: 8px; width: 100%; min-height: 31px;
  padding: 3px 6px; text-align: left; cursor: pointer; color: #c6ced9;
  background: rgba(12,15,19,0.75); border: 1px solid rgba(216,225,235,0.06); border-radius: 3px;
}
.preset-row:hover { border-color: rgba(232,168,76,0.35); }
.preset-row.active { border-color: var(--halo-accent); background: rgba(232,168,76,0.09); }
.preset-number { color: var(--halo-accent); font-family: ui-monospace, monospace; font-size: 10px; }
.preset-body { min-width: 0; display: flex; flex-direction: column; gap: 1px; }
.preset-body strong { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; font-size: 9px; font-weight: 600; letter-spacing: 0.02em; }
.preset-body small { color: #66717f; font-size: 7px; letter-spacing: 0.14em; }

.footer {
  display: flex; align-items: center; justify-content: space-between;
  padding: 0 12px; border-top: 1px solid rgba(216,225,235,0.08); background: #0a0c0f;
}
`;

const container = document.getElementById ('root');
if (container)
  createRoot (container).render (<App />);

export default App;
