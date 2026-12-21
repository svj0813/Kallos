import { useSyncExternalStore } from 'react';

// Lightweight, dependency-free binding for the JUCE 9 WebView backend. It uses
// the same event IDs and payload shapes as juce::WebSliderRelay,
// juce::WebComboBoxRelay, juce::WebToggleButtonRelay and WebBrowserComponent.
// A local mock backend keeps the Vite dev server usable in a normal browser.

type EventFn = (payload: any) => void;
type ListenerHandle = unknown;

interface JuceBackendApi {
  addEventListener: (eventId: string, fn: EventFn) => ListenerHandle;
  removeEventListener: (handle: ListenerHandle) => void;
  emitEvent: (eventId: string, payload: unknown) => void;
}

interface JuceGlobalApi {
  backend: JuceBackendApi;
  initialisationData?: Record<string, unknown[]>;
  platform?: string[];
}

declare global {
  interface Window {
    __JUCE__?: JuceGlobalApi;
  }
}

class MockBackend implements JuceBackendApi {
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

export function isJuceBackendActive(): boolean
{
  return typeof window !== 'undefined' && window.__JUCE__?.backend !== undefined;
}

function initList (name: string): string[]
{
  const raw = window.__JUCE__?.initialisationData?.[name];
  return Array.isArray (raw) ? raw.map (String) : [];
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

  constructor (public readonly name: string, initial?: Partial<SliderProperties>)
  {
    super();
    this.props = { ...defaultSliderProperties, ...initial };
    this.scaledValue = this.props.start;
    this.handle = backend().addEventListener (`__juce__slider${name}`, e => this.handleEvent (e));
    backend().emitEvent (`__juce__slider${name}`, { eventType: 'requestInitialUpdate' });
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
    return Math.pow (clamp01 ((this.scaledValue - this.props.start) / span), this.props.skew);
  }

  setNormalisedValue (normalised: number): void
  {
    const span = this.props.end - this.props.start;
    const raw = this.props.start
      + Math.pow (clamp01 (normalised), 1 / this.props.skew) * span;
    this.scaledValue = this.snapToLegalValue (raw);
    backend().emitEvent (`__juce__slider${this.name}`, {
      eventType: 'valueChanged',
      value: this.scaledValue,
    });
    this.notify();
  }

  sliderDragStarted(): void
  {
    backend().emitEvent (`__juce__slider${this.name}`, { eventType: 'sliderDragStarted' });
  }

  sliderDragEnded(): void
  {
    backend().emitEvent (`__juce__slider${this.name}`, { eventType: 'sliderDragEnded' });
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
      this.props = { ...this.props, ...rest };
      this.notify();
    }
  }
}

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

  constructor (public readonly name: string, initial?: Partial<ToggleProperties>)
  {
    super();
    this.props = { ...defaultToggleProperties, ...initial };
    this.handle = backend().addEventListener (`__juce__toggle${name}`, e => this.handleEvent (e));
    backend().emitEvent (`__juce__toggle${name}`, { eventType: 'requestInitialUpdate' });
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
      this.props = { ...this.props, ...rest };
      this.notify();
    }
  }
}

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

  constructor (public readonly name: string, initial?: Partial<ComboBoxProperties>)
  {
    super();
    this.props = { ...defaultComboProperties, ...initial };
    this.handle = backend().addEventListener (`__juce__comboBox${name}`, e => this.handleEvent (e));
    backend().emitEvent (`__juce__comboBox${name}`, { eventType: 'requestInitialUpdate' });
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

  setChoiceIndex (index: number): void
  {
    const count = this.props.choices.length;
    this.value = count > 1 ? Math.max (0, Math.min (count - 1, index)) / (count - 1) : 0;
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
      this.props = { ...this.props, ...rest };
      this.notify();
    }
  }
}

export interface PresetEntry
{
  index: number;
  name: string;
  category: string;
  pack: string;
  subtitle: string;
}

export interface HaloTelemetry
{
  outputRms: number;
  activeVoices: number;
  presets: PresetEntry[];
  activePreset: number;
  presetCount: number;
  accentArgb: number;
}

const patchNames = [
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

export const DEFAULT_PRESETS: PresetEntry[] = patchNames.map ((name, index) => ({
  index,
  name,
  category: index < 12 ? 'FACTORY' : ([13, 15, 16, 18, 20].includes (index + 1) ? 'FACTORY' : 'PRO'),
  pack: index < 6 ? 'FACTORY' : 'PRO',
  subtitle: 'KALLOS SIGNATURE PATCH',
}));

let latestTelemetry: HaloTelemetry = {
  outputRms: 0.28,
  activeVoices: 6,
  presets: DEFAULT_PRESETS,
  activePreset: 0,
  presetCount: DEFAULT_PRESETS.length,
  accentArgb: 0xffe8a84c,
};

const telemetryListeners = new Set<() => void>();

function parsePresets (raw: unknown): PresetEntry[]
{
  if (typeof raw === 'string')
  {
    try
    {
      const parsed = JSON.parse (raw);
      if (Array.isArray (parsed))
        return parsed as PresetEntry[];
    }
    catch
    {
      return DEFAULT_PRESETS;
    }
  }
  if (Array.isArray (raw))
    return raw as PresetEntry[];
  return DEFAULT_PRESETS;
}

const telemetryHandle = backend().addEventListener ('haloTelemetry', (payload: any) => {
  if (! payload || typeof payload !== 'object')
    return;

  const presets = parsePresets (payload.presets);
  latestTelemetry = {
    outputRms: typeof payload.outputRms === 'number' ? payload.outputRms : 0,
    activeVoices: typeof payload.activeVoices === 'number' ? payload.activeVoices : 0,
    presets,
    activePreset: typeof payload.activePreset === 'number' ? payload.activePreset : 0,
    presetCount: typeof payload.presetCount === 'number' ? payload.presetCount : presets.length,
    accentArgb: typeof payload.accentArgb === 'number' ? payload.accentArgb : 0xffe8a84c,
  };
  telemetryListeners.forEach (fn => fn());
});

function subscribeTelemetry (fn: () => void): () => void
{
  telemetryListeners.add (fn);
  return () => telemetryListeners.delete (fn);
}

function getTelemetrySnapshot(): HaloTelemetry
{
  return latestTelemetry;
}

export function useHaloTelemetry(): HaloTelemetry
{
  return useSyncExternalStore (subscribeTelemetry, getTelemetrySnapshot, getTelemetrySnapshot);
}

export function useBridgeValue<T> (state: {
  subscribe: (fn: () => void) => () => void;
  getSnapshot: () => T;
}): T
{
  return useSyncExternalStore (state.subscribe, state.getSnapshot, state.getSnapshot);
}

export function selectPreset (index: number): void
{
  backend().emitEvent ('haloPresetSelected', { index });
}

export function notifyUiReady(): void
{
  backend().emitEvent ('haloUiReady', {});
}

export function disposeTelemetryBridge(): void
{
  backend().removeEventListener (telemetryHandle);
}

// Convenience helpers used by the React shell.
const sliderCache = new Map<string, JuceSliderState>();
const toggleCache = new Map<string, JuceToggleState>();
const comboCache = new Map<string, JuceComboBoxState>();

export function getSliderState (name: string, initial?: Partial<SliderProperties>): JuceSliderState
{
  let state = sliderCache.get (name);
  if (! state)
  {
    state = new JuceSliderState (name, initial);
    sliderCache.set (name, state);
  }
  return state;
}

export function getToggleState (name: string, initial?: Partial<ToggleProperties>): JuceToggleState
{
  let state = toggleCache.get (name);
  if (! state)
  {
    state = new JuceToggleState (name, initial);
    toggleCache.set (name, state);
  }
  return state;
}

export function getComboBoxState (name: string, initial?: Partial<ComboBoxProperties>): JuceComboBoxState
{
  let state = comboCache.get (name);
  if (! state)
  {
    state = new JuceComboBoxState (name, initial);
    comboCache.set (name, state);
  }
  return state;
}

// Touch the init lists so relay-backed controls are created even if a future
// layout skips a control. This mirrors the JUCE frontend helper behaviour.
for (const name of initList ('__juce__sliders'))
  getSliderState (name);
for (const name of initList ('__juce__toggles'))
  getToggleState (name);
for (const name of initList ('__juce__comboBoxes'))
  getComboBoxState (name);
