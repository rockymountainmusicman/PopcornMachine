#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "bookends/BookendsStrip.h"

using namespace popcorn;

namespace
{
    const char* const order[] = { "blend", "toss", "kernels", "size", "scatter", "wander", "spread", "linger", "snap", "pattern", "harmony", "timing",
                                  "attack", "release", "bright", "drive", "motion", "speed", "depth", "room", "level" };
}

juce::AudioProcessorValueTreeState::ParameterLayout PopcornProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    using R = juce::NormalisableRange<float>;
    auto id = [] (const char* s) { return juce::ParameterID { s, 1 }; };
    auto knob = [&] (const char* s, const char* name, float lo, float hi, float step, float def, float centre = 0)
    { R r (lo, hi, step); if (centre > 0) r.setSkewForCentre (centre); layout.add (std::make_unique<juce::AudioParameterFloat> (id (s), name, r, def)); };
    auto list = [&] (const char* s, const char* name, const juce::StringArray& items, int def) { layout.add (std::make_unique<juce::AudioParameterChoice> (id (s), name, items, def)); };
    juce::StringArray names; for (const auto& k : keyboards()) names.add (k.name);

    list ("first", "First Keyboard", names, 0); list ("second", "Second Keyboard", names, 3);
    knob ("blend", "Blend", 0, 100, 1, 0);
    knob ("toss", "Toss", 0, 100, 1, 0);
    knob ("kernels", "Kernels", 1, 60, 0.1f, 14, 14);
    knob ("size", "Size", 15, 800, 1, 140, 140);
    knob ("scatter", "Scatter", 0, 100, 1, 40);
    knob ("wander", "Wander", 0, 100, 1, 6, 20);
    knob ("spread", "Spread", 0, 100, 1, 70);
    knob ("linger", "Linger", 0.05f, 8, 0.01f, 0.6f, 1);
    knob ("snap", "Snap", 0, 100, 1, 20);
    list ("pattern", "Pattern", { "Popcorn", "Escalator", "Slide", "Bouncing Ball", "Ferris Wheel" }, popcornPop);
    list ("harmony", "Notes", { "Same Note", "Octaves", "Fifths", "Major", "Minor", "Five Notes", "Keys You Hold" }, octaves);
    list ("timing", "Timing", { "Free", "1/4", "1/8", "1/8 Triplet", "1/16", "1/16 Triplet", "1/32" }, freeTime);
    knob ("attack", "Attack", 0, 3000, 1, 0, 300);
    knob ("release", "Release", 20, 5000, 1, 120, 500);
    knob ("bright", "Bright", -12, 12, 0.1f, 0);
    knob ("drive", "Drive", 0, 100, 1, 15);
    list ("motion", "Motion", { "Still", "Mono Tremolo", "Stereo Tremolo", "Chorus" }, swing);
    knob ("speed", "Speed", 0.1f, 10, 0.01f, 4.2f, 3);
    knob ("depth", "Depth", 0, 100, 1, 55);
    knob ("room", "Room", 0, 100, 1, 18);
    knob ("level", "Level", -30, 12, 0.1f, 0);
    layout.add (std::make_unique<juce::AudioParameterInt> (id ("transpose"), "Transpose", -12, 12, 0));      // not part of any preset
    return layout;
}

PopcornProcessor::PopcornProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)), juce::Thread ("Popcorn"), apvts (*this, nullptr, "STATE", umberfield::Bookends::with (createLayout()))
{
    choice = { apvts.getRawParameterValue ("first"), apvts.getRawParameterValue ("second") };
    for (auto* s : order) knobs.push_back (apvts.getRawParameterValue (s));
    transpose = apvts.getRawParameterValue ("transpose"); forgetKeys(); popper.prepare (fs);
}
PopcornProcessor::~PopcornProcessor() { stopThread (4000); }

bool PopcornProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void PopcornProcessor::prepareToPlay (double rate, int)
{
    bookends.prepare (rate);
    stopThread (4000);
    const bool sameRate = juce::exactlyEqual (rate, fs) && ready[0] >= 0;
    fs = rate; popper.prepare (rate); box.prepare (rate); both.ensureSize (4096); mine.ensureSize (4096); heard.ensureSize (4096); forgetKeys();
    for (int s = 0; s < 2; ++s)
        if (! sameRate || ready[(size_t) s] != wanted (s))
        {   // ready before the first note, also in a bounce. Twice, so nothing worked out for another rate stays behind
            const int w = wanted (s); const auto made = Rack::make (w, rate);
            for (int i = 0; i < 2; ++i) { auto r = made; popper.offer (s, r); }
            const juce::SpinLock::ScopedLockType sl (handLock); handedNew[(size_t) s] = false; handed[(size_t) s] = nullptr; ready[(size_t) s] = w;
        }
    startThread (juce::Thread::Priority::normal);
}

void PopcornProcessor::run()
{
    std::array<int, 2> made { ready[0].load(), ready[1].load() };
    while (! threadShouldExit())
    {
        { const bool done = recordDone.exchange (false); writeDown(); if (done) keepTake(); }
        { std::shared_ptr<const Performance> old; const juce::SpinLock::ScopedLockType sl (handLock); if (! nextRollNew) std::swap (old, nextRoll); }
        for (int s = 0; s < 2; ++s)
        {
            const auto q = (size_t) s; std::shared_ptr<const Rack> old, fresh;
            { const juce::SpinLock::ScopedLockType sl (handLock); std::swap (old, spent[q]); }            // freed here, outside the lock
            old = nullptr;
            if (const int w = wanted (s); w != made[q])
            {
                fresh = Rack::make (w, fs); made[q] = w;
                const juce::SpinLock::ScopedLockType sl (handLock); std::swap (handed[q], fresh); handedNew[q] = true;
            }
        }
        wait (15);
    }
}

Settings PopcornProcessor::read()
{
    size_t n = 0; auto next = [&] { return knobs[n++]->load(); };
    Settings s;
    s.blend = next() / 100; s.toss = next() / 100; s.kernels = next(); s.sizeMs = next(); s.scatter = next() / 100; s.wander = next(); s.spread = next() / 100; s.linger = next(); s.snap = next() / 100;
    s.pattern = (int) next(); s.harmony = (int) next(); s.timing = (int) next();
    s.attack = next() / 1000; s.release = next() / 1000; s.bright = next(); s.drive = next() / 100;
    s.motion = (int) next(); s.speed = next(); s.depth = next() / 100; s.room = next() / 100; s.level = juce::Decibels::decibelsToGain (next());
    bool hosted = false;
    if (auto* head = getPlayHead())
        if (const auto at = head->getPosition())
        {
            if (const auto b = at->getBpm()) { s.bpm = juce::jlimit (20.0, 400.0, *b); hosted = true; }
            if (const auto b = at->getPpqPosition()) { s.beat = *b; s.playing = at->getIsPlaying(); }
        }
    if (! hosted && ! roll->demo) { s.bpm = juce::jlimit (20.0, 400.0, roll->tempos[rolling ? rollTempo : 0].bpm); if (rolling) { s.beat = rollBeat; s.playing = true; } }     // no DAW: our own tempo
    return s;
}

void PopcornProcessor::event (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) popper.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) popper.noteOff (m.getNoteNumber());
    else if (m.isSustainPedalOn()) popper.setPedal (true);
    else if (m.isSustainPedalOff()) popper.setPedal (false);
    else if (m.isPitchWheel()) popper.setBend (2.0f * (float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isControllerOfType (1)) popper.setWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isAllSoundOff()) popper.panic();
    else if (m.isAllNotesOff()) { popper.setPedal (false); for (int k = 0; k < 128; ++k) popper.noteOff (k); }
}

// The player piano presses the same keys you do, so they move on the panel too.
void PopcornProcessor::setSong (Song fresh, bool isNew)
{
    if (isNew) { rollWanted = false; rollFrom = 0; rollAt = 0; }
    std::shared_ptr<const Performance> made = std::make_shared<const Performance> (fresh);
    { const juce::ScopedLock sl (songLock); song = std::move (fresh); }
    { const juce::SpinLock::ScopedLockType sl (handLock); std::swap (nextRoll, made); nextRollNew = true; }     // whatever was there is freed out here
    ++songVersion;
}

void PopcornProcessor::letGo (juce::MidiBuffer& out)
{
    using M = juce::MidiMessage;
    out.addEvent (M::controllerEvent (1, 64, 0), 0); out.addEvent (M::pitchWheel (1, 8192), 0); out.addEvent (M::controllerEvent (1, 1, 0), 0);
    for (int k = 0; k < 128; ++k) if (std::exchange (rollHolds[(size_t) k], false)) out.addEvent (M::noteOff (1, k), 0);
}

void PopcornProcessor::findPlace (juce::MidiBuffer& out, double beat)
{
    const auto& e = roll->events; rollBeat = beat; rollTempo = 0; rollNext = 0; const juce::MidiMessage *pedal = nullptr, *bend = nullptr, *wheel = nullptr;
    for (; rollNext < e.size() && e[rollNext].beat < beat; ++rollNext) { const auto& m = e[rollNext].message; if (m.isPitchWheel()) bend = &m; else if (m.isControllerOfType (64)) pedal = &m; else if (m.isController()) wheel = &m; }
    for (auto* m : { pedal, bend, wheel }) if (m != nullptr) out.addEvent (*m, 0);
}

void PopcornProcessor::turnRoll (juce::MidiBuffer& out, int samples)
{
    bool edited = false;
    if (const juce::SpinLock::ScopedTryLockType sl (handLock); sl.isLocked() && nextRollNew) { std::swap (roll, nextRoll); nextRollNew = false; edited = true; }
    clock.look (getPlayHead()); const bool alone = recording && ! alongside;                       // a take that was begun without the DAW is left in peace
    if (clock.started && ! alone && ! roll->demo) rollWanted = true; else if (clock.stopped && ! alone) rollWanted = false;         // our Moonlight waits until you ask for it
    const bool want = rollWanted.load(), moved = rollMoved.exchange (false);
    if (want && recordWanted.exchange (false))
    {
        if (recording.exchange (false)) { recordEnd = rollBeat; recordDone = true; }
        letGo (out); rolling = true; recording = true; alongside = clock.playing;
        if (alongside) { recordFrom = barOf (clock.beat); findPlace (out, clock.beat); }       // the DAW is running: straight in, at its place
        else { recordFrom = rollFrom.load(); findPlace (out, rollFrom.load() - countIn.load()); }
    }
    else if (want && ! rolling) { rolling = true; const double from = rollFrom.load(); findPlace (out, clock.playing ? clock.beat : from > 0 ? from : -0.3); }
    else if (! want && rolling) { rolling = false; letGo (out); if (recording) { recordEnd = rollBeat; recordDone = true; recording = false; } }
    else if (rolling && (moved || edited)) { letGo (out); findPlace (out, moved && ! recording ? rollFrom.load() : rollBeat); }
    if (! rolling) return;
    const bool follows = clock.playing && ! (recording && ! alongside);
    if (follows && std::abs (clock.beat - rollBeat) > juce::jmax (0.1, 1.5 * samples * clock.bpm / 60 / fs)) { letGo (out); findPlace (out, clock.beat); if (recording) recordFrom = juce::jmin (recordFrom.load(), barOf (clock.beat)); }      // the DAW jumped, or went round its loop
    const double steady = ! clock.there ? 0.0 : ! follows ? clock.bpm / 60 / fs : juce::jmax (1.0e-9, (clock.beat + samples * clock.bpm / 60 / fs - rollBeat) / samples);      // up to exactly where the DAW will be

    const auto& e = roll->events; const auto& t = roll->tempos;
    for (double at = 0;;)
    {
        while (rollTempo + 1 < t.size() && t[rollTempo + 1].beat <= rollBeat) ++rollTempo;
        const double perSample = steady > 0 ? steady : t[rollTempo].bpm / 60 / fs, whole = rollBeat + (samples - at) * perSample; const bool change = steady <= 0 && rollTempo + 1 < t.size() && t[rollTempo + 1].beat < whole;
        const double end = change ? t[rollTempo + 1].beat : whole;
        for (; rollNext < e.size() && e[rollNext].beat < end; ++rollNext)
        {
            const auto& m = e[rollNext].message; if (m.isNoteOnOrOff()) { auto& holds = rollHolds[(size_t) m.getNoteNumber()]; if (m.isNoteOff() && ! holds) continue; holds = m.isNoteOn(); }
            out.addEvent (m, juce::jlimit (0, samples - 1, (int) (at + (e[rollNext].beat - rollBeat) / perSample)));
        }
        if (at <= 0 && recording) capture (heard, rollBeat, perSample);
        strike (rollBeat, end, at, perSample); at += (end - rollBeat) / perSample; rollBeat = end; if (! change) break;
    }
    rollAt = juce::jmax (0.0, rollBeat); if (rollBeat > roll->end && ! follows && ! recording && ! roll->empty) { rolling = false; rollWanted = false; rollFrom = 0; rollAt = 0; letGo (out); }
}

// Transpose moves what you play, never the song. The panel lights the key you press.
void PopcornProcessor::move (const juce::MidiBuffer& in, juce::MidiBuffer& out)
{
    out.clear(); const int by = juce::roundToInt (transpose->load());
    for (const auto meta : in)
    {
        auto m = meta.getMessage(); const int when = meta.samplePosition;
        if (m.isNoteOnOrOff() || m.isAftertouch())
        {
            auto& as = soundsAs[(size_t) (m.getChannel() - 1)][(size_t) m.getNoteNumber()];
            if (m.isAftertouch()) { if (as >= 0) { m.setNoteNumber (as); out.addEvent (m, when); } continue; }
            const int next = m.isNoteOn() ? m.getNoteNumber() + by : -1, old = as; as = -1;
            if (old >= 0) if (auto& h = holders[(size_t) old]; h > 0 && --h == 0 && old != next) out.addEvent (m.isNoteOff() ? juce::MidiMessage::noteOff (m.getChannel(), old, m.getVelocity()) : juce::MidiMessage::noteOff (m.getChannel(), old), when);     // the last of the keys that hold it
            if (next >= 0 && next < 128) { as = (juce::int8) next; ++holders[(size_t) next]; m.setNoteNumber (next); out.addEvent (m, when); }
            continue;
        }
        if (m.isAllNotesOff() || m.isAllSoundOff()) forgetKeys();
        out.addEvent (m, when);
    }
}

// ---------------------------------------------------------------- the rhythm box and the recorder
void PopcornProcessor::strike (double from, double to, double at, double perSample)
{
    auto put = [&] (double when, Drum drum, float touch) { if (numHits < (int) hits.size()) hits[(size_t) numHits++] = { juce::jmax (0, (int) (at + (when - from) / perSample)), drum, touch }; };
    auto each = [&] (double step, double origin, auto&& what) { const auto end = (juce::int64) std::ceil ((to - origin) / step - 1.0e-9); for (auto k = (juce::int64) std::ceil ((from - origin) / step - 1.0e-9); k < end; ++k) what (k, origin + (double) k * step); };
    const auto& b = beats()[(size_t) juce::jlimit (0, (int) beats().size() - 1, beat.load())]; const double start = recordFrom.load(); const bool rec = recording.load(), some = beat.load() > 0;
    const double swing = b.perBeat == 3 ? 0.0 : (double) beatSwing.load();              // the ones in threes swing already
    if (some) for (auto k = (juce::int64) std::floor (from * b.perBeat) - 1; k <= (juce::int64) std::ceil (to * b.perBeat) + 1; ++k)
    {
        const double when = swung ((double) k / b.perBeat, swing); if (when < from - 1.0e-9 || when >= to - 1.0e-9) continue;
        if (when < (rec ? start : 0.0) - 1.0e-6) continue; const auto i = (size_t) (k % b.length());
        for (const auto& l : b.lines) if (l.steps != nullptr && l.steps[i] > '0') put (when, l.drum, (float) (l.steps[i] - '0') / 9.0f);
    }
    if (rec) { const double bar = countIn.load(); each (1, start, [&] (juce::int64 k, double when) { if (k >= 0 && (some || ! click.load())) return; const double q = std::fmod ((double) k, bar); put (when, std::abs (q) < 0.01 ? clickHigh : clickLow, 0.9f); }); }
}

void PopcornProcessor::capture (const juce::MidiBuffer& from, double beatNow, double perSample)
{
    for (const auto m : from) if (m.numBytes == 3 || m.numBytes == 2)
        if (const auto w = playedFifo.write (1); w.blockSize1 > 0) { auto& p = played[(size_t) w.startIndex1]; p.beat = beatNow + m.samplePosition * perSample; for (int i = 0; i < 3; ++i) p.bytes[i] = i < m.numBytes ? m.data[i] : (juce::uint8) 0; }
}

void PopcornProcessor::record()
{
    auto now = getSong(); if (now.demo) { now = Song::fresh (now.builtIn ? 100.0 : now.tempo(), beats()[(size_t) beat.load()].beats); setSong (now, true); }
    countIn = now.barLength (startsFrom()); recordWanted = true; rollWanted = true;
}

void PopcornProcessor::writeDown()
{
    const juce::ScopedLock sl (songLock); const double start = recordFrom.load();
    for (;;)
    {
        const auto r = playedFifo.read (1); if (r.blockSize1 == 0) return;
        const auto& p = played[(size_t) r.startIndex1]; const juce::MidiMessage m (p.bytes[0], p.bytes[1], p.bytes[2]);
        if (m.isNoteOnOrOff())
        {   // length 0: the key is still down
            for (auto& n : take) if (n.key == m.getNoteNumber() && n.length <= 0) n.length = juce::jmax (0.03, p.beat - n.at);
            if (m.isNoteOn() && p.beat > start - 0.3) take.push_back ({ juce::jmax (start, p.beat), 0, m.getNoteNumber(), m.getFloatVelocity(), 0, 1 });          // a first note that came a little early counts
        }
        else if ((m.isController() || m.isPitchWheel()) && p.beat > start - 0.3) takeExtras.push_back ({ juce::jmax (start, p.beat), 0, m });
    }
}

void PopcornProcessor::keepTake()
{
    auto s = getSong(); bool some = false;
    {
        const juce::ScopedLock sl (songLock); const double end = recordEnd.load(); some = ! take.empty();
        if (some)
        {
            if (const double led = clock.tempo(); led > 0 && s.notes.empty()) s.setTempo (juce::jlimit (20.0, 300.0, led)); s.written = nullptr;
            const int track = s.tracks > 1 ? s.tracks++ : 0, channel = s.notes.empty() || track > 0 ? 1 : s.notes.front().channel;             // a song with several tracks gets one more
            for (auto n : take) { if (n.length <= 0) n.length = juce::jmax (0.03, end - n.at); n.track = track; n.channel = channel; s.notes.push_back (n); }
            for (auto e : takeExtras) { e.track = track; e.message.setChannel (channel); s.extras.push_back (e); }
        }
        take.clear(); takeExtras.clear();
    }
    if (some) { s.builtIn = s.demo = false; recordedVersion = songVersion.load() + 1; setSong (std::move (s), false); }
}

void PopcornProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const auto bookended = bookends.around (buffer);
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples(), outs = buffer.getNumChannels(); if (outs == 0 || total == 0) return;
    buffer.clear();
    if (panic.exchange (false)) { popper.panic(); forgetKeys(); }
    if (const juce::SpinLock::ScopedTryLockType sl (handLock); sl.isLocked())
        for (size_t s = 0; s < 2; ++s)
            if (handedNew[s] && spent[s] == nullptr && popper.offer ((int) s, handed[s])) { std::swap (spent[s], handed[s]); handedNew[s] = false; ready[s] = popper.keyboardIn ((int) s); }

    mine.clear(); mine.addEvents (midi, 0, total, 0); keys.processNextMidiBuffer (mine, 0, total, true);         // what you play, on a keyboard or on the panel
    move (mine, heard); both.clear(); numHits = 0;
    if (const int now = previewKey.load(); now != previewing) { if (previewing >= 0) both.addEvent (juce::MidiMessage::noteOff (1, previewing), 0); if (now >= 0) both.addEvent (juce::MidiMessage::noteOn (1, now, juce::jmax (0.01f, previewTouch.load())), 0); previewing = now; }
    turnRoll (both, total); for (const auto m : both) keys.processNextMidiEvent (m.getMessage()); both.addEvents (heard, 0, total, 0);
    auto s = read(); const double from = s.beat;
    float spare[512]; auto* left = buffer.getWritePointer (0); auto* right = outs > 1 ? buffer.getWritePointer (1) : nullptr;
    auto play = [&] (int at, int end)
    {
        while (at < end)
        {
            const int n = juce::jmin (512, end - at); s.beat = from + at / fs * s.bpm / 60;
            popper.render (left + at, right != nullptr ? right + at : spare, n, s, [this] (Pop p) { if (const auto w = popFifo.write (1); w.blockSize1 > 0) pops[(size_t) w.startIndex1] = p; });
            if (right == nullptr) for (int i = 0; i < n; ++i) left[at + i] = 0.5f * (left[at + i] + spare[i]);
            at += n;
        }
    };
    int at = 0;
    for (const auto m : both) { const int when = juce::jlimit (at, total, m.samplePosition); play (at, when); at = when; event (m.getMessage()); }
    play (at, total);
    for (int i = 0; i < numHits; ++i) box.hit (hits[(size_t) i].drum, hits[(size_t) i].touch, hits[(size_t) i].when);
    const float loud = beatLevel.load(); for (int q = 0; q < total; q += 512) { const int n = juce::jmin (512, total - q); juce::FloatVectorOperations::clear (spare, 512); box.render (left + q, right != nullptr ? right + q : spare, n, loud); }
    midi.clear();
}

bool PopcornProcessor::nextPop (Pop& p) { const auto r = popFifo.read (1); if (r.blockSize1 == 0) return false; p = pops[(size_t) r.startIndex1]; return true; }

// ---------------------------------------------------------------- presets and sessions
namespace
{
    // in the order of "order", after the two keyboards
    struct Preset { const char* name; int first, second; std::array<float, 21> v; };
    const Preset presetTable[] = {
        //                          blend toss kern size scat wand spr  ling  snap  pattern        harmony     timing            att  rel  bri   drv  motion   spd   dep room lev
        { "Suitcase Ballad",  0, 3, { 0,  0,  14, 140, 40,  6,  70, 0.6f, 20,  popcornPop,    octaves,    freeTime,         0,   160, -1,   15,  swing,   4.2f, 55, 24, 0 } },
        { "Stage Bell",       1, 0, { 0,  0,  14, 140, 40,  6,  70, 0.6f, 20,  popcornPop,    octaves,    freeTime,         0,   120, 2,    10,  still,   4,    30, 14, 0 } },
        { "Stage Chorus",     1, 0, { 30, 0,  14, 140, 40,  6,  70, 0.6f, 20,  popcornPop,    octaves,    freeTime,         0,   180, 1,    12,  chorus,  0.6f, 70, 22, 0 } },
        { "Dark Reeds",       2, 3, { 0,  0,  14, 140, 40,  6,  70, 0.6f, 20,  popcornPop,    octaves,    freeTime,         0,   90,  -1,   50,  tremolo, 5.4f, 25, 12, 0 } },
        { "Growling Reeds",   3, 2, { 0,  0,  14, 140, 40,  6,  70, 0.6f, 20,  popcornPop,    octaves,    freeTime,         0,   80,  2,    65,  tremolo, 5.6f, 45, 10, -1 } },
        { "Tines and Reeds",  0, 3, { 45, 0,  14, 140, 40,  6,  70, 0.6f, 20,  popcornPop,    octaves,    freeTime,         0,   120, 0,    25,  swing,   3.6f, 40, 18, 0 } },
        { "Lightly Buttered", 0, 3, { 25, 30, 9,  320, 50,  5,  90, 1.6f, 0,   popcornPop,    octaves,    freeTime,         0,   220, 0,    12,  swing,   2.2f, 35, 32, 0 } },
        { "Fresh Popped",     1, 3, { 50, 80, 18, 70,  60,  8,  90, 0.8f, 70,  popcornPop,    octaves,    freeTime,         0,   150, 2,    10,  still,   4,    30, 28, 0 } },
        { "Escalator",        1, 0, { 20, 75, 14, 150, 5,   3,  60, 0.5f, 60,  escalator,     majorChord, sixteenth,        0,   150, 1,    10,  chorus,  0.6f, 40, 26, 0 } },
        { "Down the Slide",   3, 1, { 40, 85, 14, 120, 8,   3,  80, 0.6f, 65,  slide,         pentatonic, sixteenthTriplet, 0,   120, 1,    25,  still,   4,    30, 26, 0 } },
        { "Bouncing Ball",    1, 2, { 20, 90, 14, 90,  0,   2,  50, 2.0f, 80,  bouncingBall,  unison,     freeTime,         0,   200, 2,    10,  still,   4,    30, 34, 0 } },
        { "Ferris Wheel",     0, 1, { 50, 70, 14, 260, 10,  4, 100, 1.5f, 25,  ferrisWheel,   fifths,     eighthTriplet,    0,   300, 0,    10,  still,   2,    30, 36, 0 } },
        { "Everybody Throws", 0, 3, { 50, 85, 14, 130, 15,  3,  90, 0.4f, 55,  popcornPop,    heldKeys,   sixteenth,        0,   120, 1,    18,  still,   4,    30, 24, 0 } },
        { "Caramel Cloud",    0, 1, { 35, 100, 26, 520, 80, 14, 100, 4.0f, 0,  popcornPop,    fifths,     freeTime,         500, 1500, -2,  8,   chorus,  0.4f, 50, 60, 1 } },
        { "Midnight Matinee", 2, 0, { 50, 100, 16, 700, 90, 18, 100, 5.0f, 0,  popcornPop,    octaves,    freeTime,         900, 2000, -5,  30,  tremolo, 1.2f, 30, 70, 1 } },
        { "Rain on the Marquee", 1, 3, { 40, 100, 34, 28, 100, 10, 100, 1.5f, 90, popcornPop, pentatonic, freeTime,         0,   200, 4,    5,   still,   4,    30, 55, 2 } },
    };
}
int PopcornProcessor::getNumPresets() const { return (int) std::size (presetTable); }
juce::String PopcornProcessor::getPresetName (int i) const { return juce::isPositiveAndBelow (i, getNumPresets()) ? juce::String (presetTable[i].name) : juce::String(); }
static void setTo (juce::AudioProcessorValueTreeState& s, const char* id, float v) { auto* p = s.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); }
void PopcornProcessor::applyPreset (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumPresets())) return;
    const auto& t = presetTable[i]; setTo (apvts, "first", (float) t.first); setTo (apvts, "second", (float) t.second);
    for (size_t n = 0; n < std::size (order); ++n) setTo (apvts, order[n], t.v[n]);
}
void PopcornProcessor::chooseKeyboard (int slot, int which)
{
    which = juce::jlimit (0, numKeyboards - 1, which); setTo (apvts, slot == 0 ? "first" : "second", (float) which);
    if (slot != 0) return;
    const auto& k = keyboards()[(size_t) which];
    setTo (apvts, "motion", (float) k.motion); setTo (apvts, "speed", k.speed); setTo (apvts, "depth", k.depth * 100); setTo (apvts, "drive", k.drive * 100); setTo (apvts, "release", k.release * 1000);
}

PopcornEditor* PopcornProcessor::createPanel() { return new PopcornEditor (*this); }
juce::AudioProcessorEditor* PopcornProcessor::createEditor() { return umberfield::withBookends (createPanel(), apvts); }
void PopcornProcessor::getStateInformation (juce::MemoryBlock& dest)
{   // the song goes with the session. Saved presets leave it out (UserPresets.h)
    if (auto xml = apvts.copyState().createXml()) { const auto now = getSong(); xml->setAttribute ("song", now.builtIn ? juce::String() : now.toText()); xml->setAttribute ("songName", now.name); xml->setAttribute ("songDemo", now.demo); xml->setAttribute ("songBeat", beat.load()); xml->setAttribute ("songBeatLevel", beatLevel.load()); xml->setAttribute ("songSwing", beatSwing.load()); xml->setAttribute ("songClick", click.load()); xml->setAttribute ("songSync", clock.on.load()); xml->setAttribute ("songScore", showScore.load()); if (now.written != nullptr) xml->setAttribute ("songWritten", score::packed (now)); copyXmlToBinary (*xml, dest); }
}
void PopcornProcessor::setStateInformation (const void* data, int size)
{
    bookends.off();   // songs from before Bookends open without it
    auto xml = getXmlFromBinary (data, size); if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    if (! xml->hasAttribute ("song"))
    {   // a preset: Transpose stays where it is
        auto* p = xml->getChildByAttribute ("id", "transpose"); if (p == nullptr) { p = xml->createNewChildElement ("PARAM"); p->setAttribute ("id", "transpose"); } p->setAttribute ("value", (double) transpose->load());
    }
    else
    {
        Song s; const auto text = xml->getStringAttribute ("song");
        if (text.isEmpty()) { if (! getSong().builtIn) setSong (Song::moonlightSonata(), true); }
        else if (Song::fromText (text, xml->getStringAttribute ("songName"), s)) { score::unpack (xml->getStringAttribute ("songWritten"), s); s.demo = xml->getBoolAttribute ("songDemo"); setSong (std::move (s), true); }
        beat = juce::jlimit (0, (int) beats().size() - 1, xml->getIntAttribute ("songBeat")); beatLevel = juce::jlimit (0.0f, 1.0f, (float) xml->getDoubleAttribute ("songBeatLevel", 0.7)); beatSwing = juce::jlimit (0.0f, 1.0f, (float) xml->getDoubleAttribute ("songSwing")); click = xml->getBoolAttribute ("songClick", true); clock.on = xml->getBoolAttribute ("songSync"); showScore = xml->getBoolAttribute ("songScore");
        for (auto* a : { "song", "songName", "songDemo", "songBeat", "songBeatLevel", "songSwing", "songClick", "songSync", "songScore", "songWritten" }) xml->removeAttribute (a);
    }
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PopcornProcessor(); }
