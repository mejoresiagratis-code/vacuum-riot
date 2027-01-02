#pragma once
#include <array>
#include <atomic>
#include <cmath>

namespace vr
{
constexpr int kSteps = 16, kParts = 2;      // pasos por parte; partes A y B

struct Step { bool on = true, accent = false, slide = false, ghost = false; int semi = 0;
    int pack() const noexcept { return (on ? 1 : 0) | (accent ? 2 : 0) | (slide ? 4 : 0) | ((semi + 12) << 3) | (ghost ? 256 : 0); }
    static Step unpack (int v) noexcept { Step s; s.on = v & 1; s.accent = v & 2; s.slide = v & 4; s.semi = std::min (24, (v >> 3) & 31) - 12; s.ghost = (v & 256) && ! s.accent; return s; } };
using Riff = std::array<Step, kSteps>;

/** Reloj del secuenciador. Dispara notas en el motor mientras haya una tecla pulsada. */
class RiffPlayer
{
public:
    std::array<std::atomic<int>, kSteps * kParts> steps;
    static constexpr float fullGate = 0.985f;    // GATE al maximo: cada nota llega hasta la siguiente
    std::atomic<int> shown { -1 };               // paso que suena, para el editor

    RiffPlayer() { for (size_t i = 0; i < steps.size(); ++i) { Step s; s.on = i < kSteps; steps[i] = s.pack(); } }
    void set (const Riff& r, int part = 0) noexcept { for (size_t i = 0; i < r.size(); ++i) steps[i + (size_t) (part * kSteps)] = r[i].pack(); }
    Riff get (int part = 0) const noexcept { Riff r; for (size_t i = 0; i < r.size(); ++i) r[i] = Step::unpack (steps[i + (size_t) (part * kSteps)].load()); return r; }
    static Riff silence() noexcept { Riff r; for (auto& s : r) s.on = false; return r; }
    bool empty (int part) const noexcept { for (auto& s : get (part)) if (s.on) return false; return true; }

    void clear() noexcept { nHeld = 0; note = -1; last = none; sliding = false; shown = -1; }
    /** Al principio de cada bloque. ppq < 0: transporte parado. */
    void sync (double ppq, double stepsPerBeat, double beatsPerSample, float swingAmount = 0) noexcept
    {
        swing = swingAmount;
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
        long long s; double f, since; locate (s, f, since);
        last = f < 0.5 ? none : s;
    }
    void keyOff (int n) noexcept { remove (n); }

    /** Una muestra. slideNow indica al motor si la nota entra ligada. */
    template <typename EngineT>
    void tick (EngineT& e, int length, float gate, bool& slideNow, bool both = false) noexcept
    {
        if (nHeld == 0)
        {
            if (note >= 0) { e.noteOff (note); note = -1; }
            last = none; sliding = false; shown = -1; pos += inc; return;
        }
        long long s; double frac, since; locate (s, frac, since);
        if (s != last)
        {
            last = s;
            const int total = both ? 2 * length : length, k = (int) (((s % total) + total) % total), i = k < length ? k : kSteps + k - length;
            const auto st = Step::unpack (steps[(size_t) i].load (std::memory_order_relaxed));
            shown = i;
            const int old = note; const bool tie = sliding && old >= 0;
            sliding = false;
            if (st.on)
            {
                const int n = std::min (127, std::max (0, held[nHeld - 1] + st.semi));
                float v = st.accent ? std::min (1.0f, vel[nHeld - 1] + 0.2f) : 0.7f * vel[nHeld - 1];
                // La voz suena a 0.35 + 0.65 v: la fantasma queda unos 10 dB por debajo de la nota normal.
                if (st.ghost) v = (0.3f * (0.35f + 0.65f * v) - 0.35f) / 0.65f;
                slideNow = tie;
                if (! tie && old >= 0) e.noteOff (old);
                if (! (tie && old == n)) { e.noteOn (n, v); if (tie) e.noteOff (old); }
                note = n; sliding = st.slide;
            }
            else if (old >= 0) { e.noteOff (old); note = -1; }
        }
        else if (note >= 0 && ! sliding && (gate >= fullGate ? frac : since) >= gate) { e.noteOff (note); note = -1; }
        pos += inc;
    }
private:
    /** Paso y fraccion ya con swing: los pasos pares se alargan y los impares entran tarde.
        since: lo que ha pasado desde que entro, en pasos sin swing. El swing mueve las notas, no cambia lo que duran. */
    void locate (long long& s, double& frac, double& since) const noexcept
    {
        const double p = pos + eps, pair = std::floor (p * 0.5), x = p - 2 * pair, cut = 1.0 + swing;
        const bool odd = x >= cut;
        s = 2 * (long long) pair + (odd ? 1 : 0); since = odd ? x - cut : x; frac = since / (odd ? 2 - cut : cut);
    }
    void remove (int n) noexcept { int w = 0; for (int i = 0; i < nHeld; ++i) if (held[i] != n) { held[w] = held[i]; vel[w++] = vel[i]; } nHeld = w; }
    static constexpr long long none = -(1LL << 60); static constexpr double eps = 1.0e-5;
    int held[33] {}, nHeld = 0, note = -1; float vel[33] {}; double pos = 0, inc = 0, swing = 0; long long last = none; bool sliding = false, playing = false;
};

/** notesB: segunda parte; vacia, la frase tiene una sola. swing: 0.33 es tresillo.
    preset, rate, gate: el sonido y la velocidad pensados para la frase. root y bpm son solo la sugerencia que muestra el menu. */
struct NamedRiff { const char* cat; const char* name; int length; const char* notes; const char* preset; int rate; float gate; int root, bpm; const char* notesB = ""; float swing = 0; };
/** Notacion: semitono, "." silencio, "!" acento, "?" nota fantasma, "~" liga con el siguiente. */
inline const std::array<NamedRiff, 116>& factoryRiffs()
{
    static const std::array<NamedRiff, 116> r { {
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
        { "HARD TECHNO", "Tritono", 16, ". . 0! . . . 0 . . . 1! . . . 0~ 6", "Alarma Larga", 3, 0.9f, 41, 148 },
        { "MAKINA", "Galopa Invertida", 16, "0! 0 0!~ 0 0! 0 0~ 0 0! 0 0!~ 0 3! 3 0~ 0", "Pito Granulado", 3, 0.8f, 60, 170 },
        { "MAKINA", "Saltillo", 16, "0!~ 0~ 0 0 3!~ 3~ 3 0 0!~ 0~ 0 0 5!~ 5~ 5 3", "Pito Motor", 3, 0.8f, 60, 168 },
        { "MAKINA", "Pito Combinado", 16, "0! 0 0~ 0 12! 12 0~ 0 0!~ 0 0 0 7!~ 7 12~ 12", "Pito Nasal", 3, 0.75f, 60, 170 },
        { "MAKINA", "Octavas Old School", 16, "0!~ 0 12~ 12 0!~ 0 12~ 12 0!~ 0 12~ 12 0! 12 0 12", "Buzz Old School", 3, 0.75f, 53, 165 },
        { "MAKINA", "Pedal", 16, "0 12! 0 10! 0 7! 0 8! -4 8! -4 7! -2 5! -2 3!", "Muro Moderno", 1, 0.92f, 53, 170 },
        { "MAKINA", "Tres Tres Dos", 16, "12! 7 0 12! 7 0 12! 7 10! 5 -2 10! 5 -2 10! 3", "Pluck de Arpegio", 1, 0.9f, 60, 168 },
        { "MAKINA", "Contra Cortada", 16, ". . 0!~ 0 . . 0 0 . . 0! 0 0 . 0!~ 0", "Contra Distorsionada", 3, 0.75f, 41, 170 },
        { "MAKINA", "Piano de Cierre", 16, "0! . 12 . 10 . 0! . 12 . 0! 7 . 0! 12 .", "Stab de Piano", 3, 0.8f, 53, 170 },
        { "MAKINA", "Entrada Tarde", 16, ". . 12!~ 12 10 8 . 7 . 5!~ 5 3 . 2 3 .", "Lead con Vibrato", 1, 0.9f, 53, 165 },
        { "MAKINA", "Anacrusa", 16, "7!~ 7~ 7 . 3 5 7 . 8!~ 8 7 5 . -2 0 3", "Lead con Vibrato", 1, 0.9f, 53, 168 },
        { "HARD TECHNO", "Rodante Fantasma", 16, ". 0? 0! 0! . 0? 0! 0! . 0? 0! 0! . 0? 0! 1", "Rodante Sucio", 3, 0.7f, 41, 150 },
        { "HARD TECHNO", "Trote", 16, ". 0? 0! 0? . 0 0! 0? . 0? 0! 0 . 0? 12! 0?", "Sierra Rodante", 3, 0.7f, 41, 152 },
        { "HARD TECHNO", "Gancho Cortado", 16, "0!~ 0 . 0!~ 0~ 0 . . 0!~ 0~ 0 . 1!~ 1 . 12?", "Grito Industrial", 3, 0.85f, 53, 152 },
        { "HARD TECHNO", "Puerta Rota", 16, "0! . . 0 0? 0 0! . 0 0? 0! 0 0? 0 1! .", "Puerta Oxidada", 3, 0.6f, 41, 150 },
        { "HARD TECHNO", "Freno a Contra", 16, ". . 0!~ 0 . . 0!~ 0 . . 0!~ 0 . 12? 0! 1", "Screech Frenado", 3, 0.85f, 53, 155 },
        { "HARD TECHNO", "Galopa Industrial", 16, "0!~ 0 0? 0 0!~ 0 0? 1 0!~ 0 0? 0 6!~ 6 3? 1", "Pito Industrial", 3, 0.75f, 53, 155 },
        { "HARD TECHNO", "Tres por Cuatro", 16, "0! 0? 12 0! 0? 12 0! 0? 1 0! 0? 12 0! 0? 3 1", "Zumbido", 3, 0.6f, 41, 152 },
        { "HARD TECHNO", "Sirena Motor", 16, "0!~ 0~ 0~ 0 . . 1!~ 1~ 1~ 1 . . 6!~ 6~ 3~ 1", "Alarma Motor", 1, 0.9f, 53, 148 },
        { "MAKINA A+B", "Galopa Doble", 16, "0! 0 0~ 0 0! 0 0~ 0 3! 3 3~ 3 3!~ 3~ 3 5", "Pito Granulado", 3, 0.8f, 60, 170, "-2! -2 -2~ -2 -2! -2 -2~ -2 5!~ 5 3 3 2!~ 2 -2 2" },
        { "MAKINA A+B", "Anacrusa Larga", 16, "0!~ 0 3 . 7!~ 7 5 3 8!~ 8 7 5 3 . 2 3", "Lead con Vibrato", 1, 0.9f, 53, 168, "5!~ 5 3 . 2!~ 2 3 5 7!~ 7~ 7 . . -5 -2 2" },
        { "MAKINA A+B", "Tras el Tiempo", 16, ". . 12! 10 8~ 8 7 . . . 10! 8 7~ 7 5 .", "Lead Amanecer", 1, 0.92f, 53, 165, ". . 8! 7 5~ 5 3 . 2! . 3 5 2~ 2 -5 ." },
        { "MAKINA A+B", "Pregunta y Respuesta", 16, "0! . 0 3 . 7 . 8~ 7 . 5 . 3! . 5 .", "Costa Dorada", 3, 0.75f, 53, 168, "0! . 0 3 . 7 . 10~ 8 . 7 . 2! . 0 ." },
        { "MAKINA A+B", "Contra Jugada", 16, ". . 0!~ 0 . . 0!~ 0 . . 0! 0 0 . 0!~ 0", "Contra Distorsionada", 3, 0.75f, 41, 170, ". . -4!~ -4 . . -4!~ -4 . . -2! -2 -2 . 3! 2" },
        { "MAKINA A+B", "Pedal que Baja", 16, "0 . 12! . 0 . 12! 10 0 . 8! . 0 . 7! 8", "Muro Moderno", 3, 0.8f, 53, 170, "-4 . 8! . -4 . 8! 7 -2 . 5! . -2 . 3! 2" },
        { "MAKINA A+B", "Tres Tres Dos Largo", 16, "0! 7 12 0! 7 12 0! 7 -4! 3 8 -4! 3 8 -4! 3", "Pluck de Arpegio", 1, 0.9f, 60, 168, "-5! 3 7 -5! 3 7 -5! 3 -2! 5 10 -2! 5 10 -2! 2" },
        { "MAKINA A+B", "Piano Partido", 16, "0! . 12 . 0 12 . 0! . 12 . 0! . 12 7 .", "Stab de Piano", 3, 0.8f, 53, 170, "-4! . 8 . -4 8 . -4! . 8 . -2! . 10 5 ." },
        { "MAKINA A+B", "Saltillo Alterno", 16, "0!~ 0~ 0 7 0!~ 0~ 0 7 3!~ 3~ 3 7 3!~ 3~ 3 5", "Pito Motor", 3, 0.8f, 60, 168, "-4!~ -4~ -4 3 -4!~ -4~ -4 3 -2!~ -2~ -2 5 -2! -2 2 5" },
        { "MAKINA A+B", "Octavas en Marcha", 16, "0! . 12 0 . 12 0! . 12 . 0! 12 0 . 12 .", "Buzz Old School", 3, 0.7f, 53, 165, "-4! . 8 -4 . 8 -4! . 8 . -2! 10 -2 . 10 12" },
        { "MAKINA A+B", "Redoble Final", 16, "0! . . . 0! . . . 3! . . . 2! . . .", "Relincho", 3, 0.7f, 41, 168, "0! . 0 . 3! . 3 . 5! 5 5 5 7! 7 10 12" },
        { "MAKINA A+B", "Hasta la Octava", 16, "0! . 3 5 7~ 7 . 5 3! . 5 7 8~ 8 . 7", "Supersierra", 1, 0.9f, 53, 168, "5! . 7 8 10~ 10 . 8 7! 8 10 11 12~ 12~ 12 ." },
        { "HARD TECHNO A+B", "Trote Doble", 16, ". 0? 0! 0 . 0? 0! 0 . 0? 0! 0 . 0? 0! 3", "Rodante Sucio", 3, 0.7f, 41, 150, ". 0? 0! 0 . 0? 0! 0 . 0? 1! 0 . 0 -2! 0?", 0.12f },
        { "HARD TECHNO A+B", "Voces Cortadas", 16, "0!~ 0 . . . 0!~ 0~ 0 . . 0!~ 0 . . 1!~ 1", "Grito Industrial", 3, 0.85f, 53, 152, "0!~ 0 . . . 0!~ 0~ 0 . 6!~ 6 . 3! . 1! ." },
        { "HARD TECHNO A+B", "Golpe Triple", 16, "0! . 0 0 . . 0! 0 0! . . 0 . 0 0! .", "Pneumatic Stab", 3, 0.5f, 41, 152, "0! . 0 0 . . 0! 0 1! . . 1 . 0 12! 0" },
        { "HARD TECHNO A+B", "Freno Largo", 16, ". . 0!~ 0~ 0~ 0 . . . . 0!~ 0~ 0 . 0 .", "Screech Frenado", 3, 0.85f, 53, 155, ". . 1!~ 1~ 1~ 1 . . 6!~ 5~ 3~ 1 0 . 0! ." },
        { "HARD TECHNO A+B", "Motor Frigio", 16, ". 0? 0! 0? . 0? 0! 0? . 0? 0! 0? . 0? 1! 0?", "Motor Subterraneo", 3, 0.65f, 41, 150, ". 0? 0! 0? . 0? 0! 12? . 0? 3! 1? . 0? 1! -2", 0.2f },
        { "HARD TECHNO A+B", "Tres Contra Cuatro", 16, "0! . 0? 0! . 0? 0! . 0? 1! . 0? 0! . 0? 0!", "Stab Cemento", 3, 0.6f, 41, 155, ". 0? 0! . 0? 1! . 0? 0! . 0? 3! . 0? 1! 0" },
        { "HARD TECHNO A+B", "Sirena Lenta", 16, "0!~ 0~ 0~ 0~ 1~ 1~ 1~ 1 0!~ 0~ 0~ 0~ 3~ 3~ 1 .", "Siren District", 1, 0.95f, 41, 150, "6!~ 6~ 6~ 6~ 5~ 5~ 5~ 5 3!~ 3~ 1~ 1~ 0~ 0 . ." },
        { "HARD TECHNO A+B", "Acido Rodante", 16, "0! 0 12~ 0 . 0 3!~ 0 1 . 0! 0 . 12~ 10 0", "Acid Riot", 3, 0.6f, 41, 150, "0! 0 12~ 0 . 0 3!~ 0 6 . 5! 3 . 1~ 0 -2", 0.15f },
        { "HARD TECHNO A+B", "Taladro Doble", 16, "0! 0 0 0 . . 0! 0 0! 0 0 0 . . 1! 1", "Taladro", 3, 0.55f, 41, 152, "0! 0 0 0 . . 0! 0 3! 3 1 1 0! 0 12 12" },
        { "HARD TECHNO A+B", "Puerta Abierta", 16, "0! . 0? 0 . 0 0! . 0? 0 . 0 0! . 1 .", "Puerta Oxidada", 3, 0.6f, 41, 150, "0! . 0? 0 . 0 0! . 0? 0 6! . 5! . 1 0" },
        { "HARD TECHNO A+B", "Galope Largo", 16, "0! . 0 0 0! . 0 0 0! . 0 0 1! . 0 0", "150 Pressure", 3, 0.55f, 41, 152, "0! . 0 0 0! . 0 0 3! . 3 1 0! 0? 12 0?", 0.1f },
        { "HARD TECHNO A+B", "Grito y Silencio", 16, "0!~ 0~ 12 . . . . . . . 0! . 0 . . .", "Concrete Scream", 3, 0.8f, 41, 150, "0!~ 0~ 12 . . . . . . . 1! . 0 . 6!~ 1" },
        { "HARD TECHNO A+B", "Rodante Quinta", 16, ". 0 0! 0? . 0 0! 0? . 0 0! 0? . 0 7! 0?", "Sierra Rodante", 3, 0.65f, 53, 150, ". 0 0! 0? . 0 0! 12? . 0 -5! 0? . 0 -2! 1", 0.1f },
        { "HARD TECHNO A+B", "Rodante a Tres", 16, ". 0? 0 0! . 0? 0! 0 . 0! 0? 0 . 0 0? 0!", "Growl Bucket", 3, 0.6f, 41, 152, ". 0? 0 0! . 0? 0! 0 . 3! 0? 0 . 1 0? 0!" },
        { "HARD TECHNO A+B", "Octava Fantasma", 16, "0 12? 0! 0 . 12? 0! 0 0 12? 0! 0 . 12? 0! 3", "Rodante Sucio", 3, 0.6f, 53, 150, "0 12? 0! 0 . 12? 0! 0 1 12? 1! 1 . 12? 0! -2", 0.12f },
        { "HARD TECHNO A+B", "Sube y Vuelve", 16, ". 0 0 0! . 1 1 1! . 3 3 3! . 1 1 0!", "Paso Banda", 3, 0.6f, 41, 150, ". 0 0 0! . 1 1 1! . 6 6 5! . 3 1 0!" },
        { "HARD TECHNO A+B", "Bajo en Grupos", 16, "0? 0! 0 . 0? 0! . 0 0? 0! 0 . 0! . 0 0?", "Sierra Cruda", 3, 0.65f, 53, 148, "0? 0! 0 . 0? 0! . 0 0? 3! 1 . 0! . -2 0?", 0.1f },
        { "HARD TECHNO A+B", "Doble Golpe", 16, ". . 0! 0! . . . 0 . . 0! 0! . . 1 .", "Stab Cemento", 3, 0.5f, 41, 155, ". . 0! 0! . . . 0 . . 3! 3! . 1 . 0" },
        { "HARD TECHNO A+B", "Cinco Golpes", 16, "0! . . 0 . . 0! . . 0 . . 0! . . .", "Pneumatic Stab", 3, 0.6f, 41, 152, "0! . . 0 . . 1! . . 0 . . 6! . 5 ." },
        { "HARD TECHNO A+B", "Hueco Grande", 16, "0!~ 0 . 12! . . . . . . . . 0? 0? 0 0!", "Puerta Oxidada", 3, 0.75f, 41, 150, "0!~ 0 . 12! . . . . . . 6! . 5? 3? 1 0!" },
        { "HARD TECHNO A+B", "Llamada Industrial", 16, ". . 12!~ 12 . . 11!~ 11 . . 12!~ 12 . 6 . .", "Pito Industrial", 3, 0.85f, 41, 152, ". . 12!~ 12 . . 8!~ 8 . . 7!~ 7~ 6~ 6 . ." },
        { "HARD TECHNO A+B", "Motor Diesel", 16, "0! 0? 0 0? 0! 0? 0 0? 0! 0? 0 0? 0! 0? 0 1?", "Zumbido", 3, 0.6f, 41, 150, "0! 0? 0 0? 0! 0? 3 0? 0! 0? 1 0? -2! 0? -1 0?", 0.15f },
        { "HARD TECHNO A+B", "Motor a Rafagas", 16, "0! 0 0 0 . . . . 0! 0 . . 0! . . .", "Taladro", 5, 0.7f, 41, 150, "0! 0 0 0 . . . . 0! 0 0 0 1! 1 12 12" },
        { "HARD TECHNO A+B", "Motor que Cae", 16, "12! 0? 0 0 10! 0? 0 0 8! 0? 0 0 7! 0? 0 0", "Schranz Loop", 3, 0.55f, 41, 155, "6! 0? 0 0 5! 0? 0 0 3! 0? 0 0 1! 0? 0! 0" },
        { "HARD TECHNO A+B", "Cinco Contra Cuatro", 15, "0! . 0? 0 . 0! . 0? 3 . 0! . 0? 1 .", "Dos Octavas", 3, 0.6f, 41, 150, "0! . 0? 0 . 0! . 0? 6 . 5! . 3? 1 ." },
        { "HARD TECHNO A+B", "Siete y Siete", 14, "0!~ 12 . 0? 0 . 0 0!~ 12 . 0? 1 . 0", "Acid Riot", 3, 0.6f, 41, 150, "0!~ 12 . 0? 0 . 0 3!~ 10 . 0? 1 . -2" },
        { "MAKINA A+B", "Rodante de Nave", 16, ". 0 12! 0 . 0 12! 0 . 0 12! 0 . 3 12! 3", "Nave Industrial", 3, 0.6f, 41, 168, ". -4 8! -4 . -4 8! -4 . -2 10! -2 . 5 10! 12" },
        { "MAKINA A+B", "Pito a Tres", 16, "0! 0 0 7! 7 7 8! 8 8 7! 7 7 3! 3 5! 5", "Pito Nasal", 3, 0.75f, 60, 170, "-4! -4 -4 3! 3 3 5! 5 5 3! 3 3 2! 2 -2! 2" },
        { "MAKINA A+B", "Cinco de Fiesta", 15, "0! 3 7 3 0 3! 7 12 7 3 5! 8 12 8 5", "Pluck de Arpegio", 3, 0.7f, 60, 165, "-4! 0 3 0 -4 -2! 2 5 2 -2 0! 3 7 12 7" },
        { "MAKINA A+B", "Contra con Eco", 16, ". . 0! 0? . . 0! 0? . . 3! 3? . . 2! -2?", "Contratiempo", 3, 0.7f, 41, 168, ". . -4! -4? . . -4! -4? . . -2! -2? . 3! 5 7" },
        { "MAKINA A+B", "Himno Cortado", 16, "7!~ 7 . 7 8! . 7 . 3!~ 3 . 3 5! . 3 .", "Metal Dorado", 3, 0.75f, 53, 168, "0!~ 0 . 0 3! . 5 . 7!~ 7 . 10 8 7 5 2" },
        { "MAKINA A+B", "Vuelta a la Nave", 16, "12!~ 12~ 12 0? 10!~ 10 0? 8! 0? 7!~ 7 0? 8 7 5 3", "Muro Moderno", 3, 0.8f, 53, 170, "5!~ 5~ 5 0? 3!~ 3 0? 2! 0? 3!~ 3 0? 2 3 5 7" },
        { "GABBER", "Puerto Viejo", 16, "0! . 0 . . 0 . . 3! . 3 . . 1 . .", "Rotterdam", 3, 0.8f, 53, 180, "0! . 0 . . 0 . . 6! . 5 . 3 . 1 ." },
        { "GABBER", "Contra Gabber", 16, ". . 0! . . . 0! . . . 0! . . . 3! .", "Stab Gabber", 3, 0.7f, 53, 175, ". . 0! . . . 0! . . . -2! . . . 1! 0" },
        { "GABBER", "Nave Clausurada", 16, "0! . 3 0! . 7 . 0 8! . 7 3! . 2 . 3", "Rave a 180", 3, 0.7f, 53, 170, "-4! . 0 -4! . 3 . -4 -2! . 2 -2! . 5 3 2" },
        { "GABBER", "Pogo", 16, "0! 0 . 0! 0 . 0! . 0! 0 . 0! 0 . 3! .", "Hoover Triturado", 3, 0.65f, 53, 180, "0! 0 . 0! 0 . 0! . 1! 1 . 6! 5 . 3! 1" },
        { "GABBER", "Sirena de Puerto", 16, "0!~ 0~ 0~ 0 3!~ 3~ 3~ 3 6!~ 6~ 6~ 6 5!~ 5~ 3~ 1", "Sirena Gabber", 1, 0.95f, 48, 175, "0!~ 0~ 0~ 0 3!~ 3~ 3~ 3 8!~ 8~ 7~ 7 6!~ 6~ 6 ." },
        { "GABBER", "Silbato y Golpe", 16, "12! . 12 . 12 12 . . 10! . 10 . 7 7 . .", "Silbato Hardcore", 3, 0.65f, 53, 180, "12! . 12 . 12 12 . . 8! . 8 . 7 5 3 2" },
        { "GABBER", "Himno de Estadio", 16, "0!~ 0 3 . 7!~ 7 8 7 5!~ 5 3 . 2!~ 2 -2 .", "Coro Distorsionado", 1, 0.9f, 53, 170, "0!~ 0 3 . 7!~ 7 10 8 7!~ 7 5 3 0!~ 0~ 0 ." },
        { "GABBER", "Bajo a Golpes", 16, ". 0! 0 0 . 0! 0 0 . 0! 0 0 . 3! 1 0", "Bajo Recortado", 3, 0.65f, 41, 180, ". 0! 0 0 . 0! 0 0 . -2! -2 -2 . 1! 1 12" },
        { "GABBER", "Grito Final", 16, "0!~ 0~ 0 . . . 0! . 0!~ 0 . . 6! . 5 .", "Screech Hardcore", 3, 0.8f, 53, 185, "0!~ 0~ 0 . . . 0! . 8! . 7 . 6! 5 3 1" },
        { "GABBER", "Taladro a Tresillos", 12, "0! 0 0 . . . 0! 0 0 3! 3 3", "Taladro Hardcore", 4, 0.7f, 53, 175, "0! 0 0 . . . 6! 5 3 1! 1 0" },
        { "GABBER", "Tiron Inverso", 16, ". . 0!~ 0 . . 0!~ 0 . . 3!~ 3 . . 1!~ 1", "Hoover Inverso", 3, 0.95f, 53, 175, ". . 0!~ 0 . . 0!~ 0 . . 6!~ 6 . 5!~ 5 3" },
        { "GABBER", "Enjambre Bajo Techo", 16, "0!~ 0~ 0~ 12~ 0~ 0 3 . 0!~ 0~ 7~ 0 . 1 3 .", "Enjambre", 3, 0.9f, 53, 165, "0!~ 0~ 0~ 12~ 0~ 0 3 . -2!~ -2~ 5~ -2 . 1 0 ." } } };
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
        for (; *p == '!' || *p == '~' || *p == '?'; ++p) (*p == '!' ? s.accent : *p == '?' ? s.ghost : s.slide) = true;
        r[(size_t) i++] = s;
    }
    for (; i < kSteps; ++i) r[(size_t) i].on = false;
    return r;
}
} // namespace vr
