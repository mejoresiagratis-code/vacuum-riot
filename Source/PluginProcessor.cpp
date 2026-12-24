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
    VR_P(smpOn) VR_P(smpVol) VR_P(smpA) VR_P(smpD) VR_P(smpS) VR_P(smpR) VR_P(smpDrive) VR_P(smpSweep) VR_P(smpMode) VR_P(smpTime) VR_P(bend)
    #undef VR_P
    uiMidi.reset (44100);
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
    if (m.isNoteOn())                 engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())           engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())        { engine.bendNorm = jlimit (-1.0f, 1.0f, (float) (m.getPitchWheelValue() - 8192) / 8191.0f); bendUi = engine.bendNorm; }
    else if (m.isChannelPressure())   engine.pressure = (float) m.getChannelPressureValue() / 127.0f;
    else if (m.isAftertouch())        engine.polyPressure (m.getNoteNumber(), (float) m.getAfterTouchValue() / 127.0f);
    else if (m.isAllSoundOff())       engine.reset();
    else if (m.isAllNotesOff())       engine.allOff();
    else if (m.isController())
    {
        const float v = (float) m.getControllerValue() / 127.0f;
        switch (m.getControllerNumber())
        {
            case 1:   engine.mod = v; modUi = v; break;
            case 64:  engine.setPedal (v >= 0.5f); break;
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

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm(); b && *b > 1.0) bpm = *b;

    keyboard.processNextMidiBuffer (midi, 0, n, true);
    MidiBuffer ui; uiMidi.removeNextBlockOfMessages (ui, n);
    for (const auto m : ui) midi.addEvent (m.getMessage(), m.samplePosition);

    readPatch (engine.p);
    engine.updatePatch();
    const SpinLock::ScopedTryLockType sl (sampleLock);
    engine.setSample (sl.isLocked() ? sample.get() : nullptr);
    reverbMix.setTargetValue (engine.p.reverb);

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
            if (R)
            {
                L[start + i] = ceil (g * (d * L[start + i] + w * wl[i]));
                R[start + i] = ceil (g * (d * R[start + i] + w * wr[i]));
                pkR = jmax (pkR, std::abs (R[start + i]));
            }
            else L[start + i] = ceil (g * (d * L[start + i] + 0.5f * w * (wl[i] + wr[i])));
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
std::vector<float> VacuumRiotProcessor::snapshot() const
{
    std::vector<float> s;
    for (auto& d : vr::paramDefs()) s.push_back (apvts.getRawParameterValue (d.id)->load());
    return s;
}
void VacuumRiotProcessor::restore (const std::vector<float>& s)
{
    size_t i = 0;
    for (auto& d : vr::paramDefs()) setParam (d.id, s[i++]);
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
    return true;
}
void VacuumRiotProcessor::setName (const String& n, int index) { const ScopedLock sl (infoLock); presetName = n; presetIndex = index; }
String VacuumRiotProcessor::getPresetName() const { const ScopedLock sl (infoLock); return presetName; }
int VacuumRiotProcessor::getPresetIndex() const { const ScopedLock sl (infoLock); return presetIndex; }
bool VacuumRiotProcessor::isLocked (int s) const { const ScopedLock sl (infoLock); return locks[(size_t) s]; }
void VacuumRiotProcessor::setLocked (int s, bool b) { const ScopedLock sl (infoLock); locks[(size_t) s] = b; }

void VacuumRiotProcessor::loadFactory (int index)
{
    const auto& all = vr::factoryPresets();
    if (! isPositiveAndBelow (index, (int) all.size())) return;
    pushHistory();
    const auto& pr = all[(size_t) index];
    for (auto& d : vr::paramDefs())
    {
        // Un preset no toca la salida, el rango de bend ni la muestra cargada.
        if (d.sec == vr::secSample || String (d.id) == "output" || String (d.id) == "bend") continue;
        float v = d.def;
        for (auto& [id, x] : pr.v) if (String (id) == d.id) v = x;
        setParam (d.id, v);
    }
    setName (pr.name, index);
}
void VacuumRiotProcessor::stepPreset (int delta)
{
    const int n = (int) vr::factoryPresets().size(), i = getPresetIndex();
    loadFactory (i < 0 ? (delta > 0 ? 0 : n - 1) : (i + delta + n) % n);
}

void VacuumRiotProcessor::mutate()
{
    pushHistory();
    for (auto& d : vr::paramDefs())
    {
        if (d.sec >= vr::numLockable || isLocked (d.sec)) continue;
        auto* p = apvts.getParameter (d.id);
        if (! d.choices.isEmpty()) { if (rng.nextFloat() < 0.15f) setParam (d.id, (float) rng.nextInt (d.choices.size())); continue; }
        const float amount = String (d.id) == "blend" ? 0.10f : 0.13f;
        const float delta = amount * (rng.nextFloat() + rng.nextFloat() + rng.nextFloat() - 1.5f) * 1.6f;
        const float lo = jmin (p->getValue(), p->convertTo0to1 (d.lo)), hi = jmax (p->getValue(), p->convertTo0to1 (d.hi));
        setParam (d.id, p->convertFrom0to1 (jlimit (lo, hi, p->getValue() + delta)));
    }
    auto n = getPresetName();
    setName (n.endsWith ("*") ? n : n + " *", -1);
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
}
void VacuumRiotProcessor::randomise()
{
    for (auto& d : vr::paramDefs())
    {
        if (d.sec >= vr::numLockable || isLocked (d.sec)) continue;
        const String id (d.id);
        if (! d.choices.isEmpty()) { setParam (id, (float) (id == "sRate" && rng.nextFloat() < 0.35f ? 0 : (int) d.lo + rng.nextInt ((int) (d.hi - d.lo) + 1))); continue; }
        if (id == "blend") { const float z = rng.nextFloat(); setParam (id, z < 0.3f ? 0.0f : z < 0.6f ? 1.0f : rng.nextFloat()); continue; }
        if (id == "glide" && rng.nextFloat() < 0.6f) { setParam (id, 0); continue; }
        auto* p = apvts.getParameter (id);
        const float lo = p->convertTo0to1 (d.lo), hi = p->convertTo0to1 (d.hi);
        setParam (id, p->convertFrom0to1 (lo + rng.nextFloat() * (hi - lo)));
    }
}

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
void VacuumRiotProcessor::clearSample() { installSample (nullptr, {}, {}); }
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
void VacuumRiotProcessor::getStateInformation (MemoryBlock& dest)
{
    auto t = apvts.copyState();
    const ScopedLock il (infoLock);
    t.setProperty ("version", 1, nullptr);
    t.setProperty ("presetName", presetName, nullptr);
    t.setProperty ("presetIndex", presetIndex, nullptr);
    int bits = 0; for (size_t i = 0; i < locks.size(); ++i) bits |= (int) locks[i] << i;
    t.setProperty ("locks", bits, nullptr);
    t.removeProperty ("sampleData", nullptr); t.removeProperty ("sampleName", nullptr);
    if (sample != nullptr) { t.setProperty ("sampleName", sampleName, nullptr); t.setProperty ("sampleData", var (sampleFlac), nullptr); }
    MemoryOutputStream os (dest, false);
    t.writeToStream (os);
}
void VacuumRiotProcessor::sampleFromState (const ValueTree& t)
{
    auto* mb = t["sampleData"].getBinaryData();
    if (mb == nullptr) { clearSample(); return; }
    FlacAudioFormat fmt;
    std::unique_ptr<AudioFormatReader> rd (fmt.createReaderFor (new MemoryInputStream (*mb, false), true));
    if (rd == nullptr || rd->lengthInSamples < 16 || (double) rd->lengthInSamples > 61.0 * rd->sampleRate) { clearSample(); return; }
    const int len = (int) rd->lengthInSamples;
    AudioBuffer<float> b (2, len);
    rd->read (&b, 0, len, 0, true, true);
    auto s = std::make_unique<vr::SampleData>();
    s->rate = rd->sampleRate;
    s->l.assign (b.getReadPointer (0), b.getReadPointer (0) + len); s->r.assign (b.getReadPointer (1), b.getReadPointer (1) + len);
    installSample (std::move (s), t["sampleName"].toString(), *mb);
}
bool VacuumRiotProcessor::restoreTree (const ValueTree& t)
{
    if (! t.isValid() || t.getType() != apvts.state.getType()) return false;
    sampleFromState (t);
    setName (t.getProperty ("presetName", "User").toString(), (int) t.getProperty ("presetIndex", -1));
    const int bits = t.getProperty ("locks", 0);
    for (int i = 0; i < vr::numLockable; ++i) setLocked (i, (bits >> i & 1) != 0);
    auto c = t.createCopy();
    c.removeProperty ("sampleData", nullptr);
    apvts.replaceState (c);
    return true;
}
void VacuumRiotProcessor::setStateInformation (const void* d, int size)
{
    if (size > 0) restoreTree (ValueTree::readFromData (d, (size_t) size));
}
bool VacuumRiotProcessor::savePreset (const File& f)
{
    setName (f.getFileNameWithoutExtension(), -1);
    MemoryBlock mb; getStateInformation (mb);
    return f.replaceWithData (mb.getData(), mb.getSize());
}
bool VacuumRiotProcessor::loadPreset (const File& f)
{
    MemoryBlock mb;
    if (! f.loadFileAsData (mb) || mb.getSize() == 0) return false;
    const auto t = ValueTree::readFromData (mb.getData(), mb.getSize());
    if (! t.isValid() || t.getType() != apvts.state.getType()) return false;
    pushHistory();
    return restoreTree (t);
}
