// Pruebas del motor sin DAW. Uso: VRTests [carpeta para WAV y capturas]
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_dsp/juce_dsp.h>
#include <iostream>
#include <set>
using namespace juce;

static int fails = 0;
static void check (bool ok, const String& what) { if (! ok) ++fails; std::cout << (ok ? "ok    " : "FALLO ") << what << std::endl; }

struct Rig
{
    VacuumRiotProcessor p; double sr; int bs; AudioBuffer<float> out; int pos = 0;
    Rig (double s = 48000, int b = 256) : sr (s), bs (b) { p.enableAllBuses(); p.setRateAndBufferSizeDetails (s, b); p.prepareToPlay (s, b); }
    void set (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
    AudioBuffer<float> run (double secs, std::vector<std::pair<double, MidiMessage>> ev)
    {
        const int n = (int) (secs * sr); AudioBuffer<float> o (2, n); o.clear();
        for (int i = 0; i < n; i += bs)
        {
            const int len = jmin (bs, n - i); MidiBuffer m;
            for (auto& [t, e] : ev) { const int s = (int) (t * sr); if (s >= i && s < i + len) m.addEvent (e, s - i); }
            AudioBuffer<float> v (o.getArrayOfWritePointers(), 2, i, len); p.processBlock (v, m);
        }
        return o;
    }
};
static float rms (const AudioBuffer<float>& b, double a, double z, double sr) { return b.getRMSLevel (0, (int) (a * sr), (int) ((z - a) * sr)); }
/** Sonoridad de corto plazo: la ventana de 50 ms mas fuerte (justa tambien para stabs). */
static float loudest (const AudioBuffer<float>& b, double sr) { float m = 0; for (double t = 0; t < jmin (1.1, b.getNumSamples() / sr - 0.06); t += 0.025) m = jmax (m, rms (b, t, t + 0.05, sr)); return Decibels::gainToDecibels (m); }
static bool finite (const AudioBuffer<float>& b) { for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false; return true; }
static auto on (int n, float v = 0.85f) { return MidiMessage::noteOn (1, n, v); }
static auto off (int n) { return MidiMessage::noteOff (1, n); }
static void wav (const File& f, const AudioBuffer<float>& b, double sr)
{
    f.deleteFile(); std::unique_ptr<OutputStream> os = f.createOutputStream(); WavAudioFormat w;
    if (auto wr = w.createWriterFor (os, AudioFormatWriterOptions{}.withSampleRate (sr).withNumChannels (2).withBitsPerSample (24))) wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
/** Energia armonica frente a todo lo demas (aliasing) para una nota estable. */
static float inharmonicDb (const AudioBuffer<float>& b, double f0, double sr)
{
    constexpr int order = 15, N = 1 << order; dsp::FFT fft (order); std::vector<float> d ((size_t) N * 2);
    for (int i = 0; i < N; ++i) { const double x = 2 * MathConstants<double>::pi * i / (N - 1); d[(size_t) i] = b.getSample (0, (int) (0.5 * sr) + i) * (float) (0.35875 - 0.48829 * std::cos (x) + 0.14128 * std::cos (2 * x) - 0.01168 * std::cos (3 * x)); }
    fft.performFrequencyOnlyForwardTransform (d.data());
    double h = 0, o = 0; const double bin = sr / N;
    for (int i = 20; i < N / 2; ++i) { const double k = i * bin / f0, dist = std::abs (k - std::round (k)) * f0 / bin; (dist < 6 ? h : o) += (double) d[(size_t) i] * d[(size_t) i]; }
    return (float) (10 * std::log10 (o / h));
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    // --quick (CI): menos sonidos al azar. La version completa se pasa en local antes de subir.
    const bool quick = argc > 1 && String (argv[1]) == "--quick";
    if (quick) argc = 1;
    const int nChaos = quick ? 20 : 150, nMutate = quick ? 40 : 300, nRiff = quick ? 1000 : 20000;
    const File dir = argc > 1 ? File::getCurrentWorkingDirectory().getChildFile (argv[1]) : File();
    if (argc > 1) dir.createDirectory();
    const auto& all = vr::factoryPresets();

    // 1. Todos los presets: suenan, no recortan, nivel coherente y vuelven al silencio
    {
        float lo = 99, hi = -99;
        for (int i = 0; i < (int) all.size(); ++i)
        {
            Rig r; r.p.loadFactory (i);
            const bool bass = String (all[(size_t) i].cat) == "BASS", hyb = String (all[(size_t) i].cat) != "SCREECH";
            const int n = bass ? 33 : hyb ? 48 : 60;
            auto b = r.run (3.0, { { 0.0, on (n) }, { 1.2, off (n) }, { 1.5, on (n + 3) }, { 2.2, off (n + 3) } });
            const float pk = b.getMagnitude (0, b.getNumSamples()), db = loudest (b, 48000);
            lo = jmin (lo, db); hi = jmax (hi, db);
            std::cout << "      " << String (all[(size_t) i].name).paddedRight (' ', 24) << " nivel " << String (db, 1) << " dB  pico " << String (pk, 2) << std::endl;
            if (! finite (b) || pk > 1.0f || db < -26) check (false, String ("preset ") + all[(size_t) i].name);
            if (argc > 1) wav (dir.getChildFile (String (i + 1).paddedLeft ('0', 2) + " " + File::createLegalFileName (all[(size_t) i].name) + ".wav"), b, 48000);
        }
        check (hi - lo < 10, "dispersion de nivel entre presets " + String (hi - lo, 1) + " dB");
    }
    // 2. Silencio tras soltar y sin notas colgadas
    { Rig r; r.set ("delay", 0); r.set ("reverb", 0); r.set ("release", 0.1f); r.run (0.5, { { 0, on (60) }, { 0.1, on (64) }, { 0.3, off (60) }, { 0.35, off (64) } }); auto b = r.run (1, {}); check (rms (b, 0.5, 1, 48000) < 1e-5f && r.p.activeVoices == 0, "silencio tras soltar"); }
    { Rig r; r.set ("dist", 1); r.p.reset(); auto b = r.run (0.3, {}); check (b.getMagnitude (0, b.getNumSamples()) < 1e-4f, "sin clic al arrancar, pico " + String (b.getMagnitude (0, b.getNumSamples()), 6)); }
    // 3. Afinacion y modos de tono
    {
        auto f0 = [] (const AudioBuffer<float>& b, double t, double sr) { // autocorrelacion
            const int s = (int) (t * sr), n = 4096; double best = 0; int bl = 0; double e = 0;
            for (int i = 0; i < n; ++i) e += square ((double) b.getSample (0, s + i));
            std::vector<double> c (1200); for (int l = 40; l < 1200; ++l) { double x = 0; for (int i = 0; i < n; ++i) x += (double) b.getSample (0, s + i) * b.getSample (0, s + i + l); c[(size_t) l] = x / e; best = jmax (best, c[(size_t) l]); }
            for (int l = 41; l < 1199; ++l)
                if (c[(size_t) l] > 0.93 * best && c[(size_t) l] >= c[(size_t) l - 1] && c[(size_t) l] >= c[(size_t) l + 1]) { bl = l; break; } return bl ? sr / bl : 0.0; };
        auto mk = [&] (float blend, const char* pid, const char* mid, int mode) { Rig r; for (auto* z : { "hDetune", "hPulse", "hSub", "hChorus", "sMove", "sFm", "dist", "delay", "reverb", "sReso", "sDrive" }) r.set (z, 0); r.set ("blend", blend); r.set (pid, 0.5f); r.set (mid, (float) mode); r.set ("sweep", 0.5f); auto b = r.run (1.5, { { 0, on (69) } }); return std::pair { f0 (b, 0.04, 48000), f0 (b, 1.2, 48000) }; };
        auto isNear = [] (double a, double b) { return std::abs (1200 * std::log2 (a / b)) < 20; };
        auto a = mk (0, "hPitch", "hMode", 0); check (a.first > 500 && isNear (a.second, 440), "hoover DOWN " + String (a.first, 0) + " -> " + String (a.second, 1) + " Hz");
        a = mk (0, "hPitch", "hMode", 1); check (a.first < 380 && isNear (a.second, 440), "hoover UP " + String (a.first, 0) + " -> " + String (a.second, 1) + " Hz");
        a = mk (1, "sPitch", "sMode", 0); check (a.first > 500 && isNear (a.second, 440), "screech DOWN " + String (a.first, 0) + " -> " + String (a.second, 1) + " Hz");
        a = mk (1, "sPitch", "sMode", 1); check (a.first < 380 && isNear (a.second, 440), "screech UP " + String (a.first, 0) + " -> " + String (a.second, 1) + " Hz");
        Rig r; for (auto* z : { "hDetune", "hPulse", "hSub", "hChorus", "hPitch", "dist", "delay", "reverb", "blend" }) r.set (z, 0); r.set ("bend", 24);
        auto b = r.run (1, { { 0, on (57) }, { 0.1, MidiMessage::pitchWheel (1, 16383) } }); check (isNear (f0 (b, 0.5, 48000), 880), "bend +24 st");
    }
    // 4. Aliasing con nota aguda
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        Rig r (sr); for (auto* z : { "hDetune", "hPulse", "hSub", "hChorus", "hPitch", "dist", "delay", "reverb", "blend" }) r.set (z, 0); r.set ("sustain", 1);
        auto b = r.run (1.6, { { 0, on (84) } }); const float d = inharmonicDb (b, 1046.502, sr);
        Rig q (sr); for (auto* z : { "sMove", "sPitch", "dist", "delay", "reverb" }) q.set (z, 0); q.set ("blend", 1); q.set ("sFm", 0.5f); q.set ("sDrive", 0.7f); q.set ("sustain", 1);
        auto c = q.run (1.6, { { 0, on (84) } }); const float e = inharmonicDb (c, 1046.502, sr);
        check (d < -45 && e < -30, "aliasing C6 a " + String (sr) + ": hoover " + String (d, 1) + " dB, screech " + String (e, 1) + " dB");
    }
    // 5. Estabilidad: extremos aleatorios, frecuencias y bloques variados
    {
        Random rn (7); bool ok = true; float mx = 0;
        for (double sr : { 22050.0, 44100.0, 192000.0 }) for (int k = 0; k < 8; ++k)
        {
            Rig r (sr, 1 + rn.nextInt (900)); for (auto& d : vr::paramDefs()) r.p.apvts.getParameter (d.id)->setValueNotifyingHost (rn.nextBool() ? (float) rn.nextInt (2) : rn.nextFloat());
            r.set ("output", 6); std::vector<std::pair<double, MidiMessage>> ev; for (int j = 0; j < 40; ++j) { const int n = rn.nextInt (128); const double t = rn.nextDouble() * 0.5; ev.push_back ({ t, on (n, 1) }); if (j % 3) ev.push_back ({ t + 0.1, off (n) }); }
            ev.push_back ({ 0.2, MidiMessage::controllerEvent (1, 1, 127) }); ev.push_back ({ 0.3, MidiMessage::channelPressureChange (1, 127) });
            auto b = r.run (0.7, ev); ok = ok && finite (b); mx = jmax (mx, b.getMagnitude (0, b.getNumSamples()));
        }
        check (ok && mx <= 1.0f, "extremos aleatorios, pico " + String (mx, 3));
    }
    // 6. Legato: no reinicia; mono vuelve a la nota anterior
    {
        Rig r; r.set ("voices", 2); r.set ("decay", 0.15f); r.set ("sustain", 0); r.set ("delay", 0); r.set ("reverb", 0); auto b = r.run (1.4, { { 0, on (60) }, { 0.9, on (62) } });
        Rig q; q.set ("voices", 1); q.set ("decay", 0.15f); q.set ("sustain", 0); q.set ("delay", 0); q.set ("reverb", 0); auto c = q.run (1.4, { { 0, on (60) }, { 0.9, on (62) } });
        check (rms (b, 0.9, 1.1, 48000) < 0.01f && rms (c, 0.9, 1.1, 48000) > 0.02f, "legato no reinicia, mono si");
    }
    // 7. Muestra: importar, tono, guardar y recuperar estado
    {
        AudioBuffer<float> t (1, 44100); for (int i = 0; i < 44100; ++i) t.setSample (0, i, 0.5f * std::sin (2 * MathConstants<float>::pi * 440 * (float) i / 44100));
        AudioBuffer<float> t2 (2, 44100); t2.copyFrom (0, 0, t, 0, 0, 44100); t2.copyFrom (1, 0, t, 0, 0, 44100);
        const auto f = File::createTempFile ("wav"); wav (f, t2, 44100);
        Rig r; r.set ("sustain", 0); r.set ("decay", 0.01f); r.set ("delay", 0); r.set ("reverb", 0); r.set ("hDetune", 0.123f);
        check (r.p.loadSample (f).isEmpty(), "importar WAV"); r.p.setLocked (1, true);
        auto b = r.run (0.9, { { 0, on (72) } }); int z = 0; for (int i = 9600; i < 19200; ++i) z += b.getSample (0, i) <= 0 && b.getSample (0, i + 1) > 0;
        check (std::abs (z * 5 - 880) < 12, "muestra una octava arriba: " + String (z * 5) + " Hz");
        MemoryBlock mb; r.p.getStateInformation (mb); Rig q; q.p.setStateInformation (mb.getData(), (int) mb.getSize());
        check (q.p.getSampleInfo() == r.p.getSampleInfo() && q.p.isLocked (1) && std::abs (q.p.apvts.getRawParameterValue ("hDetune")->load() - 0.123f) < 1e-4f, "estado completo guardado y recuperado");
        auto c = q.run (0.9, { { 0, on (72) } }); check (rms (c, 0.3, 0.45, 48000) > 0.05f, "la muestra suena tras recuperar");
        const char junk[] = "basura"; q.p.setStateInformation (junk, 6); check (q.p.getSampleInfo().isNotEmpty(), "estado corrupto ignorado");
        f.replaceWithText ("no soy audio"); check (r.p.loadSample (f).isNotEmpty(), "archivo no valido rechazado"); f.deleteFile();
    }
    // 8. Generacion: respeta LOCK, deshace y siempre suena
    {
        Rig r; auto val = [&] (const char* id) { return r.p.apvts.getRawParameterValue (id)->load(); };
        r.p.setLocked (vr::secHoover, true); const float h = val ("hDetune"), s = val ("sFm"); r.p.chaos();
        check (approximatelyEqual (val ("hDetune"), h) && ! approximatelyEqual (val ("sFm"), s), "LOCK protege el bloque"); r.p.undo(); check (std::abs (val ("sFm") - s) < 1e-4f, "UNDO");
        r.p.setLocked (vr::secHoover, false); int quiet = 0; float mn = 9; double worst = 0;
        for (int i = 0; i < nChaos; ++i) { const auto t0 = Time::getMillisecondCounterHiRes(); r.p.chaos(); worst = jmax (worst, Time::getMillisecondCounterHiRes() - t0); r.p.reset(); auto b = r.run (0.5, { { 0, on (50) }, { 0.4, off (50) } }); const float v = loudest (b, 48000); mn = jmin (mn, v); quiet += v < -20.0f || ! finite (b); }
        check (quiet == 0, String (nChaos) + " sonidos generados, el mas flojo " + String (mn, 1) + " dB, generar tarda como mucho " + String (worst, 0) + " ms");
        quiet = 0; for (int i = 0; i < nMutate; ++i) { if (i % 10 == 0) r.p.chaos(); r.p.mutate(); r.p.reset(); auto b = r.run (0.3, { { 0, on (50) } }); quiet += loudest (b, 48000) < -24.0f || ! finite (b); }
        check (quiet == 0, String (nMutate) + " mutaciones audibles");
    }
    // 8b. Riff
    {
        struct Head final : AudioPlayHead { double ppq = 0, bpm = 120; bool play = true; Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (play); return i; } };
        auto prep = [] (Rig& r) { for (auto* z : { "hDetune", "hPitch", "hSub", "hPulse", "hChorus", "delay", "reverb", "dist", "blend" }) r.set (z, 0); r.set ("sustain", 1); r.set ("release", 0.005f); r.set ("attack", 0.001f); r.set ("riffOn", 1); r.set ("riffGate", 0.5f); };
        // 1/16 a 120 bpm = 125 ms por paso
        Rig r; prep (r); r.p.riff.set (vr::parseRiff ("0 . 0 0~ 0 . . .")); r.set ("riffLen", 8);
        auto b = r.run (2.2, { { 0.05, on (57) }, { 1.6, off (57) } });
        auto lv = [&] (double step) { return rms (b, 0.05 + 0.125 * step + 0.01, 0.05 + 0.125 * step + 0.05, 48000); };
        check (lv (0) > 0.02f && lv (0.55) < 1e-3f && lv (1) < 1e-3f && lv (2) > 0.02f && lv (3.55) > 0.02f && lv (5) < 1e-3f && lv (8) > 0.02f, "riff: pasos, silencios, slide y longitud");
        check (rms (b, 1.8, 2.2, 48000) < 1e-4f, "riff: calla al soltar");
        // Con transporte: la rejilla la marca el host aunque la tecla entre tarde (paso 0 pasado de la mitad)
        Rig q; prep (q); Head h; q.p.setPlayHead (&h); q.p.riff.set (vr::parseRiff ("0 0 0 0")); q.set ("riffLen", 4);
        AudioBuffer<float> o (2, 48000); bool first = true;
        for (int i = 0; i + 256 <= 48000; i += 256) { MidiBuffer m; if (first && i >= 4096) { m.addEvent (on (57), 0); first = false; } h.ppq = 4 + i / 48000.0 * 2; AudioBuffer<float> v (o.getArrayOfWritePointers(), 2, i, 256); q.p.processBlock (v, m); }
        int s0 = 0; while (s0 < 47000 && std::abs (o.getSample (0, s0)) < 0.01f) ++s0;
        check (std::abs (s0 - 6000) < 120, "riff: sincronizado con el host, entra en la muestra " + String (s0) + " (rejilla 6000)");
        q.p.setPlayHead (nullptr);
        MemoryBlock mb; r.p.getStateInformation (mb); Rig z; z.p.setStateInformation (mb.getData(), (int) mb.getSize());
        bool same = true; for (int i = 0; i < vr::kSteps; ++i) same = same && z.p.riff.steps[(size_t) i] == r.p.riff.steps[(size_t) i]; check (same, "riff guardado en el proyecto");
        const auto f = r.p.writeRiffMidi(); FileInputStream is (f); MidiFile mf; const bool rd = mf.readFrom (is); int notes = 0; if (rd) for (auto* e : *mf.getTrack (0)) notes += e->message.isNoteOn(); check (rd && notes == 3, "exportar MIDI: " + String (notes) + " notas, la ligada al mismo tono es una sola");
        int sparse = 0; for (int i = 0; i < nRiff; ++i) { r.p.newRiff(); int c = 0; for (auto& s : r.p.riff.get()) c += s.on; sparse += c < 4; } check (sparse == 0, String (nRiff) + " riffs generados, con menos de 4 notas: " + String (sparse));
        r.p.undo();
        // Un estado de la 1.0 no tiene parametros ni pasos de riff
        Rig old; old.set ("sFm", 0.77f); MemoryBlock ob; old.p.getStateInformation (ob); auto t = ValueTree::readFromData (ob.getData(), ob.getSize());
        t.removeProperty ("riff", nullptr); for (int i = t.getNumChildren(); --i >= 0;) if (t.getChild (i)["id"].toString().startsWith ("riff")) t.removeChild (i, nullptr);
        ob.reset(); { MemoryOutputStream os (ob, false); t.writeToStream (os); }
        Rig nw; nw.p.setStateInformation (ob.getData(), (int) ob.getSize());
        check (std::abs (nw.p.apvts.getRawParameterValue ("sFm")->load() - 0.77f) < 1e-4f && nw.p.apvts.getRawParameterValue ("riffOn")->load() < 0.5f && nw.p.riff.steps[0] > 0, "estado de la 1.0 compatible");
        for (auto& nr : vr::factoryRiffs()) { for (auto* line : { nr.notes, nr.notesB }) { if (*line == 0) continue; const auto rr = vr::parseRiff (line); bool any = false; for (int i = 0; i < nr.length; ++i) any = any || rr[(size_t) i].on; for (auto& x : rr) any = any && std::abs (x.semi) <= 12; if (! any || StringArray::fromTokens (line, " ", "").size() != nr.length) check (false, String ("riff ") + nr.name); } }
        // Cada riff trae su preset, RATE y GATE, y suena a un nivel parecido
        float lo = 0, hi = -100; bool good = true;
        for (int i = 0; i < (int) vr::factoryRiffs().size(); ++i)
        {
            const auto& f = vr::factoryRiffs()[(size_t) i];
            Rig d; Head hd; hd.play = false; hd.bpm = f.bpm; d.p.setPlayHead (&hd); d.p.loadRiff (i);
            auto val = [&] (const char* id) { return d.p.apvts.getRawParameterValue (id)->load(); };
            const bool set = d.p.getPresetName() == f.preset && d.p.getPresetIndex() >= 0 && roundToInt (val ("riffRate")) == f.rate && std::abs (val ("riffGate") - f.gate) < 0.01f && val ("riffOn") > 0.5f && (val ("riffAB") > 0.5f) == (*f.notesB != 0) && d.p.riff.empty (1) == (*f.notesB == 0) && std::abs (val ("riffSwing") - f.swing) < 0.01f;
            auto o2 = d.run ((*f.notesB != 0 ? 480.0 : 240.0) / f.bpm, { { 0, on (f.root) } }); d.p.setPlayHead (nullptr);
            const float v = loudest (o2, 48000); lo = jmin (lo, v); hi = jmax (hi, v);
            if (! set || ! finite (o2) || v < -26.0f || o2.getMagnitude (0, o2.getNumSamples()) > 1.0f) { good = false; std::cout << "      riff " << f.name << " " << v << " dB" << std::endl; }
        }
        check (good && hi - lo < 12, String (vr::factoryRiffs().size()) + " riffs con su sonido, entre " + String (lo, 1) + " y " + String (hi, 1) + " dB");
        {
            Rig d; auto val = [&] (const char* id) { return d.p.apvts.getRawParameterValue (id)->load(); };
            d.set ("hDetune", 0.111f); d.set ("sFm", 0.222f); d.p.setLocked (vr::secHoover, true); d.p.loadRiff (10);
            check (std::abs (val ("hDetune") - 0.111f) < 1e-3f && std::abs (val ("sFm") - 0.222f) > 1e-3f && d.p.getPresetName() == "Edited", "riff con sonido respeta LOCK");
            d.p.undo(); check (std::abs (val ("sFm") - 0.222f) < 1e-3f && val ("riffOn") < 0.5f, "un solo UNDO deshace el riff con su sonido");
            d.p.riffSound = false; d.p.loadRiff (12); check (std::abs (val ("sFm") - 0.222f) < 1e-3f && val ("riffOn") < 0.5f && d.p.riff.steps[0].load() == vr::parseRiff (".")[0].pack(), "opcion desactivada: solo cambia la frase");
            MemoryBlock sb; d.p.getStateInformation (sb); Rig e; e.p.setStateInformation (sb.getData(), (int) sb.getSize()); check (! e.p.riffSound, "opcion guardada en el proyecto");
        }
        // Mezcla: corte de graves y ducking
        {
            auto tone = [] (float hz, float cut) { vr::MixStage m; m.prepare (48000); m.set (cut, 0, -1, 0); double e = 0; for (int i = 0; i < 48000; ++i) { float l = std::sin (6.2831853f * hz * (float) i / 48000.0f), r2 = l; m.process (l, r2); if (i >= 24000) e += l * l; } return (float) (10 * std::log10 (e / 12000)); };
            bool untouched = true; { vr::MixStage m; m.prepare (48000); m.set (20, 0, -1, 1e-4); Random rnd (1); for (int i = 0; i < 20000; ++i) { const float x = rnd.nextFloat() - 0.5f; float l = x, r2 = -x; m.process (l, r2); untouched = untouched && ! (l < x || l > x || r2 < -x || r2 > -x); } }
            check (std::abs (tone (150, 150) + 3) < 0.2f && std::abs (tone (75, 150) + 12.3f) < 0.5f && std::abs (tone (2000, 150)) < 0.1f && untouched, "LOW CUT: -3 dB en el corte, 12 dB/oct, OFF no toca nada");
            auto play = [] (float duck, bool rolling, double at, int bs) { Rig d (48000, bs); Head h; h.bpm = 150; h.play = rolling; d.p.setPlayHead (&h); d.set ("duck", duck); d.set ("lowCut", 150); auto o2 = AudioBuffer<float> (2, 48000); o2.clear();
                for (int i = 0; i + bs <= 48000; i += bs) { h.ppq = i / 48000.0 * 2.5; MidiBuffer m; const int k = (int) (at * 48000); if (k >= i && k < i + bs) m.addEvent (on (53), k - i); AudioBuffer<float> v (o2.getArrayOfWritePointers(), 2, i, bs); d.p.processBlock (v, m); } d.p.setPlayHead (nullptr); return o2; };
            auto ratio = [&] (const AudioBuffer<float>& x, const AudioBuffer<float>& y, double a, double z) { return Decibels::gainToDecibels (rms (x, a, z, 48000) / rms (y, a, z, 48000)); };
            const auto dry = play (0, true, 0, 250), wet = play (0.65f, true, 0, 250), other = play (0.65f, true, 0, 480), s0 = play (0, false, 0.13, 250), s1 = play (0.65f, false, 0.13, 250);
            check (std::abs (ratio (wet, dry, 0.408, 0.42) + 9.1f) < 0.5f && std::abs (ratio (wet, dry, 0.61, 0.79)) < 0.05f && std::abs (ratio (wet, dry, 0.808, 0.82) + 9.1f) < 0.5f, "DUCK: -9 dB en la negra y entero en el contratiempo (" + String (ratio (wet, dry, 0.408, 0.42), 1) + " dB)");
            check (std::abs (ratio (other, wet, 0.4, 0.44)) < 0.3f, "DUCK: igual con otro tamano de bloque");
            { const auto full = play (1.0f, true, 0, 250); const float q = ratio (full, dry, 0.411, 0.42); bool zero = false; for (int i = 19728; i < 20160; i += 96) zero = zero || full.getMagnitude (i, 96) < 1.0f / 32768; check (q < -37 && q > -42 && ! zero, "DUCK al maximo: " + String (q, 1) + " dB, sin silencio digital"); }
            check (std::abs (ratio (s1, s0, 0.138, 0.15) + 9.1f) < 0.5f && std::abs (ratio (s1, s0, 0.34, 0.52)) < 0.05f, "DUCK: con el transporte parado arranca en la tecla");
            Rig d; auto val = [&] (const char* id) { return d.p.apvts.getRawParameterValue (id)->load(); };
            d.set ("lowCut", 150); d.set ("duck", 0.65f); d.p.loadFactory (45); d.p.loadRiff (30); d.p.chaos(); d.p.mutate();
            check (std::abs (val ("lowCut") - 150) < 1 && std::abs (val ("duck") - 0.65f) < 1e-3f, "LOW CUT y DUCK no cambian con presets, riffs ni GENERATE");
            MemoryBlock sb; d.p.getStateInformation (sb); Rig e; e.p.setStateInformation (sb.getData(), (int) sb.getSize());
            check (std::abs (e.p.apvts.getRawParameterValue ("lowCut")->load() - 150) < 1 && std::abs (e.p.apvts.getRawParameterValue ("duck")->load() - 0.65f) < 1e-3f, "LOW CUT y DUCK guardados en el proyecto");
            check (d.p.apvts.getParameter ("lowCut")->getText (0, 32) == "OFF" && d.p.apvts.getParameter ("lowCut")->getCurrentValueAsText() == "150 Hz", "LOW CUT muestra OFF y Hz");
        }
        // Notas fantasma y BUZZ
        {
            bool pack = true; for (int v = 0; v < 512; ++v) { const auto x = vr::Step::unpack (v); pack = pack && vr::Step::unpack (x.pack()).pack() == x.pack() && ! (x.accent && x.ghost); }
            const auto g = vr::parseRiff ("0 0? 12!");
            check (pack && g[1].ghost && ! g[0].ghost && g[2].accent && vr::Step::unpack (97).pack() == 97 && ! vr::Step::unpack (97).ghost, "GHOST: se guarda y los riffs antiguos no cambian");
            Rig d; prep (d); d.p.riff.set (vr::parseRiff ("0 . 0? . 0! . . .")); d.set ("riffLen", 8); d.set ("decay", 5); auto o2 = d.run (1.0, { { 0, on (57, 0.8f) } });
            auto at = [&] (int step) { return Decibels::gainToDecibels (rms (o2, 0.125 * step + 0.02, 0.125 * step + 0.055, 48000)); };
            check (at (2) < at (0) - 8 && at (4) > at (0) + 1 && at (2) > -45, "GHOST mas floja que normal, y normal que ACC (" + String (at (2) - at (0), 1) + " / " + String (at (4) - at (0), 1) + " dB)");
            // Recorrido del tono: periodos entre cruces por cero de una senal casi senoidal
            auto spread = [&] (float amount, int mode, double a, double z) { Rig q; for (auto* n : { "sFm", "sReso", "sDrive", "sMove", "sPitch", "delay", "reverb", "dist" }) q.set (n, 0); q.set ("blend", 1); q.set ("sTone", 0.3f); q.set ("sustain", 1); q.set ("sweep", 0.5f); q.set ("buzz", amount); q.set ("buzzMode", (float) mode); q.set ("buzzRate", 1);
                auto w = q.run (1.5, { { 0.3, on (81) } });   // tras asentarse BLEND
                std::vector<float> f0; double prev = -1; for (int i = (int) ((0.3 + a) * 48000); i < (int) ((0.3 + z) * 48000); ++i) { const float u = w.getSample (0, i - 1), v = w.getSample (0, i); if (u < 0 && v >= 0) { const double c = i - 1 + u / (u - v); if (prev > 0) f0.push_back ((float) (48000 / (c - prev))); prev = c; } }
                std::sort (f0.begin(), f0.end()); return f0.size() < 10 ? -1.0f : 12 * std::log2 (f0[f0.size() * 95 / 100] / f0[f0.size() * 5 / 100]); };
            const float none = spread (0, 0, 0.6, 1.1), steady = spread (0.5f, 0, 0.6, 1.1), early = spread (0.5f, 1, 0.02, 0.12), late = spread (0.5f, 1, 0.6, 1.1);
            check (none < 0.1f && std::abs (steady - 6) < 0.8f && early < 1.5f && std::abs (late - 6) < 0.8f, "BUZZ: apagado 0, fijo +-3 st, SWELL crece (" + String (none, 2) + ", " + String (steady, 1) + ", " + String (early, 1) + ", " + String (late, 1) + " st)");
        }
        // A+B, swing, VARY y MIDI
        {
            auto val = [] (Rig& x, const char* id) { return x.p.apvts.getRawParameterValue (id)->load(); };
            Rig d; prep (d); d.p.riff.set (vr::parseRiff ("0 . . .")); d.p.riff.set (vr::parseRiff (". . 0 ."), 1); d.set ("riffLen", 4); d.set ("riffAB", 1);
            auto o2 = d.run (1.2, { { 0, on (57) } }); auto lv2 = [&] (double st) { return rms (o2, 0.125 * st + 0.01, 0.125 * st + 0.05, 48000); };
            check (lv2 (0) > 0.02f && lv2 (4) < 1e-3f && lv2 (6) > 0.02f && lv2 (2) < 1e-3f && lv2 (8) > 0.02f, "A+B: toca A, luego B y vuelve");
            Rig w; prep (w); w.p.riff.set (vr::parseRiff ("0 0")); w.set ("riffLen", 2); w.set ("riffSwing", 0.5f); w.set ("riffGate", 0.3f); auto o3 = w.run (0.5, { { 0, on (57) } });
            check (rms (o3, 0.13, 0.18, 48000) < 1e-3f && rms (o3, 0.1905, 0.205, 48000) > 0.02f && rms (o3, 0.255, 0.29, 48000) > 0.02f, "SWING: el paso par entra medio paso tarde y el pulso no se mueve");
            // El swing mueve la nota, no la alarga: 0.4 de paso son 50 ms en los pares y en los impares
            w.set ("riffGate", 0.4f); auto o4 = w.run (0.5, { { 0, on (57) } });
            check (rms (o4, 0.02, 0.045, 48000) > 0.02f && rms (o4, 0.065, 0.12, 48000) < 2e-3f && rms (o4, 0.2, 0.232, 48000) > 0.02f, "SWING: las notas duran lo mismo en pasos pares e impares");
            { auto s16 = [&] (double sw) { Rig x; x.p.loadRiff (0); x.set ("riffSwing", (float) sw); x.set ("riffGate", 0.6f); const auto mf = x.p.writeRiffMidi(); Rig y; y.p.importMidi (mf); return val (y, "riffGate"); };
              check (std::abs (s16 (0.33) - 0.6f) < 0.02f && std::abs (s16 (0) - 0.6f) < 0.02f, "MIDI: la duracion de las notas sobrevive al swing"); }
            {
                Rig x; x.set ("riffOn", 1); x.p.uiTab = 1; MemoryBlock m; x.p.getStateInformation (m); Rig y; y.p.setStateInformation (m.getData(), (int) m.getSize()); const bool kept1 = y.p.uiTab == 1;
                auto old = ValueTree::readFromData (m.getData(), m.getSize()); old.removeProperty ("tab", nullptr); MemoryBlock om; { MemoryOutputStream os (om, false); old.writeToStream (os); } Rig z; z.p.setStateInformation (om.getData(), (int) om.getSize());
                check (kept1 && z.p.uiTab == 1, "el proyecto recuerda la pestana; uno antiguo con el riff encendido abre en RIFF");
                const auto sf = File::createTempFile (".txt"); check (approximatelyEqual (ui::readSize (sf), 1.0f) && ui::writeSize (sf, 1.25f) && approximatelyEqual (ui::readSize (sf), 1.25f), "tamano de ventana: se recuerda"); sf.deleteFile();
                check (ui::largestFor ({ 1920, 1040 }, 1060, 764) * 764 <= 980.5f && approximatelyEqual (ui::largestFor ({ 640, 400 }, 1060, 764), 0.6f), "tamano de ventana: cabe en la pantalla");
            }
            // VARY sobre todos los riffs de fabrica
            bool first = true, tones = true, range = true, silentOk = true; int same = 0, runs = 0, most = 0;
            for (int i = 0; i < (int) vr::factoryRiffs().size(); ++i) for (int k = 0; k < (quick ? 5 : 60); ++k)
            {
                Rig* v = &d; v->p.riffSound = false; v->p.loadRiff (i); const auto a = v->p.riff.get(); const int len = vr::factoryRiffs()[(size_t) i].length;
                v->p.varyRiff (0); const auto b2 = v->p.riff.get(); int diff = 0, na = 0, nb = 0; std::set<int> pool { 0, 12 }; for (int j = 0; j < len; ++j) if (a[(size_t) j].on) pool.insert (a[(size_t) j].semi);
                for (int j = 0; j < 16; ++j) { const auto &x = a[(size_t) j], &y = b2[(size_t) j]; diff += x.pack() != y.pack(); if (j < len) { na += x.on; nb += y.on; } if (j >= len) first = first && x.pack() == y.pack();
                    if (y.on && j < len) { range = range && std::abs (y.semi) <= 12; bool in = false; for (int q2 : pool) in = in || (q2 - y.semi) % 12 == 0; tones = tones && in; } }
                first = first && a[0].pack() == b2[0].pack(); silentOk = silentOk && nb >= jmin (na, jmax (2, na - 2)); same += diff == 0; most = jmax (most, diff); ++runs;
            }
            check (first && tones && range && silentOk && same == 0 && most <= 5, "VARY: " + String (runs) + " variaciones distintas, en tono y con el primer paso intacto (cambia hasta " + String (most) + " pasos, " + String (same) + " iguales)");
            d.p.loadRiff (30); d.p.setTwoParts (true); check (! d.p.riff.empty (1) && val (d, "riffAB") > 0.5f && d.p.riff.get (1)[0].pack() == d.p.riff.get()[0].pack(), "B vacia nace como variacion de A");
            const auto keepB = d.p.riff.get (1); d.p.setTwoParts (false); d.p.setTwoParts (true); bool kept = true; for (int j = 0; j < 16; ++j) kept = kept && keepB[(size_t) j].pack() == d.p.riff.get (1)[(size_t) j].pack(); check (kept, "apagar y encender A+B conserva B");
            d.set ("riffSwing", 0.3f); MemoryBlock sb; d.p.getStateInformation (sb); Rig e; e.p.setStateInformation (sb.getData(), (int) sb.getSize()); kept = true; for (int j = 0; j < 16; ++j) kept = kept && keepB[(size_t) j].pack() == e.p.riff.get (1)[(size_t) j].pack();
            check (kept && val (e, "riffAB") > 0.5f && std::abs (val (e, "riffSwing") - 0.3f) < 1e-3f && ValueTree::readFromData (sb.getData(), sb.getSize())["riff"].toString().retainCharacters (" ").length() == 15, "B y SWING guardados; la parte A sigue siendo legible por versiones antiguas");
            d.p.varyRiff (1); const auto changed = d.p.riff.get (1); d.p.undo(); kept = true; bool moved = false; for (int j = 0; j < 16; ++j) { kept = kept && keepB[(size_t) j].pack() == d.p.riff.get (1)[(size_t) j].pack(); moved = moved || changed[(size_t) j].pack() != keepB[(size_t) j].pack(); } check (kept && moved, "VARY en B y UNDO");
            // MIDI: cada nota es { negra, duracion, tono, velocidad }
            const auto tmp = File::createTempFile (".mid"); struct N { double t, l; int n, v; };
            auto midiFile = [&] (std::vector<N> ns) { MidiMessageSequence q; for (auto& x : ns) { q.addEvent (MidiMessage::noteOn (1, x.n, (uint8) x.v), x.t * 480); q.addEvent (MidiMessage::noteOff (1, x.n), (x.t + x.l) * 480 - 1); } MidiFile f; f.setTicksPerQuarterNote (480); f.addTrack (q); tmp.deleteFile(); FileOutputStream os (tmp); f.writeTo (os); };
            auto text = [] (Rig& x, int part, int n) { String t; const auto rr = x.p.riff.get (part); for (int j = 0; j < n; ++j) { const auto& s = rr[(size_t) j]; t << (s.on ? String (s.semi) + (s.accent ? "!" : "") + (s.ghost ? "?" : "") + (s.slide ? "~" : "") : String (".")) << (j + 1 < n ? " " : ""); } return t; };
            auto expect = [&] (const char* what, std::vector<N> ns, int rateIdx, int len, bool two, const String& a, const String& b2 = {}) { midiFile (ns); Rig m; const auto err = m.p.importMidi (tmp); const auto ga = text (m, 0, len), gb = two ? text (m, 1, len) : String();
                const bool ok = err.isEmpty() && roundToInt (val (m, "riffRate")) == rateIdx && roundToInt (val (m, "riffLen")) == len && (val (m, "riffAB") > 0.5f) == two && ga == a && gb == b2 && val (m, "riffOn") > 0.5f; check (ok, String ("MIDI: ") + what); if (! ok) std::cout << "      " << err << " rate " << val (m, "riffRate") << " len " << val (m, "riffLen") << " A[" << ga << "] B[" << gb << "]" << std::endl; };
            expect ("semicorcheas con acento y fantasma", { { 0, .2, 41, 100 }, { .25, .2, 41, 40 }, { .5, .2, 53, 127 }, { .75, .2, 41, 100 }, { 1, .2, 44, 100 }, { 1.75, .2, 41, 100 } }, 3, 8, false, "0 0? 12! 0 3 . . 0");
            expect ("nota larga ligada", { { 0, .2, 41, 100 }, { .25, .75, 48, 100 }, { 1, .25, 41, 100 }, { 1.75, .25, 41, 100 } }, 3, 8, false, "0 7~ 7~ 7 0 . . 0");
            expect ("tresillos", { { 0, .3, 41, 100 }, { 1. / 3, .3, 44, 100 }, { 2. / 3, .3, 46, 100 }, { 1, .3, 41, 100 } }, 2, 6, false, "0 3 5 0 . .");
            { std::vector<N> two; for (int j = 0; j < 32; ++j) two.push_back ({ j * .25, .2, 41 + (j >= 16 ? 3 : 0) + (j % 4 == 2 ? 5 : 0), 100 }); expect ("dos compases en A y B", two, 3, 16, true, "0 0 5 0 0 0 5 0 0 0 5 0 0 0 5 0", "3 3 8 3 3 3 8 3 3 3 8 3 3 3 8 3"); }
            expect ("con swing", { { 0, .2, 41, 100 }, { .3, .1, 44, 100 }, { .5, .2, 41, 100 }, { .8, .1, 46, 100 } }, 3, 4, false, "0 3 0 5");
            { std::vector<N> one; for (int j = 0; j < 11; ++j) one.push_back ({ j * .5, .2, 41, 100 }); one.push_back ({ 5.25, .2, 44, 100 }); expect ("una sola semicorchea entre corcheas no se pierde", one, 3, 12, true, "0 . 0 . 0 . 0 . 0 . 0 .", "0 . 0 . 0 . 0 . 0 3 . ."); }
            expect ("acordes: manda la aguda; empieza en el compas 3", { { 8, .2, 41, 100 }, { 8, .2, 48, 100 }, { 8.25, .2, 43, 100 }, { 8.75, .2, 48, 100 } }, 3, 4, false, "0 -5 . 0");
            tmp.replaceWithText ("basura"); Rig bad; const auto was = text (bad, 0, 16); check (bad.p.importMidi (tmp).isNotEmpty() && bad.p.importMidi (File()).isNotEmpty() && text (bad, 0, 16) == was && ! bad.p.canUndo(), "MIDI: archivo malo avisa y no toca nada");
            // Ida y vuelta con lo que saca DRAG MIDI
            int lost = 0; for (int i = 0; i < (int) vr::factoryRiffs().size(); ++i) { Rig x; x.p.loadRiff (i); x.p.setTwoParts (i % 2 == 1); const int rt = roundToInt (val (x, "riffRate")); const bool sw = i % 3 == 2 && rt != 2 && rt != 4; x.set ("riffSwing", sw ? 0.22f : 0.0f); const auto f = x.p.writeRiffMidi(); Rig y; if (y.p.importMidi (f).isNotEmpty()) { ++lost; continue; }
                Rig z; Head hd; hd.play = false; hd.bpm = 150; auto onsets = [&] (Rig& g) { std::vector<std::pair<double, int>> out; const float sg = val (g, "riffSwing"); const double sp = 480.0 / std::array<double, 6> { 1, 2, 3, 4, 6, 8 }[(size_t) roundToInt (val (g, "riffRate"))]; const int l = roundToInt (val (g, "riffLen")); bool tie = false; int prev = 99; for (int k = 0; k < l * (val (g, "riffAB") > 0.5f ? 2 : 1); ++k) { const auto s = g.p.riff.get (k / l)[(size_t) (k % l)]; if (s.on && ! (tie && s.semi == prev)) out.push_back ({ (k + (k % 2 ? sg : 0)) * sp, (s.semi + 200) % 12 }); tie = s.on && s.slide; prev = s.semi; } return out; };
                auto a = onsets (x), b2 = onsets (y); const int shift = a.empty() || b2.empty() ? 0 : b2[0].second - a[0].second + 12; bool eq = a.size() == b2.size(); for (size_t k = 0; eq && k < a.size(); ++k) eq = std::abs (a[k].first - b2[k].first) < 4 && (a[k].second + shift) % 12 == b2[k].second; if (! eq) { ++lost; std::cout << "      ida y vuelta: " << (sw ? "swing " : "") << val (y, "riffRate") << "/" << val (y, "riffSwing") << " " << vr::factoryRiffs()[(size_t) i].name << " " << a.size() << "/" << b2.size() << std::endl; } }
            { // Misma tecla, mismo tono: con la nota base escrita por DRAG MIDI, y sin ella (como lo exporta un DAW) si la ultima tecla es la misma
                auto pitches = [&] (Rig& g) { std::vector<int> o; const int l = roundToInt (val (g, "riffLen")); for (int k = 0; k < l * (val (g, "riffAB") > 0.5f ? 2 : 1); ++k) { const auto s = g.p.riff.get (k / l)[(size_t) (k % l)]; if (s.on) o.push_back (g.p.lastKey + s.semi); } return o; };
                int other = 0, key = 0; for (int i = 0; i < (int) vr::factoryRiffs().size(); ++i) { Rig x; x.p.loadRiff (i); Rig y; y.p.importMidi (x.p.writeRiffMidi()); const auto a = pitches (x), b2 = pitches (y); key += y.p.lastKey != x.p.lastKey;
                    for (size_t k = 0; k < jmin (a.size(), b2.size()); ++k) if (a[k] != b2[k]) { ++other; break; } }
                check (other == 0 && key == 0, "MIDI: ida y vuelta en la misma octava y la misma tecla (" + String (other) + " y " + String (key) + " distintos)");
                midiFile ({ { 0, .2, 65, 100 }, { .25, .2, 53, 100 }, { .5, .2, 53, 100 } }); Rig a; a.p.lastKey = 53; a.p.importMidi (tmp); Rig c; c.p.lastKey = 36; c.p.importMidi (tmp);
                midiFile ({ { 0, .2, 40, 100 }, { .25, .2, 52, 100 }, { .5, .2, 55, 100 }, { .75, .2, 62, 100 }, { 1, .2, 50, 100 } }); Rig w; w.p.importMidi (tmp);
                check (a.p.lastKey == 53 && pitches (a) == std::vector<int> { 65, 53, 53 } && pitches (c) == std::vector<int> { 65, 53, 53 } && pitches (w) == std::vector<int> { 40, 52, 55, 62, 50 }, "MIDI IN: respeta la tecla que se usaba y no cambia notas de octava si caben");
            }
            check (lost == 0, "MIDI: los riffs de fabrica salen y vuelven igual (" + String (lost) + " distintos)");
            tmp.deleteFile();
            // DUCK: forma
            using M = vr::MixStage; bool shapes = true; for (double x = 0; x < 1; x += 0.01) shapes = shapes && std::abs (M::shape (x, 0.5f, 0) - (x < 0.06 ? 1.0f : x >= 0.5 ? 0.0f : 0.5f + 0.5f * (float) std::cos (3.14159265358979 * (x - 0.06) / 0.44))) < 1e-5f && M::shape (x, 0.5f, 3) >= 0 && M::shape (x, 1, 1) <= 1;
            check (shapes && M::shape (0.5, 0.5f, 1) > 0.99f && M::shape (0.25, 0.5f, 2) > 0.99f && M::shape (0.2, 0.5f, 2) < 0.01f && M::shape (0.5, 0.5f, 2) > 0 && M::shape (0.5, 0.5f, 3) > 0.99f && M::shape (0.3, 0.1f, 0) < 0.01f && M::shape (0.7, 1, 0) > 0.1f, "DUCK: por defecto igual que en la 1.7; corchea, doble, triple y duracion");
        }
        // Riffs del usuario
        {
            const auto tmp = File::createTempFile (".vriff"), tone = File::createTempFile (".wav");
            Rig a; Head hd; hd.play = false; hd.bpm = 168; a.p.setPlayHead (&hd); a.p.loadRiff (13); a.p.editStep (1, vr::Step::unpack (vr::parseRiff ("7!")[0].pack())); a.set ("sFm", 0.313f); a.run (0.05, { { 0, on (53) } }); a.p.setPlayHead (nullptr);
            const bool saved = a.p.saveRiff (tmp);
            auto same = [] (Rig& x, Rig& y) { for (int i = 0; i < vr::kSteps; ++i) if (x.p.riff.steps[(size_t) i] != y.p.riff.steps[(size_t) i]) return false; return true; };
            auto val = [] (Rig& x, const char* id) { return x.p.apvts.getRawParameterValue (id)->load(); };
            Rig b; b.set ("output", 0.2f); const float out = val (b, "output");
            check (saved && b.p.loadRiffFile (tmp) && same (a, b) && std::abs (val (b, "sFm") - 0.313f) < 1e-3f && val (b, "riffOn") > 0.5f && approximatelyEqual (val (b, "output"), out) && approximatelyEqual (val (b, "riffGate"), val (a, "riffGate")), "riff propio: guarda y recupera frase y sonido");
            check (VacuumRiotProcessor::riffHint (tmp) == "168 bpm  F2", "riff propio: tempo y tecla (" + VacuumRiotProcessor::riffHint (tmp) + ")");
            b.p.undo(); check (! same (a, b) && std::abs (val (b, "sFm") - 0.313f) > 1e-3f && val (b, "riffOn") < 0.5f, "riff propio: UNDO");
            Rig c; c.set ("sFm", 0.6f); c.p.riffSound = false; c.p.loadRiffFile (tmp); check (same (a, c) && std::abs (val (c, "sFm") - 0.6f) < 1e-3f && val (c, "riffOn") < 0.5f, "riff propio: solo la frase");
            Rig l; l.set ("sFm", 0.6f); l.p.setLocked (vr::secScreech, true); l.p.loadRiffFile (tmp); check (same (a, l) && std::abs (val (l, "sFm") - 0.6f) < 1e-3f && l.p.isLocked (vr::secScreech), "riff propio: respeta LOCK");
            // Con audio importado: viaja en el riff y UNDO devuelve el anterior
            AudioBuffer<float> t1 (2, 9600), t2 (2, 4800); for (int i = 0; i < 9600; ++i) for (int ch = 0; ch < 2; ++ch) { t1.setSample (ch, i, 0.4f * std::sin (0.05f * (float) i)); if (i < 4800) t2.setSample (ch, i, 0.4f * std::sin (0.09f * (float) i)); }
            wav (tone, t1, 48000); a.p.loadSample (tone); const auto infoA = a.p.getSampleInfo(); a.p.saveRiff (tmp);
            Rig s; wav (tone, t2, 48000); s.p.loadSample (tone); const auto infoS = s.p.getSampleInfo();
            const bool got = s.p.loadRiffFile (tmp) && s.p.getSampleInfo() == infoA && infoA != infoS; s.p.undo(); check (got && s.p.getSampleInfo() == infoS, "riff propio: audio importado y UNDO");
            a.p.clearSample(); a.p.saveRiff (tmp); s.p.loadRiffFile (tmp); check (s.p.getSampleInfo() == infoS && val (s, "smpOn") < 0.5f, "riff sin audio: conserva el del usuario, apagado");
            tmp.replaceWithText ("basura"); const float before = val (s, "sFm"); check (! s.p.loadRiffFile (tmp) && ! s.p.loadRiffFile (File()) && VacuumRiotProcessor::riffHint (tmp).isEmpty() && approximatelyEqual (before, val (s, "sFm")), "riff danado rechazado");
            tmp.deleteFile(); tone.deleteFile();
        }
        if (argc > 1)
        {
            for (int i = 0; i < (int) vr::factoryRiffs().size(); ++i)
            {
                const auto& f = vr::factoryRiffs()[(size_t) i];
                Rig d; Head hd; hd.play = false; hd.bpm = f.bpm; d.p.setPlayHead (&hd); d.p.loadRiff (i);
                const double bar = (*f.notesB != 0 ? 480.0 : 240.0) / f.bpm; auto o2 = d.run (bar * 2, { { 0, on (f.root) }, { bar * 1.95, off (f.root) } });
                wav (dir.getChildFile ("riff-" + String (i).paddedLeft ('0', 2) + ".wav"), o2, 48000); d.p.setPlayHead (nullptr);
            }
        }
    }
    // 8b. El DAW se entera de los cambios que no son parametros, y no de abrir un proyecto
    {
        struct Dirty final : AudioProcessorListener
        {
            int n = 0;
            void audioProcessorParameterChanged (AudioProcessor*, int, float) override {}
            void audioProcessorChanged (AudioProcessor*, const ChangeDetails& d) override { n += d.nonParameterStateChanged; }
        } l;
        Rig r; r.p.addListener (&l);
        auto marks = [&] (const char* what, auto&& action) { l.n = 0; action(); check (l.n > 0, String ("avisa al DAW: ") + what); };
        auto silent = [&] (const char* what, auto&& action) { l.n = 0; action(); check (l.n == 0, String ("no avisa al DAW: ") + what); };
        vr::Step s; s.semi = 7; s.accent = true;
        const File pf = File::createTempFile (".vriot"), rf = File::createTempFile (".vriff");
        marks ("NEW RIFF", [&] { r.p.newRiff(); });
        marks ("editar un paso", [&] { r.p.editStep (3, s); });
        silent ("paso sin cambios", [&] { r.p.editStep (3, s); });
        marks ("LOCK", [&] { r.p.setLocked (1, true); });
        marks ("UNDO", [&] { r.p.undo(); });
        marks ("riff de fabrica, solo la frase", [&] { r.p.riffSound = false; r.p.loadRiff (3); r.p.riffSound = true; });
        marks ("preset de fabrica", [&] { r.p.loadFactory (4); });
        marks ("MUTATE", [&] { r.p.mutate(); });
        marks ("CHAOS", [&] { r.p.chaos(); });
        marks ("quitar el audio", [&] { r.p.clearSample(); });
        marks ("guardar preset", [&] { r.p.savePreset (pf); });
        marks ("cargar preset", [&] { r.p.loadPreset (pf); });
        silent ("guardar riff", [&] { r.p.saveRiff (rf); });
        marks ("cargar riff propio", [&] { r.p.loadRiffFile (rf); });
        MemoryBlock mb;
        silent ("guardar el proyecto", [&] { r.p.getStateInformation (mb); });
        silent ("abrir un proyecto", [&] { r.p.setStateInformation (mb.getData(), (int) mb.getSize()); });
        check (r.p.isLocked (1), "LOCK recuperado al abrir");
        r.p.removeListener (&l); pf.deleteFile(); rf.deleteFile();
    }
    // 9. CPU en el peor caso
    {
        Rig r; r.set ("blend", 0.5f); r.set ("release", 3); std::vector<std::pair<double, MidiMessage>> ev; for (int i = 0; i < 8; ++i) ev.push_back ({ 0, on (40 + 5 * i) });
        const auto t0 = Time::getMillisecondCounterHiRes(); r.run (5, ev); const double pc = (Time::getMillisecondCounterHiRes() - t0) / 50.0;
        check (pc < 50, "CPU con 8 voces y ambos motores: " + String (pc, 1) + " % de un nucleo");
    }
    // Favoritos
    {
        const auto tmp = File::createTempFile ("d").getChildFile ("favorites.txt");
        Favourites a (tmp), b (tmp); const bool w1 = a.toggle (Favourites::preset ("Donk")); b.toggle (Favourites::riff ("Donk"));
        a.reload(); Favourites c (tmp);
        check (w1 && a.has ("preset:Donk") && a.has ("riff:Donk") && c.has ("preset:Donk") && c.has ("riff:Donk"), "favoritos: se guardan y dos instancias no se pisan");
        a.toggle ("preset:Donk"); Favourites d (tmp); check (! d.has ("preset:Donk") && d.has ("riff:Donk"), "favoritos: desmarcar");
        const auto wall = File::createTempFile (".x"); wall.replaceWithText ("x"); Favourites e (wall.getChildFile ("favorites.txt")); check (! e.toggle ("riff:A") && e.has ("riff:A"), "favoritos: avisa si no se puede guardar");
        int clicks = 0; ui::FavRow row ("Donk", "170 bpm", false, false, [&] { return ++clicks % 2 == 1; }); row.setSize (160, 22);
        auto click = [&] (float x) { const Point<float> pt (x, 10); row.mouseUp (MouseEvent (Desktop::getInstance().getMainMouseSource(), pt, ModifierKeys(), 0, 0, 0, 0, 0, &row, &row, Time(), pt, Time(), 1, false)); };
        click (8); const bool marked = row.fav; click (8); check (marked && ! row.fav && clicks == 2, "favoritos: la estrella marca y desmarca"); 
        tmp.getParentDirectory().deleteRecursively(); wall.deleteFile();
        StringArray names; for (auto& x : vr::factoryRiffs()) names.add (x.name); const int nr = names.size(); names.removeDuplicates (false);
        StringArray pn; for (auto& x : all) pn.add (x.name); const int np = pn.size(); pn.removeDuplicates (false); check (names.size() == nr && pn.size() == np, "nombres de riffs y presets sin repetir");
        { // DRAG MIDI: en la nota sugerida si no se ha tocado nada, tambien al reabrir el proyecto o cargar un riff propio; si se toca otra, en esa
            auto first = [] (VacuumRiotProcessor& p) { const auto f = p.writeRiffMidi(); FileInputStream is (f); MidiFile mf; if (mf.readFrom (is)) for (auto* e : *mf.getTrack (0)) if (e->message.isNoteOn()) return e->message.getNoteNumber(); return -1; };
            const auto& rs = vr::factoryRiffs(); int pogo = 0; for (int k = 0; k < (int) rs.size(); ++k) if (String (rs[(size_t) k].name) == "Pogo") pogo = k;
            Rig x; x.p.loadRiff (pogo); const int a = first (x.p);
            MemoryBlock mb; x.p.getStateInformation (mb); Rig y; y.p.setStateInformation (mb.getData(), (int) mb.getSize()); const int b = first (y.p);
            TemporaryFile tf (".vriff"); x.p.saveRiff (tf.getFile()); Rig z; z.p.loadRiffFile (tf.getFile()); const int c = first (z.p);
            x.run (0.1, { { 0.0, on (41) }, { 0.05, off (41) } }); const int d = first (x.p);
            check (a == 53 && b == 53 && c == 53 && d == 41, "DRAG MIDI en la nota sugerida: " + String (a) + ", reabierto " + String (b) + ", riff propio " + String (c) + ", tras tocar 41: " + String (d));
        }
        const StringArray cats { "HOOVER", "SCREECH", "HYBRID", "BASS", "RAVE", "GABBER", "MAKINA", "HARD TECHNO", "MAKINA A+B", "HARD TECHNO A+B" }; bool known = true; // las mismas que byCategory: una que falte no saldria en el menu
        for (auto& x : all) known = known && cats.contains (x.cat); for (auto& x : vr::factoryRiffs()) known = known && cats.contains (x.cat); check (known, "todas las categorias salen en los menus");
    }

    // 10. Editor
    {
        {
            // Temas: textos legibles (4.5:1) sobre los dos extremos de su fondo
            auto lum = [] (Colour c) { auto f = [] (float v) { return v <= 0.03928f ? v / 12.92f : std::pow ((v + 0.055f) / 1.055f, 2.4f); }; return 0.2126f * f (c.getFloatRed()) + 0.7152f * f (c.getFloatGreen()) + 0.0722f * f (c.getFloatBlue()); };
            auto ratio = [&] (Colour x, Colour y) { const float a = lum (x), b = lum (y); return (jmax (a, b) + 0.05f) / (jmin (a, b) + 0.05f); };
            for (auto& t : ui::themes())
            {
                float worst = 99; String where;
                auto pair = [&] (const char* n, Colour text, Colour a, Colour b) { const float v = jmin (ratio (text, a), ratio (text, b)); if (v < worst) { worst = v; where = n; } };
                pair ("cabecera", t.text, t.bg1, t.bg2); pair ("panel", t.text, t.panel1, t.panel2); pair ("hoover", t.hooverText, t.hoover1, t.hoover2); pair ("screech", t.screechText, t.screech1, t.screech2);
                pair ("riff", t.rackText, t.rack1, t.rack2); pair ("boton", t.buttonText, t.button1, t.button2); pair ("boton riff", t.rackButtonText, t.rackButton1, t.rackButton2); pair ("encendido", t.onText, t.on, t.on);
                pair ("nombre", t.accent, t.glass1, t.glass2);
                check (worst >= 4.5f || (String (t.id) == "taller" && where == "hoover" && worst >= 3.6f), "tema " + String (t.id) + ": lo menos legible es " + where + ", " + String (worst, 1) + ":1");
            }
            const auto tf = File::createTempFile (".txt"); check (ui::readTheme (tf) == ui::defaultTheme && String (ui::themes()[(size_t) ui::defaultTheme].id) == "acero", "tema: sin elegir abre en Acero");
            check (ui::writeTheme (tf, 1) && ui::readTheme (tf) == 1, "tema: se recuerda"); tf.replaceWithText ("otro"); check (ui::readTheme (tf) == ui::defaultTheme, "tema desconocido: Acero"); tf.deleteFile();
        }
        ui::themeIndex() = ui::defaultTheme;
        Rig r; r.p.loadFactory (20); std::unique_ptr<AudioProcessorEditor> e (r.p.createEditor()); r.run (0.6, { { 0, on (48) }, { 0, MidiMessage::controllerEvent (1, 1, 50) } });
        const auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f); check (img.isValid(), "editor");
        if (argc > 1) { const auto f = dir.getChildFile ("ui.png"); f.deleteFile(); FileOutputStream os (f); PNGImageFormat().writeImageToStream (img, os); }
        r.p.uiTab = 1; r.set ("riffOn", 1); r.p.loadRiff (74); e.reset(); e.reset (r.p.createEditor()); r.run (0.7, { { 0, on (48) } });
        const auto im2 = e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f); if (argc > 1) { const auto f = dir.getChildFile ("ui-riff.png"); f.deleteFile(); FileOutputStream os (f); PNGImageFormat().writeImageToStream (im2, os); }
        if (argc > 1) for (int i = 0; i < (int) ui::themes().size(); ++i)
        {
            ui::themeIndex() = i; e.reset(); e.reset (r.p.createEditor()); r.run (0.7, { { 0, on (48) } });
            const auto im = e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f); const auto f = dir.getChildFile (String ("ui-") + ui::themes()[(size_t) i].id + ".png"); f.deleteFile(); FileOutputStream os (f); PNGImageFormat().writeImageToStream (im, os);
        }
    }
    std::cout << (fails ? String (fails) + " FALLOS" : String ("TODO CORRECTO")) << std::endl;
    return fails ? 1 : 0;
}
