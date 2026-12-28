import { useState, type FormEvent } from 'react';
import {
  addSetlistSlot,
  removeSetlistSlot,
  reorderSetlistSlot,
  stepSetlistSlot,
  triggerSetlistSlot,
  useHaloTelemetrySelector,
} from '../juceBridge';
import { STAGE_CHOICES } from '../parameters';
import { TiltPanel } from './TiltPanel';

const OCTAVE_LABELS = ['I', 'II', 'III'] as const;

function keyLabel (keyIndex: number): string
{
  return STAGE_CHOICES.droneKey[Math.max (0, Math.min (STAGE_CHOICES.droneKey.length - 1, keyIndex))] ?? 'C';
}

function octaveLabel (octaveIndex: number): string
{
  return OCTAVE_LABELS[Math.max (0, Math.min (OCTAVE_LABELS.length - 1, octaveIndex))] ?? 'I';
}

export function SetlistManagerView ()
{
  const slots = useHaloTelemetrySelector (telemetry => telemetry.setlist);
  const activeSlot = useHaloTelemetrySelector (telemetry => telemetry.activeSetlistSlot);
  const [newTitle, setNewTitle] = useState ('');

  const activeIndex = slots.length > 0
    ? Math.max (0, Math.min (slots.length - 1, activeSlot))
    : 0;
  const activeEntry = slots[activeIndex];

  const pinCurrent = (event: FormEvent<HTMLFormElement>) =>
  {
    event.preventDefault ();
    addSetlistSlot (newTitle);
    setNewTitle ('');
  };

  return (
    <TiltPanel className="setlist-panel" maxTilt={3}>
      <header className="panel-header">
        <div>
          <p className="panel-kicker">04 / SETS</p>
          <h2 className="panel-title">Setlist Manager</h2>
        </div>
        <p className="panel-note">
          {slots.length} {slots.length === 1 ? 'song' : 'songs'} · live order
        </p>
      </header>

      <div className="setlist-now" aria-live="polite">
        <button
          type="button"
          className="setlist-transport"
          disabled={slots.length <= 1}
          onClick={() => stepSetlistSlot (-1)}
          aria-label="Previous song"
        >
          ‹ Prev
        </button>

        <div className="setlist-now-info">
          <span className="setlist-now-label">
            {activeEntry ? `Now loaded · ${activeIndex + 1}/${slots.length}` : 'Setlist empty'}
          </span>
          <span className="setlist-now-title">
            {activeEntry?.songTitle ?? 'PIN A PATCH TO START'}
          </span>
          {activeEntry && (
            <span className="setlist-now-meta">
              {activeEntry.presetName} · Key {keyLabel (activeEntry.keyIndex)} · Oct {octaveLabel (activeEntry.octaveIndex)}
            </span>
          )}
        </div>

        <button
          type="button"
          className="setlist-transport"
          disabled={slots.length <= 1}
          onClick={() => stepSetlistSlot (1)}
          aria-label="Next song"
        >
          Next ›
        </button>
      </div>

      <form className="setlist-pin-row" onSubmit={pinCurrent}>
        <label className="setlist-pin-field" htmlFor="setlist-pin-input">
          <span className="setlist-pin-label">Pin current patch</span>
          <input
            id="setlist-pin-input"
            className="setlist-pin-input"
            value={newTitle}
            onChange={event => setNewTitle (event.target.value)}
            onKeyDown={event =>
            {
              if (event.key === 'Escape')
                setNewTitle ('');
            }}
            placeholder="Song title (optional)"
            spellCheck={false}
          />
        </label>
        <button type="submit" className="setlist-pin-button">+ Pin Current</button>
      </form>

      <div className="setlist-body">
        {slots.length > 0
          ? (
            <ol className="setlist-list" aria-label="Setlist order">
              {slots.map ((slot, position) =>
              {
                const isActive = position === activeIndex;

                return (
                  <li
                    key={`${position}-${slot.songTitle}`}
                    className={`setlist-item${isActive ? ' active' : ''}`}
                  >
                    <button
                      type="button"
                      className="setlist-item-main"
                      aria-current={isActive ? 'true' : undefined}
                      onClick={() => triggerSetlistSlot (position)}
                    >
                      <span className="setlist-item-index">
                        {String (position + 1).padStart (2, '0')}
                      </span>
                      <span className="setlist-item-text">
                        <span className="setlist-item-title">{slot.songTitle}</span>
                        <span className="setlist-item-meta">
                          {slot.presetName} · Key {keyLabel (slot.keyIndex)} · Oct {octaveLabel (slot.octaveIndex)}
                        </span>
                      </span>
                      {isActive && <span className="setlist-live-badge">Live</span>}
                    </button>

                    <div className="setlist-item-actions">
                      <button
                        type="button"
                        className="setlist-icon-button"
                        disabled={position <= 0}
                        onClick={() => reorderSetlistSlot (position, position - 1)}
                        aria-label={`Move ${slot.songTitle} up`}
                        title="Move up"
                      >
                        ▲
                      </button>
                      <button
                        type="button"
                        className="setlist-icon-button"
                        disabled={position >= slots.length - 1}
                        onClick={() => reorderSetlistSlot (position, position + 1)}
                        aria-label={`Move ${slot.songTitle} down`}
                        title="Move down"
                      >
                        ▼
                      </button>
                      <button
                        type="button"
                        className="setlist-icon-button remove"
                        disabled={slots.length <= 1}
                        onClick={() => removeSetlistSlot (position)}
                        aria-label={`Remove ${slot.songTitle}`}
                        title="Remove from setlist"
                      >
                        ×
                      </button>
                    </div>
                  </li>
                );
              })}
            </ol>
          )
          : (
            <div className="setlist-empty">
              <span className="setlist-empty-badge">No songs</span>
              <p className="setlist-empty-text">
                Pin the current preset, key and octave to start building your live setlist.
              </p>
            </div>
          )}
      </div>
    </TiltPanel>
  );
}
