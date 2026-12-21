#pragma once
#include <JuceHeader.h>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

struct HaloPreset
{
    juce::String name;
    juce::String category;   // "FACTORY", "PRO", or "USER"
    juce::String pack;       // "FACTORY", "PRO // NOCTURNE", "PRO // AETHER", "USER"
    juce::String bank;       // legacy alias kept for compatibility
    juce::String subtitle;   // short tonal description shown in browser
    juce::String tags;       // comma-separated mood / texture tags
    bool isPremium = false;  // metadata only: all 22 factory presets stay unlocked for testing
    juce::File   file;
    uint32_t uiAccentArgb = 0; // per-patch Morph Pad / browser theme tint
    std::vector<std::pair<juce::String, float>> values;
};

namespace HaloPresetDetail
{
using ParamValues = std::vector<std::pair<juce::String, float>>;
using Overrides   = std::initializer_list<std::pair<const char*, float>>;

inline void setParam (ParamValues& values, const juce::String& id, float value)
{
    for (auto& kv : values)
    {
        if (kv.first == id)
        {
            kv.second = value;
            return;
        }
    }
    values.emplace_back (id, value);
}

// Canonical studio patch. Every sound-shaping parameter is present, so preset
// changes are complete and cannot inherit stale ARP / morph / mixer values.
inline ParamValues basePatch()
{
    return {
        { "MASTER_VOL", 0.84f },
        { "DRONE_OCTAVE", 1.0f }, { "DRONE_LEVEL", 0.70f },
        { "OSC_A_TABLE", 2.0f }, { "OSC_A_POS", 0.55f }, { "OSC_A_WARP_MODE", 1.0f }, { "OSC_A_WARP", 0.16f }, { "OSC_A_LEVEL", 0.82f },
        { "OSC_B_TABLE", 1.0f }, { "OSC_B_POS", 0.55f }, { "OSC_B_OCT", 1.0f }, { "OSC_B_LEVEL", 0.64f }, { "AIR_NOISE", 0.10f },
        { "FILTER_MODE", 1.0f }, { "MORPH_X", 0.55f }, { "MORPH_Y", 0.60f }, { "SYNTH_RES", 0.20f }, { "SYNTH_DRIVE", 0.14f },
        { "FILTER_ENV_AMT", 0.30f }, { "LFO1_RATE", 0.28f }, { "LFO1_SHAPE", 0.0f }, { "LFO1_WT_AMT", 0.24f },
        { "LFO2_RATE", 0.16f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.16f },
        { "SHIMMER_AMT", 0.45f }, { "AMBIENCE_DECAY", 0.90f }, { "SPACE_WARP", 0.82f }, { "SPACE_MOD", 0.55f },
        { "SPACE_DAMP", 0.44f }, { "AMBIENCE_MIX", 0.58f },
        { "VOICE_SUB", 0.38f }, { "VOICE_ROOT", 0.82f }, { "VOICE_FIFTH", 0.72f }, { "VOICE_OCT", 0.68f },
        { "VOICE_NINTH", 0.30f }, { "VOICE_HIGH", 0.16f },
        { "SYNTH_DETUNE", 0.46f }, { "SYNTH_WIDTH", 0.92f }, { "SYNTH_GLIDE", 0.55f },
        { "SYNTH_ATTACK", 0.35f }, { "SYNTH_RELEASE", 2.10f },
        { "ARP_MODE", 0.0f }, { "ARP_RATE", 1.0f }, { "ARP_VOICING", 0.0f }, { "ARP_STRUM_MS", 18.0f }
    };
}

inline HaloPreset makePatch (const char* name, const char* category, const char* pack,
                             const char* subtitle, const char* tags, bool premium,
                             uint32_t accent, Overrides overrides)
{
    HaloPreset p;
    p.name = name;
    p.category = category;
    p.pack = pack;
    p.bank = pack;
    p.subtitle = subtitle;
    p.tags = tags;
    p.isPremium = premium;
    p.uiAccentArgb = accent;
    p.values = basePatch();
    for (const auto& kv : overrides)
        setParam (p.values, kv.first, kv.second);
    return p;
}

// Audited gain-staging / mapping table. Applied to all 22 patches so legacy
// factory patches and the new signatures share the same loudness ceiling,
// controlled sub energy, musical Morph corners and explicit ARP defaults.
inline void finalizePresetList (std::vector<HaloPreset>& presets)
{
    static constexpr std::array<uint32_t, 22> accents {{
        0xffE8A84C, 0xffEBCB8B, 0xffC98A55, 0xffD69A7A, 0xff7FC8D9, 0xffC88B4A,
        0xffA98BD3, 0xff5BA4CF, 0xffD8C39A, 0xffC6A7A1, 0xffF0B95C, 0xff6E8DB8,
        0xffE3A857, 0xffF5C66B, 0xff5E7FB5, 0xffD69A5A, 0xff8FD8C7, 0xffE8D2B0,
        0xff9AA8E8, 0xffA7D7EA, 0xff7B6FA8, 0xff6FC7C1
    }};

    // 0.80 - 0.84 keeps patch-to-patch level movement inside ~0.4 dB.
    static constexpr std::array<float, 22> masterTrims {{
        0.84f, 0.83f, 0.82f, 0.83f, 0.84f, 0.84f, 0.83f, 0.80f, 0.83f, 0.84f, 0.82f,
        0.80f, 0.84f, 0.82f, 0.80f, 0.84f, 0.82f, 0.84f, 0.82f, 0.80f, 0.80f, 0.82f
    }};

    static constexpr std::array<std::pair<float, float>, 22> morphTargets {{
        { 0.62f, 0.62f }, { 0.30f, 0.72f }, { 0.78f, 0.46f }, { 0.36f, 0.42f },
        { 0.80f, 0.76f }, { 0.28f, 0.34f }, { 0.42f, 0.58f }, { 0.22f, 0.28f },
        { 0.68f, 0.66f }, { 0.52f, 0.80f }, { 0.72f, 0.84f }, { 0.24f, 0.52f },
        { 0.58f, 0.68f }, { 0.72f, 0.86f }, { 0.20f, 0.24f }, { 0.46f, 0.54f },
        { 0.78f, 0.72f }, { 0.40f, 0.62f }, { 0.66f, 0.78f }, { 0.82f, 0.90f },
        { 0.18f, 0.32f }, { 0.88f, 0.58f }
    }};

    static constexpr std::array<float, 22> droneLevels {{
        0.70f, 0.70f, 0.72f, 0.70f, 0.64f, 0.68f, 0.66f, 0.66f, 0.70f, 0.64f, 0.72f,
        0.68f, 0.70f, 0.68f, 0.72f, 0.68f, 0.60f, 0.62f, 0.66f, 0.70f, 0.66f, 0.70f
    }};

    // Keeps the low end articulate; even the sub-heavy patches stay below
    // the old 0.88 sub setting that could stack with OSC_B_OCT = -1.
    static constexpr std::array<float, 22> subLevels {{
        0.30f, 0.42f, 0.52f, 0.44f, 0.18f, 0.48f, 0.44f, 0.72f, 0.30f, 0.24f, 0.36f,
        0.58f, 0.34f, 0.26f, 0.74f, 0.42f, 0.22f, 0.30f, 0.28f, 0.30f, 0.66f, 0.38f
    }};

    static constexpr std::array<float, 22> wetMixes {{
        0.60f, 0.62f, 0.56f, 0.58f, 0.60f, 0.54f, 0.56f, 0.50f, 0.58f, 0.58f, 0.62f,
        0.64f, 0.58f, 0.64f, 0.48f, 0.56f, 0.52f, 0.54f, 0.58f, 0.66f, 0.60f, 0.62f
    }};

    // 0 = OFF, 1 = CHORD STRUM, 2 = UP, 5 = AMBIENT CASCADE.
    static constexpr std::array<int, 22> arpModes {{
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 5, 0, 2, 1, 0, 0
    }};
    // 0 = 1/4, 1 = 1/8, 2 = 1/8D.
    static constexpr std::array<int, 22> arpRates {{
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 2, 0, 1, 1
    }};
    // 0 = OCTAVES, 1 = OPEN 5THS, 2 = SUS2 / ADD9.
    static constexpr std::array<int, 22> arpVoicings {{
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 2, 0, 2, 1, 0, 0
    }};
    static constexpr std::array<float, 22> arpStrums {{
        18.0f, 18.0f, 18.0f, 18.0f, 18.0f, 18.0f, 18.0f, 18.0f, 18.0f, 18.0f, 18.0f,
        18.0f, 18.0f, 20.0f, 18.0f, 20.0f, 24.0f, 16.0f, 12.0f, 44.0f, 26.0f, 30.0f
    }};

    for (size_t i = 0; i < presets.size() && i < accents.size(); ++i)
    {
        auto& p = presets[i];
        p.uiAccentArgb = accents[i];

        setParam (p.values, "MASTER_VOL",   masterTrims[i]);
        setParam (p.values, "MORPH_X",      morphTargets[i].first);
        setParam (p.values, "MORPH_Y",      morphTargets[i].second);
        setParam (p.values, "DRONE_LEVEL",  droneLevels[i]);
        setParam (p.values, "VOICE_SUB",    subLevels[i]);
        setParam (p.values, "AMBIENCE_MIX", wetMixes[i]);

        setParam (p.values, "ARP_MODE",     static_cast<float> (arpModes[i]));
        setParam (p.values, "ARP_RATE",     static_cast<float> (arpRates[i]));
        setParam (p.values, "ARP_VOICING",  static_cast<float> (arpVoicings[i]));
        setParam (p.values, "ARP_STRUM_MS", arpStrums[i]);
    }
}
} // namespace HaloPresetDetail

class HaloPresetBank
{
public:
    static juce::File getPresetsRootDir()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("HaloEngine").getChildFile ("Presets");
        dir.getChildFile ("Factory").createDirectory();
        dir.getChildFile ("User").createDirectory();
        return dir;
    }

    static const std::vector<HaloPreset>& getFactoryPresets()
    {
        static const std::vector<HaloPreset> presets = []
        {
            using namespace HaloPresetDetail;
            std::vector<HaloPreset> list = {
                // --------------------------------------------------------------
                // FACTORY // Free core collection (warm, dark, loudness-matched)
                // --------------------------------------------------------------
                { "01 // CRYSTAL KALLOS", "FACTORY", "FACTORY", "FACTORY",
                  "WARM GLASS PAD / FDN CLOUD", "PAD, GLASS, WARM, FDN", false, juce::File(), 0xffE8A84C, {
                    { "MASTER_VOL", 0.84f },
                    { "DRONE_OCTAVE", 1.0f }, { "OSC_A_TABLE", 2.0f }, { "OSC_A_POS", 0.62f }, { "OSC_A_WARP_MODE", 1.0f }, { "OSC_A_WARP", 0.16f }, { "OSC_A_LEVEL", 0.82f },
                    { "OSC_B_TABLE", 2.0f }, { "OSC_B_POS", 0.76f }, { "OSC_B_OCT", 1.0f }, { "OSC_B_LEVEL", 0.70f }, { "AIR_NOISE", 0.14f },
                    { "FILTER_MODE", 1.0f }, { "MORPH_X", 0.62f }, { "MORPH_Y", 0.62f }, { "SYNTH_RES", 0.22f }, { "SYNTH_DRIVE", 0.10f },
                    { "FILTER_ENV_AMT", 0.30f }, { "LFO1_RATE", 0.32f }, { "LFO1_SHAPE", 0.0f }, { "LFO1_WT_AMT", 0.24f },
                    { "LFO2_RATE", 0.16f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.16f },
                    { "SHIMMER_AMT", 0.58f }, { "AMBIENCE_DECAY", 0.90f }, { "SPACE_WARP", 0.82f }, { "SPACE_MOD", 0.58f }, { "SPACE_DAMP", 0.42f }, { "AMBIENCE_MIX", 0.60f },
                    { "VOICE_SUB", 0.30f }, { "VOICE_ROOT", 0.74f }, { "VOICE_FIFTH", 0.70f }, { "VOICE_OCT", 0.72f }, { "VOICE_NINTH", 0.36f }, { "VOICE_HIGH", 0.20f },
                    { "SYNTH_DETUNE", 0.42f }, { "SYNTH_WIDTH", 0.94f }, { "SYNTH_GLIDE", 0.45f }, { "SYNTH_ATTACK", 0.34f }, { "SYNTH_RELEASE", 2.00f }
                }},
                { "02 // CATHEDRAL CHOIR", "FACTORY", "FACTORY", "FACTORY",
                  "VELVET CHOIR / CATHEDRAL TAIL", "CHOIR, PAD, HALL, WARM", false, juce::File(), 0xffEBCB8B, {
                    { "MASTER_VOL", 0.83f },
                    { "DRONE_OCTAVE", 1.0f }, { "OSC_A_TABLE", 1.0f }, { "OSC_A_POS", 0.42f }, { "OSC_A_WARP_MODE", 0.0f }, { "OSC_A_WARP", 0.00f }, { "OSC_A_LEVEL", 0.90f },
                    { "OSC_B_TABLE", 1.0f }, { "OSC_B_POS", 0.72f }, { "OSC_B_OCT", 1.0f }, { "OSC_B_LEVEL", 0.72f }, { "AIR_NOISE", 0.14f },
                    { "FILTER_MODE", 2.0f }, { "MORPH_X", 0.30f }, { "MORPH_Y", 0.72f }, { "SYNTH_RES", 0.26f }, { "SYNTH_DRIVE", 0.16f },
                    { "FILTER_ENV_AMT", 0.34f }, { "LFO1_RATE", 0.24f }, { "LFO1_SHAPE", 0.0f }, { "LFO1_WT_AMT", 0.40f },
                    { "LFO2_RATE", 0.14f }, { "LFO2_SHAPE", 2.0f }, { "LFO2_CUT_AMT", 0.20f },
                    { "SHIMMER_AMT", 0.52f }, { "AMBIENCE_DECAY", 0.93f }, { "SPACE_WARP", 0.88f }, { "SPACE_MOD", 0.64f }, { "SPACE_DAMP", 0.48f }, { "AMBIENCE_MIX", 0.62f },
                    { "VOICE_SUB", 0.42f }, { "VOICE_ROOT", 0.84f }, { "VOICE_FIFTH", 0.74f }, { "VOICE_OCT", 0.72f }, { "VOICE_NINTH", 0.30f }, { "VOICE_HIGH", 0.16f },
                    { "SYNTH_DETUNE", 0.54f }, { "SYNTH_WIDTH", 0.95f }, { "SYNTH_GLIDE", 0.65f }, { "SYNTH_ATTACK", 0.58f }, { "SYNTH_RELEASE", 2.30f }
                }},
                { "03 // SUPERSAW HORIZON", "FACTORY", "FACTORY", "FACTORY",
                  "WARM ANALOG ENSEMBLE / TAPE DRIFT", "STRINGS, ANALOG, WIDE, WARM", false, juce::File(), 0xffC98A55, {
                    { "MASTER_VOL", 0.82f },
                    { "DRONE_OCTAVE", 0.0f }, { "OSC_A_TABLE", 3.0f }, { "OSC_A_POS", 0.70f }, { "OSC_A_WARP_MODE", 1.0f }, { "OSC_A_WARP", 0.30f }, { "OSC_A_LEVEL", 0.82f },
                    { "OSC_B_TABLE", 0.0f }, { "OSC_B_POS", 0.82f }, { "OSC_B_OCT", 1.0f }, { "OSC_B_LEVEL", 0.64f }, { "AIR_NOISE", 0.10f },
                    { "FILTER_MODE", 0.0f }, { "MORPH_X", 0.78f }, { "MORPH_Y", 0.46f }, { "SYNTH_RES", 0.26f }, { "SYNTH_DRIVE", 0.24f },
                    { "FILTER_ENV_AMT", 0.40f }, { "LFO1_RATE", 0.44f }, { "LFO1_SHAPE", 1.0f }, { "LFO1_WT_AMT", 0.30f },
                    { "LFO2_RATE", 0.20f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.24f },
                    { "SHIMMER_AMT", 0.44f }, { "AMBIENCE_DECAY", 0.88f }, { "SPACE_WARP", 0.78f }, { "SPACE_MOD", 0.62f }, { "SPACE_DAMP", 0.46f }, { "AMBIENCE_MIX", 0.56f },
                    { "VOICE_SUB", 0.52f }, { "VOICE_ROOT", 0.86f }, { "VOICE_FIFTH", 0.76f }, { "VOICE_OCT", 0.70f }, { "VOICE_NINTH", 0.28f }, { "VOICE_HIGH", 0.14f },
                    { "SYNTH_DETUNE", 0.68f }, { "SYNTH_WIDTH", 0.96f }, { "SYNTH_GLIDE", 0.35f }, { "SYNTH_ATTACK", 0.40f }, { "SYNTH_RELEASE", 1.90f }
                }},
                { "04 // BOWED CELLO CLOUD", "FACTORY", "FACTORY", "FACTORY",
                  "BOWED CELLO / TAPE SATURATION", "CELLO, STRINGS, TAPE, CINEMATIC", false, juce::File(), 0xffD69A7A, {
                    { "MASTER_VOL", 0.83f },
                    { "DRONE_OCTAVE", 0.0f }, { "OSC_A_TABLE", 4.0f }, { "OSC_A_POS", 0.52f }, { "OSC_A_WARP_MODE", 1.0f }, { "OSC_A_WARP", 0.24f }, { "OSC_A_LEVEL", 0.86f },
                    { "OSC_B_TABLE", 4.0f }, { "OSC_B_POS", 0.78f }, { "OSC_B_OCT", 1.0f }, { "OSC_B_LEVEL", 0.64f }, { "AIR_NOISE", 0.14f },
                    { "FILTER_MODE", 1.0f }, { "MORPH_X", 0.36f }, { "MORPH_Y", 0.42f }, { "SYNTH_RES", 0.26f }, { "SYNTH_DRIVE", 0.24f },
                    { "FILTER_ENV_AMT", 0.32f }, { "LFO1_RATE", 0.28f }, { "LFO1_SHAPE", 2.0f }, { "LFO1_WT_AMT", 0.34f },
                    { "LFO2_RATE", 0.15f }, { "LFO2_SHAPE", 2.0f }, { "LFO2_CUT_AMT", 0.20f },
                    { "SHIMMER_AMT", 0.48f }, { "AMBIENCE_DECAY", 0.91f }, { "SPACE_WARP", 0.84f }, { "SPACE_MOD", 0.56f }, { "SPACE_DAMP", 0.44f }, { "AMBIENCE_MIX", 0.58f },
                    { "VOICE_SUB", 0.44f }, { "VOICE_ROOT", 0.84f }, { "VOICE_FIFTH", 0.74f }, { "VOICE_OCT", 0.66f }, { "VOICE_NINTH", 0.26f }, { "VOICE_HIGH", 0.12f },
                    { "SYNTH_DETUNE", 0.56f }, { "SYNTH_WIDTH", 0.92f }, { "SYNTH_GLIDE", 0.75f }, { "SYNTH_ATTACK", 0.64f }, { "SYNTH_RELEASE", 2.30f }
                }},
                { "05 // CELESTIAL HARP", "FACTORY", "FACTORY", "FACTORY",
                  "FELT HARP / SHIMMER BLOOM", "HARP, BELL, SHIMMER, SOFT", false, juce::File(), 0xff7FC8D9, {
                    { "MASTER_VOL", 0.84f },
                    { "DRONE_OCTAVE", 2.0f }, { "OSC_A_TABLE", 2.0f }, { "OSC_A_POS", 0.84f }, { "OSC_A_WARP_MODE", 3.0f }, { "OSC_A_WARP", 0.20f }, { "OSC_A_LEVEL", 0.78f },
                    { "OSC_B_TABLE", 0.0f }, { "OSC_B_POS", 0.20f }, { "OSC_B_OCT", 0.0f }, { "OSC_B_LEVEL", 0.68f }, { "AIR_NOISE", 0.10f },
                    { "FILTER_MODE", 1.0f }, { "MORPH_X", 0.80f }, { "MORPH_Y", 0.76f }, { "SYNTH_RES", 0.22f }, { "SYNTH_DRIVE", 0.08f },
                    { "FILTER_ENV_AMT", 0.42f }, { "LFO1_RATE", 0.52f }, { "LFO1_SHAPE", 1.0f }, { "LFO1_WT_AMT", 0.28f },
                    { "LFO2_RATE", 0.24f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.16f },
                    { "SHIMMER_AMT", 0.60f }, { "AMBIENCE_DECAY", 0.92f }, { "SPACE_WARP", 0.86f }, { "SPACE_MOD", 0.62f }, { "SPACE_DAMP", 0.40f }, { "AMBIENCE_MIX", 0.60f },
                    { "VOICE_SUB", 0.18f }, { "VOICE_ROOT", 0.68f }, { "VOICE_FIFTH", 0.70f }, { "VOICE_OCT", 0.72f }, { "VOICE_NINTH", 0.36f }, { "VOICE_HIGH", 0.20f },
                    { "SYNTH_DETUNE", 0.44f }, { "SYNTH_WIDTH", 0.95f }, { "SYNTH_GLIDE", 0.30f }, { "SYNTH_ATTACK", 0.10f }, { "SYNTH_RELEASE", 2.20f }
                }},
                { "06 // VELVET SANCTUARY", "FACTORY", "FACTORY", "FACTORY",
                  "DARK WARM PAD / FLAT TAPE", "PAD, DARK, WARM, AMBIENT", false, juce::File(), 0xffC88B4A, {
                    { "MASTER_VOL", 0.84f },
                    { "DRONE_OCTAVE", 0.0f }, { "OSC_A_TABLE", 0.0f }, { "OSC_A_POS", 0.34f }, { "OSC_A_WARP_MODE", 0.0f }, { "OSC_A_WARP", 0.00f }, { "OSC_A_LEVEL", 0.88f },
                    { "OSC_B_TABLE", 1.0f }, { "OSC_B_POS", 0.28f }, { "OSC_B_OCT", 1.0f }, { "OSC_B_LEVEL", 0.66f }, { "AIR_NOISE", 0.08f },
                    { "FILTER_MODE", 0.0f }, { "MORPH_X", 0.28f }, { "MORPH_Y", 0.34f }, { "SYNTH_RES", 0.20f }, { "SYNTH_DRIVE", 0.24f },
                    { "FILTER_ENV_AMT", 0.26f }, { "LFO1_RATE", 0.20f }, { "LFO1_SHAPE", 0.0f }, { "LFO1_WT_AMT", 0.22f },
                    { "LFO2_RATE", 0.12f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.16f },
                    { "SHIMMER_AMT", 0.40f }, { "AMBIENCE_DECAY", 0.86f }, { "SPACE_WARP", 0.74f }, { "SPACE_MOD", 0.52f }, { "SPACE_DAMP", 0.52f }, { "AMBIENCE_MIX", 0.54f },
                    { "VOICE_SUB", 0.48f }, { "VOICE_ROOT", 0.84f }, { "VOICE_FIFTH", 0.72f }, { "VOICE_OCT", 0.62f }, { "VOICE_NINTH", 0.24f }, { "VOICE_HIGH", 0.12f },
                    { "SYNTH_DETUNE", 0.42f }, { "SYNTH_WIDTH", 0.90f }, { "SYNTH_GLIDE", 0.55f }, { "SYNTH_ATTACK", 0.46f }, { "SYNTH_RELEASE", 2.00f }
                }},

                // --------------------------------------------------------------
                // PRO // NOCTURNE // Expansion tier (unlocked for testing)
                // --------------------------------------------------------------
                { "07 // TAPE NOCTURNE", "PRO", "PRO // NOCTURNE", "PRO // NOCTURNE",
                  "NIGHT TAPE PAD / SATURATED WOBBLE", "TAPE, NOCTURNE, PAD, LOFI", true, juce::File(), 0xffA98BD3, {
                    { "MASTER_VOL", 0.83f },
                    { "DRONE_OCTAVE", 1.0f }, { "OSC_A_TABLE", 0.0f }, { "OSC_A_POS", 0.46f }, { "OSC_A_WARP_MODE", 1.0f }, { "OSC_A_WARP", 0.12f }, { "OSC_A_LEVEL", 0.84f },
                    { "OSC_B_TABLE", 1.0f }, { "OSC_B_POS", 0.30f }, { "OSC_B_OCT", 0.0f }, { "OSC_B_LEVEL", 0.64f }, { "AIR_NOISE", 0.08f },
                    { "FILTER_MODE", 0.0f }, { "MORPH_X", 0.42f }, { "MORPH_Y", 0.58f }, { "SYNTH_RES", 0.24f }, { "SYNTH_DRIVE", 0.30f },
                    { "FILTER_ENV_AMT", 0.28f }, { "LFO1_RATE", 0.18f }, { "LFO1_SHAPE", 2.0f }, { "LFO1_WT_AMT", 0.32f },
                    { "LFO2_RATE", 0.13f }, { "LFO2_SHAPE", 2.0f }, { "LFO2_CUT_AMT", 0.22f },
                    { "SHIMMER_AMT", 0.38f }, { "AMBIENCE_DECAY", 0.92f }, { "SPACE_WARP", 0.86f }, { "SPACE_MOD", 0.54f }, { "SPACE_DAMP", 0.50f }, { "AMBIENCE_MIX", 0.56f },
                    { "VOICE_SUB", 0.44f }, { "VOICE_ROOT", 0.82f }, { "VOICE_FIFTH", 0.64f }, { "VOICE_OCT", 0.52f }, { "VOICE_NINTH", 0.24f }, { "VOICE_HIGH", 0.12f },
                    { "SYNTH_DETUNE", 0.50f }, { "SYNTH_WIDTH", 0.90f }, { "SYNTH_GLIDE", 0.72f }, { "SYNTH_ATTACK", 0.70f }, { "SYNTH_RELEASE", 2.40f }
                }},
                { "08 // SUBTERRANEAN DRONE", "PRO", "PRO // NOCTURNE", "PRO // NOCTURNE",
                  "DEEP BASS DRONE / SUB HARMONICS", "DRONE, SUB, DARK, DEEP", true, juce::File(), 0xff5BA4CF, {
                    { "MASTER_VOL", 0.80f },
                    { "DRONE_OCTAVE", 0.0f }, { "OSC_A_TABLE", 0.0f }, { "OSC_A_POS", 0.34f }, { "OSC_A_WARP_MODE", 0.0f }, { "OSC_A_WARP", 0.00f }, { "OSC_A_LEVEL", 0.80f },
                    { "OSC_B_TABLE", 1.0f }, { "OSC_B_POS", 0.20f }, { "OSC_B_OCT", -1.0f }, { "OSC_B_LEVEL", 0.52f }, { "AIR_NOISE", 0.05f },
                    { "FILTER_MODE", 0.0f }, { "MORPH_X", 0.22f }, { "MORPH_Y", 0.28f }, { "SYNTH_RES", 0.22f }, { "SYNTH_DRIVE", 0.22f },
                    { "FILTER_ENV_AMT", 0.18f }, { "LFO1_RATE", 0.12f }, { "LFO1_SHAPE", 0.0f }, { "LFO1_WT_AMT", 0.18f },
                    { "LFO2_RATE", 0.09f }, { "LFO2_SHAPE", 2.0f }, { "LFO2_CUT_AMT", 0.14f },
                    { "SHIMMER_AMT", 0.20f }, { "AMBIENCE_DECAY", 0.94f }, { "SPACE_WARP", 0.90f }, { "SPACE_MOD", 0.50f }, { "SPACE_DAMP", 0.56f }, { "AMBIENCE_MIX", 0.50f },
                    { "VOICE_SUB", 0.72f }, { "VOICE_ROOT", 0.76f }, { "VOICE_FIFTH", 0.40f }, { "VOICE_OCT", 0.32f }, { "VOICE_NINTH", 0.16f }, { "VOICE_HIGH", 0.08f },
                    { "SYNTH_DETUNE", 0.48f }, { "SYNTH_WIDTH", 0.82f }, { "SYNTH_GLIDE", 0.95f }, { "SYNTH_ATTACK", 0.85f }, { "SYNTH_RELEASE", 2.70f }
                }},
                { "09 // ANALOG SOLINA", "PRO", "PRO // NOCTURNE", "PRO // NOCTURNE",
                  "SOLINA ENSEMBLE / BBD CHORUS", "SOLINA, STRINGS, CHORUS, VINTAGE", true, juce::File(), 0xffD8C39A, {
                    { "MASTER_VOL", 0.83f },
                    { "DRONE_OCTAVE", 1.0f }, { "OSC_A_TABLE", 3.0f }, { "OSC_A_POS", 0.36f }, { "OSC_A_WARP_MODE", 1.0f }, { "OSC_A_WARP", 0.08f }, { "OSC_A_LEVEL", 0.84f },
                    { "OSC_B_TABLE", 3.0f }, { "OSC_B_POS", 0.62f }, { "OSC_B_OCT", 0.0f }, { "OSC_B_LEVEL", 0.68f }, { "AIR_NOISE", 0.10f },
                    { "FILTER_MODE", 1.0f }, { "MORPH_X", 0.68f }, { "MORPH_Y", 0.66f }, { "SYNTH_RES", 0.26f }, { "SYNTH_DRIVE", 0.18f },
                    { "FILTER_ENV_AMT", 0.30f }, { "LFO1_RATE", 0.36f }, { "LFO1_SHAPE", 1.0f }, { "LFO1_WT_AMT", 0.24f },
                    { "LFO2_RATE", 0.30f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.18f },
                    { "SHIMMER_AMT", 0.36f }, { "AMBIENCE_DECAY", 0.89f }, { "SPACE_WARP", 0.80f }, { "SPACE_MOD", 0.82f }, { "SPACE_DAMP", 0.42f }, { "AMBIENCE_MIX", 0.58f },
                    { "VOICE_SUB", 0.30f }, { "VOICE_ROOT", 0.82f }, { "VOICE_FIFTH", 0.72f }, { "VOICE_OCT", 0.76f }, { "VOICE_NINTH", 0.40f }, { "VOICE_HIGH", 0.18f },
                    { "SYNTH_DETUNE", 0.68f }, { "SYNTH_WIDTH", 0.96f }, { "SYNTH_GLIDE", 0.55f }, { "SYNTH_ATTACK", 0.48f }, { "SYNTH_RELEASE", 2.10f }
                }},

                // --------------------------------------------------------------
                // PRO // AETHER // Expansion tier (unlocked for testing)
                // --------------------------------------------------------------
                { "10 // DUSTED PIANO CLOUD", "PRO", "PRO // AETHER", "PRO // AETHER",
                  "FELT PIANO / DUSTY SHIMMER CLOUD", "PIANO, FELT, CLOUD, DELICATE", true, juce::File(), 0xffC6A7A1, {
                    { "MASTER_VOL", 0.84f },
                    { "DRONE_OCTAVE", 1.0f }, { "OSC_A_TABLE", 2.0f }, { "OSC_A_POS", 0.20f }, { "OSC_A_WARP_MODE", 3.0f }, { "OSC_A_WARP", 0.08f }, { "OSC_A_LEVEL", 0.80f },
                    { "OSC_B_TABLE", 0.0f }, { "OSC_B_POS", 0.26f }, { "OSC_B_OCT", 0.0f }, { "OSC_B_LEVEL", 0.58f }, { "AIR_NOISE", 0.08f },
                    { "FILTER_MODE", 1.0f }, { "MORPH_X", 0.52f }, { "MORPH_Y", 0.80f }, { "SYNTH_RES", 0.16f }, { "SYNTH_DRIVE", 0.14f },
                    { "FILTER_ENV_AMT", 0.50f }, { "LFO1_RATE", 0.20f }, { "LFO1_SHAPE", 0.0f }, { "LFO1_WT_AMT", 0.14f },
                    { "LFO2_RATE", 0.12f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.14f },
                    { "SHIMMER_AMT", 0.34f }, { "AMBIENCE_DECAY", 0.90f }, { "SPACE_WARP", 0.86f }, { "SPACE_MOD", 0.48f }, { "SPACE_DAMP", 0.46f }, { "AMBIENCE_MIX", 0.58f },
                    { "VOICE_SUB", 0.24f }, { "VOICE_ROOT", 0.82f }, { "VOICE_FIFTH", 0.66f }, { "VOICE_OCT", 0.64f }, { "VOICE_NINTH", 0.32f }, { "VOICE_HIGH", 0.16f },
                    { "SYNTH_DETUNE", 0.34f }, { "SYNTH_WIDTH", 0.88f }, { "SYNTH_GLIDE", 0.25f }, { "SYNTH_ATTACK", 0.06f }, { "SYNTH_RELEASE", 1.80f }
                }},
                { "11 // SOLARIS STRINGS", "PRO", "PRO // AETHER", "PRO // AETHER",
                  "LUSH WARM STRINGS / SOLAR BLOOM", "STRINGS, LUSH, WARM, CINEMATIC", true, juce::File(), 0xffF0B95C, {
                    { "MASTER_VOL", 0.82f },
                    { "DRONE_OCTAVE", 1.0f }, { "OSC_A_TABLE", 4.0f }, { "OSC_A_POS", 0.46f }, { "OSC_A_WARP_MODE", 1.0f }, { "OSC_A_WARP", 0.18f }, { "OSC_A_LEVEL", 0.86f },
                    { "OSC_B_TABLE", 4.0f }, { "OSC_B_POS", 0.76f }, { "OSC_B_OCT", 1.0f }, { "OSC_B_LEVEL", 0.62f }, { "AIR_NOISE", 0.12f },
                    { "FILTER_MODE", 1.0f }, { "MORPH_X", 0.72f }, { "MORPH_Y", 0.84f }, { "SYNTH_RES", 0.20f }, { "SYNTH_DRIVE", 0.16f },
                    { "FILTER_ENV_AMT", 0.32f }, { "LFO1_RATE", 0.28f }, { "LFO1_SHAPE", 0.0f }, { "LFO1_WT_AMT", 0.24f },
                    { "LFO2_RATE", 0.16f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.14f },
                    { "SHIMMER_AMT", 0.54f }, { "AMBIENCE_DECAY", 0.93f }, { "SPACE_WARP", 0.92f }, { "SPACE_MOD", 0.62f }, { "SPACE_DAMP", 0.40f }, { "AMBIENCE_MIX", 0.62f },
                    { "VOICE_SUB", 0.36f }, { "VOICE_ROOT", 0.84f }, { "VOICE_FIFTH", 0.76f }, { "VOICE_OCT", 0.80f }, { "VOICE_NINTH", 0.28f }, { "VOICE_HIGH", 0.16f },
                    { "SYNTH_DETUNE", 0.60f }, { "SYNTH_WIDTH", 0.97f }, { "SYNTH_GLIDE", 0.70f }, { "SYNTH_ATTACK", 0.60f }, { "SYNTH_RELEASE", 2.40f }
                }},
                { "12 // OBSIDIAN HORIZON", "PRO", "PRO // AETHER", "PRO // AETHER",
                  "DARK HORIZON / DEEP FDN TAIL", "DARK, DRONE, DEEP, EVOLVING", true, juce::File(), 0xff6E8DB8, {
                    { "MASTER_VOL", 0.80f },
                    { "DRONE_OCTAVE", 0.0f }, { "OSC_A_TABLE", 0.0f }, { "OSC_A_POS", 0.70f }, { "OSC_A_WARP_MODE", 1.0f }, { "OSC_A_WARP", 0.16f }, { "OSC_A_LEVEL", 0.82f },
                    { "OSC_B_TABLE", 1.0f }, { "OSC_B_POS", 0.14f }, { "OSC_B_OCT", -1.0f }, { "OSC_B_LEVEL", 0.64f }, { "AIR_NOISE", 0.06f },
                    { "FILTER_MODE", 0.0f }, { "MORPH_X", 0.24f }, { "MORPH_Y", 0.52f }, { "SYNTH_RES", 0.28f }, { "SYNTH_DRIVE", 0.26f },
                    { "FILTER_ENV_AMT", 0.24f }, { "LFO1_RATE", 0.16f }, { "LFO1_SHAPE", 2.0f }, { "LFO1_WT_AMT", 0.32f },
                    { "LFO2_RATE", 0.11f }, { "LFO2_SHAPE", 2.0f }, { "LFO2_CUT_AMT", 0.16f },
                    { "SHIMMER_AMT", 0.42f }, { "AMBIENCE_DECAY", 0.96f }, { "SPACE_WARP", 0.96f }, { "SPACE_MOD", 0.58f }, { "SPACE_DAMP", 0.58f }, { "AMBIENCE_MIX", 0.64f },
                    { "VOICE_SUB", 0.58f }, { "VOICE_ROOT", 0.84f }, { "VOICE_FIFTH", 0.58f }, { "VOICE_OCT", 0.46f }, { "VOICE_NINTH", 0.20f }, { "VOICE_HIGH", 0.10f },
                    { "SYNTH_DETUNE", 0.52f }, { "SYNTH_WIDTH", 0.94f }, { "SYNTH_GLIDE", 0.85f }, { "SYNTH_ATTACK", 0.80f }, { "SYNTH_RELEASE", 2.90f }
                }},

                // --------------------------------------------------------------
                // PHASE 2 // Signature patches 13 - 22 (all unlocked for testing)
                // --------------------------------------------------------------
                makePatch ("13 // ANTHEM SWELL PAD", "FACTORY", "FACTORY",
                           "WARM WORSHIP FOUNDATION / +12 +7 BLOOM", "PAD, WORSHIP, WARM, SHIMMER", false, 0xffE3A857, {
                    { "OSC_A_TABLE", 1.0f }, { "OSC_A_POS", 0.48f }, { "OSC_A_WARP_MODE", 0.0f }, { "OSC_A_WARP", 0.00f }, { "OSC_A_LEVEL", 0.86f },
                    { "OSC_B_TABLE", 1.0f }, { "OSC_B_POS", 0.62f }, { "OSC_B_OCT", 0.0f }, { "OSC_B_LEVEL", 0.64f },
                    { "FILTER_MODE", 1.0f }, { "SYNTH_RES", 0.18f }, { "SYNTH_DRIVE", 0.10f }, { "FILTER_ENV_AMT", 0.26f },
                    { "LFO1_RATE", 0.20f }, { "LFO1_SHAPE", 0.0f }, { "LFO1_WT_AMT", 0.28f },
                    { "LFO2_RATE", 0.12f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.12f },
                    { "SHIMMER_AMT", 0.52f }, { "AMBIENCE_DECAY", 0.92f }, { "SPACE_WARP", 0.84f }, { "SPACE_MOD", 0.52f }, { "SPACE_DAMP", 0.46f },
                    { "VOICE_ROOT", 0.86f }, { "VOICE_FIFTH", 0.74f }, { "VOICE_OCT", 0.70f }, { "VOICE_NINTH", 0.28f }, { "VOICE_HIGH", 0.14f },
                    { "SYNTH_DETUNE", 0.42f }, { "SYNTH_WIDTH", 0.90f }, { "SYNTH_GLIDE", 0.60f }, { "SYNTH_ATTACK", 0.72f }, { "SYNTH_RELEASE", 2.60f }
                }),
                makePatch ("14 // GOLDEN HOUR SHIMMER", "PRO", "PRO // AETHER",
                           "LUMINOUS UPPER HARMONIC CLOUD", "SHIMMER, AMBER, LUSH, FDN", true, 0xffF5C66B, {
                    { "OSC_A_TABLE", 2.0f }, { "OSC_A_POS", 0.72f }, { "OSC_A_WARP_MODE", 1.0f }, { "OSC_A_WARP", 0.22f }, { "OSC_A_LEVEL", 0.80f },
                    { "OSC_B_TABLE", 2.0f }, { "OSC_B_POS", 0.84f }, { "OSC_B_OCT", 1.0f }, { "OSC_B_LEVEL", 0.70f }, { "AIR_NOISE", 0.16f },
                    { "FILTER_MODE", 1.0f }, { "SYNTH_RES", 0.16f }, { "SYNTH_DRIVE", 0.08f }, { "FILTER_ENV_AMT", 0.38f },
                    { "LFO1_RATE", 0.34f }, { "LFO1_SHAPE", 0.0f }, { "LFO1_WT_AMT", 0.34f },
                    { "LFO2_RATE", 0.18f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.18f },
                    { "SHIMMER_AMT", 0.68f }, { "AMBIENCE_DECAY", 0.94f }, { "SPACE_WARP", 0.88f }, { "SPACE_MOD", 0.64f }, { "SPACE_DAMP", 0.34f },
                    { "VOICE_ROOT", 0.80f }, { "VOICE_FIFTH", 0.76f }, { "VOICE_OCT", 0.74f }, { "VOICE_NINTH", 0.38f }, { "VOICE_HIGH", 0.22f },
                    { "SYNTH_DETUNE", 0.50f }, { "SYNTH_WIDTH", 0.96f }, { "SYNTH_GLIDE", 0.48f }, { "SYNTH_ATTACK", 0.46f }, { "SYNTH_RELEASE", 2.50f }
                }),
                makePatch ("15 // SUB-OCTAVE MONOLITH", "FACTORY", "FACTORY",
                           "DEEP CINEMATIC LOW-END BED", "SUB, DRONE, CINEMATIC, DARK", false, 0xff5E7FB5, {
                    { "DRONE_OCTAVE", 0.0f },
                    { "OSC_A_TABLE", 0.0f }, { "OSC_A_POS", 0.30f }, { "OSC_A_WARP_MODE", 0.0f }, { "OSC_A_WARP", 0.00f }, { "OSC_A_LEVEL", 0.84f },
                    { "OSC_B_TABLE", 0.0f }, { "OSC_B_POS", 0.22f }, { "OSC_B_OCT", -1.0f }, { "OSC_B_LEVEL", 0.52f }, { "AIR_NOISE", 0.04f },
                    { "FILTER_MODE", 0.0f }, { "SYNTH_RES", 0.20f }, { "SYNTH_DRIVE", 0.20f }, { "FILTER_ENV_AMT", 0.16f },
                    { "LFO1_RATE", 0.12f }, { "LFO1_SHAPE", 2.0f }, { "LFO1_WT_AMT", 0.14f },
                    { "LFO2_RATE", 0.08f }, { "LFO2_SHAPE", 2.0f }, { "LFO2_CUT_AMT", 0.12f },
                    { "SHIMMER_AMT", 0.22f }, { "AMBIENCE_DECAY", 0.92f }, { "SPACE_WARP", 0.90f }, { "SPACE_MOD", 0.44f }, { "SPACE_DAMP", 0.56f },
                    { "VOICE_ROOT", 0.78f }, { "VOICE_FIFTH", 0.44f }, { "VOICE_OCT", 0.34f }, { "VOICE_NINTH", 0.14f }, { "VOICE_HIGH", 0.06f },
                    { "SYNTH_DETUNE", 0.44f }, { "SYNTH_WIDTH", 0.78f }, { "SYNTH_GLIDE", 0.90f }, { "SYNTH_ATTACK", 0.90f }, { "SYNTH_RELEASE", 2.80f }
                }),
                makePatch ("16 // WARM TAPE HYMN", "FACTORY", "FACTORY",
                           "DETUNED CHORUS PAD / SOFT HF DAMP", "TAPE, CHORUS, WARM, HYMN", false, 0xffD69A5A, {
                    { "OSC_A_TABLE", 3.0f }, { "OSC_A_POS", 0.40f }, { "OSC_A_WARP_MODE", 1.0f }, { "OSC_A_WARP", 0.10f }, { "OSC_A_LEVEL", 0.84f },
                    { "OSC_B_TABLE", 3.0f }, { "OSC_B_POS", 0.58f }, { "OSC_B_OCT", 0.0f }, { "OSC_B_LEVEL", 0.66f }, { "AIR_NOISE", 0.10f },
                    { "FILTER_MODE", 1.0f }, { "SYNTH_RES", 0.20f }, { "SYNTH_DRIVE", 0.26f }, { "FILTER_ENV_AMT", 0.28f },
                    { "LFO1_RATE", 0.38f }, { "LFO1_SHAPE", 1.0f }, { "LFO1_WT_AMT", 0.26f },
                    { "LFO2_RATE", 0.28f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.16f },
                    { "SHIMMER_AMT", 0.36f }, { "AMBIENCE_DECAY", 0.90f }, { "SPACE_WARP", 0.80f }, { "SPACE_MOD", 0.78f }, { "SPACE_DAMP", 0.54f },
                    { "VOICE_ROOT", 0.84f }, { "VOICE_FIFTH", 0.72f }, { "VOICE_OCT", 0.66f }, { "VOICE_NINTH", 0.26f }, { "VOICE_HIGH", 0.12f },
                    { "SYNTH_DETUNE", 0.66f }, { "SYNTH_WIDTH", 0.90f }, { "SYNTH_GLIDE", 0.58f }, { "SYNTH_ATTACK", 0.52f }, { "SYNTH_RELEASE", 2.20f }
                }),
                makePatch ("17 // GLASS MARIMBA ARP", "PRO", "PRO // AETHER",
                           "PLUCKED GLASS / CASCADE ARP", "ARP, MARIMBA, GLASS, SUS2", true, 0xff8FD8C7, {
                    { "OSC_A_TABLE", 2.0f }, { "OSC_A_POS", 0.86f }, { "OSC_A_WARP_MODE", 3.0f }, { "OSC_A_WARP", 0.14f }, { "OSC_A_LEVEL", 0.78f },
                    { "OSC_B_TABLE", 0.0f }, { "OSC_B_POS", 0.18f }, { "OSC_B_OCT", 0.0f }, { "OSC_B_LEVEL", 0.58f },
                    { "FILTER_MODE", 1.0f }, { "SYNTH_RES", 0.16f }, { "SYNTH_DRIVE", 0.06f }, { "FILTER_ENV_AMT", 0.52f },
                    { "LFO1_RATE", 0.46f }, { "LFO1_SHAPE", 1.0f }, { "LFO1_WT_AMT", 0.20f },
                    { "LFO2_RATE", 0.22f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.12f },
                    { "SHIMMER_AMT", 0.48f }, { "AMBIENCE_DECAY", 0.88f }, { "SPACE_WARP", 0.84f }, { "SPACE_MOD", 0.48f }, { "SPACE_DAMP", 0.30f },
                    { "VOICE_ROOT", 0.72f }, { "VOICE_FIFTH", 0.68f }, { "VOICE_OCT", 0.76f }, { "VOICE_NINTH", 0.42f }, { "VOICE_HIGH", 0.26f },
                    { "SYNTH_DETUNE", 0.30f }, { "SYNTH_WIDTH", 0.92f }, { "SYNTH_GLIDE", 0.22f }, { "SYNTH_ATTACK", 0.06f }, { "SYNTH_RELEASE", 1.60f },
                    { "ARP_MODE", 5.0f }, { "ARP_RATE", 1.0f }, { "ARP_VOICING", 2.0f }, { "ARP_STRUM_MS", 24.0f }
                }),
                makePatch ("18 // NORDIC FELT PIANO", "FACTORY", "FACTORY",
                           "INTIMATE DAMPED FELT HYBRID", "PIANO, FELT, INTIMATE, ROOM", false, 0xffE8D2B0, {
                    { "OSC_A_TABLE", 2.0f }, { "OSC_A_POS", 0.22f }, { "OSC_A_WARP_MODE", 3.0f }, { "OSC_A_WARP", 0.08f }, { "OSC_A_LEVEL", 0.80f },
                    { "OSC_B_TABLE", 0.0f }, { "OSC_B_POS", 0.28f }, { "OSC_B_OCT", 0.0f }, { "OSC_B_LEVEL", 0.56f }, { "AIR_NOISE", 0.06f },
                    { "FILTER_MODE", 1.0f }, { "SYNTH_RES", 0.14f }, { "SYNTH_DRIVE", 0.10f }, { "FILTER_ENV_AMT", 0.46f },
                    { "LFO1_RATE", 0.18f }, { "LFO1_SHAPE", 0.0f }, { "LFO1_WT_AMT", 0.12f },
                    { "LFO2_RATE", 0.10f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.10f },
                    { "SHIMMER_AMT", 0.32f }, { "AMBIENCE_DECAY", 0.88f }, { "SPACE_WARP", 0.84f }, { "SPACE_MOD", 0.42f }, { "SPACE_DAMP", 0.52f },
                    { "VOICE_ROOT", 0.84f }, { "VOICE_FIFTH", 0.64f }, { "VOICE_OCT", 0.60f }, { "VOICE_NINTH", 0.28f }, { "VOICE_HIGH", 0.14f },
                    { "SYNTH_DETUNE", 0.32f }, { "SYNTH_WIDTH", 0.84f }, { "SYNTH_GLIDE", 0.24f }, { "SYNTH_ATTACK", 0.05f }, { "SYNTH_RELEASE", 1.80f }
                }),
                makePatch ("19 // CELESTIAL PULSE", "PRO", "PRO // NOCTURNE",
                           "DOTTED-EIGHTH SHIMMER PULSE", "PULSE, ARP, SHIMMER, 1/8D", true, 0xff9AA8E8, {
                    { "OSC_A_TABLE", 2.0f }, { "OSC_A_POS", 0.68f }, { "OSC_A_WARP_MODE", 1.0f }, { "OSC_A_WARP", 0.26f }, { "OSC_A_LEVEL", 0.80f },
                    { "OSC_B_TABLE", 1.0f }, { "OSC_B_POS", 0.74f }, { "OSC_B_OCT", 1.0f }, { "OSC_B_LEVEL", 0.66f }, { "AIR_NOISE", 0.12f },
                    { "FILTER_MODE", 2.0f }, { "SYNTH_RES", 0.30f }, { "SYNTH_DRIVE", 0.14f }, { "FILTER_ENV_AMT", 0.58f },
                    { "LFO1_RATE", 0.66f }, { "LFO1_SHAPE", 1.0f }, { "LFO1_WT_AMT", 0.30f },
                    { "LFO2_RATE", 0.34f }, { "LFO2_SHAPE", 1.0f }, { "LFO2_CUT_AMT", 0.34f },
                    { "SHIMMER_AMT", 0.56f }, { "AMBIENCE_DECAY", 0.90f }, { "SPACE_WARP", 0.86f }, { "SPACE_MOD", 0.62f }, { "SPACE_DAMP", 0.32f },
                    { "VOICE_ROOT", 0.78f }, { "VOICE_FIFTH", 0.72f }, { "VOICE_OCT", 0.74f }, { "VOICE_NINTH", 0.36f }, { "VOICE_HIGH", 0.20f },
                    { "SYNTH_DETUNE", 0.48f }, { "SYNTH_WIDTH", 0.94f }, { "SYNTH_GLIDE", 0.30f }, { "SYNTH_ATTACK", 0.12f }, { "SYNTH_RELEASE", 1.70f },
                    { "ARP_MODE", 2.0f }, { "ARP_RATE", 2.0f }, { "ARP_VOICING", 2.0f }, { "ARP_STRUM_MS", 12.0f }
                }),
                makePatch ("20 // CATHEDRAL BELLS", "FACTORY", "FACTORY",
                           "CRYSTALLINE OVERTONE CHIME", "BELLS, CATHEDRAL, EXPANSIVE, SHIMMER", false, 0xffA7D7EA, {
                    { "DRONE_OCTAVE", 2.0f },
                    { "OSC_A_TABLE", 2.0f }, { "OSC_A_POS", 0.90f }, { "OSC_A_WARP_MODE", 3.0f }, { "OSC_A_WARP", 0.18f }, { "OSC_A_LEVEL", 0.78f },
                    { "OSC_B_TABLE", 2.0f }, { "OSC_B_POS", 0.96f }, { "OSC_B_OCT", 1.0f }, { "OSC_B_LEVEL", 0.66f }, { "AIR_NOISE", 0.08f },
                    { "FILTER_MODE", 1.0f }, { "SYNTH_RES", 0.14f }, { "SYNTH_DRIVE", 0.06f }, { "FILTER_ENV_AMT", 0.56f },
                    { "LFO1_RATE", 0.22f }, { "LFO1_SHAPE", 0.0f }, { "LFO1_WT_AMT", 0.18f },
                    { "LFO2_RATE", 0.12f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.14f },
                    { "SHIMMER_AMT", 0.62f }, { "AMBIENCE_DECAY", 0.96f }, { "SPACE_WARP", 0.96f }, { "SPACE_MOD", 0.60f }, { "SPACE_DAMP", 0.28f },
                    { "VOICE_ROOT", 0.72f }, { "VOICE_FIFTH", 0.78f }, { "VOICE_OCT", 0.82f }, { "VOICE_NINTH", 0.44f }, { "VOICE_HIGH", 0.30f },
                    { "SYNTH_DETUNE", 0.36f }, { "SYNTH_WIDTH", 0.96f }, { "SYNTH_GLIDE", 0.36f }, { "SYNTH_ATTACK", 0.04f }, { "SYNTH_RELEASE", 3.00f },
                    { "ARP_MODE", 1.0f }, { "ARP_RATE", 0.0f }, { "ARP_VOICING", 1.0f }, { "ARP_STRUM_MS", 44.0f }
                }),
                makePatch ("21 // ABYSSAL HORIZON", "PRO", "PRO // NOCTURNE",
                           "DARK BROODING SCORING DRONE", "DARK, DRONE, SCORING, SLOW LFO", true, 0xff7B6FA8, {
                    { "DRONE_OCTAVE", 0.0f },
                    { "OSC_A_TABLE", 0.0f }, { "OSC_A_POS", 0.36f }, { "OSC_A_WARP_MODE", 1.0f }, { "OSC_A_WARP", 0.20f }, { "OSC_A_LEVEL", 0.82f },
                    { "OSC_B_TABLE", 1.0f }, { "OSC_B_POS", 0.16f }, { "OSC_B_OCT", -1.0f }, { "OSC_B_LEVEL", 0.60f }, { "AIR_NOISE", 0.06f },
                    { "FILTER_MODE", 0.0f }, { "SYNTH_RES", 0.32f }, { "SYNTH_DRIVE", 0.30f }, { "FILTER_ENV_AMT", 0.20f },
                    { "LFO1_RATE", 0.10f }, { "LFO1_SHAPE", 2.0f }, { "LFO1_WT_AMT", 0.34f },
                    { "LFO2_RATE", 0.07f }, { "LFO2_SHAPE", 2.0f }, { "LFO2_CUT_AMT", 0.30f },
                    { "SHIMMER_AMT", 0.34f }, { "AMBIENCE_DECAY", 0.95f }, { "SPACE_WARP", 0.94f }, { "SPACE_MOD", 0.48f }, { "SPACE_DAMP", 0.60f },
                    { "VOICE_ROOT", 0.80f }, { "VOICE_FIFTH", 0.56f }, { "VOICE_OCT", 0.42f }, { "VOICE_NINTH", 0.18f }, { "VOICE_HIGH", 0.08f },
                    { "SYNTH_DETUNE", 0.54f }, { "SYNTH_WIDTH", 0.88f }, { "SYNTH_GLIDE", 0.98f }, { "SYNTH_ATTACK", 0.95f }, { "SYNTH_RELEASE", 3.20f }
                }),
                makePatch ("22 // SOLARIS DRIFT", "PRO", "PRO // AETHER",
                           "WIDE STEREO XY SWEEP PAD", "DRIFT, WIDE, MORPH, EVOLVING", true, 0xff6FC7C1, {
                    { "OSC_A_TABLE", 4.0f }, { "OSC_A_POS", 0.64f }, { "OSC_A_WARP_MODE", 1.0f }, { "OSC_A_WARP", 0.20f }, { "OSC_A_LEVEL", 0.84f },
                    { "OSC_B_TABLE", 2.0f }, { "OSC_B_POS", 0.82f }, { "OSC_B_OCT", 1.0f }, { "OSC_B_LEVEL", 0.66f }, { "AIR_NOISE", 0.14f },
                    { "FILTER_MODE", 1.0f }, { "SYNTH_RES", 0.18f }, { "SYNTH_DRIVE", 0.12f }, { "FILTER_ENV_AMT", 0.36f },
                    { "LFO1_RATE", 0.26f }, { "LFO1_SHAPE", 2.0f }, { "LFO1_WT_AMT", 0.38f },
                    { "LFO2_RATE", 0.14f }, { "LFO2_SHAPE", 2.0f }, { "LFO2_CUT_AMT", 0.22f },
                    { "SHIMMER_AMT", 0.60f }, { "AMBIENCE_DECAY", 0.94f }, { "SPACE_WARP", 0.90f }, { "SPACE_MOD", 0.72f }, { "SPACE_DAMP", 0.36f },
                    { "VOICE_ROOT", 0.84f }, { "VOICE_FIFTH", 0.76f }, { "VOICE_OCT", 0.78f }, { "VOICE_NINTH", 0.40f }, { "VOICE_HIGH", 0.24f },
                    { "SYNTH_DETUNE", 0.64f }, { "SYNTH_WIDTH", 0.98f }, { "SYNTH_GLIDE", 0.74f }, { "SYNTH_ATTACK", 0.64f }, { "SYNTH_RELEASE", 2.70f }
                })
            };

            finalizePresetList (list);
            return list;
        }();
        return presets;
    }

    static std::vector<HaloPreset> getAllPresets()
    {
        std::vector<HaloPreset> all = getFactoryPresets();
        auto userDir = getPresetsRootDir().getChildFile ("User");
        auto files = userDir.findChildFiles (juce::File::findFiles, false, "*.halo");
        files.sort();
        for (const auto& f : files)
        {
            HaloPreset p;
            p.name = "USER // " + f.getFileNameWithoutExtension().toUpperCase();
            p.category = "USER";
            p.pack = "USER";
            p.bank = "USER";
            p.subtitle = "USER PATCH / CUSTOM VALUES";
            p.tags = "USER";
            p.isPremium = false;
            p.file = f;
            p.uiAccentArgb = 0;
            all.push_back (p);
        }
        return all;
    }

    static uint32_t getAccentArgbForPresetIndex (int presetIndex)
    {
        constexpr uint32_t fallback = 0xffE8A84C;
        if (presetIndex < 0)
            return fallback;

        const auto all = getAllPresets();
        if (all.empty())
            return fallback;

        const int count = static_cast<int> (all.size());
        const int idx = presetIndex % count;
        const uint32_t accent = all[static_cast<size_t> (idx)].uiAccentArgb;
        return accent != 0 ? accent : fallback;
    }

    static bool saveUserPreset (const juce::String& rawName, juce::AudioProcessorValueTreeState& apvts)
    {
        auto cleanName = rawName.trim().replaceCharacters ("/\\:*?\"<>|", "---------");
        if (cleanName.isEmpty()) return false;
        auto outFile = getPresetsRootDir().getChildFile ("User").getChildFile (cleanName + ".halo");
        auto state = apvts.copyState();
        std::unique_ptr<juce::XmlElement> xml (state.createXml());
        if (xml == nullptr) return false;
        xml->setAttribute ("presetName", cleanName);
        xml->setAttribute ("uiAccentArgb", static_cast<int> (getAccentArgbForPresetIndex (-1)));
        return xml->writeTo (outFile);
    }

    static void loadInitSawPatch (juce::AudioProcessorValueTreeState& apvts)
    {
        const std::vector<std::pair<juce::String, float>> initSaw {
            { "MASTER_VOL", 0.62f },
            { "DRONE_OCTAVE", 1.0f }, { "OSC_A_TABLE", 0.0f }, { "OSC_A_POS", 1.0f }, { "OSC_A_WARP_MODE", 0.0f }, { "OSC_A_WARP", 0.0f }, { "OSC_A_LEVEL", 0.85f },
            { "OSC_B_TABLE", 0.0f }, { "OSC_B_POS", 0.0f }, { "OSC_B_OCT", 0.0f }, { "OSC_B_LEVEL", 0.0f }, { "AIR_NOISE", 0.0f },
            { "FILTER_MODE", 0.0f }, { "MORPH_X", 0.50f }, { "MORPH_Y", 1.0f }, { "SYNTH_RES", 0.0f }, { "SYNTH_DRIVE", 0.0f },
            { "FILTER_ENV_AMT", 0.0f }, { "LFO1_RATE", 0.25f }, { "LFO1_SHAPE", 0.0f }, { "LFO1_WT_AMT", 0.0f },
            { "LFO2_RATE", 0.25f }, { "LFO2_SHAPE", 0.0f }, { "LFO2_CUT_AMT", 0.0f },
            { "SHIMMER_AMT", 0.0f }, { "AMBIENCE_DECAY", 0.45f }, { "SPACE_WARP", 0.40f }, { "SPACE_MOD", 0.15f }, { "SPACE_DAMP", 0.35f }, { "AMBIENCE_MIX", 0.15f },
            { "VOICE_SUB", 0.0f }, { "VOICE_ROOT", 0.85f }, { "VOICE_FIFTH", 0.0f }, { "VOICE_OCT", 0.0f }, { "VOICE_NINTH", 0.0f }, { "VOICE_HIGH", 0.0f },
            { "SYNTH_DETUNE", 0.0f }, { "SYNTH_WIDTH", 0.50f }, { "SYNTH_GLIDE", 0.15f }, { "SYNTH_ATTACK", 0.02f }, { "SYNTH_RELEASE", 0.35f },
            { "ARP_MODE", 0.0f }, { "ARP_RATE", 1.0f }, { "ARP_VOICING", 0.0f }, { "ARP_STRUM_MS", 18.0f }
        };
        for (const auto& kv : initSaw)
            if (auto* param = apvts.getParameter (kv.first))
                param->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, param->convertTo0to1 (kv.second)));
    }

    static void applyPreset (juce::AudioProcessorValueTreeState& apvts, int presetIndex)
    {
        const auto all = getAllPresets();
        if (all.empty()) return;
        int idx = ((presetIndex % static_cast<int> (all.size())) + static_cast<int> (all.size())) % static_cast<int> (all.size());
        const auto& preset = all[static_cast<size_t> (idx)];

        if (preset.bank == "USER" && preset.file.existsAsFile())
        {
            if (auto xml = juce::XmlDocument::parse (preset.file))
            {
                if (xml->hasTagName (apvts.state.getType()))
                {
                    apvts.replaceState (juce::ValueTree::fromXml (*xml));
                    return;
                }
            }
        }
        for (const auto& kv : preset.values)
            if (auto* param = apvts.getParameter (kv.first))
                param->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, param->convertTo0to1 (kv.second)));
    }
};
