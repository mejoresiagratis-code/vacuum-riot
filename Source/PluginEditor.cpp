#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;
namespace
{
String u8 (const char* s) { return String::fromUTF8 (s); }
const Rectangle<int> rHoover { 20, 84, 392, 264 }, rMotion { 424, 84, 212, 264 }, rScreech { 648, 84, 392, 264 },
                     rEnv { 20, 360, 276, 128 }, rGen { 308, 360, 160, 128 }, rFx { 480, 360, 286, 128 }, rOut { 778, 360, 262, 128 },
                     rSmp { 20, 500, 1020, 148 };
void midi (VacuumRiotProcessor& p, MidiMessage m) { m.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); p.uiMidi.addMessageToQueue (m); }
}

namespace ui
{
Font label (float h)
{
    static auto t = Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedSemiBold_ttf, BinaryData::BarlowCondensedSemiBold_ttfSize);
    return Font (FontOptions (t).withHeight (h));
}
Font logo (float h)
{
    static auto t = Typeface::createSystemTypefaceFor (BinaryData::ShrikhandRegular_ttf, BinaryData::ShrikhandRegular_ttfSize);
    return Font (FontOptions (t).withHeight (h));
}

Look::Look()
{
    setColour (PopupMenu::backgroundColourId, paper); setColour (PopupMenu::textColourId, ink);
    setColour (PopupMenu::highlightedBackgroundColourId, orange); setColour (PopupMenu::highlightedTextColourId, paper);
    setColour (PopupMenu::headerTextColourId, petrol);
    setColour (ComboBox::textColourId, ink); setColour (Label::textColourId, ink);
    setColour (BubbleComponent::backgroundColourId, ink); setColour (BubbleComponent::outlineColourId, ink);
    setColour (TooltipWindow::textColourId, paper);
    setColour (Slider::textBoxTextColourId, ink);
}
void Look::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto b = Rectangle<int> (x, y, w, h).toFloat();
    const float R = jmin (b.getWidth(), b.getHeight()) * 0.5f - 1.0f;
    const auto c = b.getCentre();
    const bool big = R > 50;
    const float ring = big ? 11.0f : 4.0f, rA = R - ring * 0.5f, ang = a0 + pos * (a1 - a0);
    const auto arcCol = s.findColour (Slider::rotarySliderFillColourId), base = s.findColour (Slider::rotarySliderOutlineColourId);
    auto arc = [&] (float f, float t, Colour col) { Path p; p.addCentredArc (c.x, c.y, rA, rA, 0, f, t, true); g.setColour (col); g.strokePath (p, PathStrokeType (ring)); };
    if (big)
    {
        // Potenciometro central: naranja hacia el hoover, petroleo hacia el screech.
        const float mid = 0.5f * (a0 + a1);
        arc (a0, mid - 0.02f, orange.withAlpha (0.25f + 0.75f * (1 - pos))); arc (mid + 0.02f, a1, petrol.withAlpha (0.25f + 0.75f * pos));
    }
    else { arc (a0, a1, base); if (pos > 0.002f) arc (a0, ang, arcCol); }

    const float k = R - ring - (big ? 7.0f : 3.0f);
    g.setColour (Colours::black.withAlpha (0.28f)); g.fillEllipse (c.x - k, c.y - k + k * 0.12f, 2 * k, 2 * k);
    // Corona estriada de baquelita
    Path skirt; const int teeth = big ? 40 : 18;
    for (int i = 0; i < teeth * 2; ++i)
    {
        const float a = ang + MathConstants<float>::pi * (float) i / (float) teeth, q = i % 2 ? k : k * 0.955f;
        const Point<float> pt (c.x + q * std::sin (a), c.y - q * std::cos (a));
        i == 0 ? skirt.startNewSubPath (pt) : skirt.lineTo (pt);
    }
    skirt.closeSubPath();
    g.setColour (ink); g.fillPath (skirt);
    const float cap = k * 0.74f;
    g.setGradientFill (ColourGradient (Colour (0xff4a453f), c.x, c.y - cap, Colour (0xff2a2622), c.x, c.y + cap, false));
    g.fillEllipse (c.x - cap, c.y - cap, 2 * cap, 2 * cap);
    Path ptr; const float pw = jmax (2.6f, k * 0.09f);
    ptr.addRoundedRectangle (-pw * 0.5f, -k * 0.97f, pw, k * 0.62f, pw * 0.4f);
    g.setColour (s.isMouseOverOrDragging() || s.hasKeyboardFocus (true) ? mustard : paper);
    g.fillPath (ptr, AffineTransform::rotation (ang).translated (c));
}
void Look::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider& s)
{
    auto b = Rectangle<int> (x, y, w, h).toFloat().withTrimmedTop (-6).withTrimmedBottom (-6).getIntersection (s.getLocalBounds().toFloat()).reduced (4, 0);
    g.setColour (ink); g.fillRoundedRectangle (b, 5);
    // Rueda: las estrias se comprimen hacia los extremos
    const float norm = (pos - (float) y) / (float) jmax (1, h);
    for (int i = 0; i < 14; ++i)
    {
        const float a = -1.35f + 2.7f * (float) i / 13.0f, yy = b.getCentreY() + std::sin (a) * b.getHeight() * 0.46f;
        g.setColour (paper.withAlpha (0.08f + 0.18f * std::cos (a))); g.fillRect (b.getX() + 3, yy, b.getWidth() - 6, 1.5f);
    }
    g.setColour (s.findColour (Slider::thumbColourId));
    g.fillRoundedRectangle (b.getX() + 2, b.getY() + 4 + norm * (b.getHeight() - 14), b.getWidth() - 4, 6, 2);
}
void Look::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1);
    const bool on = b.getToggleState(), en = b.isEnabled();
    auto col = b.findColour (on ? TextButton::buttonOnColourId : TextButton::buttonColourId);
    if (over && en) col = col.brighter (on ? 0.12f : 0.25f);
    if (! down && ! on) { g.setColour (ink.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0, 1.5f), 4); }
    if (down) r = r.translated (0, 1);
    g.setColour (col.withMultipliedAlpha (en ? 1.0f : 0.45f)); g.fillRoundedRectangle (r, 4);
    g.setColour (b.hasKeyboardFocus (true) ? mustard : ink.withAlpha (0.75f)); g.drawRoundedRectangle (r, 4, b.hasKeyboardFocus (true) ? 2.0f : 1.0f);
}
void Look::drawButtonText (Graphics& g, TextButton& b, bool, bool down)
{
    const float h = (float) b.getProperties().getWithDefault ("fs", 16.0);
    g.setFont (label (h));
    g.setColour (b.findColour (b.getToggleState() ? TextButton::textColourOnId : TextButton::textColourOffId).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0).translated (0, down ? 1 : 0), Justification::centred, 1, 0.8f);
}
void Look::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& c)
{
    const auto r = Rectangle<int> (w, h).toFloat().reduced (1);
    g.setColour (paper); g.fillRoundedRectangle (r, 4);
    g.setColour (c.hasKeyboardFocus (true) ? mustard : ink.withAlpha (0.75f)); g.drawRoundedRectangle (r, 4, 1);
    Path p; const float x = (float) w - 11, y = (float) h * 0.5f; p.addTriangle (x - 4, y - 2, x + 4, y - 2, x, y + 3);
    g.setColour (ink); g.fillPath (p);
}
void Look::positionComboBoxText (ComboBox& c, Label& l) { l.setBounds (2, 0, c.getWidth() - 18, c.getHeight()); l.setFont (label (16)); }
static TextLayout tipLayout (const String& t)
{
    AttributedString s (t); s.setFont (label (16)); s.setColour (paper); s.setWordWrap (AttributedString::byWord);
    TextLayout l; l.createLayout (s, 280); return l;
}
Rectangle<int> Look::getTooltipBounds (const String& t, Point<int> p, Rectangle<int> area)
{
    const auto l = tipLayout (t); const int w = (int) l.getWidth() + 20, h = (int) l.getHeight() + 12;
    return Rectangle<int> (p.x > area.getCentreX() ? p.x - w - 12 : p.x + 20, p.y > area.getCentreY() ? p.y - h - 6 : p.y + 6, w, h).constrainedWithin (area);
}
void Look::drawTooltip (Graphics& g, const String& t, int w, int h) { g.fillAll (ink); tipLayout (t).draw (g, Rectangle<int> (w, h).toFloat().reduced (10, 6)); }

//==============================================================================
Knob::Knob (AudioProcessorValueTreeState& s, const String& id, const String& t, Colour arc, Colour textCol, const String& tip) : text (t), col (textCol)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setColour (Slider::rotarySliderFillColourId, arc);
    slider.setColour (Slider::rotarySliderOutlineColourId, textCol.withAlpha (0.25f));
    slider.setTooltip (tip); slider.setTitle (s.getParameter (id)->getName (64));
    slider.setWantsKeyboardFocus (true); slider.setMouseClickGrabsKeyboardFocus (false);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    auto* prm = s.getParameter (id);
    slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    addAndMakeVisible (slider);
}
void Knob::resized() { slider.setBounds (getLocalBounds().withTrimmedBottom (20)); }
void Knob::paint (Graphics& g)
{
    g.setFont (label (getWidth() > 120 ? 20.0f : 16.0f)); g.setColour (col);
    g.drawFittedText (text, getLocalBounds().removeFromBottom (19), Justification::centred, 1, 0.8f);
}

Segments::Segments (AudioProcessorValueTreeState& s, const String& id, StringArray ls, Colour on, const StringArray& tips)
    : att (*s.getParameter (id), [this] (float v) { for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == roundToInt (v), dontSendNotification); })
{
    for (int i = 0; i < ls.size(); ++i)
    {
        auto* b = buttons.add (new TextButton (ls[i]));
        b->setColour (TextButton::buttonOnColourId, on); b->setColour (TextButton::textColourOnId, on == mustard ? ink : paper);
        b->setColour (TextButton::buttonColourId, paper); b->setColour (TextButton::textColourOffId, ink);
        b->getProperties().set ("fs", 14.0); b->setTooltip (tips[i]); b->setTitle (s.getParameter (id)->getName (64) + " " + ls[i]);
        b->onClick = [this, i] { att.setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    att.sendInitialUpdate();
}
void Segments::resized()
{
    const int n = buttons.size();
    for (int i = 0; i < n; ++i) buttons[i]->setBounds (Rectangle<int>::leftTopRightBottom (getWidth() * i / n, 0, getWidth() * (i + 1) / n - 2, getHeight()));
}

void Scope::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (glass); g.fillRoundedRectangle (b, 6);
    g.setColour (col.withAlpha (0.18f));
    g.fillRect (b.getX() + 8, b.getCentreY() - 0.5f, b.getWidth() - 16, 1.0f);
    const auto& a = hoover ? p.scopeH : p.scopeS;
    constexpr int N = VacuumRiotProcessor::scopeSize, M = N - 1, len = 900;
    int s = (p.scopePos.load() - N + 8) & M;
    // Disparo por cruce ascendente para que la forma no baile
    for (int i = 0; i < N - len - 16; ++i) { const int k = (s + i) & M; if (a[(size_t) k] <= 0 && a[(size_t) ((k + 1) & M)] > 0) { s = k; break; } }
    Path w; const float h = b.getHeight() * 0.42f;
    for (int i = 0; i < len; i += 2)
    {
        const float v = std::tanh (0.8f * a[(size_t) ((s + i) & M)].load (std::memory_order_relaxed));
        const float x = b.getX() + 8 + (b.getWidth() - 16) * (float) i / (float) len, y = b.getCentreY() - h * v;
        i == 0 ? w.startNewSubPath (x, y) : w.lineTo (x, y);
    }
    g.setColour (col); g.strokePath (w, PathStrokeType (1.7f));
}
void Meter::paint (Graphics& g)
{
    g.setColour (glass); g.fillRoundedRectangle (getLocalBounds().toFloat(), 3);
    const int n = 16; const float h = ((float) getHeight() - 6) / n, w = ((float) getWidth() - 8) * 0.5f;
    for (int ch = 0; ch < 2; ++ch)
    {
        const float db = Decibels::gainToDecibels (ch ? r : l, -60.0f);
        for (int i = 0; i < n; ++i)
        {
            const float th = -45.0f + 45.0f * (float) i / (n - 1);
            const auto c = th > -3 ? orange : th > -12 ? mustard : Colour (0xff7fb7a4);
            g.setColour (db >= th - 0.5f ? c : c.withAlpha (0.13f));
            g.fillRect (3 + (float) ch * (w + 2), 3 + h * (float) (n - 1 - i), w, h - 1.5f);
        }
    }
}
void Wave::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1);
    g.setColour (glass); g.fillRoundedRectangle (b, 6);
    if (over) { g.setColour (mustard); g.drawRoundedRectangle (b, 6, 2); }
    const bool has = ! data.empty();
    if (has)
    {
        g.setColour (mustard.withAlpha (0.85f)); const float st = (b.getWidth() - 16) / (float) data.size(), mid = b.getCentreY() + 9;
        for (size_t i = 0; i < data.size(); ++i) { const float h = jmax (1.0f, data[i] * (b.getHeight() - 28)); g.fillRect (b.getX() + 8 + st * (float) i, mid - h * 0.5f, jmax (1.0f, st - 1), h); }
    }
    g.setFont (label (16)); g.setColour (error ? orange.brighter (0.4f) : paper);
    g.drawFittedText (text, getLocalBounds().reduced (10, has ? 3 : 0), has ? Justification::topLeft : Justification::centred, has ? 1 : 2, 0.8f);
}

void StepGrid::paint (Graphics& g)
{
    const int part = p.riffPart, len = roundToInt (p.apvts.getRawParameterValue ("riffLen")->load()), shown = p.riff.shown.load(), now = shown >= 0 && shown / vr::kSteps == part ? shown % vr::kSteps : -1;
    const auto r = p.riff.get (part);
    const float w = (float) getWidth() / vr::kSteps, ph = (float) (getHeight() - 2 * rowH);
    g.setColour (glass); g.fillRoundedRectangle (getLocalBounds().toFloat(), 6);
    for (int i = 0; i < vr::kSteps; ++i)
    {
        const auto& s = r[(size_t) i]; const float x = w * (float) i; const bool in = i < len;
        const float dim = in ? 1.0f : 0.25f;
        if (i % 8 < 4) { g.setColour (paper.withAlpha (0.045f)); g.fillRect (x, 0.0f, w, (float) getHeight()); }
        if (i == now) { g.setColour (paper.withAlpha (0.14f)); g.fillRect (x, 0.0f, w, (float) getHeight()); }
        const float mid = ph * 0.5f, y = mid - (float) s.semi / 12.0f * (mid - 7);
        g.setColour (paper.withAlpha (0.16f * dim)); g.fillRect (x + 3, mid - 0.5f, w - 6, 1.0f);
        if (s.on)
        {
            const auto c = (s.accent ? orange.brighter (0.15f) : s.ghost ? mustard.withAlpha (0.45f) : mustard).withMultipliedAlpha (dim);
            g.setColour (c.withMultipliedAlpha (0.35f)); g.fillRect (x + 4, jmin (y, mid), w - 8, std::abs (y - mid));
            g.setColour (c); g.fillRoundedRectangle (x + 3, y - 3, w - 6, 6, 2);
            g.setFont (label (13)); g.setColour (paper.withAlpha (dim));
            g.drawText (s.semi > 0 ? "+" + String (s.semi) : String (s.semi), Rectangle<float> (x, s.semi >= 0 ? mid + 3 : mid - 17, w, 14), Justification::centred);
        }
        auto cell = [&] (float yy, bool on, Colour c, const char* t)
        {
            const Rectangle<float> b (x + 3, yy + 1, w - 6, rowH - 3);
            g.setColour (on ? c.withMultipliedAlpha (dim) : paper.withAlpha (0.08f * dim)); g.fillRoundedRectangle (b, 2);
            g.setFont (label (11)); g.setColour (on ? ink.withAlpha (dim) : paper.withAlpha (0.45f * dim)); g.drawText (t, b, Justification::centred);
        };
        cell (ph, s.accent || s.ghost, s.ghost ? paper.withAlpha (0.6f) : orange.brighter (0.15f), s.ghost ? "GHOST" : "ACC"); cell (ph + rowH, s.slide, Colour (0xff4fc3c4), "SLIDE");
    }
    if (noteTicks > 0)
    {
        const auto b = Rectangle<int> (0, 0, getWidth(), (int) ph).reduced (8, 12).toFloat();
        g.setColour (mustard); g.fillRoundedRectangle (b, 4); g.setColour (ink); g.setFont (label (17)); g.drawText (note, b, Justification::centred);
    }
}
void StepGrid::mouseDown (const MouseEvent& e)
{
    p.beginRiffEdit();
    cur = p.riffPart * vr::kSteps + stepAt (e.x); dragged = false; noteTicks = 0; start = vr::Step::unpack (p.riff.steps[(size_t) cur].load());
    const int ph = getHeight() - 2 * rowH;
    if (e.y < ph) return;
    auto s = start;
    if (e.y >= ph + rowH) s.slide = ! s.slide;
    else { const bool acc = s.accent, gh = s.ghost; s.accent = ! acc && ! gh; s.ghost = acc; }      // normal > ACC > GHOST > normal
    p.editStep (cur, s); cur = -1; repaint();
}
void StepGrid::mouseDrag (const MouseEvent& e)
{
    if (cur < 0 || (! dragged && std::abs (e.getDistanceFromDragStartY()) < 4)) return;
    dragged = true; auto s = start; s.on = true; s.semi = jlimit (-12, 12, start.semi - roundToInt ((float) e.getDistanceFromDragStartY() / 4.0f));
    p.editStep (cur, s); repaint();
}
void StepGrid::mouseUp (const MouseEvent&)
{
    if (cur >= 0 && ! dragged) { auto s = start; s.on = ! s.on; p.editStep (cur, s); repaint(); }
    cur = -1;
}
void drawStar (Graphics& g, Rectangle<float> r, Colour c, bool filled)
{
    Path p; const float k = jmin (r.getWidth(), r.getHeight()) * 0.5f; p.addStar (r.getCentre(), 5, k * 0.45f, k);
    g.setColour (c); if (filled) g.fillPath (p); else g.strokePath (p, PathStrokeType (1.3f));
}
void FavRow::getIdealSize (int& w, int& h)
{
    getLookAndFeel().getIdealPopupMenuItemSize (hint.isEmpty() ? text : text + "   " + hint, false, -1, w, h);
    w += starW - tuck;
}
void FavRow::paint (Graphics& g)
{
    const bool hi = isItemHighlighted(); auto r = getLocalBounds(); const auto s = r.removeFromLeft (starW); r.setLeft (r.getX() - tuck);   // el margen del texto ya deja hueco
    getLookAndFeel().drawPopupMenuItem (g, r, false, true, hi, ticked, false, text, hint, nullptr, nullptr);
    drawStar (g, s.toFloat().withSizeKeepingCentre (15, 15), fav || over ? mustard : getLookAndFeel().findColour (PopupMenu::textColourId).withAlpha (0.35f), fav);
}
void FavRow::mouseUp (const MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    if (e.x >= starW) { triggerMenuItem(); return; }
    fav = toggle(); repaint();
}
void StarButton::paintButton (Graphics& g, bool over, bool)
{
    const bool onNow = getToggleState();
    drawStar (g, getLocalBounds().toFloat().withSizeKeepingCentre (22, 22), onNow ? orange : ink.withAlpha (! isEnabled() ? 0.15f : over ? 0.9f : 0.5f), onNow);
}
} // namespace ui

//==============================================================================
using namespace ui;

VacuumRiotEditor::VacuumRiotEditor (VacuumRiotProcessor& p)
    : AudioProcessorEditor (p), proc (p), scopeH (p, true, orange.brighter (0.3f)), scopeS (p, false, Colour (0xff4fc3c4)),
      hMode (p.apvts, "hMode", { "DOWN", "UP", "WAIL" }, ink, { u8 ("Cae desde arriba hasta la nota"), u8 ("Sube desde abajo hasta la nota"), u8 ("Aullido clásico: arranca grave, sobrepasa la nota, se asienta y cae al soltar") }),
      sMode (p.apvts, "sMode", { "DOWN", "UP" }, ink, { u8 ("Cae desde arriba hasta la nota"), u8 ("Sube desde abajo hasta la nota") }),
      voices (p.apvts, "voices", { "POLY", "MONO", "LEGATO" }, ink, { "8 voces", u8 ("Una voz; cada nota reinicia la envolvente"), u8 ("Una voz; las notas ligadas no reinician la envolvente") }),
      smpMode (p.apvts, "smpMode", { "DOWN", "OFF", "UP" }, mustard, { u8 ("El tono cae hasta la nota"), "Sin barrido de tono", u8 ("El tono sube hasta la nota") }),
      smpOn (p.apvts, "smpOn", { "OFF", "ON" }, mustard, { "Silencia la capa de audio importado", "Activa la capa de audio importado" }),
      riffOn (p.apvts, "riffOn", { "OFF", "ON" }, mustard, { "Las teclas suenan directamente", u8 ("Mantén una tecla y suena el riff a partir de esa nota") }), grid (p),
      keys (p.keyboard, MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&look);
    addAndMakeVisible (content);
    const auto pc = paper;

    // HOOVER
    int x = rHoover.getX() + 10, y = rHoover.getY() + 140;
    knob ("hDetune", "DETUNE", mustard, pc, "Desafina y abre en estéreo las cinco sierras", x, y, 74, 84);
    knob ("hPulse",  "PULSE",  mustard, pc, "Modulación de los cortes de la sierra: el batido típico del hoover", x + 75, y, 74, 84);
    knob ("hSub",    "SUB",    mustard, pc, "Pulso del 25 % dos octavas por debajo", x + 150, y, 74, 84);
    knob ("hChorus", "CHORUS", mustard, pc, "Chorus estéreo de dos retardos", x + 225, y, 74, 84);
    knob ("hPitch",  "PITCH",  mustard, pc, "Recorrido del barrido de tono (hasta 24 semitonos)", x + 300, y, 74, 84);
    // MOTION
    knob ("blend", "BLEND", orange, ink, "Mezcla entre los dos motores: izquierda hoover, derecha screech", rMotion.getX() + 29, rMotion.getY() + 4, 154, 138);
    knob ("sweep", "SWEEP", orange, ink, "Duración del barrido de tono de ambos motores. También marca cuánto tarda BUZZ en aparecer o frenar", rMotion.getX() + 10, rMotion.getY() + 141, 64, 60);
    knob ("glide", "GLIDE", orange, ink, "Portamento entre notas", rMotion.getX() + 74, rMotion.getY() + 141, 64, 60);
    knob ("buzz", "BUZZ", orange, ink, "Vibración muy rápida del tono: el zumbido de los pitos de makina", rMotion.getX() + 138, rMotion.getY() + 141, 64, 60);
    // SCREECH
    x = rScreech.getX() + 7;
    const int kw = 63;
    knob ("sFm",    "FM",     mustard, pc, "Índice de FM: de silbido limpio a metal roto", x, y, kw, 84);
    knob ("sTone",  "TONE",   mustard, pc, "Frecuencia del pico resonante. Sigue al teclado; CC74 la desplaza", x + kw, y, kw, 84);
    knob ("sReso",  "RESO",   mustard, pc, "Resonancia y segundo formante: cuanto más alta, más grito", x + kw * 2, y, kw, 84);
    knob ("sDrive", "DRIVE",  mustard, pc, "Saturación antes y después del filtro", x + kw * 3, y, kw, 84);
    knob ("sMove",  "MOVE",   mustard, pc, "Movimiento del filtro y la FM. La rueda de modulación lo empuja", x + kw * 4, y, kw, 84);
    knob ("sPitch", "PITCH",  mustard, pc, "Recorrido del barrido de tono (hasta 24 semitonos)", x + kw * 5, y, kw, 84);
    // ENVELOPE
    y = rEnv.getY() + 34; x = rEnv.getX() + 6;
    knob ("attack", "ATTACK", orange, ink, "Tiempo de ataque", x, y, 66, 86);
    knob ("decay", "DECAY", orange, ink, "Tiempo de caída hasta el sustain", x + 66, y, 66, 86);
    knob ("sustain", "SUSTAIN", orange, ink, "Nivel mientras se mantiene la nota", x + 132, y, 66, 86);
    knob ("release", "RELEASE", orange, ink, "Tiempo de extinción al soltar", x + 198, y, 66, 86);
    // FX
    x = rFx.getX() + 8;
    knob ("dist", "DISTORTION", orange, ink, "Distorsión global con antialiasing", x, y, 74, 86);
    knob ("delay", "DELAY", orange, ink, "Delay ping-pong sincronizado al tempo", x + 74, y, 64, 86);
    knob ("reverb", "REVERB", orange, ink, "Cantidad de reverb", x + 206, y, 66, 86);
    knob ("output", "OUTPUT", orange, ink, "Nivel de salida, con techo suave para no saturar", rOut.getX() + 160, y, 52, 86);
    knob ("lowCut", "LOW CUT", petrol, ink, "Quita graves para dejar sitio al bombo. Leads y screeches: unos 150 Hz", rOut.getX() + 4, y, 52, 86);
    knob ("duck", "DUCK", petrol, ink, "Baja el volumen en cada negra, como un sidechain con el bombo. Al 65 % baja unos 9 dB", rOut.getX() + 56, y, 52, 86);
    knob ("duckRel", "LENGTH", petrol, ink, "Cuánto tarda DUCK en volver. Corto: golpe seco. Largo: bombeo", rOut.getX() + 108, y, 52, 86);
    // SAMPLE
    y = rSmp.getY() + 62; x = rSmp.getX() + 408;
    const char* sm[][3] { { "smpVol", "VOLUME", "Nivel del audio importado" }, { "smpA", "ATTACK", "Ataque del audio importado" }, { "smpD", "DECAY", "Caída del audio importado" },
                          { "smpS", "SUSTAIN", "Nivel sostenido del audio importado" }, { "smpR", "RELEASE", "Extinción del audio importado" }, { "smpDrive", "DRIVE", "Saturación del audio importado" },
                          { "smpSweep", "SWEEP", "Recorrido del barrido de tono, en semitonos" }, { "smpTime", "TIME", "Duración del barrido de tono" } };
    for (int i = 0; i < 8; ++i) knob (sm[i][0], sm[i][1], mustard, pc, sm[i][2], x + i * 75, y, 74, 80);

    for (auto* c : std::initializer_list<Component*> { &scopeH, &scopeS, &meter, &wave, &hMode, &sMode, &voices, &smpMode, &smpOn, &rate, &dTime, &buzzRate, &buzzMode, &duckPat, &bend, &mod, &keys }) content.addAndMakeVisible (c);
    scopeH.setBounds (rHoover.getX() + 14, rHoover.getY() + 46, rHoover.getWidth() - 28, 86);
    scopeS.setBounds (rScreech.getX() + 14, rScreech.getY() + 46, rScreech.getWidth() - 28, 86);
    hMode.setBounds (rHoover.getRight() - 172, rHoover.getBottom() - 33, 162, 24);
    sMode.setBounds (rScreech.getRight() - 122, rScreech.getBottom() - 33, 112, 24);
    voices.setBounds (rMotion.getX() + 14, rMotion.getBottom() - 32, 186, 24);
    meter.setBounds (rOut.getRight() - 46, rOut.getY() + 12, 34, rOut.getHeight() - 24);

    auto combo = [&] (ComboBox& c, const char* id, const char* tip, Rectangle<int> b, std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment>& a)
    {
        c.addItemList (dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id))->choices, 1);
        c.setTooltip (u8 (tip)); c.setTitle (proc.apvts.getParameter (id)->getName (64)); c.setBounds (b);
        a = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c);
    };
    combo (rate, "sRate", "Ritmo del movimiento: libre o sincronizado al tempo", { rScreech.getX() + 100, rScreech.getBottom() - 33, 76, 24 }, rateAtt);
    combo (buzzRate, "buzzRate", "Velocidad de BUZZ, al tempo del proyecto", { rMotion.getX() + 14, rMotion.getY() + 204, 88, 24 }, buzzRateAtt);
    combo (buzzMode, "buzzMode", "STEADY: fijo. SWELL: aparece al mantener la nota. BRAKE: frena", { rMotion.getX() + 106, rMotion.getY() + 204, 94, 24 }, buzzModeAtt);
    combo (duckPat, "duckPat", "Golpes de DUCK: cada negra, cada corchea, o doble y triple en semicorcheas", { rOut.getX() + 108, rOut.getY() + 8, 100, 24 }, duckPatAtt);
    combo (dTime, "dTime", "Tiempo del delay", { rFx.getX() + 148, rFx.getY() + 60, 64, 24 }, dTimeAtt);

    // Cabecera
    button (prev, "Preset anterior", { 372, 24, 32, 34 }); button (preset, "Elegir preset", { 408, 24, 264, 34 }); content.addAndMakeVisible (star); star.setBounds (712, 24, 34, 34); star.onClick = [this] { toggleFav (starKey); starName.clear(); refresh(); };
    button (next, "Preset siguiente", { 676, 24, 32, 34 });
    button (undo, "Recupera el sonido anterior a la última generación o cambio de preset", { 788, 24, 76, 34 });
    button (load, "Abrir un preset guardado", { 870, 24, 82, 34 }); button (save, "Guardar el sonido actual como preset", { 958, 24, 82, 34 });
    preset.setColour (TextButton::buttonColourId, glass); preset.setColour (TextButton::textColourOffId, mustard); preset.getProperties().set ("fs", 21.0);
    prev.onClick = [this] { proc.stepPreset (-1); refresh(); }; next.onClick = [this] { proc.stepPreset (1); refresh(); };
    preset.onClick = [this] { showPresetMenu(); }; undo.onClick = [this] { proc.undo(); refresh(); };
    save.onClick = [this] { saveDialog(); }; load.onClick = [this] { loadDialog(); };

    button (chaos, "Inventa un sonido nuevo. Respeta los bloques con LOCK", { rGen.getX(), rGen.getY(), rGen.getWidth(), 72 });
    button (mutate, "Variación cercana del sonido actual. Respeta los bloques con LOCK", { rGen.getX(), rGen.getY() + 82, rGen.getWidth(), 46 });
    chaos.setColour (TextButton::buttonColourId, mustard); chaos.getProperties().set ("fs", 30.0); mutate.getProperties().set ("fs", 21.0);
    chaos.onClick = [this] { proc.chaos(); refresh(); }; mutate.onClick = [this] { proc.mutate(); refresh(); };

    const Rectangle<int> lb[] { { rHoover.getRight() - 60, rHoover.getY() + 11, 50, 24 }, { rScreech.getRight() - 60, rScreech.getY() + 11, 50, 24 },
                                { rMotion.getRight() - 56, rMotion.getY() + 8, 48, 22 }, { rEnv.getRight() - 58, rEnv.getY() + 8, 48, 22 }, { rFx.getRight() - 58, rFx.getY() + 8, 48, 22 } };
    for (int i = 0; i < vr::numLockable; ++i)
    {
        auto& b = locks[(size_t) i]; b.setButtonText ("LOCK"); b.setClickingTogglesState (true);
        button (b, "Protege este bloque de NEW RIOT, MUTATE y RIFFS", lb[i]);
        b.setColour (TextButton::buttonOnColourId, ink); b.setColour (TextButton::textColourOnId, mustard); b.getProperties().set ("fs", 13.0);
        b.onClick = [this, i] { proc.setLocked (i, locks[(size_t) i].getToggleState()); };
    }

    // Audio importado
    smpOn.setBounds (rSmp.getX() + 228, rSmp.getY() + 14, 84, 24);
    wave.setBounds (rSmp.getX() + 14, rSmp.getY() + 48, 380, 86);
    button (smpLoad, "WAV, AIFF, FLAC, OGG o MP3, hasta 60 s. Do central (nota 60) = tono original", { rSmp.getX() + 414, rSmp.getY() + 14, 120, 28 });
    button (smpClear, "Quitar el audio importado", { rSmp.getX() + 540, rSmp.getY() + 14, 70, 28 });
    smpMode.setBounds (rSmp.getRight() - 182, rSmp.getY() + 16, 168, 24);
    smpLoad.onClick = [this] { sampleDialog(); }; smpClear.onClick = [this] { proc.clearSample(); refresh(); };

    smpGroup = { &smpOn, &wave, &smpLoad, &smpClear, &smpMode };
    for (int i = 0; i < 8; ++i) smpGroup.push_back (knobs[knobs.size() - 8 + i]);

    // Riff
    const int rx = rSmp.getX(), ry = rSmp.getY();
    grid.setBounds (rx + 14, ry + 46, 832, 92); grid.setTooltip (u8 ("Arrastra en vertical para cambiar el tono, haz clic para activar o silenciar. ACC acentúa; otro clic lo convierte en GHOST, una nota fantasma muy floja. SLIDE liga con el paso siguiente")); content.addAndMakeVisible (grid);
    riffOn.setBounds (rx + 228, ry + 14, 84, 24); content.addAndMakeVisible (riffOn);
    combo (riffRate, "riffRate", "Valor de cada paso", { rx + 372, ry + 14, 76, 24 }, riffRateAtt); content.addAndMakeVisible (riffRate);
    button (riffMenu, "Riffs de fábrica, con su sonido y velocidad. Los bloques con LOCK no cambian", { rx + 458, ry + 12, 66, 28 });
    button (riffNew, "Inventa un riff nuevo. No cambia el sonido", { rx + 530, ry + 12, 84, 28 }); riffNew.setColour (TextButton::buttonColourId, mustard);
    content.addAndMakeVisible (midiDrag); button (midiDrag, "Arrastra este botón a una pista MIDI de tu DAW. Usa la última tecla tocada como nota base", { rx + 688, ry + 12, 88, 28 });
    button (riffVary, "Variación de la frase que ves, sea de fábrica, tuya o de un MIDI. Conserva el primer paso y el tono", { rx + 620, ry + 12, 62, 28 }); riffVary.setColour (TextButton::buttonColourId, mustard);
    button (midiIn, "Convierte un archivo MIDI en riff, hasta 32 pasos. También puedes soltarlo encima del plugin", { rx + 782, ry + 12, 82, 28 });
    button (partA, "Ver y editar la parte A", { rx + 880, ry + 12, 30, 28 }); button (partB, "Ver y editar la parte B. Si está vacía, nace como variación de A", { rx + 914, ry + 12, 30, 28 });
    button (partAB, "Toca A y después B: el doble de pasos", { rx + 948, ry + 12, 58, 28 });
    for (auto* t : { &partA, &partB, &partAB }) { t->setColour (TextButton::buttonOnColourId, mustard); t->setColour (TextButton::textColourOnId, ink); }
    partA.onClick = [this] { proc.riffPart = 0; refresh(); grid.repaint(); };
    partB.onClick = [this] { if (proc.apvts.getRawParameterValue ("riffAB")->load() < 0.5f) proc.setTwoParts (true); proc.riffPart = 1; refresh(); grid.repaint(); };
    partAB.onClick = [this] { proc.setTwoParts (proc.apvts.getRawParameterValue ("riffAB")->load() < 0.5f); refresh(); grid.repaint(); };
    riffVary.onClick = [this] { proc.varyRiff (proc.riffPart); grid.repaint(); refresh(); };
    midiIn.onClick = [this] { midiDialog(); };
    auto& kl = knob ("riffLen", "LENGTH", mustard, pc, "Número de pasos de cada parte", rx + 852, ry + 48, 54, 84);
    auto& kg = knob ("riffGate", "GATE", mustard, pc, "Duración de cada nota", rx + 906, ry + 48, 54, 84);
    auto& ks = knob ("riffSwing", "SWING", mustard, pc, "Retrasa los pasos pares para que el riff ruede. 33 %: tresillo", rx + 960, ry + 48, 54, 84);
    riffGroup = { &grid, &riffOn, &riffRate, &riffMenu, &riffNew, &midiDrag, &kl, &kg, &ks, &riffVary, &midiIn, &partA, &partB, &partAB };
    riffNew.onClick = [this] { proc.newRiff(); grid.repaint(); refresh(); }; riffMenu.onClick = [this] { showRiffMenu(); };
    midiDrag.onDrag = [this] { const auto f = proc.writeRiffMidi(); if (f.existsAsFile()) DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, &midiDrag, [safe = Component::SafePointer<ui::MidiDrag> (&midiDrag)] { if (safe != nullptr) safe->busy = false; }); };

    button (tabSample, "Capa de audio importado", { rx + 14, ry + 12, 128, 28 }); button (tabRiff, "Secuenciador de riffs", { rx + 146, ry + 12, 66, 28 });
    for (auto* t : { &tabSample, &tabRiff })
    {
        t->setColour (TextButton::buttonColourId, Colour (0xff3a3530)); t->setColour (TextButton::textColourOffId, paper);
        t->setColour (TextButton::buttonOnColourId, paper); t->setColour (TextButton::textColourOnId, ink);
    }
    tabSample.onClick = [this] { showTab (0); }; tabRiff.onClick = [this] { showTab (1); };
    showTab (proc.uiTab);

    // Ruedas y teclado
    for (auto* w : { &bend, &mod }) { w->setSliderStyle (Slider::LinearVertical); w->setTextBoxStyle (Slider::NoTextBox, false, 0, 0); w->setWantsKeyboardFocus (false); }
    bend.setRange (-1, 1); bend.spring = true; bend.setTooltip ("Pitch bend. Clic derecho: elegir recorrido"); bend.setColour (Slider::thumbColourId, orange); bend.setTitle ("Pitch bend");
    mod.setRange (0, 1); mod.setTooltip (u8 ("Modulación: vibrato y más movimiento")); mod.setColour (Slider::thumbColourId, Colour (0xff4fc3c4)); mod.setTitle ("Mod wheel");
    bend.setBounds (20, 660, 34, 74); mod.setBounds (62, 660, 34, 74);
    bend.onValueChange = [this] { midi (proc, MidiMessage::pitchWheel (1, jlimit (0, 16383, 8192 + roundToInt (bend.getValue() * 8191)))); };
    mod.onValueChange = [this] { midi (proc, MidiMessage::controllerEvent (1, 1, roundToInt (mod.getValue() * 127))); };
    bend.onMenu = [this]
    {
        PopupMenu m; m.setLookAndFeel (&look); m.addSectionHeader ("BEND RANGE");
        const int cur = roundToInt (proc.apvts.getRawParameterValue ("bend")->load());
        for (int s : { 1, 2, 5, 7, 12, 24 }) m.addItem (s, String (s) + " st", true, s == cur);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (bend), [safe = Component::SafePointer<VacuumRiotEditor> (this)] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            auto* prm = safe->proc.apvts.getParameter ("bend");
            prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) r)); prm->endChangeGesture();
        });
    };

    keys.setAvailableRange (24, 96); keys.setOctaveForMiddleC (3); keys.setScrollButtonsVisible (false);
    keys.setBounds (106, 660, 934, 92); keys.setKeyWidth (934.0f / 43.0f);
    keys.setColour (MidiKeyboardComponent::whiteNoteColourId, paper); keys.setColour (MidiKeyboardComponent::blackNoteColourId, ink);
    keys.setColour (MidiKeyboardComponent::keyDownOverlayColourId, orange.withAlpha (0.75f)); keys.setColour (MidiKeyboardComponent::mouseOverKeyOverlayColourId, mustard.withAlpha (0.4f));
    keys.setColour (MidiKeyboardComponent::shadowColourId, Colours::transparentBlack);

    refresh();
    setResizable (true, true);
    setResizeLimits (W * 6 / 10, H * 6 / 10, W * 2, H * 2);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setSize (W, H);
    startTimerHz (30);
}
VacuumRiotEditor::~VacuumRiotEditor() { stopTimer(); setLookAndFeel (nullptr); }

ui::Knob& VacuumRiotEditor::knob (const char* id, const char* t, Colour arc, Colour tc, const char* tip, int x, int y, int w, int h)
{
    auto* k = knobs.add (new Knob (proc.apvts, id, t, arc, tc, u8 (tip)));
    k->slider.setPopupDisplayEnabled (true, false, this);
    k->setBounds (x, y, w, h); content.addAndMakeVisible (k);
    return *k;
}
void VacuumRiotEditor::button (TextButton& b, const char* tip, Rectangle<int> r)
{
    b.setColour (TextButton::buttonColourId, paper); b.setColour (TextButton::textColourOffId, ink);
    b.setTooltip (u8 (tip)); b.setBounds (r); content.addAndMakeVisible (b);
}
void VacuumRiotEditor::resized()
{
    content.setBounds (0, 0, W, H);
    content.setTransform (AffineTransform::scale ((float) getWidth() / W, (float) getHeight() / H));
}

void VacuumRiotEditor::paintPanel (Graphics& g)
{
    g.setGradientFill (ColourGradient (body.brighter (0.12f), 0, 0, body.darker (0.06f), 0, H, false)); g.fillAll();
    g.setColour (ink); g.setFont (logo (42)); g.drawText ("Vacuum Riot", 20, 14, 330, 54, Justification::centredLeft);
    g.setFont (label (14)); g.setColour (ink.withAlpha (0.75f));
    g.drawText ("v" VR_VERSION, 228, 24, 110, 16, Justification::centredLeft); g.drawText ("build " VR_BUILD, 228, 40, 110, 16, Justification::centredLeft);

    // Manguera: une los dos motores por detras del mando central
    Path hose; hose.startNewSubPath (330, 216); hose.cubicTo (430, 60, 630, 60, 730, 216);
    g.setColour (ink); g.strokePath (hose, PathStrokeType (30));
    Path rings; const float dash[] { 4, 5 }; PathStrokeType (24).createDashedStroke (rings, hose, dash, 2);
    g.setColour (Colour (0xff5a544c)); g.fillPath (rings);

    auto panel = [&] (Rectangle<int> r, Colour c, const char* t, Colour tc, bool big)
    {
        g.setColour (ink.withAlpha (0.25f)); g.fillRoundedRectangle (r.toFloat().translated (0, 3), 12);
        g.setColour (c); g.fillRoundedRectangle (r.toFloat(), 12);
        g.setColour (tc);
        if (big) { g.setFont (logo (28)); g.drawText (t, r.getX() + 16, r.getY() + 6, 200, 36, Justification::centredLeft); }
        else     { g.setFont (label (19)); g.drawText (t, r.getX() + 14, r.getY() + 8, 200, 24, Justification::centredLeft); }
    };
    panel (rHoover, orange, "Hoover", paper, true);
    panel (rScreech, petrol, "Screech", paper, true);
    panel (rMotion, body.brighter (0.3f), "", ink, false);
    panel (rEnv, body.brighter (0.3f), "ENVELOPE", ink, false);
    panel (rFx, body.brighter (0.3f), "EFFECTS", ink, false);
    panel (rOut, body.brighter (0.3f), "MIX", ink, false);
    panel (rSmp, Colour (0xff3a3530), "", paper, false);

    g.setFont (label (16)); g.setColour (paper);
    g.drawText ("PITCH SWEEP", rHoover.getRight() - 262, rHoover.getBottom() - 33, 84, 24, Justification::centredRight);
    g.drawText ("MOVE RATE", rScreech.getX() + 14, rScreech.getBottom() - 33, 80, 24, Justification::centredRight);
    g.drawText ("SWEEP", rScreech.getRight() - 180, rScreech.getBottom() - 33, 52, 24, Justification::centredRight);
    if (proc.uiTab == 0) g.drawText ("PITCH SWEEP", rSmp.getRight() - 290, rSmp.getY() + 16, 100, 24, Justification::centredRight);
    else                 g.drawText ("RATE", rSmp.getX() + 322, rSmp.getY() + 14, 44, 24, Justification::centredRight);
    g.setColour (ink); g.setFont (label (13));
    g.drawText ("BEND", 14, 736, 46, 16, Justification::centred); g.drawText ("MOD", 56, 736, 46, 16, Justification::centred);
}

//==============================================================================
void VacuumRiotEditor::refresh()
{
    preset.setButtonText (proc.getPresetName());
    if (const auto now = proc.getPresetName() + "|" + String (proc.getPresetIndex()); now != starName)
    {
        starName = now; starKey = currentFavKey();
        star.setEnabled (starKey.isNotEmpty()); star.setToggleState (starKey.isNotEmpty() && favs.has (starKey), dontSendNotification);
        star.setTooltip (starKey.isNotEmpty() ? u8 ("Marcar este preset como favorito") : u8 ("Guarda el sonido con SAVE para poder marcarlo como favorito"));
    }
    undo.setEnabled (proc.canUndo());
    for (int i = 0; i < vr::numLockable; ++i) locks[(size_t) i].setToggleState (proc.isLocked (i), dontSendNotification);
    const auto s = proc.getSampleInfo();
    if (s != lastSample || wave.text.isEmpty())
    {
        lastSample = s; wave.error = false;
        wave.data = proc.getSampleOverview (120);
        wave.text = s.isEmpty() ? String ("Drop audio here (max 60 s, C3 = original pitch)") : s;
        wave.repaint();
    }
    smpClear.setEnabled (s.isNotEmpty());
    const bool both = proc.apvts.getRawParameterValue ("riffAB")->load() > 0.5f;
    if (! both) proc.riffPart = 0;
    partA.setToggleState (proc.riffPart == 0, dontSendNotification); partB.setToggleState (proc.riffPart == 1, dontSendNotification); partAB.setToggleState (both, dontSendNotification);
}
void VacuumRiotEditor::timerCallback()
{
    scopeH.repaint(); scopeS.repaint();
    if (grid.noteTicks > 0) --grid.noteTicks;
    if (proc.uiTab == 1) grid.repaint();
    const float dec = 0.86f;
    meter.l = jmax (meter.l * dec, proc.meterL.exchange (0)); meter.r = jmax (meter.r * dec, proc.meterR.exchange (0)); meter.repaint();
    if (! bend.isMouseButtonDown()) bend.setValue (proc.bendUi, dontSendNotification);
    if (! mod.isMouseButtonDown()) mod.setValue (proc.modUi, dontSendNotification);
    if (messageTicks > 0 && --messageTicks == 0) wave.text.clear();
    if (messageTicks == 0) refresh();
}
void VacuumRiotEditor::showTab (int t)
{
    proc.uiTab = t;
    for (auto* c : smpGroup) c->setVisible (t == 0);
    for (auto* c : riffGroup) c->setVisible (t == 1);
    tabSample.setToggleState (t == 0, dontSendNotification); tabRiff.setToggleState (t == 1, dontSendNotification);
    content.repaint();
}
/** Una columna por estilo, aunque los nuevos se anadan al final de la lista (los proyectos guardan el indice). */
template <typename List, typename AddItem>
static void byCategory (PopupMenu& m, const List& list, AddItem&& add)
{
    StringArray cats; for (auto& x : list) cats.addIfNotAlreadyThere (x.cat);
    for (auto& c : cats)
    {
        if (c != cats[0]) m.addColumnBreak();
        m.addSectionHeader (c);
        for (int i = 0; i < (int) list.size(); ++i) if (c == list[(size_t) i].cat) add (i);
    }
}
String VacuumRiotEditor::currentFavKey() const
{
    const int i = proc.getPresetIndex();
    if (isPositiveAndBelow (i, (int) vr::factoryPresets().size())) return Favourites::preset (String::fromUTF8 (vr::factoryPresets()[(size_t) i].name));
    const auto name = proc.getPresetName();
    if (name.isEmpty() || name != File::createLegalFileName (name)) return {};
    const auto f = VacuumRiotProcessor::presetFolder().getChildFile (name + ".vriot");
    return f.existsAsFile() ? Favourites::userFile (f) : String();
}
/** Devuelve si queda marcado. */
bool VacuumRiotEditor::toggleFav (const String& key)
{
    if (! favs.toggle (key)) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Vacuum Riot", "No se pudieron guardar los favoritos.");
    starName.clear();
    return favs.has (key);
}
void VacuumRiotEditor::addFavRow (PopupMenu& m, int id, const String& text, const String& hint, bool ticked, const String& key)
{
    m.addCustomItem (id, std::make_unique<ui::FavRow> (text, hint, ticked, favs.has (key), [safe = Component::SafePointer<VacuumRiotEditor> (this), key] { return safe != nullptr && safe->toggleFav (key); }), nullptr, text);
}
void VacuumRiotEditor::showRiffMenu()
{
    PopupMenu m; m.setLookAndFeel (&look);
    const auto& riffs = vr::factoryRiffs();
    favs.reload();
    userRiffs = VacuumRiotProcessor::riffFolder().findChildFiles (File::findFiles, false, "*.vriff"); userRiffs.sort();
    const int nUser = jmin (200, userRiffs.size());
    auto factory = [&] (int i) { const auto& f = riffs[(size_t) i]; addFavRow (m, i + 1, f.name, String (f.bpm) + " bpm  " + MidiMessage::getMidiNoteName (f.root, true, true, 3), false, Favourites::riff (f.name)); };
    auto user = [&] (int k) { addFavRow (m, 2000 + k, userRiffs[k].getFileNameWithoutExtension(), VacuumRiotProcessor::riffHint (userRiffs[k]), false, Favourites::userFile (userRiffs[k])); };
    m.addSectionHeader ("FAVORITES");
    const int before = m.getNumItems();
    for (int i = 0; i < (int) riffs.size(); ++i) if (favs.has (Favourites::riff (riffs[(size_t) i].name))) factory (i);
    for (int k = 0; k < nUser; ++k) if (favs.has (Favourites::userFile (userRiffs[k]))) user (k);
    if (m.getNumItems() == before) m.addItem (-1, "Click a star", false);
    m.addColumnBreak();
    byCategory (m, riffs, factory);
    m.addColumnBreak(); m.addSectionHeader ("USER");
    for (int k = 0; k < nUser; ++k) user (k);
    m.addItem (1001, "+ Save this riff...");
    if (! userRiffs.isEmpty()) m.addItem (1002, "Open riff folder");
    m.addColumnBreak(); m.addSectionHeader ("OPTIONS");
    m.addItem (1000, "Load sound + rate", true, proc.riffSound);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (riffMenu), [safe = Component::SafePointer<VacuumRiotEditor> (this)] (int res)
    {
        if (safe != nullptr && res == 1000) { safe->proc.riffSound = ! safe->proc.riffSound; safe->proc.markDirty(); safe->showRiffMenu(); }
        else if (safe != nullptr && res == 1001) safe->saveRiffDialog();
        else if (safe != nullptr && res == 1002) VacuumRiotProcessor::riffFolder().startAsProcess();
        else if (safe != nullptr && res >= 2000)
        {
            if (! safe->proc.loadRiffFile (safe->userRiffs[res - 2000])) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Vacuum Riot", "No se pudo abrir ese riff.");
            safe->grid.repaint(); safe->refresh();
        }
        else if (safe != nullptr && res > 0) { safe->proc.loadRiff (res - 1); safe->grid.repaint(); safe->refresh(); }
    });
}
void VacuumRiotEditor::showPresetMenu()
{
    PopupMenu m; const auto& all = vr::factoryPresets(); const int cur = proc.getPresetIndex();
    favs.reload(); starName.clear();
    userFiles = VacuumRiotProcessor::presetFolder().findChildFiles (File::findFiles, false, "*.vriot"); userFiles.sort();
    const int nUser = jmin (200, userFiles.size());
    auto factory = [&] (int i) { const auto name = String::fromUTF8 (all[(size_t) i].name); addFavRow (m, i + 1, name, {}, i == cur, Favourites::preset (name)); };
    auto user = [&] (int k) { const auto name = userFiles[k].getFileNameWithoutExtension(); addFavRow (m, 1000 + k, name, {}, cur < 0 && name == proc.getPresetName(), Favourites::userFile (userFiles[k])); };
    m.addSectionHeader ("FAVORITES");
    const int before = m.getNumItems();
    for (int i = 0; i < (int) all.size(); ++i) if (favs.has (Favourites::preset (String::fromUTF8 (all[(size_t) i].name)))) factory (i);
    for (int k = 0; k < nUser; ++k) if (favs.has (Favourites::userFile (userFiles[k]))) user (k);
    if (m.getNumItems() == before) m.addItem (-1, "Click a star", false);
    m.addColumnBreak();
    byCategory (m, all, factory);
    if (nUser > 0) { m.addColumnBreak(); m.addSectionHeader ("USER"); for (int k = 0; k < nUser; ++k) user (k); }
    m.setLookAndFeel (&look);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (preset), [safe = Component::SafePointer<VacuumRiotEditor> (this)] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r < 1000) safe->proc.loadFactory (r - 1);
        else if (! safe->proc.loadPreset (safe->userFiles[r - 1000])) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Vacuum Riot", "No se pudo abrir ese preset.");
        safe->refresh();
    });
}
static File presetDir() { auto d = VacuumRiotProcessor::presetFolder(); d.createDirectory(); return d; }
void VacuumRiotEditor::saveDialog()
{
    chooser = std::make_unique<FileChooser> ("Guardar preset", presetDir().getChildFile (File::createLegalFileName (proc.getPresetName().removeCharacters ("*#").trim()) + ".vriot"), "*.vriot");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& c)
    {
        const auto f = c.getResult(); if (f == File()) return;
        if (! proc.savePreset (f.withFileExtension ("vriot"))) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Vacuum Riot", "No se pudo guardar el preset en esa carpeta.");
        refresh();
    });
}
void VacuumRiotEditor::loadDialog()
{
    chooser = std::make_unique<FileChooser> ("Abrir preset", presetDir(), "*.vriot");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c)
    {
        const auto f = c.getResult(); if (f == File()) return;
        if (! proc.loadPreset (f)) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Vacuum Riot", u8 ("Ese archivo no es un preset de Vacuum Riot."));
        refresh();
    });
}
void VacuumRiotEditor::saveRiffDialog()
{
    const auto dir = VacuumRiotProcessor::riffFolder(); dir.createDirectory();
    int n = 1; while (dir.getChildFile ("Riff " + String (n) + ".vriff").exists()) ++n;
    chooser = std::make_unique<FileChooser> ("Guardar riff", dir.getChildFile ("Riff " + String (n) + ".vriff"), "*.vriff");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& c)
    {
        const auto f = c.getResult(); if (f == File()) return;
        if (! proc.saveRiff (f.withFileExtension ("vriff"))) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Vacuum Riot", "No se pudo guardar el riff en esa carpeta.");
    });
}
void VacuumRiotEditor::midiDialog()
{
    chooser = std::make_unique<FileChooser> ("Importar MIDI", File::getSpecialLocation (File::userDocumentsDirectory), "*.mid;*.midi");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c) { if (c.getResult() != File()) loadMidiFile (c.getResult()); });
}
void VacuumRiotEditor::loadMidiFile (const File& f)
{
    const auto err = proc.importMidi (f);
    if (err.isNotEmpty()) { AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Vacuum Riot", err); return; }
    showTab (1); grid.note = proc.riffNote; grid.noteTicks = 180; refresh(); grid.repaint();
}
static bool isMidi (const String& path) { return File (path).hasFileExtension ("mid;midi"); }
void VacuumRiotEditor::sampleDialog()
{
    chooser = std::make_unique<FileChooser> ("Importar audio", File::getSpecialLocation (File::userMusicDirectory), proc.formats.getWildcardForAllFormats());
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c) { if (c.getResult() != File()) loadSampleFile (c.getResult()); });
}
void VacuumRiotEditor::loadSampleFile (const File& f)
{
    const auto err = proc.loadSample (f);
    wave.over = false;
    if (err.isEmpty()) { messageTicks = 0; wave.text.clear(); refresh(); return; }
    wave.text = err; wave.error = true; wave.data.clear(); messageTicks = 120; wave.repaint();
}
bool VacuumRiotEditor::isInterestedInFileDrag (const StringArray& f) { return f.size() == 1 && ! midiDrag.busy && (isMidi (f[0]) || proc.formats.findFormatForFileExtension (File (f[0]).getFileExtension()) != nullptr); }
void VacuumRiotEditor::filesDropped (const StringArray& f, int, int) { wave.over = false; if (isMidi (f[0])) loadMidiFile (File (f[0])); else loadSampleFile (File (f[0])); }
