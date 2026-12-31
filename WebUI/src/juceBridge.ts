import { useSyncExternalStore } from 'react';
import { STAGE_CHOICES } from './parameters';

// JUCE 9 WebView bridge. This speaks the exact wire protocol used by
// @juce-framework/webview (getSliderState / getComboBoxState / getToggleState /
// getNativeFunction) so the native relays and `withNativeFunction` handlers work
// without any additional runtime dependency. When opened in a plain browser via
// Vite, a deterministic mock backend keeps the whole interface interactive.

type EventFn = (payload: any) => void;
type ListenerHandle = unknown;

interface JuceBackendApi
{
  addEventListener: (eventId: string, fn: EventFn) => ListenerHandle;
  removeEventListener: (handle: ListenerHandle) => void;
  emitEvent: (eventId: string, payload: unknown) => void;
}

interface JuceGlobalApi
{
  backend: JuceBackendApi;
  initialisationData?: Record<string, unknown[]>;
  platform?: string[];
}

declare global
{
  interface Window
  {
    __JUCE__?: JuceGlobalApi;
  }
}

class MockBackend implements JuceBackendApi
{
  private listeners = new Map<string, Map<number, EventFn>>();
  private nextId = 1;

  addEventListener (eventId: string, fn: EventFn): ListenerHandle
  {
    let list = this.listeners.get (eventId);
    if (! list)
    {
      list = new Map();
      this.listeners.set (eventId, list);
    }
    const id = this.nextId++;
    list.set (id, fn);
    return { eventId, id };
  }

  removeEventListener (handle: ListenerHandle): void
  {
    if (! handle || typeof handle !== 'object')
      return;
    const h = handle as { eventId?: string; id?: number };
    if (typeof h.eventId !== 'string' || typeof h.id !== 'number')
      return;
    this.listeners.get (h.eventId)?.delete (h.id);
  }

  emitEvent (eventId: string, payload: unknown): void
  {
    this.listeners.get (eventId)?.forEach (fn => fn (payload));
  }
}

const mockBackend = new MockBackend();

function backend(): JuceBackendApi
{
  return window.__JUCE__?.backend ?? mockBackend;
}

function hasJuceBackend(): boolean
{
  return typeof window !== 'undefined'
    && window.__JUCE__ !== undefined
    && window.__JUCE__.backend !== undefined;
}

export function isJuceBackendActive(): boolean
{
  return hasJuceBackend();
}

function initList (name: string): string[]
{
  const raw = window.__JUCE__?.initialisationData?.[name];
  return Array.isArray (raw) ? raw.map (String) : [];
}

function hasNativeFunction (name: string): boolean
{
  if (! hasJuceBackend())
    return false;
  const functions = window.__JUCE__?.initialisationData?.__juce__functions;
  return Array.isArray (functions) && functions.includes (name);
}

const clamp01 = (value: number) => Math.max (0, Math.min (1, value));

abstract class BridgeState
{
  private listeners = new Set<() => void>();

  subscribe = (fn: () => void): (() => void) =>
  {
    this.listeners.add (fn);
    return () => this.listeners.delete (fn);
  };

  protected notify(): void
  {
    this.listeners.forEach (fn => fn());
  }
}

//==============================================================================
// Slider state (WebSliderRelay)
//==============================================================================
export interface SliderProperties
{
  start: number;
  end: number;
  skew: number;
  name: string;
  label: string;
  numSteps: number;
  interval: number;
  parameterIndex: number;
}

const defaultSliderProperties: SliderProperties = {
  start: 0,
  end: 1,
  skew: 1,
  name: '',
  label: '',
  numSteps: 100,
  interval: 0,
  parameterIndex: -1,
};

export class JuceSliderState extends BridgeState
{
  private handle: ListenerHandle;
  private props: SliderProperties;
  private scaledValue: number;

  constructor (public readonly name: string,
               initial?: Partial<SliderProperties>,
               mockNormalised?: number)
  {
    super();
    this.props = { ...defaultSliderProperties, ...initial };
    this.scaledValue = this.props.start;
    if (mockNormalised !== undefined)
      this.scaledValue = this.snapToLegalValue (
        this.normalisedToScaledValue (clamp01 (mockNormalised)));

    this.handle = backend().addEventListener (
      `__juce__slider${this.name}`,
      event => this.handleEvent (event));

    backend().emitEvent (`__juce__slider${this.name}`,
                         { eventType: 'requestInitialUpdate' });
  }

  dispose(): void
  {
    backend().removeEventListener (this.handle);
  }

  getSnapshot = (): number => this.getNormalisedValue();

  getProperties(): SliderProperties
  {
    return this.props;
  }

  getScaledValue(): number
  {
    return this.scaledValue;
  }

  getNormalisedValue(): number
  {
    const span = this.props.end - this.props.start;
    if (span === 0)
      return 0;
    const ratio = clamp01 ((this.scaledValue - this.props.start) / span);
    return Math.pow (ratio, this.props.skew);
  }

  normalisedToScaledValue (normalisedValue: number): number
  {
    const span = this.props.end - this.props.start;
    const skew = this.props.skew === 0 ? 1 : this.props.skew;
    return Math.pow (normalisedValue, 1 / skew) * span + this.props.start;
  }

  setNormalisedValue (normalised: number): void
  {
    this.scaledValue = this.snapToLegalValue (
      this.normalisedToScaledValue (clamp01 (normalised)));

    backend().emitEvent (`__juce__slider${this.name}`, {
      eventType: 'valueChanged',
      value: this.scaledValue,
    });
    this.notify();
  }

  sliderDragStarted(): void
  {
    backend().emitEvent (`__juce__slider${this.name}`,
                         { eventType: 'sliderDragStarted' });
  }

  sliderDragEnded(): void
  {
    backend().emitEvent (`__juce__slider${this.name}`,
                         { eventType: 'sliderDragEnded' });
  }

  private snapToLegalValue (value: number): number
  {
    const interval = this.props.interval;
    if (interval <= 0)
      return value;
    const snapped = this.props.start
      + interval * Math.floor ((value - this.props.start) / interval + 0.5);
    return Math.max (this.props.start, Math.min (this.props.end, snapped));
  }

  private handleEvent (event: any): void
  {
    if (! event || typeof event !== 'object')
      return;

    if (event.eventType === 'valueChanged' && typeof event.value === 'number')
    {
      this.scaledValue = event.value;
      this.notify();
      return;
    }

    if (event.eventType === 'propertiesChanged')
    {
      const { eventType: _eventType, ...rest } = event;
      this.props = { ...defaultSliderProperties, ...rest };
      this.notify();
    }
  }
}

//==============================================================================
// Toggle state (WebToggleButtonRelay)
//==============================================================================
export interface ToggleProperties
{
  name: string;
  parameterIndex: number;
}

const defaultToggleProperties: ToggleProperties = { name: '', parameterIndex: -1 };

export class JuceToggleState extends BridgeState
{
  private handle: ListenerHandle;
  private props: ToggleProperties;
  private value = false;

  constructor (public readonly name: string,
               initial?: Partial<ToggleProperties>,
               mockValue?: boolean)
  {
    super();
    this.props = { ...defaultToggleProperties, ...initial };
    if (mockValue !== undefined)
      this.value = mockValue;

    this.handle = backend().addEventListener (
      `__juce__toggle${this.name}`,
      event => this.handleEvent (event));

    backend().emitEvent (`__juce__toggle${this.name}`,
                         { eventType: 'requestInitialUpdate' });
  }

  dispose(): void
  {
    backend().removeEventListener (this.handle);
  }

  getSnapshot = (): boolean => this.value;

  getValue(): boolean
  {
    return this.value;
  }

  setValue (newValue: boolean): void
  {
    this.value = newValue;
    backend().emitEvent (`__juce__toggle${this.name}`, {
      eventType: 'valueChanged',
      value: newValue,
    });
    this.notify();
  }

  private handleEvent (event: any): void
  {
    if (! event || typeof event !== 'object')
      return;

    if (event.eventType === 'valueChanged' && typeof event.value === 'boolean')
    {
      this.value = event.value;
      this.notify();
      return;
    }

    if (event.eventType === 'propertiesChanged')
    {
      const { eventType: _eventType, ...rest } = event;
      this.props = { ...defaultToggleProperties, ...rest };
      this.notify();
    }
  }
}

//==============================================================================
// ComboBox state (WebComboBoxRelay)
//==============================================================================
export interface ComboBoxProperties
{
  name: string;
  parameterIndex: number;
  choices: string[];
}

const defaultComboProperties: ComboBoxProperties = {
  name: '',
  parameterIndex: -1,
  choices: [],
};

export class JuceComboBoxState extends BridgeState
{
  private handle: ListenerHandle;
  private props: ComboBoxProperties;
  private value = 0;

  constructor (public readonly name: string,
               initial?: Partial<ComboBoxProperties>,
               mockIndex?: number)
  {
    super();
    this.props = { ...defaultComboProperties, ...initial };
    if (mockIndex !== undefined)
    {
      const count = this.props.choices.length;
      this.value = count > 1 ? clamp01 (mockIndex / (count - 1)) : 0;
    }

    this.handle = backend().addEventListener (
      `__juce__comboBox${this.name}`,
      event => this.handleEvent (event));

    backend().emitEvent (`__juce__comboBox${this.name}`,
                         { eventType: 'requestInitialUpdate' });
  }

  dispose(): void
  {
    backend().removeEventListener (this.handle);
  }

  getSnapshot = (): number => this.getChoiceIndex();

  getChoices(): string[]
  {
    return this.props.choices;
  }

  getChoiceIndex(): number
  {
    const last = Math.max (0, this.props.choices.length - 1);
    return Math.round (clamp01 (this.value) * last);
  }

  getNormalisedValue(): number
  {
    return clamp01 (this.value);
  }

  setChoiceIndex (index: number): void
  {
    const count = this.props.choices.length;
    this.value = count > 1 ? clamp01 (index / (count - 1)) : 0;
    backend().emitEvent (`__juce__comboBox${this.name}`, {
      eventType: 'valueChanged',
      value: this.value,
    });
    this.notify();
  }

  private handleEvent (event: any): void
  {
    if (! event || typeof event !== 'object')
      return;

    if (event.eventType === 'valueChanged' && typeof event.value === 'number')
    {
      this.value = event.value;
      this.notify();
      return;
    }

    if (event.eventType === 'propertiesChanged')
    {
      const { eventType: _eventType, ...rest } = event;
      this.props = { ...defaultComboProperties, ...rest };
      this.notify();
    }
  }
}

//==============================================================================
// Telemetry + Preset library
//==============================================================================
export interface PresetEntry
{
  index: number;
  name: string;
  category: string;
  pack: string;
  subtitle: string;
  accentArgb: number;
}

export interface SetlistEntry
{
  index: number;
  songTitle: string;
  presetIndex: number;
  presetName: string;
  keyIndex: number;
  octaveIndex: number;
}

export interface MidiBindingEntry
{
  paramId: string;
  label: string;
  cc: number;
  learning: boolean;
}

export interface HaloTelemetry
{
  outputRmsL: number;
  outputRmsR: number;
  activeVoices: number;
  processBlockUs: number;
  dspCpuLoadPercent: number;
  deadlineOverrunCount: number;
  presets: PresetEntry[];
  activePreset: number;
  presetCount: number;
  accentArgb: number;
  initMode: boolean;
  setlist: SetlistEntry[];
  activeSetlistSlot: number;
  midiBindings: MidiBindingEntry[];
}

const NATIVE_PATCH_NAMES = [
  '01 // CRYSTAL KALLOS',
  '02 // CATHEDRAL CHOIR',
  '03 // SUPERSAW HORIZON',
  '04 // BOWED CELLO CLOUD',
  '05 // CELESTIAL HARP',
  '06 // VELVET SANCTUARY',
  '07 // TAPE NOCTURNE',
  '08 // SUBTERRANEAN DRONE',
  '09 // ANALOG SOLINA',
  '10 // DUSTED PIANO CLOUD',
  '11 // SOLARIS STRINGS',
  '12 // OBSIDIAN HORIZON',
  '13 // ANTHEM SWELL PAD',
  '14 // GOLDEN HOUR SHIMMER',
  '15 // SUB-OCTAVE MONOLITH',
  '16 // WARM TAPE HYMN',
  '17 // GLASS MARIMBA ARP',
  '18 // NORDIC FELT PIANO',
  '19 // CELESTIAL PULSE',
  '20 // CATHEDRAL BELLS',
  '21 // ABYSSAL HORIZON',
  '22 // SOLARIS DRIFT',
];

const NATIVE_CATEGORIES = [
  'FACTORY', 'FACTORY', 'FACTORY', 'FACTORY', 'FACTORY', 'FACTORY',
  'PRO', 'PRO', 'PRO', 'PRO', 'PRO', 'PRO',
  'FACTORY', 'PRO', 'FACTORY', 'FACTORY', 'PRO', 'FACTORY', 'PRO', 'FACTORY', 'PRO', 'PRO',
];

const NATIVE_PACKS = [
  'FACTORY', 'FACTORY', 'FACTORY', 'FACTORY', 'FACTORY', 'FACTORY',
  'PRO // NOCTURNE', 'PRO // NOCTURNE', 'PRO // NOCTURNE',
  'PRO // AETHER', 'PRO // AETHER', 'PRO // AETHER',
  'FACTORY', 'PRO // AETHER', 'FACTORY', 'FACTORY', 'PRO // AETHER', 'FACTORY',
  'PRO // NOCTURNE', 'FACTORY', 'PRO // NOCTURNE', 'PRO // AETHER',
];

const NATIVE_SUBTITLES = [
  'WARM GLASS PAD / FDN CLOUD',
  'VELVET CHOIR / CATHEDRAL TAIL',
  'WARM ANALOG ENSEMBLE / TAPE DRIFT',
  'BOWED CELLO / TAPE SATURATION',
  'FELT HARP / SHIMMER BLOOM',
  'DARK WARM PAD / FLAT TAPE',
  'NIGHT TAPE PAD / SATURATED WOBBLE',
  'DEEP BASS DRONE / SUB HARMONICS',
  'SOLINA ENSEMBLE / BBD CHORUS',
  'FELT PIANO / DUSTY SHIMMER CLOUD',
  'LUSH WARM STRINGS / SOLAR BLOOM',
  'DARK HORIZON / DEEP FDN TAIL',
  'WARM WORSHIP FOUNDATION / +12 +7 BLOOM',
  'LUMINOUS UPPER HARMONIC CLOUD',
  'DEEP CINEMATIC LOW-END BED',
  'DETUNED CHORUS PAD / SOFT HF DAMP',
  'PLUCKED GLASS / CASCADE ARP',
  'INTIMATE DAMPED FELT HYBRID',
  'DOTTED-EIGHTH SHIMMER PULSE',
  'CRYSTALLINE OVERTONE CHIME',
  'DARK BROODING SCORING DRONE',
  'WIDE STEREO XY SWEEP PAD',
];

const NATIVE_ACCENTS = [
  0xffe8a84c, 0xffebcb8b, 0xffc98a55, 0xffd69a7a, 0xff7fc8d9, 0xffc88b4a,
  0xffa98bd3, 0xff5ba4cf, 0xffd8c39a, 0xffc6a7a1, 0xfff0b95c, 0xff6e8db8,
  0xffe3a857, 0xfff5c66b, 0xff5e7fb5, 0xffd69a5a, 0xff8fd8c7, 0xffe8d2b0,
  0xff9aa8e8, 0xffa7d7ea, 0xff7b6fa8, 0xff6fc7c1,
];

export const DEFAULT_PRESETS: PresetEntry[] = NATIVE_PATCH_NAMES.map ((name, index) => ({
  index,
  name,
  category: NATIVE_CATEGORIES[index] ?? 'FACTORY',
  pack: NATIVE_PACKS[index] ?? 'FACTORY',
  subtitle: NATIVE_SUBTITLES[index] ?? 'KALLOS SIGNATURE PATCH',
  accentArgb: NATIVE_ACCENTS[index] ?? 0xffe8a84c,
}));

const DEFAULT_SETLIST_RAW: Array<Pick<SetlistEntry, 'songTitle' | 'presetIndex' | 'keyIndex' | 'octaveIndex'>> = [
  { songTitle: '01 // OPENING ATMOSPHERE', presetIndex: 0, keyIndex: 0, octaveIndex: 1 },
  { songTitle: '02 // ANTHEM BUILD',       presetIndex: 2, keyIndex: 7, octaveIndex: 0 },
  { songTitle: '03 // WORSHIP SWELL',      presetIndex: 1, keyIndex: 9, octaveIndex: 1 },
  { songTitle: '04 // ALTAR PRAYER',       presetIndex: 5, keyIndex: 5, octaveIndex: 0 },
];

export const DEFAULT_SETLIST: SetlistEntry[] = DEFAULT_SETLIST_RAW.map ((entry, index) => ({
  index,
  ...entry,
  presetName: DEFAULT_PRESETS[entry.presetIndex]?.name
    ?? `PATCH ${String (entry.presetIndex + 1).padStart (2, '0')}`,
}));

const MIDI_LEARNABLE_PARAMS = [
  { paramId: 'MASTER_VOL', label: 'Master Volume' },
  { paramId: 'DRONE_LEVEL', label: 'Drone Level' },
  { paramId: 'SHIMMER_AMT', label: 'Shimmer Octave' },
  { paramId: 'AMBIENCE_DECAY', label: 'Space Decay' },
  { paramId: 'AMBIENCE_MIX', label: 'Ambience Mix' },
  { paramId: 'SPACE_WARP', label: 'Cloud Warp' },
  { paramId: 'SPACE_MOD', label: 'Tank Mod' },
  { paramId: 'SPACE_DAMP', label: 'Air Damp' },
  { paramId: 'MORPH_X', label: 'Texture Morph X' },
  { paramId: 'MORPH_Y', label: 'Brightness Morph Y' },
  { paramId: 'AIR_NOISE', label: 'Organic Air' },
] as const;

export const DEFAULT_MIDI_BINDINGS: MidiBindingEntry[] = MIDI_LEARNABLE_PARAMS.map (entry => ({
  paramId: entry.paramId,
  label: entry.label,
  cc: -1,
  learning: false,
}));

let latestTelemetry: HaloTelemetry = {
  outputRmsL: 0.33,
  outputRmsR: 0.27,
  activeVoices: 6,
  processBlockUs: 0,
  dspCpuLoadPercent: 0,
  deadlineOverrunCount: 0,
  presets: DEFAULT_PRESETS,
  activePreset: 0,
  presetCount: DEFAULT_PRESETS.length,
  accentArgb: DEFAULT_PRESETS[0]!.accentArgb,
  initMode: false,
  setlist: DEFAULT_SETLIST,
  activeSetlistSlot: 0,
  midiBindings: DEFAULT_MIDI_BINDINGS,
};

let lastPresetsJson: string | undefined;
let lastSetlistJson: string | undefined;
let lastMidiJson: string | undefined;

const telemetryListeners = new Set<() => void>();

function notifyTelemetry(): void
{
  telemetryListeners.forEach (fn => fn());
}

function normalisePreset (raw: any, fallbackIndex: number): PresetEntry
{
  const index = typeof raw?.index === 'number' ? raw.index : fallbackIndex;
  const accent = typeof raw?.accentArgb === 'number'
    ? raw.accentArgb
    : (NATIVE_ACCENTS[index] ?? 0xffe8a84c);
  const name = typeof raw?.name === 'string' ? raw.name : `PATCH ${String (index + 1).padStart (2, '0')}`;
  const category = typeof raw?.category === 'string' ? raw.category : 'FACTORY';
  return {
    index,
    name,
    category,
    pack: typeof raw?.pack === 'string' ? raw.pack : category,
    subtitle: typeof raw?.subtitle === 'string' ? raw.subtitle : 'KALLOS SIGNATURE PATCH',
    accentArgb: accent,
  };
}

function parsePresets (raw: unknown): PresetEntry[]
{
  if (typeof raw === 'string')
  {
    try
    {
      const parsed = JSON.parse (raw);
      if (Array.isArray (parsed) && parsed.length > 0)
        return parsed.map (normalisePreset);
    }
    catch
    {
      return DEFAULT_PRESETS;
    }
  }
  if (Array.isArray (raw) && raw.length > 0)
    return raw.map (normalisePreset);
  return DEFAULT_PRESETS;
}

function normaliseSetlistEntry (raw: any, fallbackIndex: number, presets: PresetEntry[]): SetlistEntry
{
  const rawPresetIndex = typeof raw?.presetIndex === 'number' ? Math.round (raw.presetIndex) : 0;
  const presetIndex = presets.length > 0
    ? Math.max (0, Math.min (presets.length - 1, rawPresetIndex))
    : rawPresetIndex;
  const songTitle = typeof raw?.songTitle === 'string' && raw.songTitle.trim ().length > 0
    ? raw.songTitle
    : `SONG ${String (fallbackIndex + 1).padStart (2, '0')}`;
  const presetName = typeof raw?.presetName === 'string' && raw.presetName.length > 0
    ? raw.presetName
    : (presets[presetIndex]?.name ?? `PATCH ${String (presetIndex + 1).padStart (2, '0')}`);
  const keyIndex = typeof raw?.keyIndex === 'number'
    ? Math.max (0, Math.min (11, Math.round (raw.keyIndex)))
    : 0;
  const octaveIndex = typeof raw?.octaveIndex === 'number'
    ? Math.max (0, Math.min (2, Math.round (raw.octaveIndex)))
    : 1;

  return {
    index: typeof raw?.index === 'number' ? raw.index : fallbackIndex,
    songTitle,
    presetIndex,
    presetName,
    keyIndex,
    octaveIndex,
  };
}

function parseSetlist (raw: unknown, presets: PresetEntry[]): SetlistEntry[]
{
  if (typeof raw === 'string')
  {
    try
    {
      const parsed = JSON.parse (raw);
      if (Array.isArray (parsed))
        return parsed.map ((item, index) => normaliseSetlistEntry (item, index, presets));
    }
    catch
    {
      return DEFAULT_SETLIST;
    }
  }
  if (Array.isArray (raw))
    return raw.map ((item, index) => normaliseSetlistEntry (item, index, presets));
  return DEFAULT_SETLIST;
}

function normaliseMidiBinding (raw: any, fallbackIndex: number): MidiBindingEntry
{
  const fallback = MIDI_LEARNABLE_PARAMS[fallbackIndex % MIDI_LEARNABLE_PARAMS.length]!;
  const paramId = typeof raw?.paramId === 'string' && raw.paramId.length > 0
    ? raw.paramId
    : fallback.paramId;
  const known = MIDI_LEARNABLE_PARAMS.find (entry => entry.paramId === paramId);
  const label = known?.label
    ?? (typeof raw?.label === 'string' && raw.label.length > 0 ? raw.label : paramId);
  const cc = typeof raw?.cc === 'number' && Number.isFinite (raw.cc)
    ? Math.max (-1, Math.min (127, Math.round (raw.cc)))
    : -1;
  return {
    paramId,
    label,
    cc,
    learning: raw?.learning === true,
  };
}

function parseMidiBindings (raw: unknown): MidiBindingEntry[]
{
  if (typeof raw === 'string')
  {
    try
    {
      const parsed = JSON.parse (raw);
      if (Array.isArray (parsed) && parsed.length > 0)
        return parsed.map (normaliseMidiBinding);
    }
    catch
    {
      return DEFAULT_MIDI_BINDINGS;
    }
  }
  if (Array.isArray (raw) && raw.length > 0)
    return raw.map (normaliseMidiBinding);
  return DEFAULT_MIDI_BINDINGS;
}

const telemetryHandle = backend().addEventListener ('telemetry', (payload: any) =>
{
  if (! payload || typeof payload !== 'object')
    return;

  const rawPresets = payload.presetsJson ?? payload.presets;
  let presets: PresetEntry[];
  if (typeof rawPresets === 'string')
  {
    if (rawPresets === lastPresetsJson)
    {
      presets = latestTelemetry.presets;
    }
    else
    {
      presets = parsePresets (rawPresets);
      lastPresetsJson = rawPresets;
    }
  }
  else if (Array.isArray (rawPresets) && rawPresets.length > 0)
  {
    const serialised = JSON.stringify (rawPresets);
    if (serialised === lastPresetsJson)
    {
      presets = latestTelemetry.presets;
    }
    else
    {
      presets = parsePresets (rawPresets);
      lastPresetsJson = serialised;
    }
  }
  else
  {
    presets = latestTelemetry.presets;
  }

  const activePreset = typeof payload.presetIndex === 'number'
    ? payload.presetIndex
    : (typeof payload.activePreset === 'number' ? payload.activePreset : 0);
  const safeActive = Math.max (0, Math.min (presets.length - 1, activePreset));
  const accentArgb = typeof payload.accentArgb === 'number'
    ? payload.accentArgb
    : (presets[safeActive]?.accentArgb ?? 0xffe8a84c);

  const rawSetlist = payload.setlistJson ?? payload.setlist;
  let setlist: SetlistEntry[];
  if (typeof rawSetlist === 'string')
  {
    if (rawSetlist === lastSetlistJson)
    {
      setlist = latestTelemetry.setlist;
    }
    else
    {
      setlist = parseSetlist (rawSetlist, presets);
      lastSetlistJson = rawSetlist;
    }
  }
  else if (Array.isArray (rawSetlist))
  {
    const serialised = JSON.stringify (rawSetlist);
    if (serialised === lastSetlistJson)
    {
      setlist = latestTelemetry.setlist;
    }
    else
    {
      setlist = parseSetlist (rawSetlist, presets);
      lastSetlistJson = serialised;
    }
  }
  else
  {
    setlist = latestTelemetry.setlist;
  }

  const rawActiveSlot = typeof payload.setlistSlot === 'number'
    ? payload.setlistSlot
    : (typeof payload.activeSetlistSlot === 'number'
      ? payload.activeSetlistSlot
      : latestTelemetry.activeSetlistSlot);
  const safeActiveSlot = setlist.length > 0
    ? Math.max (0, Math.min (setlist.length - 1, rawActiveSlot))
    : 0;

  const rawMidi = payload.midiJson ?? payload.midiBindings;
  let midiBindings: MidiBindingEntry[];
  if (typeof rawMidi === 'string')
  {
    if (rawMidi === lastMidiJson)
    {
      midiBindings = latestTelemetry.midiBindings;
    }
    else
    {
      midiBindings = parseMidiBindings (rawMidi);
      lastMidiJson = rawMidi;
    }
  }
  else if (Array.isArray (rawMidi))
  {
    const serialised = JSON.stringify (rawMidi);
    if (serialised === lastMidiJson)
    {
      midiBindings = latestTelemetry.midiBindings;
    }
    else
    {
      midiBindings = parseMidiBindings (rawMidi);
      lastMidiJson = serialised;
    }
  }
  else
  {
    midiBindings = latestTelemetry.midiBindings;
  }

  latestTelemetry = {
    outputRmsL: typeof payload.outputRmsL === 'number'
      ? payload.outputRmsL
      : (typeof payload.outputRms === 'number' ? payload.outputRms : 0),
    outputRmsR: typeof payload.outputRmsR === 'number'
      ? payload.outputRmsR
      : (typeof payload.outputRms === 'number' ? payload.outputRms : 0),
    activeVoices: typeof payload.activeVoices === 'number' ? payload.activeVoices : 0,
    processBlockUs: typeof payload.processBlockUs === 'number' ? payload.processBlockUs : 0,
    dspCpuLoadPercent: typeof payload.dspCpuLoadPercent === 'number' ? payload.dspCpuLoadPercent : 0,
    deadlineOverrunCount: typeof payload.deadlineOverrunCount === 'number' ? payload.deadlineOverrunCount : 0,
    presets,
    activePreset: safeActive,
    presetCount: presets.length,
    accentArgb: accentArgb >>> 0,
    initMode: payload.initMode === true,
    setlist,
    activeSetlistSlot: safeActiveSlot,
    midiBindings,
  };
  notifyTelemetry();
});

// Gentle mock telemetry so the Vite preview meters and XY field stay alive.
if (typeof window !== 'undefined' && ! hasJuceBackend())
{
  let mockPhase = 0;
  window.setInterval (() =>
  {
    if (hasJuceBackend())
      return;
    mockPhase += 0.11;
    const l = 0.33 + Math.sin (mockPhase) * 0.035 + Math.sin (mockPhase * 2.3) * 0.015;
    const r = 0.275 + Math.sin (mockPhase * 1.17 + 0.8) * 0.03 + Math.cos (mockPhase * 2.9) * 0.012;
    latestTelemetry = {
      ...latestTelemetry,
      outputRmsL: Math.max (0.04, l),
      outputRmsR: Math.max (0.04, r),
      activeVoices: 5 + Math.round ((Math.sin (mockPhase * 0.7) + 1) * 1.6),
    };
    notifyTelemetry();
  }, 120);
}

function subscribeTelemetry (fn: () => void): () => void
{
  telemetryListeners.add (fn);
  return () => { telemetryListeners.delete (fn); };
}

function getTelemetrySnapshot(): HaloTelemetry
{
  return latestTelemetry;
}

export function getHaloTelemetry(): HaloTelemetry
{
  return latestTelemetry;
}

export function useHaloTelemetry(): HaloTelemetry
{
  return useSyncExternalStore (subscribeTelemetry, getTelemetrySnapshot, getTelemetrySnapshot);
}

/**
 * Subscribe to a derived slice of telemetry. The selector must return a
 * primitive or an existing (reference-stable) value, otherwise React's
 * snapshot equality check will re-render on every telemetry tick.
 */
export function useHaloTelemetrySelector<T> (selector: (telemetry: HaloTelemetry) => T): T
{
  return useSyncExternalStore (
    subscribeTelemetry,
    () => selector (latestTelemetry),
    () => selector (latestTelemetry));
}

export function useBridgeValue<T> (state: {
  subscribe: (fn: () => void) => () => void;
  getSnapshot: () => T;
}): T
{
  return useSyncExternalStore (state.subscribe, state.getSnapshot, state.getSnapshot);
}

//==============================================================================
// Native function invocation
//==============================================================================
let nextInvokeId = 1;
const pendingInvokes = new Map<number, (value: unknown) => void>();
let completeListenerInstalled = false;

function ensureCompleteListener(): void
{
  if (completeListenerInstalled || ! hasJuceBackend())
    return;
  completeListenerInstalled = true;
  window.__JUCE__!.backend.addEventListener ('__juce__complete', (payload: any) =>
  {
    if (! payload || typeof payload !== 'object')
      return;
    const id = payload.promiseId;
    if (typeof id !== 'number')
      return;
    const resolve = pendingInvokes.get (id);
    if (resolve)
    {
      pendingInvokes.delete (id);
      resolve (payload.result);
    }
  });
}

function invokeNative (name: string, ...params: unknown[]): Promise<unknown>
{
  if (! hasNativeFunction (name))
    return Promise.resolve (undefined);

  ensureCompleteListener();
  const resultId = nextInvokeId++;
  return new Promise (resolve =>
  {
    pendingInvokes.set (resultId, resolve);
    window.__JUCE__!.backend.emitEvent ('__juce__invoke', {
      name,
      params,
      resultId,
    });
    window.setTimeout (() =>
    {
      if (pendingInvokes.delete (resultId))
        resolve (undefined);
    }, 4000);
  });
}

export function selectPreset (index: number): void
{
  const presets = latestTelemetry.presets;
  const clamped = Math.max (0, Math.min (presets.length - 1, Math.round (index)));
  latestTelemetry = {
    ...latestTelemetry,
    activePreset: clamped,
    initMode: false,
    accentArgb: (presets[clamped]?.accentArgb ?? 0xffe8a84c) >>> 0,
  };
  notifyTelemetry();
  void invokeNative ('selectPreset', clamped);
}

export function initPreset(): void
{
  latestTelemetry = {
    ...latestTelemetry,
    initMode: true,
    accentArgb: 0xffe8a84c,
  };
  notifyTelemetry();
  void invokeNative ('initPreset');
}

export function savePreset(): void
{
  void invokeNative ('savePreset');
}

function wrapSetlistIndex (index: number, count: number): number
{
  if (count <= 0)
    return 0;
  return ((Math.round (index) % count) + count) % count;
}

function activePresetFromSetlist (presetIndex: number): number
{
  const presets = latestTelemetry.presets;
  if (presets.length === 0)
    return Math.max (0, presetIndex);
  return Math.max (0, Math.min (presets.length - 1, presetIndex));
}

export function triggerSetlistSlot (index: number): void
{
  const slots = latestTelemetry.setlist;
  if (slots.length === 0)
    return;

  const target = wrapSetlistIndex (index, slots.length);
  const slot = slots[target]!;
  const presetIndex = activePresetFromSetlist (slot.presetIndex);
  const presets = latestTelemetry.presets;

  latestTelemetry = {
    ...latestTelemetry,
    activeSetlistSlot: target,
    activePreset: presetIndex,
    initMode: false,
    accentArgb: (presets[presetIndex]?.accentArgb ?? 0xffe8a84c) >>> 0,
  };
  notifyTelemetry();

  // The plain-browser preview has no native APVTS; keep the Stage relays in
  // sync with the slot's key/octave so all views agree.
  if (! hasJuceBackend())
  {
    const keyLast = STAGE_CHOICES.droneKey.length - 1;
    const octLast = STAGE_CHOICES.droneOctave.length - 1;
    setEngineParam ('DRONE_KEY', keyLast > 0 ? slot.keyIndex / keyLast : 0);
    setEngineParam ('DRONE_OCTAVE', octLast > 0 ? slot.octaveIndex / octLast : 0);
  }

  void invokeNative ('setlistTrigger', target);
}

export function stepSetlistSlot (delta: number): void
{
  const slots = latestTelemetry.setlist;
  if (slots.length === 0)
    return;
  triggerSetlistSlot (latestTelemetry.activeSetlistSlot + delta);
}

export function reorderSetlistSlot (from: number, to: number): void
{
  const slots = latestTelemetry.setlist;
  if (from < 0 || from >= slots.length || to < 0 || to >= slots.length || from === to)
    return;

  const next = [...slots];
  const [moved] = next.splice (from, 1);
  if (! moved)
    return;
  next.splice (to, 0, moved);

  let active = latestTelemetry.activeSetlistSlot;
  if (active === from)
    active = to;
  else if (from < active && to >= active)
    active -= 1;
  else if (from > active && to <= active)
    active += 1;

  latestTelemetry = {
    ...latestTelemetry,
    setlist: next.map ((slot, index) => ({ ...slot, index })),
    activeSetlistSlot: active,
  };
  notifyTelemetry();
  void invokeNative ('setlistReorder', from, to);
}

export function addSetlistSlot (title?: string): void
{
  const slots = latestTelemetry.setlist;
  const presets = latestTelemetry.presets;
  const presetIndex = activePresetFromSetlist (latestTelemetry.activePreset);
  const trimmed = (title ?? '').trim ();
  const songTitle = trimmed.length > 0
    ? trimmed
    : `${String (slots.length + 1).padStart (2, '0')} // NEW SONG`;
  const keyNorm = getEngineParam ('DRONE_KEY', 0);
  const octNorm = getEngineParam ('DRONE_OCTAVE', 0.5);
  const keyLast = STAGE_CHOICES.droneKey.length - 1;
  const octLast = STAGE_CHOICES.droneOctave.length - 1;
  const keyIndex = Math.max (0, Math.min (keyLast, Math.round (keyNorm * keyLast)));
  const octaveIndex = Math.max (0, Math.min (octLast, Math.round (octNorm * octLast)));

  const entry: SetlistEntry = {
    index: slots.length,
    songTitle,
    presetIndex,
    presetName: presets[presetIndex]?.name
      ?? `PATCH ${String (presetIndex + 1).padStart (2, '0')}`,
    keyIndex,
    octaveIndex,
  };
  const next = [...slots, entry];
  latestTelemetry = {
    ...latestTelemetry,
    setlist: next,
    activeSetlistSlot: next.length - 1,
  };
  notifyTelemetry();
  void invokeNative ('setlistAdd', trimmed);
}

export function removeSetlistSlot (index: number): void
{
  const slots = latestTelemetry.setlist;
  if (slots.length <= 1 || index < 0 || index >= slots.length)
    return;

  const next = slots
    .filter ((_, position) => position !== index)
    .map ((slot, position) => ({ ...slot, index: position }));

  let active = latestTelemetry.activeSetlistSlot;
  if (active > index)
    active -= 1;
  if (active >= next.length)
    active = Math.max (0, next.length - 1);

  latestTelemetry = {
    ...latestTelemetry,
    setlist: next,
    activeSetlistSlot: active,
  };
  notifyTelemetry();
  void invokeNative ('setlistRemove', index);
}

export function switchNativeTab (tabIndex: 0 | 1): void
{
  void invokeNative ('setActiveTab', tabIndex);
}

export function notifyUiReady(): void
{
  // Kept for callers that want a first-paint hook in dev. The native side
  // streams telemetry on its own 30 Hz cadence once the page finishes loading.
}

export function disposeTelemetryBridge(): void
{
  backend().removeEventListener (telemetryHandle);
}

//==============================================================================
// State caches + helpers
//==============================================================================
const sliderCache = new Map<string, JuceSliderState>();
const toggleCache = new Map<string, JuceToggleState>();
const comboCache = new Map<string, JuceComboBoxState>();

export function getSliderState (name: string,
                                initial?: Partial<SliderProperties>,
                                mockNormalised?: number): JuceSliderState
{
  let state = sliderCache.get (name);
  if (! state)
  {
    state = new JuceSliderState (name, initial, mockNormalised);
    sliderCache.set (name, state);
  }
  return state;
}

export function getToggleState (name: string,
                                mockValue?: boolean): JuceToggleState
{
  let state = toggleCache.get (name);
  if (! state)
  {
    state = new JuceToggleState (name, undefined, mockValue);
    toggleCache.set (name, state);
  }
  return state;
}

export function getComboBoxState (name: string,
                                  initial?: Partial<ComboBoxProperties>,
                                  mockIndex?: number): JuceComboBoxState
{
  let state = comboCache.get (name);
  if (! state)
  {
    state = new JuceComboBoxState (name, initial, mockIndex);
    comboCache.set (name, state);
  }
  return state;
}

// Create states for every relay advertised by the native backend up front.
for (const name of initList ('__juce__sliders'))
  getSliderState (name);
for (const name of initList ('__juce__toggles'))
  getToggleState (name);
for (const name of initList ('__juce__comboBoxes'))
  getComboBoxState (name);

// Plain-browser mock defaults for the Stage relays (native backend owns the real
// values and choice lists when window.__JUCE__ is present).
if (! hasJuceBackend())
{
  getComboBoxState ('DRONE_KEY',   { choices: [...STAGE_CHOICES.droneKey] }, 0);
  getComboBoxState ('ARP_MODE',    { choices: [...STAGE_CHOICES.arpMode] }, 0);
  getComboBoxState ('ARP_RATE',    { choices: [...STAGE_CHOICES.arpRate] }, 1);
  getComboBoxState ('ARP_VOICING', { choices: [...STAGE_CHOICES.arpVoicing] }, 0);
  getToggleState ('DRONE_ACTIVE', true);
  getToggleState ('SWELL_ACTIVE', false);
}

export function openAudioSettings(): void
{
  void invokeNative ('openAudioSettings');
}

export function startMidiLearn (paramId: string): void
{
  latestTelemetry = {
    ...latestTelemetry,
    midiBindings: latestTelemetry.midiBindings.map (binding => ({
      ...binding,
      learning: binding.paramId === paramId,
    })),
  };
  notifyTelemetry();
  void invokeNative ('midiLearnStart', paramId);
}

export function cancelMidiLearn (): void
{
  if (! latestTelemetry.midiBindings.some (binding => binding.learning))
    return;

  latestTelemetry = {
    ...latestTelemetry,
    midiBindings: latestTelemetry.midiBindings.map (binding =>
      binding.learning ? { ...binding, learning: false } : binding),
  };
  notifyTelemetry();
  void invokeNative ('midiLearnCancel');
}

export function clearMidiCC (paramId: string): void
{
  latestTelemetry = {
    ...latestTelemetry,
    midiBindings: latestTelemetry.midiBindings.map (binding =>
      binding.paramId === paramId
        ? { ...binding, cc: -1, learning: false }
        : binding),
  };
  notifyTelemetry();
  void invokeNative ('midiClearCC', paramId);
}

//==============================================================================
// WebUI Parameter <-> JUCE WebSliderRelay bridge (bidirectional, loop-free)
//==============================================================================
const PARAM_TO_RELAY: Record<string, string> = {
  WAVETABLE_POSITION: 'OSC_A_POS',
  SHIMMER_MIX:        'SHIMMER',
  REVERB_DECAY:       'SIZE',
  OUTPUT_GAIN:        'MASTER_GAIN',
  MORPH_X:            'MORPH_X',
  MORPH_Y:            'MORPH_Y',
  DRONE_LEVEL:        'DRONE',
  DRONE_OCTAVE:       'DRONE_OCTAVE',
  ARP_STRUM_MS:       'ARP_STRUM_MS',
  TIMBRE:             'TIMBRE',
  SPACE:              'SPACE',
  CHORUS:             'CHORUS',
  DAMP:               'DAMP',
  AIR:                'AIR',
};

const PARAM_TO_TOGGLE: Record<string, string> = {
  DRONE_ACTIVE: 'DRONE_ACTIVE',
  SWELL_ACTIVE: 'SWELL_ACTIVE',
};

const PARAM_TO_COMBO: Record<string, string> = {
  DRONE_KEY:   'DRONE_KEY',
  ARP_MODE:    'ARP_MODE',
  ARP_RATE:    'ARP_RATE',
  ARP_VOICING: 'ARP_VOICING',
};

const PARAM_TO_APVTS: Record<string, string> = {};

export function getEngineParam (paramId: string, fallback = 0): number
{
  const relayName = PARAM_TO_RELAY[paramId];
  if (relayName)
    return getSliderState (relayName, undefined, fallback).getNormalisedValue();

  const toggleName = PARAM_TO_TOGGLE[paramId];
  if (toggleName)
    return getToggleState (toggleName).getValue() ? 1 : 0;

  const comboName = PARAM_TO_COMBO[paramId];
  if (comboName)
    return getComboBoxState (comboName).getNormalisedValue();

  return fallback;
}

export function getEngineParamChoices (paramId: string, fallback: string[]): string[]
{
  const comboName = PARAM_TO_COMBO[paramId];
  if (! comboName)
    return fallback;

  const choices = getComboBoxState (comboName).getChoices();
  return choices.length > 0 ? choices : fallback;
}

export function subscribeEngineParam (paramId: string, onChange: (normalisedValue: number) => void): () => void
{
  const relayName = PARAM_TO_RELAY[paramId];
  if (relayName)
  {
    const state = getSliderState (relayName);
    return state.subscribe (() =>
    {
      onChange (state.getNormalisedValue());
    });
  }

  const toggleName = PARAM_TO_TOGGLE[paramId];
  if (toggleName)
  {
    const state = getToggleState (toggleName);
    return state.subscribe (() =>
    {
      onChange (state.getValue() ? 1 : 0);
    });
  }

  const comboName = PARAM_TO_COMBO[paramId];
  if (comboName)
  {
    const state = getComboBoxState (comboName);
    return state.subscribe (() =>
    {
      onChange (state.getNormalisedValue());
    });
  }

  return () => {};
}

export function setEngineParam (paramId: string, normalisedValue: number): void
{
  const clamped = clamp01 (normalisedValue);
  const relayName = PARAM_TO_RELAY[paramId];
  if (relayName)
  {
    const state = getSliderState (relayName);
    if (Math.abs (state.getNormalisedValue() - clamped) > 1e-6)
      state.setNormalisedValue (clamped);
    return;
  }

  const toggleName = PARAM_TO_TOGGLE[paramId];
  if (toggleName)
  {
    const state = getToggleState (toggleName);
    const next = clamped >= 0.5;
    if (state.getValue() !== next)
      state.setValue (next);
    return;
  }

  const comboName = PARAM_TO_COMBO[paramId];
  if (comboName)
  {
    const state = getComboBoxState (comboName);
    const last = Math.max (0, state.getChoices().length - 1);
    const index = last > 0 ? Math.round (clamped * last) : 0;
    if (state.getChoiceIndex() !== index)
      state.setChoiceIndex (index);
    return;
  }

  const apvtsId = PARAM_TO_APVTS[paramId] ?? paramId;
  void invokeNative ('setParam', apvtsId, clamped);
}
