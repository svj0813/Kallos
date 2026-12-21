#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>

//==============================================================================
// Scale-locked Ambient Arp / Chord engine (sample-accurate, RT-safe).
// - Modes: Off, Chord Strum, Up, Down, Up/Down, Ambient Cascade
// - Host PPQ sync with 120 BPM internal fallback when transport/PPQ unavailable.
// - Tracks generated notes to prevent stuck notes on mode/key/release changes.
//==============================================================================
class AmbientArpEngine
{
public:
    enum Mode { off = 0, chordStrum, up, down, upDown, ambientCascade, numModes };
    enum Rate { r1_4 = 0, r1_8, r1_8d, r1_16, numRates };
    enum Voicing { octaves = 0, open5ths, sus2Add9, numVoicings };

    struct Settings
    {
        int    mode = off;
        int    rate = r1_8;
        int    voicing = octaves;
        float  strumMs = 18.0f;
        int    keyIndex = 0; // 0=C ... 11=B (matches DRONE_KEY)
        double bpm = 120.0;
        bool   hostPlaying = false;
        double ppqPosition = 0.0;
        bool   hasPpq = false;
    };

    void prepare (double sr)
    {
        sampleRate = (sr > 0.0 ? sr : 44100.0);
        reset();
    }

    void reset()
    {
        for (auto& n : heldNotes) n.active = false;
        heldCount = 0;
        for (auto& g : generated) g.active = false;
        generatedCount = 0;
        stepIndex = 0;
        directionUp = true;
        phaseSamples = 0.0;
        lastPpq = -1.0e9;
        lastMode = -1;
        lastVoicing = -1;
        lastKey = -999;
        lastRate = -1;
    }

    // Emits generated note-offs for all active generated notes into out buffer.
    void releaseAllGenerated (juce::MidiBuffer& out, int samplePos)
    {
        const int pos = juce::jlimit (0, 8192, samplePos);
        for (auto& g : generated)
        {
            if (! g.active) continue;
            out.addEvent (juce::MidiMessage::noteOff (g.ch, g.note), pos);
            g.active = false;
        }
        generatedCount = 0;
    }

    void process (const juce::MidiBuffer& in, juce::MidiBuffer& out, int numSamples, const Settings& s)
    {
        out.clear();
        if (numSamples <= 0)
            return;

        const int mode = juce::jlimit (0, (int) numModes - 1, s.mode);
        const int rate = juce::jlimit (0, (int) numRates - 1, s.rate);
        const int voicing = juce::jlimit (0, (int) numVoicings - 1, s.voicing);
        const int keyIndex = juce::jlimit (0, 11, s.keyIndex);
        const int strumSamples = juce::jlimit (0, (int) (sampleRate * 0.080),
            (int) std::round ((double) juce::jlimit (0.0f, 80.0f, s.strumMs) * 0.001 * sampleRate));
        const double bpm = juce::jlimit (20.0, 300.0, (s.bpm > 0.0 ? s.bpm : 120.0));
        const double stepBeats = rateToBeats (rate);
        const double samplesPerStep = juce::jmax (1.0, (sampleRate * 60.0 / bpm) * stepBeats);

        // Host PPQ sync (when available): lock phase to transport PPQ at block start.
        // Fallback: internal 120 BPM clock (bpm already defaulted by caller).
        if (s.hasPpq)
        {
            const bool jumped = (lastPpq > -1.0e8) && (std::abs (s.ppqPosition - lastPpq) > (stepBeats * 4.0 + 1.0));
            if (jumped || lastPpq < -1.0e8)
            {
                // Re-sync phase to PPQ on locate/loop/start.
                const double beatPhase = positiveFmod (s.ppqPosition, stepBeats);
                phaseSamples = (beatPhase / stepBeats) * samplesPerStep;
            }
            lastPpq = s.ppqPosition;
        }
        else
        {
            lastPpq = -1.0e9;
        }

        // Handle setting changes that would otherwise cause stuck notes.
        const bool settingsChanged = (mode != lastMode) || (voicing != lastVoicing) || (keyIndex != lastKey) || (rate != lastRate);
        if (settingsChanged)
        {
            releaseAllGenerated (out, 0);
            stepIndex = 0;
            directionUp = true;
            // Keep phase so timing feels continuous; but ensure no stale pool.
            rebuildArpPool (voicing, keyIndex);
        }
        lastMode = mode; lastVoicing = voicing; lastKey = keyIndex; lastRate = rate;

        // Collect incoming note events (sample-accurate) and pass through non-note MIDI.
        struct InEvent { int sample = 0; bool noteOn = false; bool noteOff = false; int note = 60; int vel = 0; int ch = 1; };
        std::array<InEvent, 256> events {};
        int eventCount = 0;

        for (const auto meta : in)
        {
            const auto msg = meta.getMessage();
            const int pos = juce::jlimit (0, numSamples - 1, meta.samplePosition);
            if (msg.isNoteOn())
            {
                if (eventCount < (int) events.size())
                    events[(size_t) eventCount++] = { pos, true, false, msg.getNoteNumber(), msg.getVelocity(), msg.getChannel() };
            }
            else if (msg.isNoteOff())
            {
                if (eventCount < (int) events.size())
                    events[(size_t) eventCount++] = { pos, false, true, msg.getNoteNumber(), 0, msg.getChannel() };
            }
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            {
                releaseAllGenerated (out, pos);
                clearHeld();
                out.addEvent (msg, pos);
            }
            else
            {
                // Pass through CC/pitchbend/etc.
                out.addEvent (msg, pos);
            }
        }

        // Stable sort by sample (insertion sort, small N)
        for (int i = 1; i < eventCount; ++i)
        {
            auto tmp = events[(size_t) i];
            int j = i - 1;
            while (j >= 0 && events[(size_t) j].sample > tmp.sample)
            {
                events[(size_t) (j + 1)] = events[(size_t) j];
                --j;
            }
            events[(size_t) (j + 1)] = tmp;
        }

        int cursor = 0;
        auto advanceTo = [&] (int nextSample)
        {
            nextSample = juce::jlimit (0, numSamples, nextSample);
            if (mode == off || mode == chordStrum)
            {
                cursor = nextSample;
                return;
            }
            // Arp modes: advance sample-accurately and fire on step boundaries.
            while (cursor < nextSample)
            {
                const int remaining = nextSample - cursor;
                const double toBoundary = samplesPerStep - phaseSamples;
                const int stepSamp = juce::jmax (1, (int) std::ceil (toBoundary - 1.0e-9));
                if (stepSamp > remaining)
                {
                    phaseSamples += (double) remaining;
                    cursor = nextSample;
                    break;
                }

                // Advance to boundary.
                cursor += stepSamp;
                phaseSamples += (double) stepSamp;
                if (phaseSamples >= samplesPerStep - 1.0e-9)
                {
                    phaseSamples = std::fmod (phaseSamples, samplesPerStep);
                    if (phaseSamples < 0.0) phaseSamples = 0.0;
                    const int trigPos = juce::jmin (numSamples - 1, cursor);
                    triggerArpStep (out, trigPos, mode, voicing, keyIndex, strumSamples, numSamples);
                }
            }
            cursor = nextSample;
        };

        for (int i = 0; i < eventCount; ++i)
        {
            const auto& ev = events[(size_t) i];
            advanceTo (ev.sample);

            if (ev.noteOn)
            {
                if (mode == off)
                {
                    out.addEvent (juce::MidiMessage::noteOn (ev.ch, ev.note, (juce::uint8) juce::jlimit (1, 127, ev.vel)), ev.sample);
                    addHeld (ev.note, ev.vel, ev.ch);
                }
                else
                {
                    removeHeld (ev.note, ev.ch);
                    addHeld (ev.note, ev.vel, ev.ch);

                    if (mode == chordStrum)
                    {
                        emitChord (out, ev.sample, ev.note, ev.vel, ev.ch, voicing, keyIndex, strumSamples, numSamples, true);
                    }
                    else
                    {
                        // Arp: rebuild pool; if this is first note, trigger immediately for responsiveness.
                        rebuildArpPool (voicing, keyIndex);
                        if (countHeld() == 1)
                        {
                            stepIndex = 0;
                            directionUp = true;
                            phaseSamples = 0.0; // start a fresh step cycle on first note
                            triggerArpStep (out, ev.sample, mode, voicing, keyIndex, strumSamples, numSamples);
                        }
                    }
                }
            }
            else if (ev.noteOff)
            {
                if (mode == off)
                {
                    out.addEvent (juce::MidiMessage::noteOff (ev.ch, ev.note), ev.sample);
                    removeHeld (ev.note, ev.ch);
                }
                else if (mode == chordStrum)
                {
                    releaseGeneratedForSource (out, ev.sample, ev.note, ev.ch);
                    removeHeld (ev.note, ev.ch);
                }
                else
                {
                    // Arp: stop generating this source's contribution.
                    removeHeld (ev.note, ev.ch);
                    releaseGeneratedForSource (out, ev.sample, ev.note, ev.ch);
                    rebuildArpPool (voicing, keyIndex);
                    if (countHeld() == 0)
                    {
                        releaseAllGenerated (out, ev.sample);
                        stepIndex = 0;
                        phaseSamples = 0.0;
                    }
                }
            }
        }

        advanceTo (numSamples);

        // Safety: if no held notes remain in arp/strum mode, ensure no hanging generated notes.
        if (mode != off && countHeld() == 0 && generatedCount > 0)
            releaseAllGenerated (out, juce::jmax (0, numSamples - 1));
    }

private:
    struct HeldNote { bool active = false; int note = 60; int vel = 100; int ch = 1; };
    struct GenNote   { bool active = false; int note = 60; int ch = 1; int sourceNote = 60; };

    static constexpr int maxHeld = 16;
    static constexpr int maxGen  = 64;
    static constexpr int maxPool = 32;

    std::array<HeldNote, maxHeld> heldNotes {};
    int heldCount = 0;
    std::array<GenNote, maxGen> generated {};
    int generatedCount = 0;

    std::array<int, maxPool> arpPoolNotes {};
    std::array<int, maxPool> arpPoolSource {};
    std::array<int, maxPool> arpPoolVel {};
    std::array<int, maxPool> arpPoolCh {};
    int arpPoolSize = 0;

    int stepIndex = 0;
    bool directionUp = true;
    double phaseSamples = 0.0;
    double lastPpq = -1.0e9;

    int lastMode = -1;
    int lastVoicing = -1;
    int lastKey = -999;
    int lastRate = -1;

    double sampleRate = 44100.0;

    static double positiveFmod (double v, double m)
    {
        if (m <= 0.0) return 0.0;
        double r = std::fmod (v, m);
        if (r < 0.0) r += m;
        return r;
    }

    static double rateToBeats (int rate)
    {
        switch (rate)
        {
            case r1_4:  return 1.0;
            case r1_8d: return 0.75;
            case r1_16: return 0.25;
            case r1_8:
            default:    return 0.5;
        }
    }

    static int snapToScale (int note, int keyIndex)
    {
        // Major scale degrees relative to selected KEY (scale-locked).
        static constexpr std::array<int, 7> scale { 0, 2, 4, 5, 7, 9, 11 };
        const int rel = ((note % 12) - keyIndex + 120) % 12;
        int best = 0;
        int bestDist = 99;
        for (int deg : scale)
        {
            int dist = std::abs (rel - deg);
            dist = std::min (dist, 12 - dist);
            if (dist < bestDist) { bestDist = dist; best = deg; }
        }
        int base = note - rel;
        int snapped = base + best;
        if (snapped - note > 6) snapped -= 12;
        if (note - snapped > 6) snapped += 12;
        return juce::jlimit (0, 127, snapped);
    }

    static void buildVoicingIntervals (int voicing, std::array<int, 6>& out, int& count)
    {
        count = 0;
        auto push = [&] (int v) { if (count < (int) out.size()) out[(size_t) count++] = v; };
        switch (voicing)
        {
            case open5ths: push (0); push (7); push (12); push (19); break;
            case sus2Add9: push (0); push (2); push (7); push (14); break;
            case octaves:
            default:       push (0); push (12); push (24); break;
        }
    }

    void clearHeld()
    {
        for (auto& n : heldNotes) n.active = false;
        heldCount = 0;
    }

    int countHeld() const
    {
        int c = 0; for (auto& n : heldNotes) if (n.active) ++c; return c;
    }

    void addHeld (int note, int vel, int ch)
    {
        for (auto& n : heldNotes)
        {
            if (n.active && n.note == note && n.ch == ch) { n.vel = vel; return; }
        }
        for (auto& n : heldNotes)
        {
            if (! n.active) { n.active = true; n.note = note; n.vel = vel; n.ch = ch; ++heldCount; return; }
        }
        // steal first active
        for (auto& n : heldNotes)
        {
            if (n.active) { n.note = note; n.vel = vel; n.ch = ch; return; }
        }
    }

    void removeHeld (int note, int ch)
    {
        for (auto& n : heldNotes)
        {
            if (n.active && n.note == note && n.ch == ch) { n.active = false; heldCount = std::max (0, heldCount - 1); return; }
        }
    }

    bool hasGenerated (int note, int ch) const
    {
        for (auto& g : generated) if (g.active && g.note == note && g.ch == ch) return true;
        return false;
    }

    void addGenerated (int note, int ch, int sourceNote)
    {
        if (hasGenerated (note, ch)) return;
        for (auto& g : generated)
        {
            if (! g.active) { g.active = true; g.note = note; g.ch = ch; g.sourceNote = sourceNote; ++generatedCount; return; }
        }
    }

    void releaseGeneratedForSource (juce::MidiBuffer& out, int samplePos, int sourceNote, int ch)
    {
        const int pos = juce::jlimit (0, 8192, samplePos);
        for (auto& g : generated)
        {
            if (g.active && g.sourceNote == sourceNote && g.ch == ch)
            {
                out.addEvent (juce::MidiMessage::noteOff (g.ch, g.note), pos);
                g.active = false;
                generatedCount = std::max (0, generatedCount - 1);
            }
        }
    }

    void emitChord (juce::MidiBuffer& out, int samplePos, int sourceNote, int vel, int ch,
                    int voicing, int keyIndex, int strumSamples, int numSamples, bool trackSource)
    {
        std::array<int, 6> intervals {}; int intervalCount = 0;
        buildVoicingIntervals (voicing, intervals, intervalCount);

        const int root = snapToScale (sourceNote, keyIndex);
        int emitted = 0;
        for (int i = 0; i < intervalCount; ++i)
        {
            int n = snapToScale (root + intervals[(size_t) i], keyIndex);
            n = juce::jlimit (0, 127, n);
            // Avoid duplicate notes in same chord.
            bool dup = false;
            for (int k = 0; k < i; ++k)
            {
                int prev = juce::jlimit (0, 127, snapToScale (root + intervals[(size_t) k], keyIndex));
                if (prev == n) { dup = true; break; }
            }
            if (dup) continue;

            const int pos = juce::jlimit (0, numSamples - 1, samplePos + emitted * strumSamples);
            const int v = juce::jlimit (1, 127, vel - emitted * 3); // slight humanize
            out.addEvent (juce::MidiMessage::noteOn (ch, n, (juce::uint8) v), pos);
            if (trackSource)
                addGenerated (n, ch, sourceNote);
            ++emitted;
        }
    }

    void rebuildArpPool (int voicing, int keyIndex)
    {
        arpPoolSize = 0;
        std::array<int, 6> intervals {}; int intervalCount = 0;
        buildVoicingIntervals (voicing, intervals, intervalCount);

        // Collect held notes in order.
        for (auto& h : heldNotes)
        {
            if (! h.active) continue;
            const int root = snapToScale (h.note, keyIndex);
            for (int i = 0; i < intervalCount; ++i)
            {
                if (arpPoolSize >= maxPool) break;
                int n = juce::jlimit (0, 127, snapToScale (root + intervals[(size_t) i], keyIndex));
                // dedupe (same pitch+channel)
                bool dup = false;
                for (int k = 0; k < arpPoolSize; ++k)
                    if (arpPoolNotes[(size_t) k] == n && arpPoolCh[(size_t) k] == h.ch) { dup = true; break; }
                if (dup) continue;
                arpPoolNotes[(size_t) arpPoolSize] = n;
                arpPoolSource[(size_t) arpPoolSize] = h.note;
                arpPoolVel[(size_t) arpPoolSize] = h.vel;
                arpPoolCh[(size_t) arpPoolSize] = h.ch;
                ++arpPoolSize;
            }
        }

        // Sort pool by note for musical up/down order.
        for (int i = 1; i < arpPoolSize; ++i)
        {
            const int n = arpPoolNotes[(size_t) i];
            const int src = arpPoolSource[(size_t) i];
            const int v = arpPoolVel[(size_t) i];
            const int c = arpPoolCh[(size_t) i];
            int j = i - 1;
            while (j >= 0 && arpPoolNotes[(size_t) j] > n)
            {
                arpPoolNotes[(size_t) (j + 1)] = arpPoolNotes[(size_t) j];
                arpPoolSource[(size_t) (j + 1)] = arpPoolSource[(size_t) j];
                arpPoolVel[(size_t) (j + 1)] = arpPoolVel[(size_t) j];
                arpPoolCh[(size_t) (j + 1)] = arpPoolCh[(size_t) j];
                --j;
            }
            arpPoolNotes[(size_t) (j + 1)] = n;
            arpPoolSource[(size_t) (j + 1)] = src;
            arpPoolVel[(size_t) (j + 1)] = v;
            arpPoolCh[(size_t) (j + 1)] = c;
        }

        if (arpPoolSize <= 0) stepIndex = 0;
        else stepIndex = juce::jlimit (0, arpPoolSize - 1, stepIndex);
    }

    void triggerArpStep (juce::MidiBuffer& out, int samplePos, int mode, int voicing, int keyIndex,
                         int strumSamples, int numSamples)
    {
        if (countHeld() == 0) return;
        rebuildArpPool (voicing, keyIndex);
        if (arpPoolSize <= 0) return;

        // Turn off previous generated arp notes (short gate) to avoid pile-up/stuck notes.
        releaseAllGenerated (out, samplePos);

        if (arpPoolSize == 1) { stepIndex = 0; directionUp = true; }
        else stepIndex = juce::jlimit (0, arpPoolSize - 1, stepIndex);

        const int idx = juce::jlimit (0, arpPoolSize - 1, stepIndex);
        const int note = arpPoolNotes[(size_t) idx];
        const int src  = arpPoolSource[(size_t) idx];
        const int vel  = arpPoolVel[(size_t) idx];
        const int ch   = arpPoolCh[(size_t) idx];

        const int pos = juce::jlimit (0, numSamples - 1, samplePos);
        out.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) juce::jlimit (1, 127, vel)), pos);
        addGenerated (note, ch, src);

        // Ambient Cascade: add a soft scale-locked fifth tail (slightly delayed/humanized).
        if (mode == ambientCascade)
        {
            const int tail = juce::jlimit (0, 127, snapToScale (note + 7, keyIndex));
            if (tail != note && ! hasGenerated (tail, ch))
            {
                const int delay = juce::jlimit (0, numSamples - 1, (strumSamples > 0 ? strumSamples : (int) (sampleRate * 0.02)));
                const int tpos = juce::jlimit (0, numSamples - 1, pos + delay);
                out.addEvent (juce::MidiMessage::noteOn (ch, tail, (juce::uint8) juce::jlimit (1, 127, vel - 18)), tpos);
                addGenerated (tail, ch, src);
            }
        }

        // Advance step index for next trigger.
        if (mode == up || mode == ambientCascade)
        {
            stepIndex = (idx + 1) % arpPoolSize;
        }
        else if (mode == down)
        {
            stepIndex = (idx - 1 + arpPoolSize) % arpPoolSize;
        }
        else if (mode == upDown)
        {
            if (arpPoolSize <= 1)
            {
                stepIndex = 0;
            }
            else if (directionUp)
            {
                if (idx >= arpPoolSize - 1) { directionUp = false; stepIndex = arpPoolSize - 2; }
                else stepIndex = idx + 1;
            }
            else
            {
                if (idx <= 0) { directionUp = true; stepIndex = 1; }
                else stepIndex = idx - 1;
            }
        }
        else
        {
            // Fallback
            stepIndex = (idx + 1) % juce::jmax (1, arpPoolSize);
        }
    }
};
