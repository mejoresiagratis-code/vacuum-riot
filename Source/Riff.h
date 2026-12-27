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

/** preset, rate, gate: el sonido y la velocidad pensados para la frase. root y bpm son solo la sugerencia que muestra el menu. */
struct NamedRiff { const char* cat; const char* name; int length; const char* notes; const char* preset; int rate; float gate; int root, bpm; };
/** Notacion: semitono, "." silencio, "!" acento, "~" liga con el siguiente. */
inline const std::array<NamedRiff, 42>& factoryRiffs()
{
    static const std::array<NamedRiff, 42> r { {
        { "RAVE", "Rolling Root",   16, "0! 0 0 0 0! 0 0 0 0! 0 0 0 0! 0 0 0", "Reese Extractor", 3, 0.55f, 36, 150 },
        { "RAVE", "Offbeat Stabs",  16, ". . 0! . . . 0! . . . 0! . . . 0! 3", "Cyclone Stab", 3, 0.6f, 48, 145 },
        { "RAVE", "Rave Call",      16, "0! . . 0 . . 3! . 0 . . 7 . . 5! 3", "Belgian Carpet '91", 3, 0.7f, 48, 145 },
        { "RAVE", "Octave Jump",    16, "0! 12 0 0 12! 0 0 12 0! 0 12 0 12! 0 10 12", "Gabber Attachment", 3, 0.5f, 41, 160 },
        { "RAVE", "Phrygian Threat",16, "0! . 0 1~ 0 . 0! . 0 3~ 1 . 0! . 1 .", "Burnt Belt", 3, 0.6f, 41, 150 },
        { "RAVE", "Slide Machine",  16, "0!~ 12 . 0 3~ 0 . 0! 0~ 7 5~ 3 . 0! 10~ 12", "Acid Mop", 3, 0.55f, 41, 145 },
        { "RAVE", "Gallop",         16, "0! . 0 0 0! . 0 0 0! . 0 0 3! . 1 1", "Growl Bucket", 3, 0.5f, 36, 150 },
        { "RAVE", "Three Over Four",12, "0! . 7 0! . 3 0! . 7 0! . 10", "Peak-Time Stab", 3, 0.5f, 48, 145 },
        { "RAVE", "Siren Bars",     16, "0!~ 0~ 0~ 0 6!~ 6~ 6~ 6 0!~ 0~ 0~ 0 7!~ 7~ 6~ 6", "Upright Siren", 1, 0.95f, 48, 145 },
        { "RAVE", "Broken Lift",    14, "0! . 3 . 0 6! . 0 . 7 0! . 10~ 12", "Two-Motor Lead", 3, 0.6f, 48, 145 },
        { "MAKINA", "Himno", 16, "0! . 0 7 . 8 7 . 3! . 3 7 . 5 3 2", "Costa Dorada", 3, 0.65f, 53, 168 },
        { "MAKINA", "Costa a Costa", 16, "0! 7 12 7 3 7 12 7 -4! 3 8 3 -2 5 10 5", "Pitido Loco", 3, 0.5f, 53, 168 },
        { "MAKINA", "A Contratiempo", 16, ". . 0! . . . 0! . . . 3! . . . -2! .", "Contratiempo", 3, 0.6f, 41, 168 },
        { "MAKINA", "Galope Makinero", 16, "0! . 0 0 3! . 3 3 5! . 5 5 7! . 5 3", "Nave Industrial", 3, 0.55f, 41, 168 },
        { "MAKINA", "Melodia de Cierre", 16, "12! . 10 8 . 7 8 . 7! . 5 3 . 2 3~ 0", "Domingo Tarde", 3, 0.8f, 53, 168 },
        { "MAKINA", "Pregunta", 16, "0! . 3 . 7 . 8~ 7 . . 5! . 3 . 2 .", "Costa Dorada", 3, 0.8f, 53, 165 },
        { "MAKINA", "Trompeta", 16, "0! 0 . 0 0! . 5 . 7! 7 . 7 8! . 7 .", "Pildora Stab", 3, 0.45f, 41, 170 },
        { "MAKINA", "Subida", 16, "0! 0 2 2 3! 3 5 5 7! 7 8 8 10! 10 11 12", "Subidon", 1, 0.95f, 41, 168 },
        { "HARD TECHNO", "Martillo", 16, "0! . 0 . 0! . 0 1 0! . 0 . 0! . 1 0", "150 Pressure", 3, 0.5f, 41, 152 },
        { "HARD TECHNO", "Offbeat Scream", 16, ". . 0! . . . 0! . . . 0!~ 12 . . 0! .", "Concrete Scream", 3, 0.7f, 41, 150 },
        { "HARD TECHNO", "Doble Filo", 16, "0! . . 0! . . 0! . . 0! . . 1! . 0! .", "Pneumatic Stab", 3, 0.45f, 41, 152 },
        { "HARD TECHNO", "Alarma", 16, "0!~ 1~ 0 . 0!~ 1~ 0 . 0!~ 1~ 0 . 6!~ 5~ 1 .", "Siren District", 3, 0.7f, 41, 152 },
        { "HARD TECHNO", "Rodillo", 16, "0! 0 0 0! 0 0 0! 0 0 0! 0 0 0! 0 3 1", "Tunnel Rumble", 3, 0.5f, 36, 150 },
        { "HARD TECHNO", "Hueco", 16, "0! . . . . . 0 . . . 0! . . 0~ -2 .", "Raw Vacuum", 3, 0.8f, 36, 148 },
        { "HARD TECHNO", "Caida Libre", 16, "12!~ 0 . 0 12!~ 0 . 0 12!~ 0 . 0 10!~ 0 1 0", "Acid Riot", 3, 0.55f, 41, 152 },
        { "HARD TECHNO", "Polimetro 5", 15, "0! . 0 1 . 0! . 0 3 . 0! . 0 6 .", "Schranz Loop", 3, 0.5f, 41, 155 },
        { "MAKINA", "Rebote", 16, ". . 0! 12 . . 0! . . . 0! 12 . . -2! 3", "Donk de Nave", 3, 0.4f, 41, 170 },
        { "MAKINA", "Dos Compases", 16, "0! . 7 . 8 7 . 5 3! . 5 . 7 3 2 .", "Ocho Semitonos", 1, 0.7f, 53, 168 },
        { "MAKINA", "Escalera", 16, "0! 3 7 3 -4! 0 3 0 3! 7 10 7 -2! 2 5 2", "Supersierra", 3, 0.55f, 53, 168 },
        { "MAKINA", "Tresillo de Nave", 16, "0! . . 3 . . 7! . . 5 . . 3! . 2 .", "Stab de Piano", 3, 0.7f, 53, 165 },
        { "MAKINA", "Relevo", 16, "7! . 7 8 7 . . . 3! . 3 5 3 . . .", "Pizzi Makinero", 3, 0.5f, 53, 170 },
        { "MAKINA", "Redoble", 16, "0! . . . 3! . . . 5! . 5 . 7! 7 8 10", "Relincho", 3, 0.7f, 41, 168 },
        { "MAKINA", "Cabalgada", 12, "0! . 0 3! . 3 7! . 5 3! . 2", "Metal Dorado", 2, 0.55f, 53, 165 },
        { "MAKINA", "Amanecer", 16, "0!~ 0 3 . 7!~ 7 8 7 5!~ 5 3 . 2!~ 2 -2 .", "Lead Amanecer", 1, 0.95f, 53, 160 },
        { "HARD TECHNO", "Tras el Bombo", 16, ". . 0! 0 . . 0! 0 . . 0! 0 . . 1! 0", "Motor Subterraneo", 3, 0.5f, 41, 152 },
        { "HARD TECHNO", "Rodillo Libre", 16, ". 0 0! 0 . 0 0! 0 . 0 0! 0 . 0 3! 12", "Taladro", 3, 0.55f, 41, 150 },
        { "HARD TECHNO", "Polimetro 7", 7, "0! . 1 . 0! . 12", "Stab Cemento", 3, 0.6f, 41, 155 },
        { "HARD TECHNO", "Acido Frigio", 16, "0! 0~ 12 . 1! 0 . 0 3!~ 1 0 . -2! . 0~ 7", "Paso Banda", 3, 0.6f, 41, 150 },
        { "HARD TECHNO", "Tresillo Animal", 12, "0! . 0 . 0!~ 12 0! . 0 1! . 0", "FM Animal", 2, 0.6f, 41, 152 },
        { "HARD TECHNO", "Rafaga", 12, "0! 0 0 . . . 0! 0 1 . . .", "Dos Octavas", 4, 0.55f, 41, 150 },
        { "HARD TECHNO", "Pregunta Sucia", 16, "0! . . 0~ 12 . . . 1! . . 0~ -12 . . .", "Sierra Cruda", 3, 0.75f, 41, 152 },
        { "HARD TECHNO", "Tritono", 16, ". . 0! . . . 0 . . . 1! . . . 0~ 6", "Alarma Larga", 3, 0.9f, 41, 148 } } };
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
