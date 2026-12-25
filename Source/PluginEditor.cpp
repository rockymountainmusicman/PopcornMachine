#include "PluginEditor.h"
#include "Fonts.h"
#include "Emblem.h"

namespace popcorn
{
namespace
{
    using P = juce::Point<float>;
    const juce::Colour ink (0xff211a17), red (0xffa92c22), redDark (0xff7d1e19), cream (0xfff5ead0), paper (0xffe6d8b6), gold (0xffe8ac3a), butter (0xfff8dc8c), caramel (0xffc77a2c), night (0xff1f3a40), teal (0xff2f6a6a);
    constexpr float sweep = 2.35f;
    P turned (P c, float angle, float r) { return { c.x + std::sin (angle) * r, c.y - std::cos (angle) * r }; }

    void cutLine (juce::Graphics& g, P a, P b, float w)      // a hand-cut line, pointed at the ends
    {
        const auto d = b - a; const float len = std::max (0.01f, d.getDistanceFromOrigin());
        const P n (-d.y / len * w * 0.5f, d.x / len * w * 0.5f), mid = a + d * 0.5f;
        juce::Path p; p.startNewSubPath (a); p.quadraticTo (mid + n * 2.0f, b); p.quadraticTo (mid - n * 2.0f, a); p.closeSubPath(); g.fillPath (p);
    }
    void grain (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, int seed, int count)
    {
        juce::Random q (seed); g.setColour (c);
        for (int i = 0; i < count; ++i) { const float w = 20 + q.nextFloat() * 70, x = r.getX() + q.nextFloat() * std::max (1.0f, r.getWidth() - w), y = r.getY() + 3 + q.nextFloat() * (r.getHeight() - 6); cutLine (g, { x, y }, { x + w, y }, 1.4f); }
    }
    void sign (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, int seed)
    {
        g.setColour (ink); g.fillRoundedRectangle (r.translated (2, 4), 9); g.setColour (fill); g.fillRoundedRectangle (r, 9);
        grain (g, r, ink.withAlpha (0.12f), seed, (int) (r.getWidth() * r.getHeight() / 1700)); g.setColour (ink); g.drawRoundedRectangle (r, 9, 2.6f);
        g.setColour (cream.withAlpha (0.45f)); g.drawRoundedRectangle (r.reduced (5), 6, 1.1f);
    }
    void drawCorn (juce::Graphics& g, P at, float s, float turn, bool sweet)
    {
        static constexpr float lobes[6][3] { { -0.50f, -0.18f, 0.34f }, { -0.05f, -0.42f, 0.50f }, { 0.52f, -0.02f, 0.44f }, { 0.12f, 0.36f, 0.30f }, { -0.42f, 0.34f, 0.24f }, { 0.44f, 0.42f, 0.18f } };
        const float c = std::cos (turn), n = std::sin (turn); auto spot = [&] (const float* l, float grow) { const float x = (l[0] * c - l[1] * n) * s + at.x, y = (l[0] * n + l[1] * c) * s + at.y, r = l[2] * s + grow; g.fillEllipse (x - r, y - r, 2 * r, 2 * r); };
        g.setColour (ink); for (auto& l : lobes) spot (l, 1.3f);
        g.setColour (sweet ? caramel : cream); for (auto& l : lobes) spot (l, 0);
g.setColour (sweet ? ink.withAlpha (0.65f) : caramel);                                // two creases where the lobes meet
        auto at2 = [&] (float x, float y) { return P ((x * c - y * n) * s + at.x, (x * n + y * c) * s + at.y); }; cutLine (g, at2 (-0.38f, 0.02f), at2 (0.16f, 0.12f), s * 0.20f); cutLine (g, at2 (0.16f, 0.12f), at2 (0.30f, -0.34f), s * 0.16f);
    }
}

Fonts::Fonts()
{
    using namespace fontdata;
    title = juce::Typeface::createSystemTypefaceFor (abril, sizeof abril);
    caps  = juce::Typeface::createSystemTypefaceFor (spectral, sizeof spectral);
    label = juce::Typeface::createSystemTypefaceFor (barlow, sizeof barlow);
}

Look::Look (const Fonts& f) : fonts (f)
{
    setDefaultSansSerifTypeface (f.label);
    using C = juce::ComboBox; using B = juce::TextButton; using M = juce::PopupMenu; using T = juce::TooltipWindow; using A = juce::AlertWindow; using E = juce::TextEditor;
    setColour (C::backgroundColourId, cream); setColour (C::textColourId, ink); setColour (C::outlineColourId, ink); setColour (C::arrowColourId, ink);
    setColour (B::buttonColourId, cream); setColour (B::textColourOffId, ink); setColour (B::textColourOnId, ink);
    setColour (M::backgroundColourId, cream); setColour (M::textColourId, ink); setColour (M::headerTextColourId, ink.withAlpha (0.65f));
    setColour (M::highlightedBackgroundColourId, redDark); setColour (M::highlightedTextColourId, cream);
    setColour (T::backgroundColourId, ink); setColour (T::textColourId, cream); setColour (T::outlineColourId, ink);
    setColour (A::backgroundColourId, cream); setColour (A::textColourId, ink); setColour (A::outlineColourId, ink);
    setColour (E::backgroundColourId, juce::Colours::white); setColour (E::textColourId, ink); setColour (E::outlineColourId, ink);
    setColour (juce::CaretComponent::caretColourId, ink);
}

// ---------------------------------------------------------------- knobs: the caps of a soda fountain, scalloped, with a butter pointer
Knob::Knob (const juce::String& name, const juce::String& help, float diameter, const Fonts& f) : d (diameter), fonts (f)
{
    setSliderStyle (RotaryHorizontalVerticalDrag); setTextBoxStyle (NoTextBox, false, 0, 0); setMouseDragSensitivity (220);
    setName (name); setTitle (name); setTooltip (help); setWantsKeyboardFocus (true);
}
void Knob::placeAt (float cx, float cy) { const float w = std::max (d + 28.0f, 78.0f); setBounds (juce::Rectangle<float> (cx - w * 0.5f, cy - d * 0.5f - 9.0f, w, d + 50.0f).toNearestInt()); }
bool Knob::hitTest (int x, int y) { return centre().getDistanceFrom ({ (float) x, (float) y }) <= d * 0.5f + 6.0f; }
void Knob::paint (juce::Graphics& g)
{
    const auto c = centre(); const float r = d * 0.5f, angle = ((float) valueToProportionOfLength (getValue()) * 2 - 1) * sweep;
    for (int i = 0; i <= 10; ++i) { const float a = ((float) i / 5 - 1) * sweep; g.setColour (a <= angle + 0.01f ? gold : cream.withAlpha (0.55f)); g.drawLine ({ turned (c, a, r + 3.0f), turned (c, a, r + 8.0f) }, i % 5 == 0 ? 2.4f : 1.6f); }
    juce::Path cap; for (int i = 0; i <= 120; ++i) { const float a = (float) i / 120 * juce::MathConstants<float>::twoPi, q = r * (0.955f + 0.045f * std::cos (14 * (a - angle))); if (i == 0) cap.startNewSubPath (turned (c, a, q)); else cap.lineTo (turned (c, a, q)); } cap.closeSubPath();
    g.setColour (ink); g.fillPath (cap, juce::AffineTransform::translation (1.5f, 3.0f)); g.setColour (cream); g.fillPath (cap); g.setColour (ink); g.strokePath (cap, juce::PathStrokeType (2.2f));
    { juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (cap); for (int i = 0; i < 7; ++i) { const float y = c.y + r * (0.16f + 0.12f * (float) i); cutLine (g, { c.x + r * 0.95f, y }, { c.x + r * (0.55f - 0.17f * (float) i), y }, 1.7f); } }
    const float in = r * 0.62f; g.setColour (paper); g.fillEllipse (c.x - in, c.y - in, 2 * in, 2 * in); g.setColour (ink); g.drawEllipse (c.x - in, c.y - in, 2 * in, 2 * in, 1.6f);
    juce::Path p; p.startNewSubPath (turned (c, angle, r * 0.18f)); p.lineTo (turned (c, angle, r * 0.88f));
    g.setColour (ink); g.strokePath (p, juce::PathStrokeType (r * 0.26f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (gold); g.strokePath (p, juce::PathStrokeType (r * 0.13f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    auto words = getLocalBounds().toFloat().withTop (c.y + r + 5);
    g.setColour (cream); g.setFont (Fonts::of (fonts.title, 15.0f)); g.drawText (getName(), words.removeFromTop (17), juce::Justification::centred, false);
    g.setColour (over || hasKeyboardFocus (false) ? butter : cream.withAlpha (0.88f)); g.setFont (Fonts::of (fonts.label, 15.0f)); g.drawText (getTextFromValue (getValue()), words.removeFromTop (15), juce::Justification::centred, false);
}

// ---------------------------------------------------------------- the machine
Machine::Machine()
{
    setTooltip ("Every kernel is a grain of sound being thrown: cream from the first keyboard, caramel from the second. Turn up Toss and play");
    for (int i = 0; i < 95; ++i) { const float x = random.nextFloat(); heap.push_back ({ x, random.nextFloat(), 0, 0, random.nextFloat() * 6, 0, 8.0f + random.nextFloat() * 4, random.nextFloat() < 0.2f }); }
    std::sort (heap.begin(), heap.end(), [] (const Corn& a, const Corn& b) { return a.y < b.y; });
}
float Machine::floorAt (float x) const { const float w = (float) getWidth(), q = (x / w - 0.5f) * 2; return (float) getHeight() - 26 - 40 * (1 - q * q); }
void Machine::add (const Pop& p)
{
    if (flying.size() > 90) return;
    const float w = (float) getWidth(), side = (float) p.pan / 100.0f;
    flying.push_back ({ w * 0.5f + side * 36, 104, side * 210 + (random.nextFloat() - 0.5f) * 90, -90 - (float) p.strength * 0.55f - random.nextFloat() * 60, random.nextFloat() * 6, (random.nextFloat() - 0.5f) * 14, 15.0f - 8.0f * (float) (p.key - 21) / 91.0f, p.which == 1 });
    glow = 1;
}
void Machine::move (float dt)
{
    glow *= std::exp (-dt * 3);
    const float w = (float) getWidth();
    for (auto& c : flying) { c.vy += 620 * dt; c.x += c.vx * dt; c.y += c.vy * dt; c.turn += c.spin * dt; if (c.x < 20 || c.x > w - 20) { c.vx *= -0.6f; c.x = juce::jlimit (20.0f, w - 20, c.x); } if (c.y < 22) { c.y = 22; c.vy = std::abs (c.vy) * 0.3f; } }
    flying.erase (std::remove_if (flying.begin(), flying.end(), [this] (const Corn& c) { return c.vy > 0 && c.y > floorAt (c.x); }), flying.end());
    if (! flying.empty() || glow > 0.01f || ! quiet) repaint();
    quiet = flying.empty() && glow <= 0.01f;
}
void Machine::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2); const float w = r.getWidth(), cx = r.getCentreX();
    g.setColour (ink); g.fillRoundedRectangle (r, 6); const auto glass = r.reduced (9, 9);
    g.setGradientFill ({ juce::Colour (0xffffe7a6), cx, 40, juce::Colour (0xffd68f35), cx + w * 0.62f, r.getBottom(), true }); g.fillRect (glass);
    {   // the lamp's rays
        juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (glass.toNearestInt()); g.setColour (cream.withAlpha (0.20f + 0.18f * glow));
        for (int i = 0; i < 18; ++i) { const float a = (float) i / 18 * juce::MathConstants<float>::twoPi; juce::Path ray; ray.addTriangle ({ cx, 92 }, turned ({ cx, 92 }, a - 0.085f, 420), turned ({ cx, 92 }, a + 0.085f, 420)); g.fillPath (ray); }
        for (const auto& c : heap) { const float x = 14 + c.x * (w - 24), q = (x / w - 0.5f) * 2, top = (float) getHeight() - 24 - 40 * (1 - q * q); drawCorn (g, { x, top + c.y * ((float) getHeight() - 8 - top) }, c.size, c.turn, c.caramel); }
        // the kettle on its rod
        g.setColour (ink); g.fillRect (cx - 3, 0.0f, 6.0f, 88.0f); g.fillRect (cx - 62, 20.0f, 124.0f, 5.0f);
        juce::Path pot; pot.startNewSubPath (cx - 52, 98); pot.lineTo (cx + 52, 98); pot.quadraticTo (cx + 48, 146, cx + 24, 148); pot.lineTo (cx - 24, 148); pot.quadraticTo (cx - 48, 146, cx - 52, 98); pot.closeSubPath();
        for (const auto& c : flying) if (c.vy < 0 && c.y > 80) drawCorn (g, { c.x, c.y }, c.size, c.turn, c.caramel);
        g.setColour (juce::Colour (0xffb96a34)); g.fillPath (pot); { juce::Graphics::ScopedSaveState s2 (g); g.reduceClipRegion (pot); g.setColour (ink); for (int i = 0; i < 9; ++i) cutLine (g, { cx + 60, 106.0f + (float) i * 5 }, { cx + 26 - (float) i * 5, 106.0f + (float) i * 5 }, 2.0f); g.setColour (butter); cutLine (g, { cx - 40, 104 }, { cx - 30, 138 }, 4.0f); }
        g.setColour (ink); g.strokePath (pot, juce::PathStrokeType (3)); g.fillRoundedRectangle (cx - 58, 92, 116, 9, 4); g.setColour (gold); g.fillRoundedRectangle (cx - 55, 94, 110, 4.5f, 2);
        juce::Path flame; flame.startNewSubPath (cx - 16, 168); flame.quadraticTo (cx - 14, 158, cx, 151 - 4 * glow); flame.quadraticTo (cx + 14, 158, cx + 16, 168); flame.closeSubPath(); g.setColour (red); g.fillPath (flame); g.setColour (gold); g.fillEllipse (cx - 6, 159, 12, 9);
        for (const auto& c : flying) if (! (c.vy < 0 && c.y > 80)) drawCorn (g, { c.x, c.y }, c.size, c.turn, c.caramel);
        g.setColour (juce::Colours::white.withAlpha (0.16f)); juce::Path shine; shine.addQuadrilateral (38, 0, 74, 0, 24, 300, -12, 300); g.fillPath (shine); juce::Path thin; thin.addQuadrilateral (86, 0, 94, 0, 44, 300, 36, 300); g.fillPath (thin);
    }
    g.setColour (gold); g.drawRect (glass.expanded (3), 2.0f);
}

// ---------------------------------------------------------------- transpose
Transpose::Transpose (juce::RangedAudioParameter& p, const Fonts& f) : fonts (f), attachment (p, [this] (float v) { value = juce::roundToInt (v); repaint(); })
{
    setTitle ("Transpose"); down.setTitle ("Transpose down"); up.setTitle ("Transpose up"); down.onClick = [this] { step (-1); }; up.onClick = [this] { step (1); };
    const char* help = "Moves what you play up or down, a half step at a time, up to an octave. The song plays as written. Double-click the number for 0"; setTooltip (help); down.setTooltip (help); up.setTooltip (help);
    addAndMakeVisible (down); addAndMakeVisible (up); attachment.sendInitialUpdate();
}
void Transpose::resized() { down.setBounds (0, 0, 27, getHeight()); up.setBounds (getWidth() - 27, 0, 27, getHeight()); }
void Transpose::paint (juce::Graphics& g)
{
    const auto r = number().toFloat().reduced (1, 1); g.setColour (value == 0 ? cream : gold); g.fillRoundedRectangle (r, 3); g.setColour (ink); g.drawRoundedRectangle (r, 3, 1.6f);
    g.setFont (Fonts::of (fonts.label, 17)); g.drawText ((value > 0 ? "+" : "") + juce::String (value), r, juce::Justification::centred, false);
}

// ---------------------------------------------------------------- the keys
Keys::Keys (juce::MidiKeyboardState& s) : juce::MidiKeyboardComponent (s, horizontalKeyboard)
{
    setAvailableRange (28, 88); setScrollButtonsVisible (false); setLowestVisibleKey (28); setBlackNoteLengthProportion (0.62f); setKeyPressBaseOctave (4);
    setColour (whiteNoteColourId, cream); setColour (keySeparatorLineColourId, ink); setTitle ("Keyboard");
}
void Keys::drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> r, bool down, bool over, juce::Colour, juce::Colour)
{
    g.setColour (down ? gold : over ? butter : cream); g.fillRect (r); g.setColour (ink); g.fillRect (r.getX(), r.getY(), 1.6f, r.getHeight()); if (note == 88) g.fillRect (r.getRight() - 1.6f, r.getY(), 1.6f, r.getHeight());
    g.setColour (ink.withAlpha (0.18f)); cutLine (g, { r.getX() + 5, r.getBottom() - 5 }, { r.getRight() - 4, r.getBottom() - 5 }, 2.4f);
    if (note % 12 == 0) { g.setColour (ink.withAlpha (0.7f)); g.setFont (juce::Font (juce::FontOptions (getLookAndFeel().getTypefaceForFont (juce::Font (juce::FontOptions (13.0f)))).withHeight (14))); g.drawText ("C" + juce::String (note / 12 - 1), r.withTop (r.getBottom() - 24), juce::Justification::centredTop, false); }
}
void Keys::drawBlackNote (int, juce::Graphics& g, juce::Rectangle<float> r, bool down, bool over, juce::Colour)
{
    g.setColour (ink); g.fillRoundedRectangle (r, 2.5f); g.setColour (down ? gold : juce::Colour (0xff4a3b33).brighter (over ? 0.3f : 0)); g.fillRoundedRectangle (r.reduced (3).withTrimmedBottom (5), 2);
}
}

// ---------------------------------------------------------------- the window
using namespace popcorn;

PopcornEditor::PopcornEditor (PopcornProcessor& p) : AudioProcessorEditor (&p), processor (p), keys (p.keys)
{
    setLookAndFeel (&look); emblem = juce::Drawable::parseSVGPath (emblemPath);
    addAndMakeVisible (content);
    back.owner = this; back.setInterceptsMouseClicks (false, false); back.setBufferedToImage (true); content.addAndMakeVisible (back);
    juce::StringArray factory; for (int i = 0; i < processor.getNumPresets(); ++i) factory.add (processor.getPresetName (i));
    presets = std::make_unique<ufx::PresetBar> (processor, "The Popcorn Machine", factory, [this] (int i) { processor.applyPreset (i); }); content.addAndMakeVisible (*presets);
    content.addAndMakeVisible (machine); content.addAndMakeVisible (keys); content.addAndMakeVisible (transpose);
    keys.setTooltip ("Play with the mouse: lower on a key is harder. Or use a MIDI keyboard");

    auto& st = processor.apvts;
    for (int s = 0; s < 2; ++s)
    {
        auto& b = boards[s]; juce::String family; int n = 0;
        for (const auto& k : keyboards()) { if (family != k.era) { family = k.era; b.addSectionHeading (family); } b.addItem (k.name, ++n); }
        b.setTitle (s == 0 ? "First keyboard" : "Second keyboard");
        b.setTooltip (s == 0 ? "The first keyboard. Choosing one also sets Drive, Release and Motion the way it is usually heard" : "The second keyboard. Turn up Blend to hear it");
        b.onChange = [this, s] { if (const int i = boards[s].getSelectedId() - 1; i >= 0 && i != (int) get (s == 0 ? "first" : "second")) processor.chooseKeyboard (s, i); };
        content.addAndMakeVisible (b);
    }
    auto list = [&] (juce::ComboBox& b, const char* id, const char* title, const char* help)
    {
        b.addItemList (dynamic_cast<juce::AudioParameterChoice*> (st.getParameter (id))->choices, 1); b.setTitle (title); b.setTooltip (help); content.addAndMakeVisible (b);
        boxAttachments.push_back (std::make_unique<CA> (st, id, b));
    };
    list (pattern, "pattern", "Pattern", "How the kernels fly. Popcorn: anywhere. Escalator: up. Slide: down. Bouncing Ball: faster and faster. Ferris Wheel: round the room");
    list (harmony, "harmony", "Notes", "Which notes the kernels land on, counted from the key you press. Keys You Hold passes your whole chord around");
    list (timing, "timing", "Timing", "Free lets the kernels pop on their own. The others lock them to the song's tempo");
    list (motion, "motion", "Motion", "The Whirly Bird's mono tremolo, the Rhodeo's stereo tremolo that pans from side to side, or a chorus");

    player.setTooltip ("The player piano plays the song on whatever you have set up. Turn the knobs while it plays. It comes with Beethoven's Moonlight Sonata");
    midiFile.setTooltip ("The song's paper roll: open a MIDI file, change its notes and save it. You can also drop a MIDI file on the window");
    midiFile.onClick = [this] { showSong (! roll.isVisible()); }; content.addAndMakeVisible (midiFile);
    space.onPress = [this] { return roll.spaceBar(); }; roll.onClose = [this] { showSong (false); }; roll.onHeight = [this] { showSong (true, ! rollTall); }; content.addChildComponent (roll);
    player.setClickingTogglesState (false); player.onClick = [this] { processor.playRoll (! processor.isRollPlaying()); step (0); }; content.addAndMakeVisible (player);

    auto percent = [] (double v) { return juce::String (juce::roundToInt (v)) + "%"; };
    auto time = [] (double v) { return v >= 1000 ? juce::String (v / 1000, 1) + " s" : juce::String (juce::roundToInt (v)) + " ms"; };
    auto knob = [&] (const char* id, const char* name, const char* help, float d, std::function<juce::String (double)> text)
    {
        auto* k = knobs.add (new Knob (name, help, d, fonts)); content.addAndMakeVisible (k); attachments.push_back (std::make_unique<SA> (st, id, *k));
        k->textFromValueFunction = std::move (text); k->updateText(); k->setDoubleClickReturnValue (true, st.getParameter (id)->convertFrom0to1 (st.getParameter (id)->getDefaultValue()));
    };
    knob ("toss", "Toss", "At 0 you play the instrument itself. Turn it up and the sound breaks into kernels that are thrown about", 66, percent);
    knob ("kernels", "Kernels", "How many kernels pop each second when Timing is Free, and how fast the Bouncing Ball goes", 46, [] (double v) { return juce::String (v, v < 10 ? 1 : 0) + " a sec"; });
    knob ("size", "Size", "How long each kernel lasts: short ones tick, long ones melt together", 46, time);
    knob ("scatter", "Scatter", "How untidy it gets: timing, length, and which moment of the note each kernel comes from", 46, percent);
    knob ("wander", "Wander", "How far each kernel may drift out of tune", 46, [] (double v) { return juce::String (juce::roundToInt (v)) + " cents"; });
    knob ("spread", "Spread", "How far left and right the kernels are thrown", 46, percent);
    knob ("snap", "Snap", "Soft kernels swell and fade. Snappy ones start with a knock", 46, percent);
    knob ("linger", "Linger", "How long kernels keep popping after you let go", 46, [] (double v) { return juce::String (v, v < 1 ? 2 : 1) + " s"; });
    knob ("blend", "Blend", "From the first keyboard to the second", 46, percent);
    knob ("attack", "Attack", "How slowly a note comes in", 46, time);
    knob ("release", "Release", "How slowly a note goes after you let go", 46, time);
    knob ("bright", "Bright", "Darker to the left, brighter to the right", 46, [] (double v) { return (v > 0.04 ? "+" : "") + juce::String (std::abs (v) < 0.05 ? 0.0 : v, 1) + " dB"; });
    knob ("drive", "Drive", "The amplifier: from clean to growling", 46, percent);
    knob ("speed", "Speed", "How fast the motion goes", 46, [] (double v) { return juce::String (v, v < 1 ? 2 : 1) + " Hz"; });
    knob ("depth", "Depth", "How strong the motion is. The mod wheel adds more", 46, percent);
    knob ("room", "Room", "The picture house around it", 46, percent);
    knob ("level", "Level", "How loud it all is", 46, [] (double v) { return (v > 0.04 ? "+" : "") + juce::String (std::abs (v) < 0.05 ? 0.0 : v, 1) + " dB"; });

    setResizable (true, true); setResizeLimits (baseW * 6 / 10, baseH * 6 / 10, baseW * 2, baseH * 2); getConstrainer()->setFixedAspectRatio ((double) baseW / baseH);
    step (0); setSize (baseW, baseH); startTimerHz (30);
}
PopcornEditor::~PopcornEditor() { stopTimer(); setLookAndFeel (nullptr); }

void PopcornEditor::step (float dt)
{
    const int now[2] { (int) get ("first"), (int) get ("second") };
    if (now[0] != shown[0] || now[1] != shown[1]) { for (int s = 0; s < 2; ++s) { shown[s] = now[s]; boards[s].setSelectedId (now[s] + 1, juce::dontSendNotification); } back.repaint(); }
    Pop p; while (processor.nextPop (p)) machine.add (p);
    machine.move (dt);
    if (const juce::String words = processor.isRollPlaying() ? "Stop" : "Play"; player.getButtonText() != words) player.setButtonText (words);
    if (roll.isVisible()) roll.move();
    const bool still = (int) get ("motion") == 0; for (auto* k : knobs) if (k->getName() == "Speed" || k->getName() == "Depth") { const float a = still ? 0.45f : 1.0f; if (! juce::approximatelyEqual (k->getAlpha(), a)) k->setAlpha (a); }
}

void PopcornEditor::paint (juce::Graphics& g) { g.fillAll (night); }

void PopcornEditor::paintCard (juce::Graphics& g, juce::Rectangle<float> r, int slot)
{
    const auto& k = keyboards()[(size_t) juce::jmax (0, shown[slot])];
    sign (g, r, slot == 0 ? cream : juce::Colour (0xffe9c58d), 70 + slot);
    g.setColour (ink); g.setFont (Fonts::of (fonts.title, 19)); g.drawText (slot == 0 ? "First keyboard" : "Second keyboard", r.reduced (18, 0).withY (r.getY() + 12).withHeight (24), juce::Justification::centredLeft, false);
    drawCorn (g, { r.getRight() - 28, r.getY() + 25 }, 10, 0.4f + (float) slot, slot == 1);

    // the instrument itself, on its four legs
    const juce::Rectangle<float> body (r.getX() + 32, r.getY() + 98, r.getWidth() - 64, 62); const bool reeds = k.kind == reed; const bool early = shown[slot] == 2, suitcase = shown[slot] == 0;
    g.setColour (ink); if (suitcase) g.fillRoundedRectangle (body.getX() + 6, body.getBottom() - 6, body.getWidth() - 12, 38, 3);
    else for (float x : { body.getX() + 14, body.getRight() - 22 }) { juce::Path leg; const float lean = x < body.getCentreX() ? -10.0f : 10.0f; leg.addQuadrilateral (x, body.getBottom() - 4, x + 8, body.getBottom() - 4, x + 6 + lean, body.getBottom() + 34, x + 1 + lean, body.getBottom() + 34); g.fillPath (leg); }
    if (suitcase) { g.setColour (paper); for (int i = 0; i < 4; ++i) g.drawEllipse (body.getX() + 28 + (float) i * 46, body.getBottom() + 2, 24, 24, 1.8f); }
    juce::Path lid; const float x0 = body.getX(), x1 = body.getRight(), y0 = body.getY(), y1 = body.getBottom();
    if (reeds) { lid.startNewSubPath (x0, y1); lid.lineTo (x0, y0 + 24); lid.quadraticTo (x0 + 2, y0, x0 + 30, y0); lid.lineTo (x1 - 30, y0); lid.quadraticTo (x1 - 2, y0, x1, y0 + 24); lid.lineTo (x1, y1); lid.closeSubPath(); } else lid.addRoundedRectangle (body, 5);
    g.setColour (reeds ? early ? juce::Colour (0xff8a5a3a) : teal : juce::Colour (0xff3a322e)); g.fillPath (lid);
    { juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (lid); g.setColour (ink.withAlpha (0.5f)); for (int i = 0; i < 5; ++i) cutLine (g, { x1, y0 + 6 + (float) i * 4 }, { x1 - 120 + (float) i * 16, y0 + 6 + (float) i * 4 }, 1.8f); }
    g.setColour (ink); g.strokePath (lid, juce::PathStrokeType (3)); if (! reeds) { g.setColour (juce::Colour (0xffb9b4a8)); g.fillRect (x0 + 8, y0 + 24, body.getWidth() - 16, 5.0f); }
    g.setColour (gold); if (reeds) { g.fillRect (x0 + 16, y0 + 25, body.getWidth() - 32, 2.6f); } else { g.fillEllipse (x0 + 14, y0 + 8, 10, 10); g.fillEllipse (x0 + 30, y0 + 8, 10, 10); }
    const juce::Rectangle<float> row (x0 + 8, y0 + 32, body.getWidth() - 16, 24); g.setColour (cream); g.fillRect (row); g.setColour (ink); g.drawRect (row, 1.6f);
    const float kw = row.getWidth() / 28; for (int i = 1; i < 28; ++i) g.fillRect (row.getX() + (float) i * kw, row.getY(), 1.0f, row.getHeight()); for (int i = 0; i < 27; ++i) if (const int o = i % 7; o != 2 && o != 6) g.fillRect (row.getX() + ((float) i + 0.70f) * kw, row.getY(), kw * 0.6f, 14.0f);

    g.setFont (Fonts::of (fonts.caps, 15)); g.setColour (ink); g.drawFittedText (k.about, r.reduced (18, 0).withTop (y1 + 39).withBottom (r.getBottom() - 8).toNearestInt(), juce::Justification::centred, 2, 1.0f);
}

void PopcornEditor::paintBack (juce::Graphics& g)
{
    g.fillAll (night); grain (g, { 0, 60, (float) baseW, (float) baseH - 60 }, ink.withAlpha (0.25f), 41, 340);
    // the marquee, with its bulbs
    g.setColour (red); g.fillRect (0, 0, baseW, 62); grain (g, { 0, 0, (float) baseW, 60 }, ink.withAlpha (0.12f), 9, 60);
    g.setColour (ink); g.fillRect (0, 60, baseW, 16); for (int i = 0; i < 46; ++i) { const float x = 12 + (float) i * 23.9f; g.setColour (gold.withAlpha (0.35f)); g.fillEllipse (x - 7, 61, 14, 14); g.setColour (butter); g.fillEllipse (x - 4, 64, 8, 8); }
    g.setFont (Fonts::of (fonts.title, 38)); g.setColour (ink); g.drawText ("The Popcorn Machine", 23, 9, 470, 46, juce::Justification::centredLeft, false); g.setColour (cream); g.drawText ("The Popcorn Machine", 20, 6, 470, 46, juce::Justification::centredLeft, false);

    paintCard (g, { 14, 88, 300, 258 }, 0); paintCard (g, { (float) baseW - 314, 88, 300, 258 }, 1);
    // the machine's red cabinet around the glass
    const auto m = machine.getBounds().toFloat(); juce::Path roof; roof.startNewSubPath (m.getX() - 14, m.getY() + 6); roof.lineTo (m.getX() + 14, 84); roof.lineTo (m.getRight() - 14, 84); roof.lineTo (m.getRight() + 14, m.getY() + 6); roof.closeSubPath();
    g.setColour (ink); g.fillRoundedRectangle (m.expanded (10, 0).withBottom (350), 5); g.setColour (red); g.fillRoundedRectangle (m.expanded (7, 0).withBottom (347), 4);
    g.setColour (red); g.fillPath (roof); g.setColour (ink); g.strokePath (roof, juce::PathStrokeType (3, juce::PathStrokeType::curved));
    { juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (roof); for (int i = 0; i < 12; ++i) if (i % 2) { const float w = (m.getWidth() + 28) / 12, x = m.getX() - 14 + (float) i * w; g.setColour (cream); g.fillRect (x, 84.0f, w, 40.0f); } } g.setColour (ink); g.strokePath (roof, juce::PathStrokeType (3, juce::PathStrokeType::curved));

    sign (g, { 14, 358, (float) baseW - 28, 128 }, redDark, 90); sign (g, { 14, 496, 512, 128 }, teal.darker (0.35f), 91); sign (g, { 536, 496, (float) baseW - 550, 128 }, teal.darker (0.35f), 92);
    g.setColour (cream); g.setFont (Fonts::of (fonts.title, 14.5f));
    auto tag = [&] (const char* t, const juce::Component& c) { g.drawText (t, juce::Rectangle<int> (c.getX(), c.getY() - 16, c.getWidth(), 16).toFloat(), juce::Justification::centredLeft, false); };
    tag ("Pattern", pattern); tag ("Notes", harmony); g.drawText ("Timing", juce::Rectangle<int> (timing.getX(), timing.getY() - 16, 100, 16), juce::Justification::centredLeft, false); tag ("Motion", motion); g.drawText ("Player Piano", juce::Rectangle<int> (player.getX(), player.getY() - 16, 118, 16), juce::Justification::centredLeft, false);

    g.drawText ("Transpose", 994, 639, 100, 17, juce::Justification::centred, false);
    // the key bed
    const auto k = keys.getBounds().toFloat(); g.setColour (ink); g.fillRoundedRectangle (k.expanded (8, 7), 6); g.setColour (red); g.fillRect (k.getX(), k.getY() - 4, k.getWidth(), 4.0f);
    g.setColour (cream); g.fillPath (emblem, emblem.getTransformToScaleToFit ({ 1029, 689, 30, 30 }, true));
    g.setFont (Fonts::of (fonts.title, 16)); g.drawText ("Umberfield", 994, 719, 100, 20, juce::Justification::centred, false); g.setFont (Fonts::of (fonts.caps, 13)); g.drawText ("Audio", 994, 736, 100, 16, juce::Justification::centred, false);
}

bool PopcornEditor::keyPressed (const juce::KeyPress& k) { return roll.isVisible() && ! roll.ours() && k.isKeyCode (juce::KeyPress::spaceKey) && roll.spaceBar(); }        // in a DAW, also while the keyboard has the keys
void PopcornEditor::parentHierarchyChanged() { AudioProcessorEditor::parentHierarchyChanged(); space.watch (roll.ours() && getParentComponent() != nullptr ? getTopLevelComponent() : nullptr); }
void PopcornEditor::showSong (bool shown, bool tall)
{
    rollTall = tall; roll.setTall (tall); roll.setBounds (14, 82, baseW - 28, tall ? 546 : 272); roll.setVisible (shown); if (shown) { roll.toFront (false); roll.move(); }
}

void PopcornEditor::resized()
{
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseW)); content.setBounds (0, 0, baseW, baseH);
    presets->setBounds (560, 16, baseW - 580, 29);
    machine.setBounds (340, 106, baseW - 680, 236);
    boards[0].setBounds (32, 128, 264, 29); boards[1].setBounds (baseW - 296, 128, 264, 29);
    pattern.setBounds (30, 385, 136, 26); harmony.setBounds (30, 437, 136, 26); timing.setBounds (176, 385, 118, 26); player.setBounds (176, 437, 57, 26); midiFile.setBounds (237, 437, 57, 26);
    const float top[8] { 362, 474, 562, 650, 738, 826, 914, 1010 }; for (int i = 0; i < 8; ++i) knobs[i]->placeAt (top[i], i == 0 ? 405.0f : 406.0f);
    const float keysRow[5] { 72, 170, 268, 366, 464 }; for (int i = 0; i < 5; ++i) knobs[8 + i]->placeAt (keysRow[i], 544);
    motion.setBounds (554, 536, 124, 26);
    const float roomRow[4] { 742, 832, 934, 1030 }; for (int i = 0; i < 4; ++i) knobs[13 + i]->placeAt (roomRow[i], 544);
    keys.setBounds (24, 644, 954, 110); keys.setKeyWidth (954.0f / 36.0f);
    transpose.setBounds (996, 658, 96, 26);
    back.setBounds (content.getLocalBounds()); back.repaint();
}
