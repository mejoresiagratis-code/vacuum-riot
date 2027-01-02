#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

VacuumRiotProcessor::VacuumRiotProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VacuumRiot", vr::makeLayout())
{
    formats.registerBasicFormats();
    #define VR_P(x) r.x = apvts.getRawParameterValue (#x);
    VR_P(blend) VR_P(sweep) VR_P(glide) VR_P(voices) VR_P(hDetune) VR_P(hPulse) VR_P(hSub) VR_P(hChorus) VR_P(hPitch) VR_P(hMode)
    VR_P(sFm) VR_P(sTone) VR_P(sReso) VR_P(sDrive) VR_P(sMove) VR_P(sRate) VR_P(sPitch) VR_P(sMode)
    VR_P(attack) VR_P(decay) VR_P(sustain) VR_P(release) VR_P(dist) VR_P(delay) VR_P(dTime) VR_P(reverb) VR_P(output)
    VR_P(smpOn) VR_P(smpVol) VR_P(smpA) VR_P(smpD) VR_P(smpS) VR_P(smpR) VR_P(smpDrive) VR_P(smpSweep) VR_P(smpMode) VR_P(smpTime) VR_P(bend) VR_P(riffOn) VR_P(riffRate) VR_P(riffLen) VR_P(riffGate) VR_P(lowCut) VR_P(duck) VR_P(buzz) VR_P(buzzRate) VR_P(buzzMode) VR_P(duckRel) VR_P(duckPat) VR_P(riffAB) VR_P(riffSwing)
    #undef VR_P
    uiMidi.reset (44100);
    riff.set (vr::parseRiff (vr::factoryRiffs()[2].notes));
    loadFactory (0);
    history.clear();
}

bool VacuumRiotProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == AudioChannelSet::stereo() || l.getMainOutputChannelSet() == AudioChannelSet::mono();
}

void VacuumRiotProcessor::prepareToPlay (double sr, int block)
{
    readPatch (engine.p);
    engine.prepare (sr);
    mixStage.prepare (sr);
    reverb.setSampleRate (sr);
    reverb.setParameters ({ 0.72f, 0.45f, 1.0f, 0.0f, 1.0f, 0.0f });
    reverbMix.reset (sr, 0.03);
    reverbMix.setCurrentAndTargetValue (r.reverb->load());
    wet.setSize (2, jmax (16, block));
    uiMidi.reset (sr);
    reset();
}

void VacuumRiotProcessor::reset()
{
    engine.reset();
    mixStage.reset(); heldKeys = 0;
    riff.clear();
    reverb.reset();
    meterL = meterR = 0;
}

void VacuumRiotProcessor::readPatch (vr::Patch& p) const
{
    auto f = [] (std::atomic<float>* a) { return a->load (std::memory_order_relaxed); };
    auto i = [] (std::atomic<float>* a) { return (int) (a->load (std::memory_order_relaxed) + 0.5f); };
    static constexpr float rates[] { 0, 0.5f, 1, 2, 3, 4, 6, 8 };            // ciclos por negra
    static constexpr float times[] { 0.25f, 0.5f, 0.75f, 1, 1.5f, 2 };       // negras
    const float beat = (float) (bpm.load() / 60.0);
    p.blend = f (r.blend); p.sweep = f (r.sweep); p.glide = f (r.glide); p.voiceMode = i (r.voices);
    p.hDetune = f (r.hDetune); p.hPulse = f (r.hPulse); p.hSub = f (r.hSub); p.hChorus = f (r.hChorus); p.hPitch = f (r.hPitch); p.hMode = i (r.hMode);
    p.sFm = f (r.sFm); p.sTone = f (r.sTone); p.sReso = f (r.sReso); p.sDrive = f (r.sDrive); p.sMove = f (r.sMove); p.sPitch = f (r.sPitch); p.sMode = i (r.sMode);
    p.moveHz = rates[jlimit (0, 7, i (r.sRate))] * beat;
    p.a = f (r.attack); p.d = f (r.decay); p.s = f (r.sustain); p.r = f (r.release);
    static constexpr float buzzes[] { 4, 8, 32.0f / 3, 16, 64.0f / 3 };      // ciclos por negra
    p.buzz = f (r.buzz); p.buzzHz = buzzes[jlimit (0, 4, i (r.buzzRate))] * beat; p.buzzMode = i (r.buzzMode);
    p.dist = f (r.dist); p.delay = f (r.delay); p.reverb = f (r.reverb);
    p.delaySec = times[jlimit (0, 5, i (r.dTime))] / beat;
    while (p.delaySec > 2.0f) p.delaySec *= 0.5f;                            // tempos muy lentos
    p.gain = Decibels::decibelsToGain (f (r.output), -47.9f);
    p.smpOn = i (r.smpOn) != 0; p.smpVol = f (r.smpVol); p.smpA = f (r.smpA); p.smpD = f (r.smpD); p.smpS = f (r.smpS); p.smpR = f (r.smpR);
    p.smpDrive = f (r.smpDrive); p.smpSweep = f (r.smpSweep); p.smpMode = i (r.smpMode); p.smpTime = f (r.smpTime);
    p.bendRange = f (r.bend);
}

void VacuumRiotProcessor::handleMidi (const MidiMessage& m)
{
    if (m.isNoteOn())
    {
        lastKey = m.getNoteNumber();
        if (++heldKeys == 1) mixStage.firstKey();
        riffWasOn ? riff.keyOn (m.getNoteNumber(), m.getFloatVelocity()) : engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    }
    else if (m.isNoteOff())           { heldKeys = jmax (0, heldKeys - 1); riffWasOn ? riff.keyOff (m.getNoteNumber()) : engine.noteOff (m.getNoteNumber()); }
    else if (m.isPitchWheel())        { engine.bendNorm = jlimit (-1.0f, 1.0f, (float) (m.getPitchWheelValue() - 8192) / 8191.0f); bendUi = engine.bendNorm; }
    else if (m.isChannelPressure())   engine.pressure = (float) m.getChannelPressureValue() / 127.0f;
    else if (m.isAftertouch())        engine.polyPressure (m.getNoteNumber(), (float) m.getAfterTouchValue() / 127.0f);
    else if (m.isAllSoundOff())       { heldKeys = 0; riff.clear(); engine.reset(); }
    else if (m.isAllNotesOff())       { heldKeys = 0; riff.clear(); engine.allOff(); }
    else if (m.isController())
    {
        const float v = (float) m.getControllerValue() / 127.0f;
        switch (m.getControllerNumber())
        {
            case 1:   engine.mod = v; modUi = v; break;
            case 64:  if (! riffWasOn) engine.setPedal (v >= 0.5f); break;
            case 74:  engine.cc74 = 2.0f * v - 1.0f; break;
            case 121: engine.mod = engine.pressure = engine.cc74 = engine.bendNorm = 0; engine.setPedal (false); modUi = 0; bendUi = 0; break;
            default: break;
        }
    }
}

void VacuumRiotProcessor::processBlock (AudioBuffer<float>& buf, MidiBuffer& midi)
{
    ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    buf.clear();
    if (n == 0) return;

    double ppq = -1;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm(); b && *b > 1.0) bpm = *b;
            if (auto q = pos->getPpqPosition(); q && pos->getIsPlaying()) ppq = jmax (0.0, *q);
        }

    keyboard.processNextMidiBuffer (midi, 0, n, true);
    MidiBuffer ui; uiMidi.removeNextBlockOfMessages (ui, n);
    for (const auto m : ui) midi.addEvent (m.getMessage(), m.samplePosition);

    readPatch (engine.p);
    const bool riffOn = r.riffOn->load() > 0.5f;
    if (riffOn != riffWasOn) { riffWasOn = riffOn; riff.clear(); engine.allOff(); }
    const float userGlide = engine.p.glide;
    const int riffLen = jlimit (1, vr::kSteps, roundToInt (r.riffLen->load())); const float riffGate = r.riffGate->load(); const bool riffBoth = r.riffAB->load() > 0.5f;
    if (riffOn)
    {
        static constexpr double perBeat[] { 1, 2, 3, 4, 6, 8 };
        riff.sync (ppq, perBeat[jlimit (0, 5, roundToInt (r.riffRate->load()))], bpm.load() / 60.0 / getSampleRate(), r.riffSwing->load());
        engine.p.voiceMode = 2;                      // una voz: solo ligan los pasos con slide
        engine.p.glide = riffSlide ? jmax (0.06f, userGlide) : 0.0f;
    }
    engine.updatePatch();
    const SpinLock::ScopedTryLockType sl (sampleLock);
    engine.setSample (sl.isLocked() ? sample.get() : nullptr);
    reverbMix.setTargetValue (engine.p.reverb);
    mixStage.set (r.lowCut->load(), r.duck->load(), ppq, bpm.load() / 60.0 / getSampleRate(), r.duckRel->load(), roundToInt (r.duckPat->load()));

    auto* L = buf.getWritePointer (0);
    auto* R = buf.getNumChannels() > 1 ? buf.getWritePointer (1) : nullptr;
    auto it = midi.begin();
    float pkL = 0, pkR = 0;
    const int chunk = wet.getNumSamples();

    // El host puede mandar bloques mayores que los anunciados: se trocean.
    for (int start = 0; start < n; start += chunk)
    {
        const int len = jmin (chunk, n - start);
        auto* wl = wet.getWritePointer (0); auto* wr = wet.getWritePointer (1);
        for (int i = 0; i < len; ++i)
        {
            for (; it != midi.end() && (*it).samplePosition <= start + i; ++it) handleMidi ((*it).getMessage());
            if (riffOn)
            {
                const bool was = riffSlide;
                riff.tick (engine, riffLen, riffGate, riffSlide, riffBoth);
                if (was != riffSlide) engine.p.glide = riffSlide ? jmax (0.06f, userGlide) : 0.0f;
            }
            float l = 0, rr = 0;
            engine.process (l, rr);
            wl[i] = l; wr[i] = rr;
            L[start + i] = l; if (R) R[start + i] = rr; else L[start + i] = 0.5f * (l + rr);
            if (++scopeDiv >= 2)
            {
                scopeDiv = 0;
                scopeH[(size_t) scopeW].store (engine.scopeH, std::memory_order_relaxed);
                scopeS[(size_t) scopeW].store (engine.scopeS, std::memory_order_relaxed);
                scopeW = (scopeW + 1) % scopeSize; scopePos.store (scopeW, std::memory_order_relaxed);
            }
        }
        reverb.processStereo (wl, wr, len);
        for (int i = 0; i < len; ++i)
        {
            const float mix = reverbMix.getNextValue(), w = 0.55f * mix, d = 1.0f - 0.3f * mix, g = engine.nextGain();
            // Techo suave: lineal hasta 0.7 y asintota en 1.
            auto ceil = [] (float x) { const float a = std::abs (x); return a < 0.7f ? x : std::copysign (0.7f + 0.3f * std::tanh ((a - 0.7f) / 0.3f), x); };
            float l = R ? d * L[start + i] + w * wl[i] : d * L[start + i] + 0.5f * w * (wl[i] + wr[i]), rr = R ? d * R[start + i] + w * wr[i] : l;
            mixStage.process (l, rr);
            L[start + i] = ceil (g * l);
            if (R) { R[start + i] = ceil (g * rr); pkR = jmax (pkR, std::abs (R[start + i])); }
            pkL = jmax (pkL, std::abs (L[start + i]));
        }
    }
    for (; it != midi.end(); ++it) handleMidi ((*it).getMessage());
    if (! R) pkR = pkL;
    meterL = jmax (pkL, meterL.load()); meterR = jmax (pkR, meterR.load());
    activeVoices = engine.activeVoices();
    midi.clear();
}

AudioProcessorEditor* VacuumRiotProcessor::createEditor() { return new VacuumRiotEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VacuumRiotProcessor(); }

//==============================================================================
void VacuumRiotProcessor::setParam (const String& id, float v)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float nv = p->convertTo0to1 (v);
        if (approximatelyEqual (nv, p->getValue())) return;
        p->beginChangeGesture(); p->setValueNotifyingHost (nv); p->endChangeGesture();
    }
}
VacuumRiotProcessor::Snapshot VacuumRiotProcessor::snapshot() const
{
    Snapshot s; s.riff = riff.get(); s.riffB = riff.get (1);
    for (auto& d : vr::paramDefs()) s.values.push_back (apvts.getRawParameterValue (d.id)->load());
    return s;
}
void VacuumRiotProcessor::restore (const Snapshot& s)
{
    riff.set (s.riff); riff.set (s.riffB, 1);
    if (s.audio.isValid()) sampleFromState (s.audio);
    size_t i = 0;
    for (auto& d : vr::paramDefs()) setParam (d.id, s.values[i++]);
}
void VacuumRiotProcessor::pushHistory()
{
    history.push_back (snapshot());
    if (history.size() > 50) history.erase (history.begin());
}
bool VacuumRiotProcessor::undo()
{
    if (history.empty()) return false;
    const auto s = history.back(); history.pop_back();
    restore (s);
    setName ("Edited", -1);
    markDirty();
    return true;
}
void VacuumRiotProcessor::setName (const String& n, int index) { const ScopedLock sl (infoLock); presetName = n; presetIndex = index; }
String VacuumRiotProcessor::getPresetName() const { const ScopedLock sl (infoLock); return presetName; }
int VacuumRiotProcessor::getPresetIndex() const { const ScopedLock sl (infoLock); return presetIndex; }
bool VacuumRiotProcessor::isLocked (int s) const { const ScopedLock sl (infoLock); return locks[(size_t) s]; }
void VacuumRiotProcessor::setLocked (int s, bool b) { { const ScopedLock sl (infoLock); locks[(size_t) s] = b; } markDirty(); }
/** El riff, los LOCK, el nombre y la muestra se guardan en el proyecto, pero el DAW solo vigila los parametros. */
void VacuumRiotProcessor::markDirty() { updateHostDisplay (ChangeDetails{}.withNonParameterStateChanged (true)); }

void VacuumRiotProcessor::loadFactory (int index)
{
    if (! isPositiveAndBelow (index, (int) vr::factoryPresets().size())) return;
    pushHistory();
    applyFactory (index, false);
    markDirty();
}
void VacuumRiotProcessor::applyFactory (int index, bool respectLocks)
{
    const auto& pr = vr::factoryPresets()[(size_t) index];
    bool partial = false;
    for (auto& d : vr::paramDefs())
    {
        // Un preset de fabrica no toca la salida, el rango de bend, la muestra ni el riff.
        if (d.sec == vr::secSample || d.sec == vr::secRiff || vr::isMixParam (d.id)) continue;
        if (respectLocks && d.sec < vr::numLockable && isLocked (d.sec)) { partial = true; continue; }
        float v = d.def;
        for (auto& [id, x] : pr.v) if (String (id) == d.id) v = x;
        setParam (d.id, v);
    }
    if (partial) setName ("Edited", -1); else setName (pr.name, index);
}
void VacuumRiotProcessor::stepPreset (int delta)
{
    const int n = (int) vr::factoryPresets().size(), i = getPresetIndex();
    loadFactory (i < 0 ? (delta > 0 ? 0 : n - 1) : (i + delta + n) % n);
}

void VacuumRiotProcessor::mutate()
{
    pushHistory();
    // Cada intento parte del sonido original. Se descartan las variaciones claramente mas flojas.
    const auto base = snapshot();
    const float floorDb = jmin (-20.0f, audition() - 1.0f);
    for (int attempt = 0; attempt < 6; ++attempt)
    {
        size_t k = 0;
        for (auto& d : vr::paramDefs())
        {
            const float from = base.values[k++];
            if (d.sec >= vr::numLockable || isLocked (d.sec)) continue;
            auto* p = apvts.getParameter (d.id);
            if (! d.choices.isEmpty()) { setParam (d.id, rng.nextFloat() < 0.15f ? (float) rng.nextInt (d.choices.size()) : from); continue; }
            const float amount = String (d.id) == "blend" ? 0.10f : 0.13f, x = p->convertTo0to1 (from);
            const float delta = amount * (rng.nextFloat() + rng.nextFloat() + rng.nextFloat() - 1.5f) * 1.6f;
            const float lo = jmin (x, p->convertTo0to1 (d.lo)), hi = jmax (x, p->convertTo0to1 (d.hi));
            setParam (d.id, p->convertFrom0to1 (jlimit (lo, hi, x + delta)));
        }
        if (audition() > floorDb) break;
    }
    auto n = getPresetName();
    setName (n.endsWith ("*") ? n : n + " *", -1);
    markDirty();
}
/** Toca una nota en un motor aparte y devuelve la ventana de 50 ms mas fuerte. */
float VacuumRiotProcessor::audition() const
{
    vr::Engine e;
    readPatch (e.p);
    e.p.smpOn = false; e.p.gain = 1;
    e.prepare (44100);
    e.updatePatch();
    e.noteOn (50, 0.85f);
    double best = 0;
    for (int w = 0; w < 7; ++w)
    {
        double sum = 0;
        for (int i = 0; i < 2205; ++i) { float l = 0, rr = 0; e.process (l, rr); sum += 0.5 * (l * l + rr * rr); }
        best = jmax (best, sum / 2205);
    }
    return Decibels::gainToDecibels ((float) std::sqrt (best));
}
void VacuumRiotProcessor::chaos()
{
    pushHistory();
    // Si el resultado queda demasiado flojo se descarta. Con bloques en LOCK puede no haber alternativa.
    for (int attempt = 0; attempt < 6; ++attempt) { randomise(); if (audition() > -18.0f) break; }
    setName ("Riot #" + String (rng.nextInt (9000) + 1000), -1);
    markDirty();
}
void VacuumRiotProcessor::randomise()
{
    for (auto& d : vr::paramDefs())
    {
        if (d.sec >= vr::numLockable || isLocked (d.sec)) continue;
        const String id (d.id);
        if (! d.choices.isEmpty()) { setParam (id, (float) (id == "sRate" && rng.nextFloat() < 0.35f ? 0 : (int) d.lo + rng.nextInt ((int) (d.hi - d.lo) + 1))); continue; }
        if (id == "blend") { const float z = rng.nextFloat(); setParam (id, z < 0.3f ? 0.0f : z < 0.6f ? 1.0f : rng.nextFloat()); continue; }
        if ((id == "glide" || id == "buzz") && rng.nextFloat() < 0.6f) { setParam (id, 0); continue; }
        auto* p = apvts.getParameter (id);
        const float lo = p->convertTo0to1 (d.lo), hi = p->convertTo0to1 (d.hi);
        setParam (id, p->convertFrom0to1 (lo + rng.nextFloat() * (hi - lo)));
    }
}

//==============================================================================
void VacuumRiotProcessor::loadRiff (int i)
{
    if (! isPositiveAndBelow (i, (int) vr::factoryRiffs().size())) return;
    pushHistory();
    const auto& f = vr::factoryRiffs()[(size_t) i];
    riff.set (vr::parseRiff (f.notes)); riff.set (vr::parseRiff (f.notesB), 1); setParam ("riffLen", (float) f.length); setParam ("riffAB", *f.notesB != 0 ? 1.0f : 0.0f); setParam ("riffSwing", f.swing); riffPart = 0; lastKey = f.root; markDirty(); // DRAG MIDI sale en la nota sugerida hasta que se toque otra
    if (! riffSound) return;
    const auto& all = vr::factoryPresets();
    for (int k = 0; k < (int) all.size(); ++k) if (String (all[(size_t) k].name) == f.preset) applyFactory (k, true);
    setParam ("riffRate", (float) f.rate); setParam ("riffGate", f.gate); setParam ("riffOn", 1);
}
void VacuumRiotProcessor::editStep (int i, vr::Step s) { if (riff.steps[(size_t) i].exchange (s.pack()) != s.pack()) markDirty(); }
void VacuumRiotProcessor::newRiff()
{
    pushHistory();
    // Motivo de 4 u 8 pasos que se repite con cambios: suena a frase, no a azar.
    static constexpr int scales[][6] { { 0, 3, 5, 7, 10, 12 }, { 0, 1, 3, 7, 8, 12 }, { 0, 3, 6, 7, 10, 12 }, { 0, 0, 7, 12, 12, 10 } };
    const auto& scale = scales[rng.nextInt (4)];
    const int motif = rng.nextBool() ? 4 : 8; const float density = 0.55f + 0.4f * rng.nextFloat(), slides = 0.3f * rng.nextFloat();
    auto make = [&] (int i)
    {
        vr::Step s; const bool beat = i % 4 == 0;
        s.on = beat ? rng.nextFloat() < 0.85f : rng.nextFloat() < density;
        s.semi = rng.nextFloat() < (beat ? 0.75f : 0.4f) ? 0 : scale[rng.nextInt (6)] - (rng.nextFloat() < 0.12f ? 12 : 0);
        s.accent = rng.nextFloat() < (beat ? 0.6f : 0.15f); s.slide = s.on && rng.nextFloat() < slides;
        s.ghost = ! beat && ! s.accent && rng.nextFloat() < 0.2f;
        return s;
    };
    vr::Riff n;
    int notes = 0;
    for (int attempt = 0; attempt < 50 && notes < 5; ++attempt)      // descarta frases casi vacias
    {
        for (int i = 0; i < vr::kSteps; ++i) n[(size_t) i] = i < motif || rng.nextFloat() < (i >= 12 ? 0.6f : 0.15f) ? make (i) : n[(size_t) (i % motif)];
        n[0].on = true; n[0].semi = 0;
        notes = 0; for (auto& s : n) notes += s.on;
    }
    riff.set (n);
    riff.set (r.riffAB->load() > 0.5f ? variation (n, roundToInt (r.riffLen->load())) : vr::RiffPlayer::silence(), 1);
    markDirty();
}
vr::Riff VacuumRiotProcessor::variation (const vr::Riff& from, int length)
{
    length = jlimit (1, vr::kSteps, length);
    // Solo notas que ya estan en la frase, mas fundamental y octava: no se sale del tono.
    Array<int> pool { 0, 12 };
    for (int i = 0; i < length; ++i) if (from[(size_t) i].on) pool.addIfNotAlreadyThere (from[(size_t) i].semi);
    auto count = [length] (const vr::Riff& x) { int n = 0; for (int i = 0; i < length; ++i) n += x[(size_t) i].on; return n; };
    const int notes = count (from), wanted = length < 4 ? 1 : 2 + rng.nextInt (jmax (1, length / 5));
    auto out = from;
    for (int attempt = 0, done = 0; attempt < 200 && done < wanted; ++attempt)
    {
        // El primer paso se respeta siempre y se toca mas el final, como un relleno.
        const int i = length < 2 ? 0 : jlimit (1, length - 1, rng.nextFloat() < 0.6f ? length / 2 + rng.nextInt (jmax (1, length - length / 2)) : 1 + rng.nextInt (length - 1));
        auto s = out[(size_t) i]; const auto before = s.pack(); const float dice = rng.nextFloat();
        if (! s.on)
        {
            if (dice > 0.6f) continue;               // los huecos importan: casi todos se quedan
            s = {}; s.semi = pool[rng.nextInt (pool.size())]; s.ghost = i % 4 != 0 && rng.nextBool();
        }
        else if (dice < 0.45f) s.semi = pool[rng.nextInt (pool.size())];
        else if (dice < 0.60f) s.semi = s.semi > 0 ? s.semi - 12 : s.semi + 12;
        else if (dice < 0.85f) { const bool a = s.accent; s.accent = ! a && ! s.ghost; s.ghost = a && i % 4 != 0; }
        else if (i % 4 != 0 && count (out) > jmax (2, notes - 2)) { const int semi = s.semi; s = {}; s.on = false; s.semi = semi; }
        if (s.pack() == before || s.pack() == from[(size_t) i].pack()) continue;
        if (out[(size_t) i].pack() == from[(size_t) i].pack()) ++done;
        out[(size_t) i] = s;
    }
    return out;
}
void VacuumRiotProcessor::varyRiff (int part)
{
    pushHistory();
    riff.set (variation (riff.get (part), roundToInt (r.riffLen->load())), part);
    markDirty();
}
void VacuumRiotProcessor::setTwoParts (bool on)
{
    pushHistory();
    if (on && riff.empty (1)) riff.set (variation (riff.get(), roundToInt (r.riffLen->load())), 1);
    if (! on) riffPart = 0;
    setParam ("riffAB", on ? 1.0f : 0.0f);
    markDirty();
}
static const char* const rootTag = "Vacuum Riot root=";
String VacuumRiotProcessor::importMidi (const File& f)
{
    MidiFile mf; FileInputStream in (f);
    if (! in.openedOk() || ! mf.readFrom (in) || mf.getTimeFormat() <= 0) return "Ese archivo no es un MIDI que se pueda leer.";
    struct Note { double on, off; int n; float v; double end = 0; };      // end: final sin enderezar el swing
    std::vector<Note> notes; const double tpq = mf.getTimeFormat(); int wanted = -1;    // nota base escrita por DRAG MIDI
    // La pista con mas notas, sin contar la bateria (canal 10).
    for (int t = 0; t < mf.getNumTracks(); ++t)
    {
        MidiMessageSequence q (*mf.getTrack (t)); q.updateMatchedPairs(); std::vector<Note> mine;
        for (auto* e : q) if (e->message.isTextMetaEvent()) { const auto s = e->message.getTextFromTextMetaEvent(); if (s.startsWith (rootTag)) wanted = s.fromFirstOccurrenceOf (rootTag, false, false).getIntValue(); }
        for (auto* e : q) if (e->message.isNoteOn() && e->message.getChannel() != 10)
        {
            const double a = e->message.getTimeStamp() / tpq, b = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() / tpq : a + 0.25;
            mine.push_back ({ a, jmax (a + 0.01, b), e->message.getNoteNumber(), e->message.getFloatVelocity() });
        }
        if (mine.size() > notes.size()) notes = std::move (mine);
    }
    if (notes.empty()) return "Ese MIDI no tiene notas.";
    std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.on < b.on; });
    const double bar = 4 * std::floor ((notes.front().on + 0.06) / 4);
    for (auto& x : notes) { x.on = jmax (0.0, x.on - bar); x.off -= bar; x.end = x.off; }

    // La rejilla mas sencilla en la que caben casi todas las notas del trozo que se va a usar.
    static constexpr int grids[] { 2, 4, 3, 6, 8 }, rateOf[] { 0, 0, 1, 2, 3, 0, 4, 0, 5 };
    auto straight = [&] (int g) { for (auto& x : notes) if (x.on < 32.0 / g && std::abs (x.on * g - std::round (x.on * g)) / g > 0.015) return false; return true; };
    float swing = 0;
    if (! straight (2) && ! straight (4)) for (int g : { 4, 2 })
    {
        // Swing: los pares clavados y todos los impares igual de tarde. Se endereza y se pasa al mando SWING.
        double sum = 0, lo = 9, hi = 0; int odd = 0; bool fits = true;
        for (auto& x : notes) if (x.on < 32.0 / g)
        {
            const double p = x.on * g, late = p - 2 * std::floor (p * 0.5 + 0.02);
            if (std::abs (late) < 0.05) continue;
            fits = fits && late > 1.0 && late < 1.78; sum += late; lo = jmin (lo, late); hi = jmax (hi, late); ++odd;
        }
        if (! fits || odd == 0 || hi - lo > 0.06) continue;
        const double cut = sum / odd; swing = (float) (cut - 1);
        auto unswing = [&] (double beat) { const double p = beat * g, pair = std::floor (p * 0.5), x = p - 2 * pair; return (2 * pair + (x < cut ? x / cut : 1 + (x - cut) / (2 - cut))) / g; };
        for (auto& x : notes) { x.on = unswing (x.on); x.off = unswing (x.off); }
        break;
    }
    // Primero, una en la que quepan todas; si no la hay, se perdona una nota de cada diez.
    int per = 0;
    for (int slack : { 0, 1 }) for (int g : grids)
    {
        if (per != 0 || (slack == 0 && g == 8)) continue;
        int total = 0, bad = 0;
        std::vector<int> used;
        for (auto& x : notes) if (x.on < 32.0 / g)
        {
            const double p = x.on * g; const int st = roundToInt (p); ++total; bad += std::abs (p - st) / g > 0.045;
            // Dos notas seguidas en el mismo paso: hace falta una rejilla mas fina. Un acorde no cuenta.
            if (! used.empty() && used.back() == st && x.on - notes[(size_t) total - 2].on > 0.045) ++bad;
            used.push_back (st);
        }
        if (total > 0 && bad * 10 <= total * slack) per = g;
    }
    if (per == 0) per = 8;
    const int maxPart = per == 3 || per == 6 ? 12 : 16;
    // Una nota por paso: en los acordes manda la mas aguda.
    std::vector<int> pick ((size_t) (2 * maxPart), -1); bool cut = false; double end = 0;
    for (size_t k = 0; k < notes.size(); ++k)
    {
        const int st = roundToInt (notes[k].on * per);
        if (st >= 2 * maxPart) { cut = true; continue; }
        auto& p = pick[(size_t) st]; if (p < 0 || notes[k].n > notes[(size_t) p].n) p = (int) k;
        end = jmax (end, jmin (2.0 * maxPart, notes[k].off * per));
    }
    int first = 0; while (first < (int) pick.size() && pick[(size_t) first] < 0) ++first;
    if (first == (int) pick.size()) return "Ese MIDI no tiene notas.";
    // Nota base: la primera, en la octava en la que mas notas quedan a 12 semitonos o menos.
    int root = notes[(size_t) pick[(size_t) first]].n, best = 1 << 30; const int start = root;
    for (int o : { 0, -12, 12, -24, 24 })
    {
        int out = 0; for (int p : pick) if (p >= 0 && std::abs (notes[(size_t) p].n - start - o) > 12) ++out;
        if (start + o >= 0 && start + o < 128 && out < best) { best = out; root = start + o; }
    }
    // Que suene en su octava: si todas las notas caben a 12 semitonos de una tecla, se usa. Antes que otra, la que puso DRAG MIDI
    // y la ultima tocada (o sugerida) si es la misma nota en otra octava; si no, la mas repetida que sirva.
    auto fits = [&] (int o) { if (o < 0 || o > 127) return false; for (int p : pick) if (p >= 0 && std::abs (notes[(size_t) p].n - o) > 12) return false; return true; };
    if (fits (wanted)) root = wanted;
    else if (const int key = lastKey; key >= 0 && (key - start) % 12 == 0 && fits (key)) root = key;
    else if (best > 0)
    {
        int votes[12] {}, top = -1; for (int p : pick) if (p >= 0) ++votes[notes[(size_t) p].n % 12];
        for (int o = jmax (0, start - 24); o <= jmin (127, start + 24); ++o) if (fits (o) && votes[o % 12] > top) { top = votes[o % 12]; root = o; }
    }
    int moved = 0; for (int p : pick) if (p >= 0 && std::abs (notes[(size_t) p].n - root) > 12) ++moved;
    float mean = 0; int used = 0; for (int p : pick) if (p >= 0) { mean += notes[(size_t) p].v; ++used; }
    mean /= (float) used;
    const int lastStep = jlimit (1, 2 * maxPart, (int) std::ceil (end - 0.05));
    int total = jmin (2 * maxPart, (lastStep + per - 1) / per * per); if (per == 8 || per == 6) total = jmin (2 * maxPart, (lastStep + per / 2 - 1) / (per / 2) * (per / 2));
    const bool two = total > 16; const int len = two ? jmin (maxPart, (total + 1) / 2 + ((total + 1) / 2 % 2)) : total;

    vr::Riff parts[2] { vr::RiffPlayer::silence(), vr::RiffPlayer::silence() };
    Array<float> gates;
    const int all = two ? 2 * len : len;
    auto at = [&] (int st) -> vr::Step& { return parts[st / len][(size_t) (st % len)]; };
    for (int st = 0; st < all; ++st)
    {
        if (pick[(size_t) st] < 0) continue;
        const auto& x = notes[(size_t) pick[(size_t) st]];
        int next = st + 1; while (next < all && pick[(size_t) next] < 0) ++next;
        int semi = x.n - root; while (semi > 12) semi -= 12; while (semi < -12) semi += 12;
        const double length = x.off * per - st; const int hold = jlimit (1, next - st, (int) std::ceil (length - 0.3));
        for (int h = 0; h < hold; ++h)
        {
            auto& s = at (st + h); s = {}; s.semi = semi; s.slide = h + 1 < hold;
            s.accent = h == 0 && x.v > mean + 0.1f; s.ghost = h == 0 && x.v < 0.6f * mean;
        }
        // Se pisa con la siguiente: ligadura.
        if (st + hold == next && next < all && x.off * per > next + 0.05) at (next - 1).slide = true;
        else { const int z = st + hold - 1; gates.add ((float) jlimit (0.1, 1.0, x.end * per - z - (z % 2 ? swing : 0.0f))); }
    }
    pushHistory();
    riff.set (parts[0]); riff.set (parts[1], 1); riffPart = 0;
    setParam ("riffLen", (float) len); setParam ("riffAB", two ? 1.0f : 0.0f); setParam ("riffRate", (float) rateOf[per]); setParam ("riffSwing", swing); setParam ("riffOn", 1);
    if (! gates.isEmpty()) { gates.sort(); setParam ("riffGate", gates[gates.size() / 2]); }
    lastKey = root;
    riffNote = String (all) + " steps" + (cut ? " (first part of the file)" : "") + "  -  hold " + noteName (root) + " for the original pitch" + (moved > 0 ? "  -  " + String (moved) + " notes moved an octave" : String());
    markDirty();
    return {};
}
File VacuumRiotProcessor::writeRiffMidi() const
{
    static constexpr double perBeat[] { 1, 2, 3, 4, 6, 8 };
    constexpr int tpq = 960;
    const int part = jlimit (1, vr::kSteps, roundToInt (r.riffLen->load())), len = r.riffAB->load() > 0.5f ? 2 * part : part;
    std::vector<vr::Step> s; for (int i = 0; i < len; ++i) s.push_back (riff.get (i / part)[(size_t) (i % part)]);
    const double t = tpq / perBeat[jlimit (0, 5, roundToInt (r.riffRate->load()))], gate = r.riffGate->load(), swing = r.riffSwing->load();
    auto at = [&] (int i) { return t * (i + (i % 2 ? swing : 0.0)); };
    MidiMessageSequence q; const int root = rootKey();
    q.addEvent (MidiMessage::textMetaEvent (1, rootTag + String (root)), 0);      // para que MIDI IN vuelva a la misma tecla
    for (int i = 0; i < len; ++i)
    {
        const auto& a = s[(size_t) i]; if (! a.on) continue;
        const int n = jlimit (0, 127, root + a.semi);
        // Una ligadura a la misma nota la mantiene, igual que en el motor: sale una sola nota larga.
        int e = i; while (e + 1 < len && s[(size_t) e].slide && s[(size_t) e + 1].on && s[(size_t) e + 1].semi == a.semi) ++e;
        const bool tie = s[(size_t) e].slide && e + 1 < len && s[(size_t) e + 1].on;
        const double off = at (e) + (tie ? 1.1 : gate >= vr::RiffPlayer::fullGate ? 0.98 : jmin (0.98, gate * t / (at (e + 1) - at (e)))) * (at (e + 1) - at (e));      // ligada a otra nota: se solapan un poco
        q.addEvent (MidiMessage::noteOn (1, n, (uint8) (a.accent ? 120 : a.ghost ? 36 : 84)), at (i)); q.addEvent (MidiMessage::noteOff (1, n), off);
        i = e;
    }
    q.updateMatchedPairs();
    q.addEvent (MidiMessage::endOfTrack(), jmax (t * len, q.getEndTime()));
    MidiFile f; f.setTicksPerQuarterNote (tpq); f.addTrack (q);
    const auto out = File::getSpecialLocation (File::tempDirectory).getChildFile ("Vacuum Riot riff.mid");
    out.deleteFile(); FileOutputStream os (out);
    return os.openedOk() && f.writeTo (os) ? out : File();
}
File VacuumRiotProcessor::riffFolder() { return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Vacuum Riot Riffs"); }
File VacuumRiotProcessor::presetFolder() { return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Vacuum Riot Presets"); }

//==============================================================================
String VacuumRiotProcessor::loadSample (const File& f)
{
    std::unique_ptr<AudioFormatReader> rd (formats.createReaderFor (f));
    if (rd == nullptr) return "Formato no reconocido. Usa WAV, AIFF, FLAC, OGG o MP3.";
    if (rd->lengthInSamples < 16 || rd->sampleRate < 1000) return "El archivo no contiene audio utilizable.";
    if ((double) rd->lengthInSamples / rd->sampleRate > 60.0) return "Demasiado largo: el maximo es 60 segundos.";

    const int len = (int) rd->lengthInSamples;
    AudioBuffer<float> b (2, len);
    if (! rd->read (&b, 0, len, 0, true, true)) return "No se pudo leer el archivo.";
    if (rd->numChannels == 1) b.copyFrom (1, 0, b, 0, 0, len);

    // Copia FLAC dentro del proyecto: la sesion no depende del archivo original.
    MemoryBlock flac;
    {
        std::unique_ptr<OutputStream> os = std::make_unique<MemoryOutputStream> (flac, false);
        FlacAudioFormat fmt;
        auto w = fmt.createWriterFor (os, AudioFormatWriterOptions{}.withSampleRate (rd->sampleRate).withNumChannels (2).withBitsPerSample (16));
        if (w == nullptr || ! w->writeFromAudioSampleBuffer (b, 0, len)) return "No se pudo guardar el audio en el proyecto.";
    }
    auto s = std::make_unique<vr::SampleData>();
    s->rate = rd->sampleRate;
    s->l.assign (b.getReadPointer (0), b.getReadPointer (0) + len);
    s->r.assign (b.getReadPointer (1), b.getReadPointer (1) + len);
    installSample (std::move (s), f.getFileName(), std::move (flac));
    markDirty();
    return {};
}
void VacuumRiotProcessor::installSample (std::unique_ptr<vr::SampleData> s, const String& name, MemoryBlock flac)
{
    {
        const ScopedLock il (infoLock);
        const SpinLock::ScopedLockType sl (sampleLock);
        std::swap (sample, s);
        sampleName = name; sampleFlac.swapWith (flac);
    }   // la muestra anterior se libera aqui, fuera del hilo de audio
}
void VacuumRiotProcessor::clearSample() { installSample (nullptr, {}, {}); markDirty(); }
String VacuumRiotProcessor::getSampleInfo() const
{
    const ScopedLock il (infoLock);
    if (sample == nullptr) return {};
    return sampleName + "   " + String ((double) sample->l.size() / sample->rate, 2) + " s";
}
std::vector<float> VacuumRiotProcessor::getSampleOverview (int points) const
{
    const ScopedLock il (infoLock);
    std::vector<float> o;
    if (sample == nullptr) return o;
    const auto& l = sample->l; const size_t n = l.size();
    for (int i = 0; i < points; ++i)
    {
        float m = 0;
        for (size_t k = n * (size_t) i / (size_t) points; k < n * (size_t) (i + 1) / (size_t) points; ++k) m = jmax (m, std::abs (l[k]), std::abs (sample->r[k]));
        o.push_back (m);
    }
    return o;
}

//==============================================================================
ValueTree VacuumRiotProcessor::stateTree() const
{
    auto t = const_cast<AudioProcessorValueTreeState&> (apvts).copyState();
    const ScopedLock il (infoLock);
    t.setProperty ("version", 1, nullptr);
    t.setProperty ("presetName", presetName, nullptr);
    t.setProperty ("presetIndex", presetIndex, nullptr);
    int bits = 0; for (size_t i = 0; i < locks.size(); ++i) bits |= (int) locks[i] << i;
    t.setProperty ("locks", bits, nullptr);
    t.setProperty ("riffSound", riffSound.load(), nullptr);
    // Cada parte en su propiedad: las versiones anteriores a la 1.8 siguen leyendo la A.
    for (int k = 0; k < vr::kParts; ++k)
    {
        StringArray st; for (auto& x : riff.get (k)) st.add (String (x.pack()));
        t.setProperty (k == 0 ? "riff" : "riffB", st.joinIntoString (" "), nullptr);
    }
    t.removeProperty ("sampleData", nullptr); t.removeProperty ("sampleName", nullptr);
    if (sample != nullptr) { t.setProperty ("sampleName", sampleName, nullptr); t.setProperty ("sampleData", var (sampleFlac), nullptr); }
    return t;
}
void VacuumRiotProcessor::getStateInformation (MemoryBlock& dest)
{
    MemoryOutputStream os (dest, false);
    auto t = stateTree(); t.setProperty ("tab", uiTab.load(), nullptr); t.setProperty ("lastKey", lastKey.load(), nullptr);
    t.writeToStream (os);
}
/** Tras pushHistory(): si lo que entra trae otra muestra, UNDO debe devolver la actual. */
void VacuumRiotProcessor::keepAudioForUndo (const ValueTree& incoming)
{
    const ScopedLock il (infoLock);
    auto* in = incoming["sampleData"].getBinaryData();
    if (in != nullptr ? *in == sampleFlac : sample == nullptr) return;
    ValueTree a ("AUDIO");
    if (sample != nullptr) { a.setProperty ("sampleName", sampleName, nullptr); a.setProperty ("sampleData", var (sampleFlac), nullptr); }
    history.back().audio = a;
}
void VacuumRiotProcessor::sampleFromState (const ValueTree& t)
{
    auto* mb = t["sampleData"].getBinaryData();
    if (mb == nullptr) { installSample (nullptr, {}, {}); return; }
    FlacAudioFormat fmt;
    std::unique_ptr<AudioFormatReader> rd (fmt.createReaderFor (new MemoryInputStream (*mb, false), true));
    if (rd == nullptr || rd->lengthInSamples < 16 || (double) rd->lengthInSamples > 61.0 * rd->sampleRate) { installSample (nullptr, {}, {}); return; }
    const int len = (int) rd->lengthInSamples;
    AudioBuffer<float> b (2, len);
    rd->read (&b, 0, len, 0, true, true);
    auto s = std::make_unique<vr::SampleData>();
    s->rate = rd->sampleRate;
    s->l.assign (b.getReadPointer (0), b.getReadPointer (0) + len); s->r.assign (b.getReadPointer (1), b.getReadPointer (1) + len);
    installSample (std::move (s), t["sampleName"].toString(), *mb);
}
vr::Riff VacuumRiotProcessor::partFrom (const ValueTree& t, const char* property)
{
    const auto st = StringArray::fromTokens (t[property].toString(), " ", ""); auto out = vr::RiffPlayer::silence();
    if (st.size() == vr::kSteps) for (int i = 0; i < vr::kSteps; ++i) out[(size_t) i] = vr::Step::unpack (st[i].getIntValue());
    return out;
}
bool VacuumRiotProcessor::restoreTree (const ValueTree& t)
{
    if (! t.isValid() || t.getType() != apvts.state.getType()) return false;
    sampleFromState (t);
    setName (t.getProperty ("presetName", "User").toString(), (int) t.getProperty ("presetIndex", -1));
    const int bits = t.getProperty ("locks", 0);
    const auto st = StringArray::fromTokens (t["riff"].toString(), " ", "");
    if (st.size() == vr::kSteps) { riff.set (partFrom (t, "riff")); riff.set (partFrom (t, "riffB"), 1); riffPart = 0; }
    { const ScopedLock sl (infoLock); for (int i = 0; i < vr::numLockable; ++i) locks[(size_t) i] = (bits >> i & 1) != 0; }
    auto c = t.createCopy();
    c.removeProperty ("sampleData", nullptr);
    apvts.replaceState (c);
    return true;
}
void VacuumRiotProcessor::setStateInformation (const void* d, int size)
{
    if (size <= 0) return;
    const auto t = ValueTree::readFromData (d, (size_t) size);
    if (! restoreTree (t)) return;
    riffSound = (bool) t.getProperty ("riffSound", true);
    lastKey = jlimit (-1, 127, (int) t.getProperty ("lastKey", lastKey.load()));
    uiTab = jlimit (0, 1, (int) t.getProperty ("tab", r.riffOn->load() > 0.5f ? 1 : 0));
}
bool VacuumRiotProcessor::savePreset (const File& f)
{
    setName (f.getFileNameWithoutExtension(), -1); markDirty();
    MemoryBlock mb; getStateInformation (mb);
    return f.replaceWithData (mb.getData(), mb.getSize());
}
bool VacuumRiotProcessor::loadPreset (const File& f)
{
    MemoryBlock mb;
    if (! f.loadFileAsData (mb) || mb.getSize() == 0) return false;
    const auto t = ValueTree::readFromData (mb.getData(), mb.getSize());
    if (! t.isValid() || t.getType() != apvts.state.getType()) return false;
    pushHistory(); keepAudioForUndo (t);
    const bool ok = restoreTree (t); markDirty();
    return ok;
}

//==============================================================================
bool VacuumRiotProcessor::saveRiff (const File& f) const
{
    auto t = stateTree();
    t.setProperty ("riffBpm", roundToInt (bpm.load()), nullptr); t.setProperty ("riffRoot", rootKey(), nullptr);
    MemoryOutputStream os; t.writeToStream (os);
    f.getParentDirectory().createDirectory();
    return f.replaceWithData (os.getData(), os.getDataSize());
}
static ValueTree readTree (const File& f)
{
    MemoryBlock mb;
    return f.loadFileAsData (mb) && mb.getSize() > 0 ? ValueTree::readFromData (mb.getData(), mb.getSize()) : ValueTree();
}
bool VacuumRiotProcessor::loadRiffFile (const File& f)
{
    const auto t = readTree (f);
    const auto st = StringArray::fromTokens (t["riff"].toString(), " ", "");
    if (! t.isValid() || t.getType() != apvts.state.getType() || st.size() != vr::kSteps) return false;
    auto value = [&t] (const vr::ParamDef& d) { const auto v = (float) t.getChildWithProperty ("id", String (d.id)).getProperty ("value", d.def); return std::isfinite (v) ? v : d.def; };
    pushHistory();
    riff.set (partFrom (t, "riff")); riff.set (partFrom (t, "riffB"), 1); riffPart = 0;
    if (t.hasProperty ("riffRoot")) lastKey = jlimit (0, 127, (int) t["riffRoot"]);
    const bool sound = riffSound, audio = t["sampleData"].getBinaryData() != nullptr;
    if (sound && audio) { keepAudioForUndo (t); sampleFromState (t); }
    bool partial = false;
    for (auto& d : vr::paramDefs())
    {
        const String id (d.id);
        if (id == "riffLen" || id == "riffAB") { setParam (id, value (d)); continue; }
        if (! sound || vr::isMixParam (id)) continue;
        if (d.sec < vr::numLockable && isLocked (d.sec)) { partial = true; continue; }
        // Sin audio propio, el que tenga cargado el usuario se queda, pero apagado.
        if (d.sec == vr::secSample && ! audio) { if (id == "smpOn") setParam (id, 0); continue; }
        setParam (id, id == "riffOn" ? 1.0f : value (d));
    }
    if (sound) { if (partial) setName ("Edited", -1); else setName (t.getProperty ("presetName", "User").toString(), (int) t.getProperty ("presetIndex", -1)); }
    markDirty();
    return true;
}
String VacuumRiotProcessor::riffHint (const File& f)
{
    if (f.getSize() > 256 * 1024) return {};         // lleva audio: no merece la pena leerlo solo para el menu
    const auto t = readTree (f);
    if (! t.hasProperty ("riffBpm")) return {};
    return t["riffBpm"].toString() + " bpm  " + noteName (jlimit (0, 127, (int) t["riffRoot"]));
}
