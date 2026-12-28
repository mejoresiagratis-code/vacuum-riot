#pragma once
#include "PluginProcessor.h"
#include "Favourites.h"
#include "Theme.h"

namespace ui
{
enum Zone { panelZone, hooverZone, screechZone, rackZone };      // de que panel toma los colores un mando
juce::Font label (float h);
juce::Font logo (float h);

struct Look final : juce::LookAndFeel_V4
{
    void apply();                                    // colores del tema actual
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return label (16); }
    juce::Font getPopupMenuFont() override { return label (17); }
    juce::Font getLabelFont (juce::Label&) override { return label (16); }
    juce::Font getSliderPopupFont (juce::Slider&) override { return label (16); }
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int, int) override;
};

class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& text, Zone, const juce::String& tip);
    void tick();
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::Slider slider;
private:
    void show (int t);
    juce::String text; Zone zone; int ticks = 0;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

/** Selector de segmentos unido a un parametro de opciones. */
class Segments final : public juce::Component
{
public:
    Segments (juce::AudioProcessorValueTreeState&, const juce::String& id, juce::StringArray labels, bool inRack, const juce::StringArray& tips);
    void resized() override;
private:
    juce::OwnedArray<juce::TextButton> buttons;
    juce::ParameterAttachment att;
};

class Scope final : public juce::Component
{
public:
    Scope (VacuumRiotProcessor& pr, bool hooverBus) : p (pr), hoover (hooverBus) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
private:
    VacuumRiotProcessor& p; bool hoover;
};
/** Dibujo de la envolvente. */
class EnvView final : public juce::Component
{
public:
    explicit EnvView (juce::AudioProcessorValueTreeState& s) { size_t i = 0; for (auto* id : { "attack", "decay", "sustain", "release" }) prm[i++] = s.getParameter (id); setInterceptsMouseClicks (false, false); tick(); }
    void paint (juce::Graphics&) override;
    void tick() { bool c = false; for (size_t i = 0; i < 4; ++i) if (const float n = prm[i]->getValue(); ! juce::approximatelyEqual (n, v[i])) { v[i] = n; c = true; } if (c) repaint(); }
private:
    std::array<juce::RangedAudioParameter*, 4> prm {}; std::array<float, 4> v {};
};
class Meter final : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    float l = 0, r = 0;
};
class Wave final : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    std::vector<float> data; juce::String text; bool over = false, error = false;
};
/** Rejilla de 16 pasos: arrastrar = tono, clic = activar, filas inferiores = acento y slide. */
class StepGrid final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepGrid (VacuumRiotProcessor& pr) : p (pr) { setTitle ("Riff steps"); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    static constexpr int rowH = 17;
    juce::String note; int noteTicks = 0;           // aviso breve encima de los pasos
    void flashChanges (const vr::Riff& before);     // ilumina un momento los pasos que han cambiado
    void tick();
private:
    int stepAt (int x) const { return juce::jlimit (0, vr::kSteps - 1, x * vr::kSteps / juce::jmax (1, getWidth())); }
    VacuumRiotProcessor& p; int cur = -1; bool dragged = false; vr::Step start; std::array<int, vr::kSteps> flash {};
};
/** Se arrastra a una pista del DAW. */
struct MidiDrag final : juce::TextButton
{
    MidiDrag() : juce::TextButton ("DRAG MIDI") {}
    void mouseDrag (const juce::MouseEvent& e) override { if (! busy && e.getDistanceFromDragStart() > 6 && onDrag) { busy = true; onDrag(); } }
    void mouseUp (const juce::MouseEvent& e) override { busy = false; juce::TextButton::mouseUp (e); }
    std::function<void()> onDrag; bool busy = false;
};
struct Wheel final : juce::Slider
{
    void mouseUp (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) return; juce::Slider::mouseUp (e); if (spring) setValue (0, juce::sendNotificationSync); }
    void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); } else juce::Slider::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::Slider::mouseDrag (e); }
    bool spring = false; std::function<void()> onMenu;
};
void drawStar (juce::Graphics&, juce::Rectangle<float>, juce::Colour, bool filled);

/** Fila de menu con estrella: pulsar la estrella marca el favorito sin cerrar el menu; el resto de la fila la elige. */
class FavRow final : public juce::PopupMenu::CustomComponent
{
public:
    FavRow (juce::String t, juce::String h, bool isTicked, bool isFav, std::function<bool()> onToggle) : CustomComponent (false), text (std::move (t)), hint (std::move (h)), ticked (isTicked), fav (isFav), toggle (std::move (onToggle)) {}
    void getIdealSize (int& w, int& h) override;
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override { const bool o = e.x < starW; if (o != over) { over = o; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    static constexpr int starW = 26, tuck = 10;
    juce::String text, hint; bool ticked, fav, over = false; std::function<bool()> toggle;
};
class StarButton final : public juce::Button
{
public:
    StarButton() : Button ("Favorite") {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
};
class ThemeButton final : public juce::Button
{
public:
    ThemeButton() : Button ("Theme") {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
};
class Keys final : public juce::MidiKeyboardComponent
{
public:
    using MidiKeyboardComponent::MidiKeyboardComponent;
    void drawWhiteNote (int, juce::Graphics&, juce::Rectangle<float>, bool, bool, juce::Colour, juce::Colour) override;
    void drawBlackNote (int, juce::Graphics&, juce::Rectangle<float>, bool, bool, juce::Colour) override;
};
} // namespace ui

class VacuumRiotEditor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit VacuumRiotEditor (VacuumRiotProcessor&);
    ~VacuumRiotEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (ui::T().bg2); }
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { wave.over = true; wave.repaint(); }
    void fileDragExit (const juce::StringArray&) override { wave.over = false; wave.repaint(); }

    static constexpr int W = 1060, H = 764;
private:
    struct Backdrop final : juce::Component { VacuumRiotEditor& e; explicit Backdrop (VacuumRiotEditor& x) : e (x) {} void paint (juce::Graphics& g) override { e.paintPanel (g); } };
    void paintPanel (juce::Graphics&);
    void layout();
    void timerCallback() override;
    void refresh();
    void showPresetMenu();
    void showThemeMenu();
    void applyTheme();
    void fitToScreen();
    float largest = 0; int openedW = 0, shownTab = 0, screenTicks = 0;
    bool toggleFav (const juce::String& key);
    juce::String currentFavKey() const;
    void addFavRow (juce::PopupMenu&, int id, const juce::String& text, const juce::String& hint, bool ticked, const juce::String& key);
    void showRiffMenu();
    void showTab (int);
    void saveDialog();
    void loadDialog();
    void sampleDialog();
    void midiDialog();
    void loadMidiFile (const juce::File&);
    void loadSampleFile (const juce::File&);
    ui::Knob& knob (const char* id, const char* text, ui::Zone, const char* tip, int x, int y, int w, int h);
    void button (juce::TextButton&, const char* tip, juce::Rectangle<int>);

    VacuumRiotProcessor& proc;
    ui::Look look;
    juce::Component content; Backdrop backdrop { *this };
    juce::OwnedArray<ui::Knob> knobs;
    ui::Scope scopeH, scopeS;
    ui::EnvView envView;
    ui::Meter meter;
    ui::Wave wave;
    ui::Segments hMode, sMode, voices, smpMode, smpOn, riffOn;
    ui::StepGrid grid;
    ui::MidiDrag midiDrag;
    juce::ComboBox rate, dTime, riffRate, buzzRate, buzzMode, duckPat;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAtt, dTimeAtt, riffRateAtt, buzzRateAtt, buzzModeAtt, duckPatAtt;
    juce::TextButton prev { "<" }, next { ">" }, preset, save { "SAVE" }, load { "LOAD" }, undo { "UNDO" }, mutate { "MUTATE" }, chaos { "NEW RIOT" },
                     smpLoad { "LOAD AUDIO" }, smpClear { "CLEAR" }, tabSample { "IMPORTED AUDIO" }, tabRiff { "RIFF" }, riffNew { "NEW RIFF" }, riffMenu { "RIFFS" },
                     riffVary { "VARY" }, midiIn { "MIDI IN" }, partA { "A" }, partB { "B" }, partAB { "A+B" };
    std::vector<juce::Component*> smpGroup, riffGroup; juce::Array<juce::File> userFiles, userRiffs;
    Favourites favs; ui::StarButton star; ui::ThemeButton themeButton; int themeSeen = -1; juce::String starKey, starName;
    void saveRiffDialog();
    std::array<juce::TextButton, vr::numLockable> locks;
    ui::Wheel bend, mod;
    ui::Keys keys;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tips { this, 600 };
    juce::String lastSample; int messageTicks = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VacuumRiotEditor)
};
