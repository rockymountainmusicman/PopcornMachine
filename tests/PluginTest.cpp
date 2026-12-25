// Draws the panel to PNG, checks the plugin itself, and records the listening clip.   PluginTest <folder>
#include "PluginEditor.h"
#include <cstdio>

static int fails = 0;
#define CHECK(c, m) do { if (! (c)) { std::printf ("FAIL: %s\n", juce::String (m).toRawUTF8()); ++fails; } } while (0)
using M = juce::MidiMessage;
static void set (PopcornProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static juce::AudioBuffer<float> play (PopcornProcessor& p, const juce::MidiBuffer& notes, int total, int size = 512, int channels = 2)
{
    juce::AudioBuffer<float> all (channels, total); 
    for (int at = 0; at < total; at += size) { const int n = juce::jmin (size, total - at); juce::AudioBuffer<float> b (channels, n); juce::MidiBuffer m; m.addEvents (notes, at, n, -at); p.processBlock (b, m); for (int c = 0; c < channels; ++c) all.copyFrom (c, at, b, c, 0, n); }
    return all;
}
struct Head final : juce::AudioPlayHead { double beat = 0, bpm = 120; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (beat); i.setIsPlaying (true); return i; } };

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "panels"); dir.createDirectory();
    juce::MidiBuffer chord; for (int k : { 48, 55, 60, 64 }) { chord.addEvent (M::noteOn (1, k, 0.8f), 100); chord.addEvent (M::noteOff (1, k), 48000); }
    for (double rate : { 44100.0, 48000.0, 96000.0 }) for (int size : { 32, 333, 2048 })
    {
        PopcornProcessor p; p.setPlayConfigDetails (0, 2, rate, size); p.prepareToPlay (rate, size); set (p, "room", 0); const auto y = play (p, chord, 144000, size);
        CHECK (y.getMagnitude (0, 0, 100) < 1e-6f && y.getMagnitude (0, 100, 200) > 1e-4f, "the first note sounds at once and on time"); CHECK (y.getMagnitude (0, 0, 144000) < 1.0f, "no overload"); CHECK (y.getMagnitude (0, 130000, 14000) < 1e-4f, "it stops");
    }
    {   // mono, session, junk, keys and pedal
        PopcornProcessor m; m.setPlayConfigDetails (0, 1, 48000, 512); m.prepareToPlay (48000, 512); CHECK (play (m, chord, 24000, 512, 1).getMagnitude (0, 0, 24000) > 0.02f, "mono");
        PopcornProcessor a, b; a.applyPreset (8); set (a, "size", 333); juce::MemoryBlock s; a.getStateInformation (s); b.setStateInformation (s.getData(), (int) s.getSize());
        for (auto* q : a.getParameters()) CHECK (std::abs (q->getValue() - b.getParameters()[q->getParameterIndex()]->getValue()) < 1e-5f, "session: " + q->getName (40)); b.setStateInformation ("junk", 4);
        for (auto* q : { &a, &b }) { q->setPlayConfigDetails (0, 2, 48000, 512); q->prepareToPlay (48000, 512); } const auto x = play (a, chord, 48000), y = play (b, chord, 48000); bool same = true; for (int i = 0; i < 48000; ++i) same &= juce::exactlyEqual (x.getSample (0, i), y.getSample (0, i)); CHECK (same, "a session sounds the same again");
        CHECK (a.apvts.getRawParameterValue ("size")->load() == 333.0f, "size kept");
        PopcornProcessor c; c.setPlayConfigDetails (0, 2, 48000, 512); c.prepareToPlay (48000, 512); c.keys.noteOn (1, 60, 1.0f); CHECK (play (c, {}, 9600).getMagnitude (0, 0, 9600) > 0.03f, "the keys on the panel play"); c.keys.noteOff (1, 60, 0); play (c, {}, 96000); CHECK (play (c, {}, 9600).getMagnitude (0, 0, 9600) < 1e-4f, "and let go");
        c.keys.noteOn (1, 60, 1.0f); play (c, {}, 4800); c.reset(); play (c, {}, 96000); CHECK (play (c, {}, 9600).getMagnitude (0, 0, 9600) < 1e-4f, "reset silences");
    }
    {   // choosing another keyboard while playing: how long until it plays
        PopcornProcessor p; p.setPlayConfigDetails (0, 2, 48000, 256); p.prepareToPlay (48000, 256); double worst = 0; juce::MidiBuffer note; note.addEvent (M::noteOn (1, 60, 0.7f), 0);
        for (int i = 0; i < 12; ++i) { p.chooseKeyboard (0, (i + 1) % popcorn::numKeyboards); const auto t = juce::Time::getMillisecondCounterHiRes(); while (! p.isReady() && juce::Time::getMillisecondCounterHiRes() - t < 3000) { play (p, i % 2 ? note : juce::MidiBuffer(), 256, 256); juce::Thread::sleep (2); } worst = juce::jmax (worst, juce::Time::getMillisecondCounterHiRes() - t); }
        std::printf ("  a new keyboard plays after at most %.0f ms\n", worst); CHECK (worst < 1500, "keyboards arrive");
        juce::MemoryBlock s; p.getStateInformation (s); std::printf ("  a session takes %d bytes\n", (int) s.getSize());
    }
    for (int i = 0; i < PopcornProcessor().getNumPresets(); ++i)
    {   // every preset: loudness and cost
        PopcornProcessor p; p.applyPreset (i); p.setPlayConfigDetails (0, 2, 48000, 256); p.prepareToPlay (48000, 256); juce::MidiBuffer held; for (int k : { 48, 55, 60, 64 }) held.addEvent (M::noteOn (1, k, 0.75f), 0);
        const auto t = juce::Time::getMillisecondCounterHiRes(); const auto y = play (p, held, 192000, 256); const double ms = juce::Time::getMillisecondCounterHiRes() - t; const float db = juce::Decibels::gainToDecibels (y.getRMSLevel (0, 0, 192000)), top = juce::Decibels::gainToDecibels (y.getMagnitude (0, 192000));
        std::printf ("  %-22s %6.1f dB, peak %5.1f, %4.1f%% of one core\n", p.getPresetName (i).toRawUTF8(), db, top, ms / 40); CHECK (db > -32 && db < -11 && top < -0.05f, p.getPresetName (i) + " level");
    }
    {   // the panel
        PopcornProcessor q; q.setPlayConfigDetails (0, 2, 48000, 512); q.prepareToPlay (48000, 512); std::unique_ptr<PopcornEditor> ed (dynamic_cast<PopcornEditor*> (q.createEditor()));
        auto shot = [&] (const char* name, float scale) { juce::MessageManager::getInstance()->runDispatchLoopUntil (120); auto f = dir.getChildFile (juce::String (name) + ".png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, scale), o); };
        shot ("first", 1.5f); q.applyPreset (7); for (int k : { 48, 55, 60, 64, 72 }) q.keys.noteOn (1, k, 0.8f); for (int i = 0; i < 45; ++i) { play (q, {}, 1600); ed->step (1 / 30.0f); } shot ("popping", 1.5f); ed->setSize (660, 461); shot ("small", 1.0f);
    }
    {   // the player piano: plays, stops when told, and ends by itself with nothing left ringing
        PopcornProcessor p; p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512); p.playRoll (true); CHECK (play (p, {}, 240000).getMagnitude (0, 240000) > 0.02f, "the roll plays");
        p.playRoll (false); play (p, {}, 192000); CHECK (play (p, {}, 9600).getMagnitude (0, 9600) < 1e-4f, "the roll stops"); for (int k = 0; k < 128; ++k) CHECK (! p.keys.isNoteOn (1, k), "a key stays down");
        std::vector<juce::AudioBuffer<float>> takes; int total = 0;
        for (int preset : { 0, 6 })
        {
            PopcornProcessor q; q.applyPreset (preset); q.setPlayConfigDetails (0, 2, 48000, 512); q.prepareToPlay (48000, 512); q.playRoll (true); auto y = play (q, {}, 53 * 48000);
            CHECK (! q.isRollPlaying(), "the roll ends"); for (int k = 0; k < 128; ++k) CHECK (! q.keys.isNoteOn (1, k), "a key stays down after the roll"); std::printf ("  Moonlight on %s: %.1f dB, peak %.2f, last second %.5f\n", q.getPresetName (preset).toRawUTF8(), juce::Decibels::gainToDecibels (y.getRMSLevel (0, 0, y.getNumSamples())), y.getMagnitude (0, y.getNumSamples()), y.getMagnitude (52 * 48000, 48000));
            y.applyGain (0.09f / y.getRMSLevel (0, 0, y.getNumSamples())); total += y.getNumSamples(); takes.push_back (std::move (y));
        }
        juce::AudioBuffer<float> all (2, total); int at = 0; for (auto& y : takes) { for (int c = 0; c < 2; ++c) all.copyFrom (c, at, y, c, 0, y.getNumSamples()); at += y.getNumSamples(); } all.applyGain (juce::jmin (1.0f, 0.89f / all.getMagnitude (0, total)));
        auto f = dir.getChildFile ("Moonlight-Sonata-listening.wav"); f.deleteFile(); std::unique_ptr<juce::OutputStream> o (f.createOutputStream()); auto w = juce::WavAudioFormat().createWriterFor (o, juce::AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (2).withBitsPerSample (16)); w->writeFromAudioSampleBuffer (all, 0, total);
    }
    {   // the listening clip: the four pianos on one phrase, then what the kernels do with it
        constexpr double rate = 48000, beat = 60.0 / 92; std::vector<juce::AudioBuffer<float>> parts; int length = 0; Head head; head.bpm = 92;
        struct Note { double at, length; int key; float touch; };
        static const Note phrase[] { { 0, 1.8, 41, 0.62f }, { 0, 1.7, 56, 0.5f }, { 0, 1.7, 60, 0.52f }, { 0, 1.7, 63, 0.6f }, { 0.5, 0.4, 67, 0.7f }, { 1, 0.4, 68, 0.78f }, { 1.5, 0.9, 67, 0.66f }, { 2, 1.8, 46, 0.7f }, { 2, 0.3, 56, 0.8f }, { 2, 0.3, 62, 0.85f }, { 2.5, 0.2, 67, 0.95f }, { 2.75, 1.2, 65, 0.7f }, { 3, 0.9, 56, 0.45f }, { 3, 0.9, 62, 0.5f },
                                     { 4, 2.6, 39, 0.6f }, { 4, 2.6, 55, 0.45f }, { 4, 2.6, 58, 0.5f }, { 4, 2.6, 62, 0.55f }, { 4.5, 0.5, 70, 0.6f }, { 5, 0.5, 67, 0.5f }, { 5.5, 1.2, 65, 0.42f } };
        for (int i : { 0, 1, 3, 4, 6, 7, 8, 11, 13 })
        {
            PopcornProcessor p; p.applyPreset (i); p.setPlayHead (&head); p.setPlayConfigDetails (0, 2, rate, 512); p.prepareToPlay (rate, 512); juce::MidiBuffer m; const bool long_ = i == 13;
            for (const auto& n : phrase) { m.addEvent (M::noteOn (1, n.key, n.touch), (int) (n.at * beat * rate)); m.addEvent (M::noteOff (1, n.key), (int) ((n.at + n.length) * beat * rate)); }
            const int total = (int) ((long_ ? 12 : 9) * beat * rate); juce::AudioBuffer<float> y (2, total);
            for (int at = 0; at < total; at += 512) { const int n = juce::jmin (512, total - at); head.beat = at / rate / beat; juce::AudioBuffer<float> b (2, n); juce::MidiBuffer q; q.addEvents (m, at, n, -at); p.processBlock (b, q); for (int c = 0; c < 2; ++c) y.copyFrom (c, at, b, c, 0, n); }
            y.applyGainRamp (total - 9600, 9600, 1, 0); y.applyGain (0.1f / juce::jmax (0.001f, 0.5f * (y.getRMSLevel (0, 0, total) + y.getRMSLevel (1, 0, total)))); std::printf ("  clip: %-20s from %5.1f s, peak %.2f\n", p.getPresetName (i).toRawUTF8(), length / rate, y.getMagnitude (0, total)); length += total; parts.push_back (std::move (y));
        }
        juce::AudioBuffer<float> all (2, length); int at = 0; for (auto& y : parts) { for (int c = 0; c < 2; ++c) all.copyFrom (c, at, y, c, 0, y.getNumSamples()); at += y.getNumSamples(); }
        all.applyGain (juce::jmin (1.0f, 0.89f / all.getMagnitude (0, length))); auto f = dir.getChildFile ("Popcorn-Machine-listening.wav"); f.deleteFile(); std::unique_ptr<juce::OutputStream> o (f.createOutputStream());
        auto w = juce::WavAudioFormat().createWriterFor (o, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (2).withBitsPerSample (24)); w->writeFromAudioSampleBuffer (all, 0, length);
    }
    std::printf (fails ? "%d FAILURES\n" : "All plugin tests passed\n", fails); return fails ? 1 : 0;
}
