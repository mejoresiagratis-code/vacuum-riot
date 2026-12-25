#pragma once
#include <array>
#include <atomic>
#include <cmath>

namespace vr
{
constexpr int kSteps = 16;

struct Step { bool on = true, accent = false, slide = false; int semi = 0;
    int pack() const noexcept { return (on ? 1 : 0) | (accent ? 2 : 0) | (slide ? 4 : 0) | ((semi + 12) << 3); }
    static Step unpack (int v) noexcept { Step s; s.on = v & 1; s.accent = v & 2; s.slide = v & 4; s.semi = std::min (24, std::max (0, v >> 3)) - 12; return s; } };
using Riff = std::array<Step, kSteps>;

/** Reloj del secuenciador. Dispara notas en el motor mientras haya una tecla pulsada. */
class RiffPlayer
{
public:
    std::array<std::atomic<int>, kSteps> steps;
    std::atomic<int> shown { -1 };               // paso que suena, para el editor

    RiffPlayer() { for (auto& s : steps) s = Step{}.pack(); }
    void set (const Riff& r) noexcept { for (size_t i = 0; i < r.size(); ++i) steps[i] = r[i].pack(); }
    Riff get() const noexcept { Riff r; for (size_t i = 0; i < r.size(); ++i) r[i] = Step::unpack (steps[i].load()); return r; }

    void clear() noexcept { nHeld = 0; note = -1; last = none; sliding = false; shown = -1; }
    /** Al principio de cada bloque. ppq < 0: transporte parado. */
    void sync (double ppq, double stepsPerBeat, double beatsPerSample) noexcept
    {
        inc = stepsPerBeat * beatsPerSample;
        playing = ppq >= 0;
        if (playing) pos = ppq * stepsPerBeat;
    }
    void keyOn (int n, float v) noexcept
    {
        remove (n);
        if (nHeld < 32) { held[nHeld] = n; vel[nHeld++] = v; }
        if (nHeld != 1) return;
        if (! playing) { pos = 0; last = none; return; }
        // Con el transporte en marcha se respeta la rejilla: si se llega muy tarde se espera al paso siguiente.
        const double f = pos + eps - std::floor (pos + eps);
        last = f < 0.5 ? none : (long long) std::floor (pos + eps);
    }
    void keyOff (int n) noexcept { remove (n); }

    /** Una muestra. slideNow indica al motor si la nota entra ligada. */
    template <typename EngineT>
    void tick (EngineT& e, int length, float gate, bool& slideNow) noexcept
    {
        if (nHeld == 0)
        {
            if (note >= 0) { e.noteOff (note); note = -1; }
            last = none; sliding = false; shown = -1; pos += inc; return;
        }
        const long long s = (long long) std::floor (pos + eps);
        const double frac = pos + eps - (double) s;
        if (s != last)
        {
            last = s;
            const int i = (int) (((s % length) + length) % length);
            const auto st = Step::unpack (steps[(size_t) i].load (std::memory_order_relaxed));
            shown = i;
            const int old = note; const bool tie = sliding && old >= 0;
            sliding = false;
            if (st.on)
            {
                const int n = std::min (127, std::max (0, held[nHeld - 1] + st.semi));
                const float v = st.accent ? std::min (1.0f, vel[nHeld - 1] + 0.2f) : 0.7f * vel[nHeld - 1];
                slideNow = tie;
                if (! tie && old >= 0) e.noteOff (old);
                if (! (tie && old == n)) { e.noteOn (n, v); if (tie) e.noteOff (old); }
                note = n; sliding = st.slide;
            }
            else if (old >= 0) { e.noteOff (old); note = -1; }
        }
        else if (note >= 0 && ! sliding && frac >= gate) { e.noteOff (note); note = -1; }
        pos += inc;
    }
private:
    void remove (int n) noexcept { int w = 0; for (int i = 0; i < nHeld; ++i) if (held[i] != n) { held[w] = held[i]; vel[w++] = vel[i]; } nHeld = w; }
    static constexpr long long none = -(1LL << 60); static constexpr double eps = 1.0e-5;
    int held[33] {}, nHeld = 0, note = -1; float vel[33] {}; double pos = 0, inc = 0; long long last = none; bool sliding = false, playing = false;
};

struct NamedRiff { const char* cat; const char* name; int length; const char* notes; };
/** Notacion: semitono, "." silencio, "!" acento, "~" liga con el siguiente. */
inline const std::array<NamedRiff, 26>& factoryRiffs()
{
    static const std::array<NamedRiff, 26> r { {
        { "RAVE", "Rolling Root",   16, "0! 0 0 0 0! 0 0 0 0! 0 0 0 0! 0 0 0" },
        { "RAVE", "Offbeat Stabs",  16, ". . 0! . . . 0! . . . 0! . . . 0! 3" },
        { "RAVE", "Rave Call",      16, "0! . . 0 . . 3! . 0 . . 7 . . 5! 3" },
        { "RAVE", "Octave Jump",    16, "0! 12 0 0 12! 0 0 12 0! 0 12 0 12! 0 10 12" },
        { "RAVE", "Phrygian Threat",16, "0! . 0 1~ 0 . 0! . 0 3~ 1 . 0! . 1 ." },
        { "RAVE", "Slide Machine",  16, "0!~ 12 . 0 3~ 0 . 0! 0~ 7 5~ 3 . 0! 10~ 12" },
        { "RAVE", "Gallop",         16, "0! . 0 0 0! . 0 0 0! . 0 0 3! . 1 1" },
        { "RAVE", "Three Over Four",12, "0! . 7 0! . 3 0! . 7 0! . 10" },
        { "RAVE", "Siren Bars",     16, "0!~ 0~ 0~ 0 6!~ 6~ 6~ 6 0!~ 0~ 0~ 0 7!~ 7~ 6~ 6" },
        { "RAVE", "Broken Lift",    14, "0! . 3 . 0 6! . 0 . 7 0! . 10~ 12" },
        { "MAKINA", "Himno", 16, "0! . 0 7 . 8 7 . 3! . 3 7 . 5 3 2" },
        { "MAKINA", "Costa a Costa", 16, "0! 7 12 7 3 7 12 7 -4! 3 8 3 -2 5 10 5" },
        { "MAKINA", "A Contratiempo", 16, ". . 0! . . . 0! . . . 3! . . . -2! ." },
        { "MAKINA", "Galope Makinero", 16, "0! . 0 0 3! . 3 3 5! . 5 5 7! . 5 3" },
        { "MAKINA", "Melodia de Cierre", 16, "12! . 10 8 . 7 8 . 7! . 5 3 . 2 3~ 0" },
        { "MAKINA", "Pregunta", 16, "0! . 3 . 7 . 8~ 7 . . 5! . 3 . 2 ." },
        { "MAKINA", "Trompeta", 16, "0! 0 . 0 0! . 5 . 7! 7 . 7 8! . 7 ." },
        { "MAKINA", "Subida", 16, "0! 0 2 2 3! 3 5 5 7! 7 8 8 10! 10 11 12" },
        { "HARD TECHNO", "Martillo", 16, "0! . 0 . 0! . 0 1 0! . 0 . 0! . 1 0" },
        { "HARD TECHNO", "Offbeat Scream", 16, ". . 0! . . . 0! . . . 0!~ 12 . . 0! ." },
        { "HARD TECHNO", "Doble Filo", 16, "0! . . 0! . . 0! . . 0! . . 1! . 0! ." },
        { "HARD TECHNO", "Alarma", 16, "0!~ 1~ 0 . 0!~ 1~ 0 . 0!~ 1~ 0 . 6!~ 5~ 1 ." },
        { "HARD TECHNO", "Rodillo", 16, "0! 0 0 0! 0 0 0! 0 0 0! 0 0 0! 0 3 1" },
        { "HARD TECHNO", "Hueco", 16, "0! . . . . . 0 . . . 0! . . 0~ -2 ." },
        { "HARD TECHNO", "Caida Libre", 16, "12!~ 0 . 0 12!~ 0 . 0 12!~ 0 . 0 10!~ 0 1 0" },
        { "HARD TECHNO", "Polimetro 5", 15, "0! . 0 1 . 0! . 0 3 . 0! . 0 6 ." } } };
    return r;
}
inline Riff parseRiff (const char* p)
{
    Riff r; int i = 0;
    while (*p && i < kSteps)
    {
        while (*p == ' ') ++p;
        if (! *p) break;
        Step s; s.semi = 0;
        if (*p == '.') { s.on = false; ++p; }
        else { const bool neg = *p == '-'; if (neg) ++p; while (*p >= '0' && *p <= '9') s.semi = s.semi * 10 + (*p++ - '0'); if (neg) s.semi = -s.semi; }
        for (; *p == '!' || *p == '~'; ++p) (*p == '!' ? s.accent : s.slide) = true;
        r[(size_t) i++] = s;
    }
    for (; i < kSteps; ++i) r[(size_t) i].on = false;
    return r;
}
} // namespace vr
