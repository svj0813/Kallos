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

const OCTAVE_LABELS = ['I', 'II', 'III'] as const;

function keyLabel (keyIndex: number): string
{
  return STAGE_CHOICES.droneKey[Math.max (0, Math.min (STAGE_CHOICES.droneKey.length - 1, keyIndex))] ?? 'C';
}

function octaveLabel (octaveIndex: number): string
{
  return OCTAVE_LABELS[Math.max (0, Math.min (OCTAVE_LABELS.length - 1, octaveIndex))] ?? 'I';
}

function displayName (value: string): string
{
  return value.replace (/^\d+\s*\/\/\s*/, '');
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

  const addCurrent = (event: FormEvent<HTMLFormElement>) =>
  {
    event.preventDefault ();
    addSetlistSlot (newTitle);
    setNewTitle ('');
  };

  return (
    <section className="view view-setlist fp-page" aria-label="Setlist Manager">
      <header className="fp-view-bar">
        <div className="fp-view-title-group">
          <span className="fp-view-kicker">04 // PERFORMANCE ORDER</span>
          <h2 className="fp-view-title">SETLIST MANAGER</h2>
        </div>
        <span className="fp-view-note">
          {slots.length} {slots.length === 1 ? 'CUE' : 'CUES'} // LIVE PATCH SEQUENCER
        </span>
      </header>

      <div className="fp-section setlist-shell">
        <div className="setlist-cue-deck" aria-live="polite">
          <button
            type="button"
            className="cue-transport"
            disabled={slots.length <= 1}
            onClick={() => stepSetlistSlot (-1)}
            aria-label="Previous cue"
          >
            &lt; PREV
          </button>

          <div className="cue-now">
            <div className="cue-now-head">
              <span className={`cue-led${activeEntry ? ' live' : ''}`} aria-hidden="true" />
              <span className="cue-now-kicker">NOW PLAYING</span>
              {activeEntry && (
                <span className="cue-now-count">
                  {String (activeIndex + 1).padStart (2, '0')} / {String (slots.length).padStart (2, '0')}
                </span>
              )}
            </div>
            <span className="cue-now-title">
              {activeEntry ? activeEntry.songTitle : 'NO CUES LOADED'}
            </span>
            {activeEntry && (
              <span className="cue-now-meta">
                {displayName (activeEntry.presetName)} // KEY {keyLabel (activeEntry.keyIndex)} // OCT {octaveLabel (activeEntry.octaveIndex)}
              </span>
            )}
          </div>

          <button
            type="button"
            className="cue-transport"
            disabled={slots.length <= 1}
            onClick={() => stepSetlistSlot (1)}
            aria-label="Next cue"
          >
            NEXT &gt;
          </button>
        </div>

        <form className="setlist-add-row" onSubmit={addCurrent}>
          <input
            className="setlist-add-input"
            value={newTitle}
            onChange={event => setNewTitle (event.target.value)}
            onKeyDown={event =>
            {
              if (event.key === 'Escape')
                setNewTitle ('');
            }}
            placeholder="Add current patch..."
            aria-label="Add current patch"
            spellCheck={false}
          />
          <button type="submit" className="setlist-add-button">
            + ADD CURRENT PATCH
          </button>
        </form>

        <div className="setlist-list-scroll no-scrollbar">
          {slots.length > 0
            ? (
              <ol className="setlist-list" aria-label="Setlist cues">
                {slots.map ((slot, position) =>
                {
                  const isActive = position === activeIndex;
                  return (
                    <li
                      key={`${position}-${slot.songTitle}-${slot.presetIndex}`}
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
                          <span className="setlist-item-title">
                            <span className="setlist-item-slash" aria-hidden="true">//</span>
                            {displayName (slot.songTitle)}
                            {isActive && <span className="setlist-live-badge">LIVE</span>}
                          </span>
                          <span className="setlist-item-meta">
                            {displayName (slot.presetName)} // KEY {keyLabel (slot.keyIndex)} // OCT {octaveLabel (slot.octaveIndex)}
                          </span>
                        </span>
                      </button>

                      <div className="setlist-item-actions">
                        <button
                          type="button"
                          className="setlist-icon-button"
                          disabled={position <= 0}
                          onClick={() => reorderSetlistSlot (position, position - 1)}
                          aria-label={`Move ${slot.songTitle} up`}
                        >
                          ▲
                        </button>
                        <button
                          type="button"
                          className="setlist-icon-button"
                          disabled={position >= slots.length - 1}
                          onClick={() => reorderSetlistSlot (position, position + 1)}
                          aria-label={`Move ${slot.songTitle} down`}
                        >
                          ▼
                        </button>
                        <button
                          type="button"
                          className="setlist-icon-button remove"
                          disabled={slots.length <= 1}
                          onClick={() => removeSetlistSlot (position)}
                          aria-label={`Remove ${slot.songTitle}`}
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
                <span className="preset-empty-badge">NO CUES</span>
                <p className="preset-empty-text">
                  Add the current patch to begin building a live setlist.
                </p>
              </div>
            )}
        </div>
      </div>
    </section>
  );
}
