#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Params.h"
#include "Presets.h"
#include "Riff.h"

class VacuumRiotProcessor final : public juce::AudioProcessor
{
public:
    VacuumRiotProcessor();
    static juce::File presetFolder();
    static juce::File riffFolder();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Vacuum Riot"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }      // el navegador de presets es propio
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Vacuum Riot"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //== Presets y generacion (hilo de mensajes)
    void loadFactory (int index);
    void stepPreset (int delta);
    juce::String getPresetName() const;
    int getPresetIndex() const;                      // -1 = usuario o generado
    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);
    void mutate();                                   // variacion cercana
    void chaos();                                    // sonido nuevo dentro de margenes musicales
    bool undo();
    bool canUndo() const { return ! history.empty(); }
    bool isLocked (int section) const;
    void setLocked (int section, bool);
    void markDirty();                                // avisa al DAW de cambios que no son parametros. No usar al abrir un proyecto

    //== Audio importado
    juce::String loadSample (const juce::File&);     // "" si va bien; si no, el motivo
    void clearSample();
    juce::String getSampleInfo() const;
    std::vector<float> getSampleOverview (int points) const;

    //== Riff
    vr::RiffPlayer riff;
    void loadRiff (int index);                       // con riffSound, tambien su preset, RATE y GATE, y lo activa
    std::atomic<bool> riffSound { true };
    bool saveRiff (const juce::File&) const;         // frase, sonido, tempo y ultima tecla
    bool loadRiffFile (const juce::File&);           // respeta riffSound y LOCK, igual que los de fabrica
    /** Octava del do central (MIDI 60) en los nombres: la del DAW. FL Studio lo llama C5; los demas, C3. */
    static int middleC() { static const int o = juce::PluginHostType().isFruityLoops() ? 5 : 3; return o; }
    static juce::String noteName (int note) { return juce::MidiMessage::getMidiNoteName (note, true, true, middleC()); }
    static juce::String riffHint (const juce::File&);  // "168 bpm  F2", o "" si no se sabe
    void newRiff();
    void varyRiff (int part);                        // variacion de la parte que se ve: mismas notas y pulso, algunos pasos distintos
    void setTwoParts (bool);                         // A+B. Si B esta vacia, nace como variacion de A
    juce::String importMidi (const juce::File&);     // "" si va bien; si no, el motivo. Hasta 32 pasos
    juce::String riffNote;                           // aviso breve para la rejilla
    void editStep (int index, vr::Step);
    void beginRiffEdit() { pushHistory(); }
    juce::File writeRiffMidi() const;                // archivo temporal para arrastrar al DAW
    int rootKey() const { const int k = lastKey; return k < 0 ? 36 : k; }
    std::atomic<int> lastKey { -1 } /* -1: aun no se ha tocado ni sugerido ninguna */, uiTab { 0 }, riffPart { 0 };

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboard;
    juce::MidiMessageCollector uiMidi;
    juce::AudioFormatManager formats;

    //== Medidores para el editor
    static constexpr int scopeSize = 2048;
    std::array<std::atomic<float>, scopeSize> scopeH {}, scopeS {};
    std::atomic<int> scopePos { 0 };
    std::atomic<float> meterL { 0 }, meterR { 0 }, bendUi { 0 }, modUi { 0 };
    std::atomic<int> activeVoices { 0 };

private:
    struct Snapshot { std::vector<float> values; vr::Riff riff, riffB; juce::ValueTree audio; };   // audio: solo si la accion cambia la muestra
    void keepAudioForUndo (const juce::ValueTree& incoming);
    juce::ValueTree stateTree() const;
    void readPatch (vr::Patch&) const;
    float audition() const;                          // nivel del sonido actual, en dB
    void randomise();
    vr::Riff variation (const vr::Riff&, int length);
    static vr::Riff partFrom (const juce::ValueTree&, const char* property);
    void handleMidi (const juce::MidiMessage&);
    Snapshot snapshot() const;
    void restore (const Snapshot&);
    void applyFactory (int index, bool respectLocks);
    void pushHistory();
    void setParam (const juce::String& id, float realValue);
    void setName (const juce::String&, int index);
    void installSample (std::unique_ptr<vr::SampleData>, const juce::String& name, juce::MemoryBlock flac);
    void sampleFromState (const juce::ValueTree&);
    bool restoreTree (const juce::ValueTree&);

    vr::Engine engine;
    vr::MixStage mixStage; int heldKeys = 0;
    struct Raw { std::atomic<float> *blend, *sweep, *glide, *voices, *hDetune, *hPulse, *hSub, *hChorus, *hPitch, *hMode, *sFm, *sTone, *sReso, *sDrive, *sMove, *sRate, *sPitch, *sMode,
                 *attack, *decay, *sustain, *release, *dist, *delay, *dTime, *reverb, *output, *smpOn, *smpVol, *smpA, *smpD, *smpS, *smpR, *smpDrive, *smpSweep, *smpMode, *smpTime, *bend, *riffOn, *riffRate, *riffLen, *riffGate, *lowCut, *duck, *buzz, *buzzRate, *buzzMode, *duckRel, *duckPat, *riffAB, *riffSwing; } r {};
    juce::Reverb reverb;
    juce::SmoothedValue<float> reverbMix;
    juce::AudioBuffer<float> wet;
    juce::SpinLock sampleLock;                       // el audio solo hace tryLock
    std::unique_ptr<vr::SampleData> sample;
    mutable juce::CriticalSection infoLock;
    juce::String sampleName, presetName; int presetIndex = 0; std::array<bool, vr::numLockable> locks {};
    juce::MemoryBlock sampleFlac;
    std::vector<Snapshot> history;
    juce::Random rng;
    std::atomic<double> bpm { 120 }; int scopeDiv = 0, scopeW = 0; bool riffWasOn = false, riffSlide = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VacuumRiotProcessor)
};
