#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace vr
{
enum Section { secHoover, secScreech, secMotion, secEnv, secFx, secSample, secRiff, secNone, numLockable = 5 };
enum Unit { uPercent, uSeconds, uDb, uSemis, uSteps, uCount, uHz };
/** Ajustes de mezcla del usuario: ni los presets ni los riffs de fabrica los cambian. */
inline bool isMixParam (const juce::String& id) { return id == "output" || id == "bend" || id == "lowCut" || id.startsWith ("duck"); }

struct ParamDef
{
    const char* id; const char* name; Section sec; Unit unit;
    float min, max, def, mid;      // mid: valor a mitad de recorrido (0 = lineal)
    float lo, hi;                  // margen musical para GENERATE (valor real)
    juce::StringArray choices {};
};

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> d {
        { "blend",   "Blend",            secMotion,  uPercent, 0, 1, 0.35f, 0, 0.0f, 1.0f },
        { "sweep",   "Sweep Time",       secMotion,  uSeconds, 0.02f, 2.0f, 0.35f, 0.35f, 0.08f, 0.9f },
        { "glide",   "Glide",            secMotion,  uSeconds, 0, 1.0f, 0, 0.15f, 0, 0.12f },
        { "buzz",    "Buzz",             secMotion,  uPercent, 0, 1, 0, 0, 0.1f, 0.55f },
        { "buzzRate","Buzz Rate",        secMotion,  uCount, 0, 4, 2, 0, 0, 4, { "1/16", "1/32", "1/64D", "1/64", "1/128D" } },
        { "buzzMode","Buzz Mode",        secMotion,  uCount, 0, 2, 0, 0, 0, 2, { "STEADY", "SWELL", "BRAKE" } },
        { "voices",  "Voice Mode",       secNone,    uCount, 0, 2, 0, 0, 0, 2, { "POLY", "MONO", "LEGATO" } },

        { "hDetune", "Hoover Detune",    secHoover,  uPercent, 0, 1, 0.45f, 0, 0.2f, 0.85f },
        { "hPulse",  "Hoover Pulse",     secHoover,  uPercent, 0, 1, 0.55f, 0, 0.25f, 1.0f },
        { "hSub",    "Hoover Sub",       secHoover,  uPercent, 0, 1, 0.5f, 0, 0.1f, 0.9f },
        { "hChorus", "Hoover Chorus",    secHoover,  uPercent, 0, 1, 0.6f, 0, 0.2f, 0.9f },
        { "hPitch",  "Hoover Pitch",     secHoover,  uPercent, 0, 1, 0.35f, 0, 0.0f, 0.7f },
        { "hMode",   "Hoover Pitch Mode",secHoover,  uCount, 0, 2, 2, 0, 0, 2, { "DOWN", "UP", "WAIL" } },

        { "sFm",     "Screech FM",       secScreech, uPercent, 0, 1, 0.4f, 0, 0.1f, 0.9f },
        { "sTone",   "Screech Tone",     secScreech, uPercent, 0, 1, 0.5f, 0, 0.3f, 0.8f },
        { "sReso",   "Screech Resonance",secScreech, uPercent, 0, 1, 0.55f, 0, 0.35f, 0.9f },
        { "sDrive",  "Screech Drive",    secScreech, uPercent, 0, 1, 0.5f, 0, 0.25f, 0.9f },
        { "sMove",   "Screech Movement", secScreech, uPercent, 0, 1, 0.4f, 0, 0.1f, 0.9f },
        { "sRate",   "Movement Rate",    secScreech, uCount, 0, 7, 0, 0, 0, 6, { "FREE", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" } },
        { "sPitch",  "Screech Pitch",    secScreech, uPercent, 0, 1, 0.25f, 0, 0.0f, 0.8f },
        { "sMode",   "Screech Pitch Mode",secScreech,uCount, 0, 1, 0, 0, 0, 1, { "DOWN", "UP" } },

        { "attack",  "Attack",           secEnv,     uSeconds, 0.001f, 3, 0.003f, 0.2f, 0.001f, 0.06f },
        { "decay",   "Decay",            secEnv,     uSeconds, 0.01f, 5, 0.6f, 0.6f, 0.15f, 1.5f },
        { "sustain", "Sustain",          secEnv,     uPercent, 0, 1, 0.8f, 0, 0.2f, 1.0f },
        { "release", "Release",          secEnv,     uSeconds, 0.005f, 5, 0.25f, 0.4f, 0.05f, 0.7f },

        { "dist",    "Distortion",       secFx,      uPercent, 0, 1, 0.25f, 0, 0.0f, 0.75f },
        { "delay",   "Delay",            secFx,      uPercent, 0, 1, 0.15f, 0, 0.0f, 0.4f },
        { "dTime",   "Delay Time",       secFx,      uCount, 0, 5, 2, 0, 0, 5, { "1/16", "1/8", "1/8D", "1/4", "1/4D", "1/2" } },
        { "reverb",  "Reverb",           secFx,      uPercent, 0, 1, 0.2f, 0, 0.0f, 0.5f },
        { "output",  "Output",           secNone,    uDb, -48, 12, 0, 0, 0, 0 },

        { "smpOn",   "Sample On",        secSample,  uCount, 0, 1, 1, 0, 0, 1, { "OFF", "ON" } },
        { "smpVol",  "Sample Volume",    secSample,  uPercent, 0, 1, 0.7f, 0, 0, 1 },
        { "smpA",    "Sample Attack",    secSample,  uSeconds, 0.001f, 3, 0.001f, 0.2f, 0, 1 },
        { "smpD",    "Sample Decay",     secSample,  uSeconds, 0.01f, 5, 1.0f, 0.6f, 0, 1 },
        { "smpS",    "Sample Sustain",   secSample,  uPercent, 0, 1, 1, 0, 0, 1 },
        { "smpR",    "Sample Release",   secSample,  uSeconds, 0.005f, 5, 0.1f, 0.4f, 0, 1 },
        { "smpDrive","Sample Drive",     secSample,  uPercent, 0, 1, 0, 0, 0, 1 },
        { "smpSweep","Sample Pitch Sweep",secSample, uSemis, 0, 24, 12, 0, 0, 24 },
        { "smpMode", "Sample Pitch Mode",secSample,  uCount, 0, 2, 1, 0, 0, 2, { "DOWN", "OFF", "UP" } },
        { "smpTime", "Sample Sweep Time",secSample,  uSeconds, 0.02f, 2.0f, 0.3f, 0.35f, 0, 1 },
        { "riffOn",  "Riff On",          secRiff,    uCount, 0, 1, 0, 0, 0, 1, { "OFF", "ON" } },
        { "riffRate","Riff Rate",        secRiff,    uCount, 0, 5, 3, 0, 0, 5, { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" } },
        { "riffLen", "Riff Length",      secRiff,    uSteps, 1, 16, 16, 0, 1, 16 },
        { "riffGate","Riff Gate",        secRiff,    uPercent, 0.05f, 1, 0.6f, 0, 0.1f, 1 },
        { "riffAB",  "Riff A+B",         secRiff,    uCount, 0, 1, 0, 0, 0, 1, { "OFF", "ON" } },
        { "riffSwing","Riff Swing",      secRiff,    uPercent, 0, 0.75f, 0, 0, 0, 0.5f },
        { "bend",    "Bend Range",       secNone,    uSemis, 1, 24, 12, 0, 1, 24 },
        { "lowCut",  "Low Cut",          secNone,    uHz, 20, 600, 20, 120, 20, 600 },
        { "duck",    "Duck",             secNone,    uPercent, 0, 1, 0, 0, 0, 1 },
        { "duckRel", "Duck Length",      secNone,    uPercent, 0.1f, 1, 0.5f, 0, 0.1f, 1 },
        { "duckPat", "Duck Pattern",     secNone,    uCount, 0, 3, 0, 0, 0, 3, { "DUCK 1/4", "DUCK 1/8", "DUCK x2", "DUCK x3" } },
    };
    return d;
}

inline juce::NormalisableRange<float> rangeOf (const ParamDef& p)
{
    juce::NormalisableRange<float> r (p.min, p.max, p.unit == uSemis || p.unit == uSteps ? 1.0f : 0.0f);
    if (p.mid > p.min) r.setSkewForCentre (p.mid);
    return r;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (auto& p : paramDefs())
    {
        const juce::ParameterID id { p.id, 1 };
        if (! p.choices.isEmpty()) { l.add (std::make_unique<juce::AudioParameterChoice> (id, p.name, p.choices, (int) p.def)); continue; }
        const auto unit = p.unit;
        auto toText = [unit] (float v, int) -> juce::String
        {
            switch (unit)
            {
                case uPercent: return juce::String (juce::roundToInt (v * 100)) + " %";
                case uSeconds: return v < 1 ? juce::String (juce::roundToInt (v * 1000)) + " ms" : juce::String (v, 2) + " s";
                case uDb:      return v <= -47.9f ? juce::String ("-inf dB") : juce::String (v, 1) + " dB";
                case uSemis:   return juce::String (juce::roundToInt (v)) + " st";
                case uSteps:   return juce::String (juce::roundToInt (v));
                case uHz:      return v < 20.5f ? juce::String ("OFF") : juce::String (juce::roundToInt (v)) + " Hz";
                case uCount:
                default:       return juce::String (v, 2);
            }
        };
        auto fromText = [unit] (const juce::String& s) -> float
        {
            const float v = s.getFloatValue();
            if (unit == uDb && s.containsIgnoreCase ("inf")) return -48.0f;
            if (unit == uPercent) return v / 100.0f;
            if (unit == uSeconds) return s.containsIgnoreCase ("ms") ? v / 1000.0f : v;
            return v;
        };
        l.add (std::make_unique<juce::AudioParameterFloat> (id, p.name, rangeOf (p), p.def,
               juce::AudioParameterFloatAttributes().withStringFromValueFunction (toText).withValueFromStringFunction (fromText)));
    }
    return l;
}
} // namespace vr
