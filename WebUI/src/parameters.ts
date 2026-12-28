// Parameter contract for the Kallos WebUI.
// Every value crosses the JUCE boundary normalised to 0..1.

export const PARAMETER_IDS = {
  wavetablePosition: 'WAVETABLE_POSITION',
  shimmerMix: 'SHIMMER_MIX',
  reverbDecay: 'REVERB_DECAY',
  outputGain: 'OUTPUT_GAIN',
  morphX: 'MORPH_X',
  morphY: 'MORPH_Y',
  droneLevel: 'DRONE_LEVEL',
  droneActive: 'DRONE_ACTIVE',
  droneKey: 'DRONE_KEY',
  droneOctave: 'DRONE_OCTAVE',
  swellActive: 'SWELL_ACTIVE',
  arpMode: 'ARP_MODE',
  arpRate: 'ARP_RATE',
  arpVoicing: 'ARP_VOICING',
  arpStrumMs: 'ARP_STRUM_MS',
  timbre: 'TIMBRE',
  space: 'SPACE',
  chorus: 'CHORUS',
  damp: 'DAMP',
  air: 'AIR',
} as const;

export type ParameterId = (typeof PARAMETER_IDS)[keyof typeof PARAMETER_IDS];

export type ParameterValues = Record<ParameterId, number>;

export type OnParameterChange = (paramId: ParameterId, value: number) => void;

export const clamp01 = (value: number): number => Math.min(1, Math.max(0, value));

// Fallback labels for the native choice parameters. The native combo relays
// send the authoritative choice list; these keep the plain-browser preview working.
export const STAGE_CHOICES = {
  droneKey: ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'],
  droneOctave: ['LOW', 'MID', 'HIGH'],
  arpMode: ['OFF', 'CHORD STRUM', 'UP', 'DOWN', 'UP/DOWN', 'AMBIENT CASCADE'],
  arpRate: ['1/4', '1/8', '1/8D', '1/16'],
  arpVoicing: ['OCTAVES', 'OPEN 5THS', 'SUS2 / ADD9'],
} as const;

export const DEFAULT_PARAMETERS: ParameterValues = {
  [PARAMETER_IDS.wavetablePosition]: 0.42,
  [PARAMETER_IDS.shimmerMix]: 0.58,
  [PARAMETER_IDS.reverbDecay]: 0.62,
  [PARAMETER_IDS.outputGain]: 0.7,
  [PARAMETER_IDS.morphX]: 0.5,
  [PARAMETER_IDS.morphY]: 0.5,
  [PARAMETER_IDS.droneLevel]: 0.72,
  [PARAMETER_IDS.droneActive]: 1,
  [PARAMETER_IDS.droneKey]: 0,
  [PARAMETER_IDS.droneOctave]: 0.5,
  [PARAMETER_IDS.swellActive]: 0,
  [PARAMETER_IDS.arpMode]: 0,
  [PARAMETER_IDS.arpRate]: 1 / 3,
  [PARAMETER_IDS.arpVoicing]: 0,
  [PARAMETER_IDS.arpStrumMs]: 18 / 80,
  [PARAMETER_IDS.timbre]: (0.35 + 1) / 2,
  [PARAMETER_IDS.space]: 0.58,
  [PARAMETER_IDS.chorus]: 0.42,
  [PARAMETER_IDS.damp]: 0.32,
  [PARAMETER_IDS.air]: 0.14,
};

export function formatPercent (value: number): string
{
  return `${Math.round (clamp01 (value) * 100)}%`;
}

export function formatDecay (value: number): string
{
  // 0..1 maps to 0.2 s .. 8.0 s.
  return `${(0.2 + clamp01 (value) * 7.8).toFixed (1)} s`;
}

export function formatGain (value: number): string
{
  // 0..1 maps to -24 dB .. +6 dB.
  const db = -24 + clamp01 (value) * 30;
  const rounded = Math.abs (db) < 0.05 ? 0 : db;
  return `${rounded > 0 ? '+' : ''}${rounded.toFixed (1)} dB`;
}

export function formatUnit (value: number): string
{
  return `.${String (Math.round (clamp01 (value) * 100)).padStart (2, '0')}`;
}

export function formatStrumMs (value: number): string
{
  // 0..1 maps to 0..80 ms.
  return `${Math.round (clamp01 (value) * 80)} ms`;
}

export function formatBipolarPercent (value: number): string
{
  // 0..1 maps to -100% .. +100% for bipolar parameters (FILTER_ENV_AMT).
  const percent = Math.round ((clamp01 (value) * 2 - 1) * 100);
  return `${percent > 0 ? '+' : ''}${percent}%`;
}
