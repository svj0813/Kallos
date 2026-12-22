import {
  useEffect,
  useLayoutEffect,
  useRef,
  useState,
  type ReactElement,
  type KeyboardEvent as ReactKeyboardEvent,
  type PointerEvent as ReactPointerEvent,
  type WheelEvent as ReactWheelEvent,
} from 'react';
import { createRoot } from 'react-dom/client';
import './styles.css';
import orbitalSignature from './assets/orbital-signature.svg';
import slottedFastener from './assets/slotted-fastener.svg';
import presetDropdown from './assets/preset-dropdown.svg';
import caretIcon from './assets/caret.svg';
import phasePlot from './assets/spectral-orbit-phase-plot.svg';
import gridBlank from './assets/crosshair-grid-blank.svg';
import gridWaveSource from './assets/crosshair-grid-base.svg?raw';
import morphPuck from './assets/morph-puck.svg';
import machinedEncoderBlank from './assets/machined-encoder-blank.svg';
import masterMiniEncoderBlank from './assets/master-mini-encoder-blank.svg';
import {
  getComboBoxState,
  getHaloTelemetry,
  getSliderState,
  getToggleState,
  initPreset,
  savePreset,
  selectPreset,
  switchNativeTab,
  useBridgeValue,
  useHaloTelemetrySelector,
  type PresetEntry,
} from './juceBridge';

//==============================================================================
// Constants + small pure helpers
//==============================================================================
const clamp01 = (value: number): number => Math.max(0, Math.min(1, value));

const ARP_MODES = ['OFF', 'CHORD STRUM', 'UP', 'DOWN', 'UP/DOWN', 'AMBIENT CASCADE'];
const ARP_RATES = ['1/4', '1/8', '1/8D', '1/16'];
const ARP_VOICINGS = ['OCTAVES', 'OPEN 5THS', 'SUS2 / ADD9'];
const DRONE_KEYS = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];

const pad2 = (value: number): string => String(Math.max(0, Math.round(value))).padStart(2, '0');

function argbToCss (value: number): string
{
  return `#${(value >>> 0 & 0x00ffffff).toString(16).padStart(6, '0')}`;
}

function shortPresetName (rawName: string): string
{
  const separator = rawName.indexOf('//');
  return (separator >= 0 ? rawName.slice(separator + 2) : rawName).trim();
}

function toTitleCase (value: string): string
{
  return value
    .toLowerCase()
    .replace(/(^|[\s\-/])([a-z0-9])/g, (_match, prefix: string, char: string) => prefix + char.toUpperCase());
}

function splitTitle (title: string): [string, string | null]
{
  const words = title.split(/\s+/).filter(Boolean);
  if (words.length <= 1)
    return [title, null];
  if (words.length === 2)
    return [words[0]!, words[1]!];

  let bestSplit = 1;
  let bestScore = Number.POSITIVE_INFINITY;
  let bestDiff = Number.POSITIVE_INFINITY;

  for (let split = 1; split < words.length; ++split)
  {
    const first = words.slice(0, split).join(' ');
    const second = words.slice(split).join(' ');
    const maxLength = Math.max(first.length, second.length);
    const diff = Math.abs(first.length - second.length);

    if (maxLength < bestScore || (maxLength === bestScore && diff < bestDiff))
    {
      bestScore = maxLength;
      bestDiff = diff;
      bestSplit = split;
    }
  }

  return [words.slice(0, bestSplit).join(' '), words.slice(bestSplit).join(' ')];
}

function formatUnitReadout (value: number): string
{
  const percent = Math.round(clamp01(value) * 100);
  if (percent >= 100)
    return '1.00';
  return `.${pad2(percent)}`;
}

function meterLitCount (rms: number): number
{
  if (! Number.isFinite(rms) || rms <= 0)
    return 0;
  return Math.max(0, Math.min(15, Math.floor(15 * Math.sqrt(clamp01(rms * 1.95)))));
}

function meterSegmentColour (index: number, lit: boolean): string
{
  if (! lit)
    return '#26313a';
  if (index < 6)
    return '#35657e';
  if (index < 10)
    return '#5ba4cf';
  return '#e8a84c';
}

function shortVoicing (choice: string): string
{
  const upper = choice.toUpperCase();
  if (upper.startsWith('OPEN'))
    return 'OPEN';
  if (upper.startsWith('SUS2'))
    return 'SUS2';
  if (upper.startsWith('OCT'))
    return 'OCTAVES';
  return upper.split(' ')[0] ?? upper;
}

//==============================================================================
// JUCE relay states (created once; the native side owns the authoritative values)
//==============================================================================
const sliders = {
  drone: getSliderState('DRONE', undefined, 0.36),
  timbre: getSliderState('TIMBRE', { start: -1, end: 1 }, 0.64),
  shimmer: getSliderState('SHIMMER', undefined, 0.58),
  space: getSliderState('SPACE', undefined, 0.72),
  size: getSliderState('SIZE', undefined, 0.66),
  chorus: getSliderState('CHORUS', undefined, 0.24),
  damp: getSliderState('DAMP', undefined, 0.41),
  air: getSliderState('AIR', undefined, 0.82),
  master: getSliderState('MASTER_GAIN', { start: 0, end: 1.5 }, 1 / 3),
  morphX: getSliderState('MORPH_X', undefined, 0.64),
  morphY: getSliderState('MORPH_Y', undefined, 0.64),
  arpStrum: getSliderState('ARP_STRUM_MS', { start: 0, end: 80, interval: 1, numSteps: 81 }, 18 / 80),
  droneOctave: getSliderState('DRONE_OCTAVE', { start: 0, end: 2, interval: 1, numSteps: 3 }, 0.5),
};

const arpModeState = getComboBoxState('ARP_MODE', { choices: ARP_MODES }, 2);
const arpRateState = getComboBoxState('ARP_RATE', { choices: ARP_RATES }, 1);
const arpVoicingState = getComboBoxState('ARP_VOICING', { choices: ARP_VOICINGS }, 1);
const droneKeyState = getComboBoxState('DRONE_KEY', { choices: DRONE_KEYS }, 0);
const droneActiveState = getToggleState('DRONE_ACTIVE', true);
const swellActiveState = getToggleState('SWELL_ACTIVE', true);

//==============================================================================
// Header
//==============================================================================
function PresetLcd ()
{
  const [open, setOpen] = useState(false);
  const lcdRef = useRef<HTMLButtonElement> (null);
  const menuRef = useRef<HTMLDivElement> (null);
  const lcdText = useHaloTelemetrySelector (telemetry =>
  {
    if (telemetry.initMode)
      return 'INIT // RAW SAW';
    const active = telemetry.presets[telemetry.activePreset] ?? telemetry.presets[0];
    const name = active ? shortPresetName(active.name).toUpperCase() : 'CRYSTAL KALLOS';
    return `${pad2(telemetry.activePreset + 1)} // ${name}`;
  });
  const activePreset = useHaloTelemetrySelector (telemetry => telemetry.activePreset);
  const initMode = useHaloTelemetrySelector (telemetry => telemetry.initMode);
  const presets = useHaloTelemetrySelector (telemetry => telemetry.presets);

  useEffect (() =>
  {
    if (! open)
      return;

    const onPointerDown = (event: PointerEvent) =>
    {
      const target = event.target as Node | null;
      if (target && (lcdRef.current?.contains (target) || menuRef.current?.contains (target)))
        return;
      setOpen (false);
    };
    const onKeyDown = (event: KeyboardEvent) =>
    {
      if (event.key === 'Escape')
        setOpen (false);
    };

    document.addEventListener ('pointerdown', onPointerDown, true);
    document.addEventListener ('keydown', onKeyDown);
    return () =>
    {
      document.removeEventListener ('pointerdown', onPointerDown, true);
      document.removeEventListener ('keydown', onKeyDown);
    };
  }, [open]);

  useEffect (() =>
  {
    if (! open)
      return;
    const selected = menuRef.current?.querySelector ('[data-selected="true"]') as HTMLElement | null;
    selected?.scrollIntoView ({ block: 'nearest' });
  }, [open]);

  return (
    <>
      <button
        ref={lcdRef}
        type="button"
        className={`preset-lcd${open ? ' open' : ''}`}
        aria-haspopup="listbox"
        aria-expanded={open}
        aria-label="Preset library"
        onClick={() => setOpen (value => ! value)}
      >
        <span className="preset-lcd-glow" />
        <span className="preset-kicker">PRESET</span>
        <span className="preset-lcd-text">{lcdText}</span>
        <img className="preset-caret" src={presetDropdown} alt="" />
      </button>
      {open && (
        <div ref={menuRef} className="preset-menu" role="listbox" aria-label="Preset library">
          {presets.map ((preset, index) =>
          {
            const active = ! initMode && index === activePreset;
            const category = (preset.category || 'FACTORY').toUpperCase();
            const pillClass = category === 'PRO' ? 'pro' : (category === 'USER' ? 'factory' : 'factory');
            const pillLabel = category === 'PRO' ? 'PRO' : (category === 'USER' ? 'USER' : 'FACTORY');
            return (
              <button
                key={`${index}-${preset.name}`}
                type="button"
                role="option"
                aria-selected={active}
                data-selected={active ? 'true' : undefined}
                className={`preset-menu-row${active ? ' selected' : ''}`}
                onClick={() =>
                {
                  selectPreset (index);
                  setOpen (false);
                }}
              >
                <span className="preset-menu-num">{pad2 (index + 1)}</span>
                <span className="preset-menu-name">{toTitleCase (shortPresetName (preset.name))}</span>
                <span className={`preset-menu-pill ${pillClass}`}>{pillLabel}</span>
              </button>
            );
          })}
        </div>
      )}
    </>
  );
}

const MASTER_ARC_PATH = 'M8.2 25.2C6.46466 23.7242 5.18523 21.785 4.51126 19.6089C3.8373 17.4329 3.79664 15.11 4.39404 12.9117C4.99143 10.7134 6.20221 8.73059 7.88484 7.19498C9.56747 5.65937 11.6524 4.63443 13.896 4.23995C16.1396 3.84547 18.4492 4.09776 20.5547 4.96732C22.6602 5.83688 24.4747 7.28779 25.7861 9.15046C27.0975 11.0131 27.8517 13.2106 27.9604 15.486C28.0691 17.7614 27.5279 20.0208 26.4 22';

function formatMasterDb (scaledValue: number): string
{
  if (! Number.isFinite (scaledValue) || scaledValue <= 0.001)
    return '−∞ dB';
  const db = 20 * Math.log10 (scaledValue);
  const rounded = Math.abs (db) < 0.05 ? 0 : db;
  if (rounded === 0)
    return '0.0 dB';
  return `${rounded < 0 ? '−' : '+'}${Math.abs (rounded).toFixed (1)} dB`;
}

function HeaderMaster ()
{
  const state = sliders.master;
  const normalised = useBridgeValue (state);
  const dragRef = useRef<{ startY: number; startValue: number } | null> (null);

  const setValue = (value: number) => state.setNormalisedValue (clamp01 (value));
  const endDrag = () =>
  {
    if (! dragRef.current)
      return;
    dragRef.current = null;
    state.sliderDragEnded();
  };

  const onPointerDown = (event: ReactPointerEvent<HTMLDivElement>) =>
  {
    if (event.button !== 0)
      return;
    event.preventDefault();
    event.currentTarget.setPointerCapture (event.pointerId);
    dragRef.current = { startY: event.clientY, startValue: state.getNormalisedValue() };
    state.sliderDragStarted();
  };

  const onPointerMove = (event: ReactPointerEvent<HTMLDivElement>) =>
  {
    if (! dragRef.current)
      return;
    const delta = (dragRef.current.startY - event.clientY) / 180;
    setValue (dragRef.current.startValue + delta * (event.shiftKey ? 0.25 : 1));
  };

  const onWheel = (event: ReactWheelEvent<HTMLDivElement>) =>
  {
    event.preventDefault();
    const direction = event.deltaY < 0 ? 1 : -1;
    setValue (state.getNormalisedValue() + direction * (event.shiftKey ? 0.004 : 0.02));
  };

  const onKeyDown = (event: ReactKeyboardEvent<HTMLDivElement>) =>
  {
    const step = event.shiftKey ? 0.004 : 0.02;
    if (event.key === 'ArrowUp' || event.key === 'ArrowRight')
      setValue (state.getNormalisedValue() + step);
    else if (event.key === 'ArrowDown' || event.key === 'ArrowLeft')
      setValue (state.getNormalisedValue() - step);
    else if (event.key === 'Home')
      setValue (0);
    else if (event.key === 'End')
      setValue (1);
    else
      return;
    event.preventDefault();
  };

  const taper = Math.pow (clamp01 (normalised), 0.31);
  const angle = 130 + 260 * taper;
  const rotation = angle - 315;
  const scaled = state.getScaledValue();

  return (
    <>
      <div
        className="master-knob"
        role="slider"
        tabIndex={0}
        aria-label="Master output gain"
        aria-valuemin={0}
        aria-valuemax={100}
        aria-valuenow={Math.round (normalised * 100)}
        title={`Master gain ${formatMasterDb (scaled)}`}
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={endDrag}
        onPointerCancel={endDrag}
        onLostPointerCapture={endDrag}
        onWheel={onWheel}
        onKeyDown={onKeyDown}
        onDoubleClick={() => setValue (0.85 / 1.5)}
      >
        <img className="master-blank" src={masterMiniEncoderBlank} alt="" draggable={false} />
        <svg className="master-overlay" viewBox="0 0 32 32" aria-hidden="true">
          <path d={MASTER_ARC_PATH} fill="none" stroke="#E8A84C" strokeWidth="1" />
          <line
            x1="16"
            y1="13"
            x2="20"
            y2="9"
            stroke="#FFD298"
            strokeWidth="1.4"
            strokeLinecap="round"
            transform={`rotate(${rotation.toFixed (3)} 16 16)`}
          />
        </svg>
      </div>
      <span className="master-label">MASTER</span>
      <span className="master-db">{formatMasterDb (scaled)}</span>
    </>
  );
}

function MeterRow ({ channel }: { channel: 'left' | 'right' })
{
  const lit = useHaloTelemetrySelector (telemetry =>
    meterLitCount (channel === 'left' ? telemetry.outputRmsL : telemetry.outputRmsR));
  const top = channel === 'left' ? 15 : 28;
  return (
    <>
      <span className={`meter-label ${channel}`}>{channel === 'left' ? 'L' : 'R'}</span>
      {Array.from ({ length: 15 }, (_unused, index) =>
      {
        const left = 857 + index * 5.6;
        return (
          <span
            key={index}
            className="meter-segment"
            style={{ left: `${left}px`, top: `${top}px`, background: meterSegmentColour (index, index < lit) }}
          />
        );
      })}
    </>
  );
}

function Header ()
{
  return (
    <header className="header">
      <img className="header-logo" src={orbitalSignature} alt="" draggable={false} />
      <h1 className="header-title">KALLOS</h1>
      <p className="header-subtitle">AMBIENT SCORING ENGINE</p>

      <div className="tab-track" aria-hidden="true">
        <span className="tab-pill" />
      </div>
      <button type="button" className="tab-button stage" onClick={() => switchNativeTab (0)}>STAGE</button>
      <button type="button" className="tab-button engine" onClick={() => switchNativeTab (1)}>ENGINE</button>

      <PresetLcd />

      <button type="button" className="header-action init" onClick={() => initPreset()}>INIT</button>
      <button type="button" className="header-action save" onClick={() => savePreset()}>SAVE</button>

      <span className="header-divider output" />
      <HeaderMaster />
      <span className="header-divider meter" />
      <MeterRow channel="left" />
      <MeterRow channel="right" />
    </header>
  );
}

//==============================================================================
// XY Morph Pad
//==============================================================================
interface WavePath
{
  points: Array<[number, number]>;
}

function parseWavePaths (svgSource: string): WavePath[]
{
  const paths: WavePath[] = [];
  const pathRegex = /<path id="Vector_(?:28|29|3\d|40)"[^>]*\bd="([^"]+)"/g;
  let match: RegExpExecArray | null;

  while ((match = pathRegex.exec (svgSource)) !== null)
  {
    const tokens = match[1]!.match (/[MLHV]|-?\d+(?:\.\d+)?/g);
    if (! tokens)
      continue;

    const points: Array<[number, number]> = [];
    let x = 0;
    let y = 0;
    let i = 0;

    while (i < tokens.length)
    {
      const command = tokens[i++];
      if (command === 'M' || command === 'L')
      {
        x = parseFloat (tokens[i++] ?? '0');
        y = parseFloat (tokens[i++] ?? '0');
        points.push ([x, y]);
      }
      else if (command === 'H')
      {
        x = parseFloat (tokens[i++] ?? '0');
        points.push ([x, y]);
      }
      else if (command === 'V')
      {
        y = parseFloat (tokens[i++] ?? '0');
        points.push ([x, y]);
      }
    }

    if (points.length > 2)
      paths.push ({ points });
  }

  return paths;
}

const WAVE_PATHS = parseWavePaths (gridWaveSource);

function MorphReadout ()
{
  const x = useBridgeValue (sliders.morphX);
  const y = useBridgeValue (sliders.morphY);
  return (
    <div className="xy-readout-well">
      <p className="xy-readout-text">{`X ${formatUnitReadout (x)}   Y ${formatUnitReadout (y)}`}</p>
    </div>
  );
}

function MorphPad ()
{
  const fieldRef = useRef<HTMLDivElement> (null);
  const canvasRef = useRef<HTMLCanvasElement> (null);
  const dragPointerRef = useRef<number | null> (null);

  useEffect (() =>
  {
    const canvas = canvasRef.current;
    const ctx = canvas?.getContext ('2d');
    if (! canvas || ! ctx)
      return;

    const dpr = Math.min (2, Math.max (1, window.devicePixelRatio || 1));
    canvas.width = Math.round (516 * dpr);
    canvas.height = Math.round (276 * dpr);
    ctx.setTransform (dpr, 0, 0, dpr, 0, 0);

    const puckImage = new Image();
    puckImage.src = morphPuck;
    let puckReady = false;
    puckImage.onload = () => { puckReady = true; };

    let animationFrame = 0;
    const startedAt = performance.now();

    const drawFrame = (timestamp: number) =>
    {
      animationFrame = window.requestAnimationFrame (drawFrame);

      const elapsed = Math.max (0, (timestamp - startedAt) * 0.001);
      const telemetry = getHaloTelemetry();
      const xValue = clamp01 (sliders.morphX.getNormalisedValue());
      const yValue = clamp01 (sliders.morphY.getNormalisedValue());
      const rms = Math.max (0, Math.max (telemetry.outputRmsL, telemetry.outputRmsR));
      const voiceEnergy = clamp01 (telemetry.activeVoices / 8);

      const puckX = 18 + xValue * 480;
      const puckY = 22 + (1 - yValue) * 232;

      ctx.clearRect (0, 0, 516, 276);

      if (WAVE_PATHS.length > 0)
      {
        const gradient = ctx.createLinearGradient (18, 0, 498, 0);
        gradient.addColorStop (0, 'rgba(91, 164, 207, 0.16)');
        gradient.addColorStop (0.57, 'rgba(91, 164, 207, 0.85)');
        gradient.addColorStop (1, 'rgba(232, 168, 76, 0.65)');

        ctx.strokeStyle = gradient;
        ctx.lineWidth = 0.75;
        ctx.lineJoin = 'round';
        ctx.lineCap = 'round';

        const stretch = 0.6 + yValue * 0.58;
        const ripple = (2.5 + xValue * 9 + clamp01 (rms * 2.2) * 6) * 0.62;
        const speed = 0.55 + voiceEnergy * 0.35;
        const slowSpeed = 0.35 + voiceEnergy * 0.2;

        for (let pathIndex = 0; pathIndex < WAVE_PATHS.length; ++pathIndex)
        {
          const wave = WAVE_PATHS[pathIndex]!;
          ctx.globalAlpha = pathIndex === 6 ? 0.95 : 0.58;
          ctx.beginPath();

          for (let pointIndex = 0; pointIndex < wave.points.length; ++pointIndex)
          {
            const point = wave.points[pointIndex]!;
            const baseX = point[0];
            const baseY = point[1];
            const nx = clamp01 ((baseX - 18) / 480);
            const envelope = Math.sin (Math.PI * nx);
            const wobble =
              Math.sin (nx * Math.PI * (2.2 + xValue * 2.0) + elapsed * speed * Math.PI + pathIndex * 0.28 + yValue * 1.3)
              + 0.55 * Math.sin (nx * Math.PI * 5.3 - elapsed * slowSpeed * Math.PI + pathIndex * 0.17 + yValue * 2.0);
            let y = 138 + (baseY - 138) * stretch + wobble * ripple * envelope;
            y = Math.max (24, Math.min (252, y));

            if (pointIndex === 0)
              ctx.moveTo (baseX, y);
            else
              ctx.lineTo (baseX, y);
          }

          ctx.stroke();
        }
        ctx.globalAlpha = 1;
      }

      // Dynamic dashed crosshair tied to the puck position.
      ctx.save();
      ctx.lineWidth = 1;
      ctx.setLineDash ([4, 4]);
      ctx.strokeStyle = 'rgba(189, 138, 70, 0.9)';
      ctx.beginPath();
      ctx.moveTo (18, puckY);
      ctx.lineTo (498, puckY);
      ctx.stroke();

      ctx.strokeStyle = 'rgba(115, 177, 213, 0.9)';
      ctx.beginPath();
      ctx.moveTo (puckX, 22);
      ctx.lineTo (puckX, 254);
      ctx.stroke();
      ctx.restore();

      // Amber puck glow pulses with live RMS + voice count.
      const pulse = 0.55 + 0.28 * Math.sin (elapsed * (1.7 + voiceEnergy * 1.3))
        + clamp01 (rms * 2.2) * 0.22;
      const glow = ctx.createRadialGradient (puckX, puckY, 4, puckX, puckY, 44);
      glow.addColorStop (0, 'rgba(232, 168, 76, 0.45)');
      glow.addColorStop (0.48, 'rgba(232, 168, 76, 0.16)');
      glow.addColorStop (1, 'rgba(232, 168, 76, 0)');
      ctx.globalAlpha = Math.max (0.25, Math.min (1, pulse));
      ctx.fillStyle = glow;
      ctx.beginPath();
      ctx.arc (puckX, puckY, 44, 0, Math.PI * 2);
      ctx.fill();
      ctx.globalAlpha = 1;

      if (puckReady && puckImage.naturalWidth > 0)
      {
        ctx.drawImage (puckImage, puckX - 27, puckY - 27, 54, 54);
      }
      else
      {
        ctx.fillStyle = '#0b1118';
        ctx.strokeStyle = '#E8A84C';
        ctx.lineWidth = 1.2;
        ctx.beginPath();
        ctx.arc (puckX, puckY, 12, 0, Math.PI * 2);
        ctx.fill();
        ctx.stroke();
      }
    };

    animationFrame = window.requestAnimationFrame (drawFrame);
    return () => window.cancelAnimationFrame (animationFrame);
  }, []);

  const updateFromPointer = (event: ReactPointerEvent<HTMLDivElement>) =>
  {
    const field = fieldRef.current;
    if (! field)
      return;
    const rect = field.getBoundingClientRect();
    const localX = event.clientX - rect.left;
    const localY = event.clientY - rect.top;
    const xValue = clamp01 ((localX - 18) / 480);
    const yValue = clamp01 (1 - (localY - 22) / 232);
    sliders.morphX.setNormalisedValue (xValue);
    sliders.morphY.setNormalisedValue (yValue);
  };

  const onPointerDown = (event: ReactPointerEvent<HTMLDivElement>) =>
  {
    if (event.button !== 0)
      return;
    event.preventDefault();
    event.currentTarget.setPointerCapture (event.pointerId);
    dragPointerRef.current = event.pointerId;
    sliders.morphX.sliderDragStarted();
    sliders.morphY.sliderDragStarted();
    updateFromPointer (event);
  };

  const onPointerMove = (event: ReactPointerEvent<HTMLDivElement>) =>
  {
    if (dragPointerRef.current !== event.pointerId)
      return;
    updateFromPointer (event);
  };

  const endDrag = (event: ReactPointerEvent<HTMLDivElement>) =>
  {
    if (dragPointerRef.current !== event.pointerId)
      return;
    dragPointerRef.current = null;
    if (event.currentTarget.hasPointerCapture (event.pointerId))
      event.currentTarget.releasePointerCapture (event.pointerId);
    sliders.morphX.sliderDragEnded();
    sliders.morphY.sliderDragEnded();
  };

  return (
    <section className="panel xy-panel">
      <img className="xy-fastener" src={slottedFastener} alt="" draggable={false} />
      <p className="xy-number">01</p>
      <h2 className="xy-title">XY MORPH PAD</h2>
      <p className="xy-status">STAGE / LIVE FIELD</p>

      <div
        ref={fieldRef}
        className="xy-field"
        role="application"
        aria-label="XY morph pad"
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={endDrag}
        onPointerCancel={endDrag}
        onLostPointerCapture={endDrag}
      >
        <img className="xy-grid-image" src={gridBlank} alt="" draggable={false} />
        <canvas ref={canvasRef} className="xy-canvas" width={516} height={276} style={{ width: 516, height: 276 }} />
        <p className="xy-field-label" style={{ left: 19, top: 4 }}>+1</p>
        <p className="xy-field-label" style={{ left: 488, top: 4 }}>Y</p>
        <p className="xy-field-label" style={{ left: 19, top: 257 }}>−1</p>
        <p className="xy-field-label" style={{ left: 485, top: 257 }}>+1</p>
        <MorphReadout />
      </div>

      <p className="xy-footer-x">X // HARMONIC TIMBRE</p>
      <p className="xy-footer-y">Y // SPATIAL DEPTH</p>
    </section>
  );
}

//==============================================================================
// Preset Browser
//==============================================================================
function PresetBrowser ()
{
  const activePreset = useHaloTelemetrySelector (telemetry => telemetry.activePreset);
  const initMode = useHaloTelemetrySelector (telemetry => telemetry.initMode);
  const presets = useHaloTelemetrySelector (telemetry => telemetry.presets);
  const accentArgb = useHaloTelemetrySelector (telemetry => telemetry.accentArgb);

  const listRef = useRef<HTMLDivElement> (null);
  const [scrollTop, setScrollTop] = useState (0);

  const safeIndex = Math.max (0, Math.min (presets.length - 1, activePreset));
  const selected: PresetEntry | undefined = presets[safeIndex];
  const selectedName = selected ? shortPresetName (selected.name) : 'Crystal Kallos';
  const title = initMode ? 'Raw Saw' : toTitleCase (selectedName);
  const [titleLine1, titleLine2] = splitTitle (title);
  const kicker = initMode ? 'INIT PATCH' : `PATCH ${pad2 (safeIndex + 1)} / ${presets.length}`;
  const subtitle = initMode
    ? 'ENGINE DEFAULT'
    : (selected?.subtitle || 'KALLOS SIGNATURE PATCH').toUpperCase();
  const code = initMode ? 'INIT' : `${pad2 (safeIndex + 1)}-A`;
  const accentColour = initMode ? '#e8a84c' : argbToCss (accentArgb || selected?.accentArgb || 0xffe8a84c);

  const updateScroll = () =>
  {
    const list = listRef.current;
    if (list)
      setScrollTop (list.scrollTop);
  };

  useLayoutEffect (() =>
  {
    const list = listRef.current;
    if (! list)
      return;
    if (! initMode)
    {
      const rowTop = activePreset * 29;
      if (rowTop < list.scrollTop)
        list.scrollTop = rowTop;
      else if (rowTop + 29 > list.scrollTop + 145)
        list.scrollTop = rowTop + 29 - 145;
    }
    setScrollTop (list.scrollTop);
  }, [activePreset, initMode, presets]);

  useEffect (() =>
  {
    const list = listRef.current;
    if (list)
      setScrollTop (list.scrollTop);
  }, [presets.length]);

  const maxScroll = Math.max (1, presets.length * 29 - 145);
  const thumbTop = 184 + clamp01 (scrollTop / maxScroll) * 110;

  return (
    <section className="panel preset-panel">
      <div className="artwork-card">
        <img className="artwork-plot" src={phasePlot} alt="" draggable={false} />
        <p className="artwork-kicker">{kicker}</p>
        <p className="artwork-title-line line-1">{titleLine1}</p>
        {titleLine2 && <p className="artwork-title-line line-2">{titleLine2}</p>}
        <p className="artwork-subtitle">{subtitle}</p>
        <span className="artwork-accent" style={{ background: accentColour }} />
        <p className="artwork-code">{code}</p>
      </div>

      <p className="preset-section-number">02</p>
      <h2 className="preset-section-title">PRESET LIBRARY</h2>
      <p className="preset-count">{presets.length} PATCHES</p>

      <div ref={listRef} className="preset-list" onScroll={updateScroll}>
        {presets.map ((preset, index) =>
        {
          const active = ! initMode && index === activePreset;
          const category = (preset.category || 'FACTORY').toUpperCase();
          const pillClass = category === 'PRO' ? 'pro' : (category === 'USER' ? 'user' : 'factory');
          const pillLabel = category === 'PRO' ? 'PRO' : (category === 'USER' ? 'USER' : 'FACTORY');
          return (
            <button
              key={`${index}-${preset.name}`}
              type="button"
              className={`preset-row ${active ? 'selected' : (index % 2 === 1 ? 'odd' : 'even')}`}
              onClick={() => selectPreset (index)}
            >
              {active && <span className="preset-row-marker" />}
              <span className="preset-row-divider" />
              <span className="preset-row-num">{pad2 (index + 1)}</span>
              <span className="preset-row-name">{toTitleCase (shortPresetName (preset.name))}</span>
              <span className={`preset-pill ${pillClass}`}>{pillLabel}</span>
            </button>
          );
        })}
      </div>

      <span className="preset-scroll-track" />
      <span className="preset-scroll-thumb" style={{ top: `${thumbTop}px` }} />

      <p className="preset-footer-left">BANK A  /  MIXED COLLECTION</p>
      <p className="preset-footer-right">{`SCROLL / ${presets.length}`}</p>
    </section>
  );
}

//==============================================================================
// Machined macro encoders
//==============================================================================
interface Point
{
  x: number;
  y: number;
}

function polarPoint (cx: number, cy: number, radius: number, angleDegrees: number): Point
{
  const radians = angleDegrees * Math.PI / 180;
  return { x: cx + radius * Math.cos (radians), y: cy + radius * Math.sin (radians) };
}

function describeArc (cx: number, cy: number, radius: number, startAngle: number, endAngle: number): string
{
  const sweep = endAngle - startAngle;
  if (sweep <= 0.01)
    return '';
  const start = polarPoint (cx, cy, radius, startAngle);
  const end = polarPoint (cx, cy, radius, endAngle);
  const largeArc = sweep > 180 ? 1 : 0;
  return `M ${start.x.toFixed (3)} ${start.y.toFixed (3)} A ${radius} ${radius} 0 ${largeArc} 1 ${end.x.toFixed (3)} ${end.y.toFixed (3)}`;
}

interface MacroDefinition
{
  key: string;
  label: string;
  state: typeof sliders.drone;
  resetNorm: number;
}

const MACROS: MacroDefinition[] = [
  { key: 'DRONE', label: 'DRONE', state: sliders.drone, resetNorm: 0.72 },
  { key: 'TIMBRE', label: 'TIMBRE', state: sliders.timbre, resetNorm: (0.35 + 1) / 2 },
  { key: 'SHIMMER', label: 'SHIMMER', state: sliders.shimmer, resetNorm: 0.62 },
  { key: 'SPACE', label: 'SPACE', state: sliders.space, resetNorm: 0.58 },
  { key: 'SIZE', label: 'SIZE', state: sliders.size, resetNorm: 0.86 },
  { key: 'CHORUS', label: 'CHORUS', state: sliders.chorus, resetNorm: 0.42 },
  { key: 'DAMP', label: 'DAMP', state: sliders.damp, resetNorm: 0.32 },
  { key: 'AIR', label: 'AIR', state: sliders.air, resetNorm: 0.14 },
];

function MacroEncoder ({ definition, index }: { definition: MacroDefinition; index: number })
{
  const { state, label, resetNorm, key } = definition;
  const normalised = useBridgeValue (state);
  const dragRef = useRef<{ startY: number; startValue: number } | null> (null);
  const value = clamp01 (normalised);

  const setValue = (next: number) => state.setNormalisedValue (clamp01 (next));
  const endDrag = () =>
  {
    if (! dragRef.current)
      return;
    dragRef.current = null;
    state.sliderDragEnded();
  };

  const onPointerDown = (event: ReactPointerEvent<HTMLDivElement>) =>
  {
    if (event.button !== 0)
      return;
    event.preventDefault();
    event.currentTarget.setPointerCapture (event.pointerId);
    dragRef.current = { startY: event.clientY, startValue: state.getNormalisedValue() };
    state.sliderDragStarted();
  };

  const onPointerMove = (event: ReactPointerEvent<HTMLDivElement>) =>
  {
    if (! dragRef.current)
      return;
    const delta = (dragRef.current.startY - event.clientY) / 180;
    setValue (dragRef.current.startValue + delta * (event.shiftKey ? 0.25 : 1));
  };

  const onWheel = (event: ReactWheelEvent<HTMLDivElement>) =>
  {
    event.preventDefault();
    const direction = event.deltaY < 0 ? 1 : -1;
    setValue (state.getNormalisedValue() + direction * (event.shiftKey ? 0.004 : 0.02));
  };

  const onKeyDown = (event: ReactKeyboardEvent<HTMLDivElement>) =>
  {
    const step = event.shiftKey ? 0.004 : 0.02;
    if (event.key === 'ArrowUp' || event.key === 'ArrowRight')
      setValue (state.getNormalisedValue() + step);
    else if (event.key === 'ArrowDown' || event.key === 'ArrowLeft')
      setValue (state.getNormalisedValue() - step);
    else if (event.key === 'Home')
      setValue (0);
    else if (event.key === 'End')
      setValue (1);
    else
      return;
    event.preventDefault();
  };

  const endAngle = 135 + 270 * value;
  const arcPath = describeArc (35, 35, 27.7, 135, endAngle);
  const pointerOuter = polarPoint (35, 35, 19.3, endAngle);
  const pointerInner = polarPoint (35, 35, 13.8, endAngle);
  const gradientStart = polarPoint (35, 35, 27.7, 135);
  const gradientEnd = value > 0.02 ? polarPoint (35, 35, 27.7, endAngle) : polarPoint (35, 35, 27.7, 160);
  const gradientId = `macro-arc-gradient-${key}`;

  const ticks: ReactElement[] = [];
  if (value > 0.005)
  {
    for (let tick = 0; tick < 25; ++tick)
    {
      const tickAngle = 135 + tick * 11.25;
      if (tickAngle > endAngle + 0.05)
        break;
      const major = tick % 4 === 0;
      const inner = polarPoint (35, 35, major ? 30.8 : 32, tickAngle);
      const outer = polarPoint (35, 35, 33.5, tickAngle);
      ticks.push (
        <line
          key={tick}
          x1={inner.x}
          y1={inner.y}
          x2={outer.x}
          y2={outer.y}
          stroke="#A87843"
          strokeWidth={major ? 0.95 : 0.58}
        />,
      );
    }
  }

  return (
    <div className="macro-cell" style={{ left: `${index * 116}px` }}>
      {index > 0 && <span className="macro-divider" />}
      <p className="macro-label">{label}</p>
      <div
        className="macro-knob"
        role="slider"
        tabIndex={0}
        aria-label={label}
        aria-valuemin={0}
        aria-valuemax={100}
        aria-valuenow={Math.round (value * 100)}
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={endDrag}
        onPointerCancel={endDrag}
        onLostPointerCapture={endDrag}
        onWheel={onWheel}
        onKeyDown={onKeyDown}
        onDoubleClick={() => setValue (resetNorm)}
      >
        <img className="macro-blank" src={machinedEncoderBlank} alt="" draggable={false} />
        <svg className="macro-overlay" viewBox="0 0 70 70" aria-hidden="true">
          <defs>
            <linearGradient
              id={gradientId}
              x1={gradientStart.x}
              y1={gradientStart.y}
              x2={gradientEnd.x}
              y2={gradientEnd.y}
              gradientUnits="userSpaceOnUse"
            >
              <stop stopColor="#A4612E" />
              <stop offset="0.57" stopColor="#E8A84C" />
              <stop offset="1" stopColor="#FFD898" />
            </linearGradient>
          </defs>
          {ticks}
          {arcPath && (
            <path d={arcPath} fill="none" stroke="#E8A84C" opacity={0.16} strokeWidth={5} strokeLinecap="round" />
          )}
          {arcPath && (
            <path d={arcPath} fill="none" stroke={`url(#${gradientId})`} strokeWidth={2.25} strokeLinecap="round" />
          )}
          <line
            x1={pointerInner.x}
            y1={pointerInner.y}
            x2={pointerOuter.x}
            y2={pointerOuter.y}
            stroke="#FFE0A9"
            strokeWidth={2.35}
            strokeLinecap="round"
          />
        </svg>
      </div>
      <div className="macro-recess">
        <span className="macro-readout">{Math.round (value * 100)}%</span>
      </div>
    </div>
  );
}

function MacroStrip ()
{
  return (
    <section className="macro-strip" aria-label="Macro controls">
      {MACROS.map ((definition, index) => (
        <MacroEncoder key={definition.key} definition={definition} index={index} />
      ))}
    </section>
  );
}

//==============================================================================
// Performance dock
//==============================================================================
function KeyButtons ()
{
  const keyIndex = useBridgeValue (droneKeyState);
  const activeKey = Math.max (0, Math.min (DRONE_KEYS.length - 1, keyIndex));
  return (
    <>
      <p className="dock-label" style={{ left: 11 }}>MUSICAL KEY</p>
      {DRONE_KEYS.map ((key, index) => (
        <button
          key={key}
          type="button"
          className={`dock-key${index === activeKey ? ' active' : ''}`}
          style={{ left: `${11 + index * 24}px` }}
          onClick={() => droneKeyState.setChoiceIndex (index)}
        >
          {key}
        </button>
      ))}
    </>
  );
}

function OctaveButtons ()
{
  const normalised = useBridgeValue (sliders.droneOctave);
  const activeIndex = Math.max (0, Math.min (2, Math.round (normalised * 2)));
  const labels = ['I', 'II', 'III'];
  return (
    <>
      <p className="dock-label" style={{ left: 317 }}>OCTAVE</p>
      {labels.map ((label, index) => (
        <button
          key={label}
          type="button"
          className={`dock-octave${index === activeIndex ? ' active' : ''}`}
          style={{ left: `${317 + index * 29}px` }}
          onClick={() => sliders.droneOctave.setNormalisedValue (index / 2)}
        >
          {label}
        </button>
      ))}
    </>
  );
}

function ModeButtons ()
{
  const modeIndex = useBridgeValue (arpModeState);
  const arpActive = modeIndex !== 0;
  const choices = arpModeState.getChoices();
  const currentMode = (choices.length > 0 ? choices[modeIndex] : ARP_MODES[modeIndex]) ?? 'OFF';
  return (
    <>
      <p className="dock-label" style={{ left: 426 }}>MODE</p>
      <button
        type="button"
        className={`dock-mode${arpActive ? ' active' : ''}`}
        style={{ left: 426, width: 42 }}
        title={`ARP MODE: ${currentMode}`}
        onClick={() =>
        {
          if (modeIndex === 0)
            arpModeState.setChoiceIndex (1);
          else
            arpModeState.setChoiceIndex (modeIndex >= 5 ? 1 : modeIndex + 1);
        }}
      >
        ARP
      </button>
      <button
        type="button"
        className={`dock-mode${! arpActive ? ' active' : ''}`}
        style={{ left: 472, width: 58 }}
        title="CHORD STRUM"
        onClick={() => arpModeState.setChoiceIndex (0)}
      >
        CHORD
      </button>
    </>
  );
}

function adjustStrumMs (deltaMs: number)
{
  const state = sliders.arpStrum;
  const props = state.getProperties();
  const span = props.end - props.start;
  const current = state.getScaledValue();
  const next = Math.max (props.start, Math.min (props.end, Math.round (current + deltaMs)));
  if (span > 0)
    state.setNormalisedValue ((next - props.start) / span);
}

function resetStrumMs ()
{
  const state = sliders.arpStrum;
  const props = state.getProperties();
  const span = props.end - props.start;
  if (span > 0)
    state.setNormalisedValue ((18 - props.start) / span);
}

function StrumWheelHandler (event: ReactWheelEvent<HTMLElement>)
{
  if (! event.shiftKey)
    return;
  event.preventDefault();
  adjustStrumMs (event.deltaY < 0 ? 5 : -5);
}

function RateBox ()
{
  const index = useBridgeValue (arpRateState);
  const strumMs = useBridgeValue (sliders.arpStrum);
  const choices = arpRateState.getChoices();
  const options = choices.length > 0 ? choices : ARP_RATES;
  const count = Math.max (1, options.length);
  const clampedIndex = Math.max (0, Math.min (count - 1, index));
  const label = options[clampedIndex] ?? '1/8';
  const strumDisplay = Math.round (sliders.arpStrum.getScaledValue());
  void strumMs;

  return (
    <>
      <p className="dock-label" style={{ left: 553 }}>RATE</p>
      <button
        type="button"
        className="dock-select"
        style={{ left: 553, width: 58 }}
        title={`ARP RATE: ${label} · STRUM ${strumDisplay} ms (Shift+Wheel / Double-click reset)`}
        onClick={() => arpRateState.setChoiceIndex ((clampedIndex + 1) % count)}
        onContextMenu={event =>
        {
          event.preventDefault();
          arpRateState.setChoiceIndex ((clampedIndex - 1 + count) % count);
        }}
        onWheel={StrumWheelHandler}
        onDoubleClick={resetStrumMs}
      >
        {label}
      </button>
      <img className="dock-select-caret" src={caretIcon} alt="" style={{ left: 597, top: 29 }} draggable={false} />
    </>
  );
}

function VoicingBox ()
{
  const index = useBridgeValue (arpVoicingState);
  const strumMs = useBridgeValue (sliders.arpStrum);
  const choices = arpVoicingState.getChoices();
  const options = choices.length > 0 ? choices : ARP_VOICINGS;
  const count = Math.max (1, options.length);
  const clampedIndex = Math.max (0, Math.min (count - 1, index));
  const rawLabel = options[clampedIndex] ?? 'OCTAVES';
  const label = shortVoicing (rawLabel);
  const strumDisplay = Math.round (sliders.arpStrum.getScaledValue());
  void strumMs;

  return (
    <>
      <p className="dock-label" style={{ left: 635 }}>VOICING</p>
      <button
        type="button"
        className="dock-select"
        style={{ left: 635, width: 71 }}
        title={`ARP VOICING: ${rawLabel} · STRUM ${strumDisplay} ms (Shift+Wheel / Double-click reset)`}
        onClick={() => arpVoicingState.setChoiceIndex ((clampedIndex + 1) % count)}
        onContextMenu={event =>
        {
          event.preventDefault();
          arpVoicingState.setChoiceIndex ((clampedIndex - 1 + count) % count);
        }}
        onWheel={StrumWheelHandler}
        onDoubleClick={resetStrumMs}
      >
        {label}
      </button>
      <img className="dock-select-caret" src={caretIcon} alt="" style={{ left: 693, top: 29 }} draggable={false} />
    </>
  );
}

function PerformanceSwitch ({ kind }: { kind: 'drone' | 'swell' })
{
  const state = kind === 'drone' ? droneActiveState : swellActiveState;
  const active = useBridgeValue (state);
  const label = kind === 'drone' ? 'DRONE' : 'SWELL';
  const left = kind === 'drone' ? 730 : 823;
  return (
    <>
      <button
        type="button"
        className={`dock-switch ${kind}${active ? ' active' : ''}`}
        style={{ left }}
        aria-pressed={active}
        onClick={() => state.setValue (! active)}
      >
        <span className="dock-switch-halo" />
        <span className="dock-switch-led" />
        <span className="dock-switch-text">{label}</span>
      </button>
    </>
  );
}

function PerformanceDock ()
{
  return (
    <section className="dock" aria-label="Performance controls">
      <KeyButtons />

      <span className="dock-separator" style={{ left: 305 }} />
      <OctaveButtons />

      <span className="dock-separator" style={{ left: 414 }} />
      <ModeButtons />

      <span className="dock-separator" style={{ left: 541 }} />
      <RateBox />

      <span className="dock-separator" style={{ left: 623 }} />
      <VoicingBox />

      <span className="dock-separator" style={{ left: 718 }} />
      <p className="dock-label" style={{ left: 730 }}>PERFORMANCE</p>
      <PerformanceSwitch kind="drone" />
      <PerformanceSwitch kind="swell" />
    </section>
  );
}

//==============================================================================
// App
//==============================================================================
function App ()
{
  return (
    <main className="app">
      <Header />
      <MorphPad />
      <PresetBrowser />
      <MacroStrip />
      <PerformanceDock />
    </main>
  );
}

const rootElement = document.getElementById ('root');
if (rootElement)
  createRoot (rootElement).render (<App />);
