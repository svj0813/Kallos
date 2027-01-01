import { useCallback, type ChangeEvent } from 'react';
import { clamp01, STAGE_CHOICES, type ParameterId } from '../parameters';
import { setEngineParam } from '../juceBridge';
import { useEngineParam } from '../useEngineParam';
import caret from '../assets/caret.svg?url';

const KEYS = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'] as const;

function indexFrom (value: number, last: number): number
{
  return Math.max (0, Math.min (last, Math.round (clamp01 (value) * last)));
}

export function PerfDock ()
{
  const keyValue = useEngineParam ('DRONE_KEY');
  const octValue = useEngineParam ('DRONE_OCTAVE');
  const modeValue = useEngineParam ('ARP_MODE');
  const rateValue = useEngineParam ('ARP_RATE');
  const voicingValue = useEngineParam ('ARP_VOICING');
  const droneActive = useEngineParam ('DRONE_ACTIVE') >= 0.5;
  const swellActive = useEngineParam ('SWELL_ACTIVE') >= 0.5;

  const keyIndex = indexFrom (keyValue, KEYS.length - 1);
  const octIndex = indexFrom (octValue, 2);
  const rateChoices = STAGE_CHOICES.arpRate;
  const voicingChoices = STAGE_CHOICES.arpVoicing;
  const rateIndex = indexFrom (rateValue, rateChoices.length - 1);
  const voicingIndex = indexFrom (voicingValue, voicingChoices.length - 1);
  const modeIsArp = modeValue > 0.5;

  const selectKey = (index: number) => setEngineParam ('DRONE_KEY', index / (KEYS.length - 1));
  const selectOctave = (index: number) => setEngineParam ('DRONE_OCTAVE', index / 2);
  const selectMode = (isArp: boolean) => setEngineParam ('ARP_MODE', isArp ? 2 / 5 : 1 / 5);
  const selectRate = (event: ChangeEvent<HTMLSelectElement>) =>
  {
    const index = Number (event.target.value);
    setEngineParam ('ARP_RATE', index / (rateChoices.length - 1));
  };
  const selectVoicing = (event: ChangeEvent<HTMLSelectElement>) =>
  {
    const index = Number (event.target.value);
    setEngineParam ('ARP_VOICING', index / (voicingChoices.length - 1));
  };
  const toggleDrone = () => setEngineParam ('DRONE_ACTIVE', droneActive ? 0 : 1);
  const toggleSwell = () => setEngineParam ('SWELL_ACTIVE', swellActive ? 0 : 1);

  return (
    <section className="dock" aria-label="Performance dock">
      <div className="dock-section" style={{ left: 12, top: 6 }}>MUSICAL KEY</div>
      <div className="keybank" style={{ left: 12, top: 21 }}>
        {KEYS.map ((key, index) => (
          <button
            key={key}
            type="button"
            className={`key-btn${keyIndex === index ? ' active' : ''}${!key.includes ('#') ? ' white' : ''}`}
            role="button"
            aria-pressed={keyIndex === index}
            onClick={() => selectKey (index)}
          >
            {key}
          </button>
        ))}
      </div>
      <div className="dock-separator" style={{ left: 306, top: 9 }} aria-hidden="true" />
      <div className="dock-section" style={{ left: 318, top: 6 }}>OCTAVE</div>
      <div className="octave" style={{ left: 318, top: 21 }}>
        {['I', 'II', 'III'].map ((label, index) => (
          <button
            key={label}
            type="button"
            className={`octave-btn${octIndex === index ? ' active' : ''}`}
            aria-pressed={octIndex === index}
            onClick={() => selectOctave (index)}
          >
            {label}
          </button>
        ))}
      </div>
      <div className="dock-separator" style={{ left: 415, top: 9 }} aria-hidden="true" />
      <div className="dock-section" style={{ left: 427, top: 6 }}>MODE</div>
      <div className="mode" style={{ left: 427, top: 21 }}>
        <button
          type="button"
          className={`mode-btn${modeIsArp ? ' active' : ''}`}
          aria-pressed={modeIsArp}
          onClick={() => selectMode (true)}
        >
          ARP
        </button>
        <button
          type="button"
          className={`mode-btn${!modeIsArp ? ' active' : ''}`}
          aria-pressed={!modeIsArp}
          onClick={() => selectMode (false)}
        >
          CHORD
        </button>
      </div>
      <div className="dock-separator" style={{ left: 542, top: 9 }} aria-hidden="true" />
      <div className="dock-section" style={{ left: 554, top: 6 }}>RATE</div>
      <div className="dock-combo-wrap" style={{ left: 554, top: 21 }}>
        <select
          className="dock-combo"
          value={rateIndex}
          onChange={selectRate}
          aria-label="Arp rate"
        >
          {rateChoices.map ((choice, index) => (
            <option key={choice} value={index}>
              {choice}
            </option>
          ))}
        </select>
        <img src={caret} className="dock-caret" alt="" aria-hidden="true" />
      </div>
      <div className="dock-separator" style={{ left: 624, top: 9 }} aria-hidden="true" />
      <div className="dock-section" style={{ left: 636, top: 6 }}>VOICING</div>
      <div className="dock-combo-wrap" style={{ left: 636, top: 21 }}>
        <select
          className="dock-combo"
          value={voicingIndex}
          onChange={selectVoicing}
          aria-label="Arp voicing"
        >
          {voicingChoices.map ((choice, index) => (
            <option key={choice} value={index}>
              {choice}
            </option>
          ))}
        </select>
        <img src={caret} className="dock-caret" alt="" aria-hidden="true" />
      </div>
      <div className="dock-separator" style={{ left: 719, top: 9 }} aria-hidden="true" />
      <div className="dock-section" style={{ left: 731, top: 6 }}>PERFORMANCE</div>
      <button
        type="button"
        className={`perf-switch${droneActive ? ' active' : ''}`}
        aria-pressed={droneActive}
        onClick={toggleDrone}
      >
        <span className="perf-led">
          <span className="perf-led-inner" aria-hidden="true" />
        </span>
        <span className="perf-label">DRONE</span>
      </button>
      <button
        type="button"
        className={`perf-switch${swellActive ? ' active' : ''}`}
        aria-pressed={swellActive}
        onClick={toggleSwell}
      >
        <span className="perf-led">
          <span className="perf-led-inner" aria-hidden="true" />
        </span>
        <span className="perf-label">SWELL</span>
      </button>
    </section>
  );
}
