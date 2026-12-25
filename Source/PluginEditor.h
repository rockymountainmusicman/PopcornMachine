#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "UserPresets.h"
#include "SongView.h"
#include "SpaceBar.h"

// The face of The Popcorn Machine: the lobby of a 1930s picture house. In the middle stands the machine, and every kernel that jumps
// in its glass case is a grain of sound that was just thrown. All drawn in code.
namespace popcorn
{
struct Fonts
{
    juce::Typeface::Ptr title, caps, label;
    Fonts();
    static juce::Font of (const juce::Typeface::Ptr& t, float h) { return juce::Font (juce::FontOptions (t).withHeight (h)); }
};

struct Look final : public juce::LookAndFeel_V4
{
    explicit Look (const Fonts&);
    juce::Font getComboBoxFont (juce::ComboBox&) override               { return Fonts::of (fonts.label, 16.5f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override      { return Fonts::of (fonts.label, 16.0f); }
    juce::Font getLabelFont (juce::Label&) override                     { return Fonts::of (fonts.label, 16.0f); }
    juce::Font getPopupMenuFont() override                              { return Fonts::of (fonts.label, 17.0f); }
    const Fonts& fonts;
};

class Knob final : public juce::Slider
{
public:
    Knob (const juce::String& name, const juce::String& help, float diameter, const Fonts&);
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseEnter (const juce::MouseEvent& e) override { over = true;  repaint(); juce::Slider::mouseEnter (e); }
    void mouseExit (const juce::MouseEvent& e) override  { over = false; repaint(); juce::Slider::mouseExit (e); }
    void placeAt (float cx, float cy);
private:
    juce::Point<float> centre() const { return { (float) getWidth() * 0.5f, d * 0.5f + 9.0f }; }
    const float d; const Fonts& fonts; bool over = false;
};

// The glass case with the kettle
class Machine final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Machine();
    void paint (juce::Graphics&) override;
    void add (const Pop&);
    void move (float seconds);
private:
    struct Corn { float x, y, vx, vy, turn, spin, size; bool caramel; };
    std::vector<Corn> flying, heap; juce::Random random { 5 }; float glow = 0; bool quiet = true;
    float floorAt (float x) const;
};

// Minus, the number, plus. Double-click the number for 0
class Transpose final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Transpose (juce::RangedAudioParameter&, const Fonts&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (number().contains (e.getPosition())) attachment.setValueAsCompleteGesture (0); }
private:
    juce::Rectangle<int> number() const { return getLocalBounds().reduced (28, 0); }
    void step (int by) { attachment.setValueAsCompleteGesture ((float) juce::jlimit (-12, 12, value + by)); }
    const Fonts& fonts; int value = 0; juce::TextButton down { "-" }, up { "+" }; juce::ParameterAttachment attachment;
};

// Four and a half octaves to play with the mouse
class Keys final : public juce::MidiKeyboardComponent, public juce::SettableTooltipClient
{
public:
    explicit Keys (juce::MidiKeyboardState&);
    void drawWhiteNote (int, juce::Graphics&, juce::Rectangle<float>, bool down, bool over, juce::Colour, juce::Colour) override;
    void drawBlackNote (int, juce::Graphics&, juce::Rectangle<float>, bool down, bool over, juce::Colour) override;
};
}

class PopcornEditor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit PopcornEditor (PopcornProcessor&);
    ~PopcornEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void step (float seconds);                                      // moves the picture on (the timer does this, and the tests)
    void showSong (bool shown, bool tall = false);                  // the paper roll, in front of the machine
    popcorn::SongView& getSongView() { return roll; }
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && popcorn::SongView::opens (f[0]) && ! juce::File (f[0]).isAChildOf (popcorn::SongView::carried()); }
    void filesDropped (const juce::StringArray& f, int, int) override { if (isInterestedInFileDrag (f)) { showSong (true, rollTall); roll.openFile (juce::File (f[0])); } }
    bool keyPressed (const juce::KeyPress&) override;
    void parentHierarchyChanged() override;
    SpaceBar& getSpaceForTests() { return space; }
    static constexpr int baseW = 1100, baseH = 768;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    void timerCallback() override { step (1.0f / 30.0f); }
    float get (const char* id) const { return processor.apvts.getRawParameterValue (id)->load(); }
    void paintBack (juce::Graphics&);
    void paintCard (juce::Graphics&, juce::Rectangle<float>, int slot);
    struct Back final : juce::Component { PopcornEditor* owner = nullptr; void paint (juce::Graphics& g) override { owner->paintBack (g); } };

    PopcornProcessor& processor;
    popcorn::Fonts fonts;                // before everything that draws with them
    popcorn::Look look { fonts };
    juce::Component content; Back back; juce::Path emblem;
    std::unique_ptr<ufx::PresetBar> presets;
    popcorn::Machine machine;
    juce::OwnedArray<popcorn::Knob> knobs;
    juce::TextButton player { "Play" }, midiFile { "MIDI" };
    popcorn::SongView roll { processor, fonts }; bool rollTall = false;
    juce::ComboBox boards[2], pattern, harmony, timing, motion;
    popcorn::Keys keys;
    popcorn::Transpose transpose { *processor.apvts.getParameter ("transpose"), fonts };
    std::vector<std::unique_ptr<SA>> attachments; std::vector<std::unique_ptr<CA>> boxAttachments;
    int shown[2] { -1, -1 };
    SpaceBar space;
    juce::TooltipWindow tips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PopcornEditor)
};
