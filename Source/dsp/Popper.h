#pragma once

#include "Keyboards.h"

#include <atomic>

// The popcorn machine itself. Every sound is made of grains read from a Rack's frames. The steady part of a note is a chain of short,
// evenly overlapping grains that stay in phase, so it sounds like the instrument. Toss moves the sound over to kernels: separate grains
// taken from any moment of the note, thrown to other pitches, places and times, freely or in step with the song.
namespace popcorn
{
enum Pattern { popcornPop, escalator, slide, bouncingBall, ferrisWheel, numPatterns };
enum Harmony { unison, octaves, fifths, majorChord, minorChord, pentatonic, heldKeys, numHarmonies };
enum Timing { freeTime, quarter, eighth, eighthTriplet, sixteenth, sixteenthTriplet, thirtySecond, numTimings };

struct Settings
{
    float blend = 0;                                                // 0 the first keyboard, 1 the second
    float toss = 0, kernels = 14, sizeMs = 140, scatter = 0.4f, wander = 6, spread = 0.7f, linger = 0.6f, snap = 0;
    int pattern = popcornPop, harmony = octaves, timing = freeTime;
    float attack = 0, release = 0.12f, bright = 0, drive = 0.15f;   // attack and release in seconds, bright in dB
    int motion = still; float speed = 4, depth = 0.4f, room = 0.15f, level = 1;
    double bpm = 120, beat = 0; bool playing = false;
};

struct Pop { std::uint8_t key; std::uint8_t which; std::int8_t pan; std::uint8_t strength; };     // for the picture: a kernel just left the kettle

class Popper
{
public:
    static constexpr int numVoices = 24, numKernels = 160, chunk = 16;

    void prepare (double rate)
    {
        fs = rate; for (auto& v : voices) v = {}; for (auto& k : kernels) k = {};
        for (size_t i = 0; i < windowSize + 2; ++i) window[i] = (float) (0.5 - 0.5 * std::cos (2 * pi * (double) i / windowSize));
        hop = std::max (32, (int) (0.012 * fs));
        for (auto& l : line) l.assign (mask + 1, 0.0f);
        const int size[8] { 1433, 1601, 1867, 2053, 2251, 2399, 2617, 2797 };
        for (size_t i = 0; i < 8; ++i) { hall[i].assign ((size_t) (size[i] * fs / 48000) + 1, 0.0f); hallAt[i] = 0; damp[i] = 0; }
        write = 0; lfo = 0; swell = {}; tilt = {}; dc = {}; last = {}; sum = 0; volume = -1; song = 0;
    }
    void panic() { for (auto& v : voices) v.on = false; for (auto& k : kernels) k.on = false; pedal = false; }

    // The racks. The audio thread takes a new one only when nothing that sounds still reads the one before last, so a swap never clicks.
    bool offer (int slot, std::shared_ptr<const Rack>& r)           // audio thread. On success r holds the old one, to be freed elsewhere
    {
        auto& s = slots[(size_t) slot];
        if (s.before != nullptr) { for (auto& k : kernels) if (k.on && k.rack == s.before.get()) return false; for (auto& v : voices) if (v.on) for (auto* q : v.rack) if (q == s.before.get()) return false; }
        std::swap (s.before, r); std::swap (s.before, s.now); return true;      // before <- now <- new, and the oldest goes out through r
    }
    int  keyboardIn (int slot) const { const auto& r = slots[(size_t) slot].now; return r == nullptr ? -1 : r->keyboard; }
    int  sounding() const { int n = 0; for (auto& v : voices) n += v.on; return n; }
    int  popping() const  { int n = 0; for (auto& k : kernels) n += k.on; return n; }

    // ---- keys ----
    void noteOn (int key, float velocity)
    {
        if (slots[0].now == nullptr || slots[1].now == nullptr) return;
        Voice* pick = nullptr;
        for (auto& v : voices) if (v.on && v.key == key && ! v.quick) v.quick = true;                         // the same key again: the old note steps aside
        for (auto& v : voices) if (! v.on) { pick = &v; break; }
        if (pick == nullptr) for (auto& v : voices) if (pick == nullptr || v.env < pick->env) pick = &v;
        auto& v = *pick; v = {}; v.on = v.held = true; v.key = key; v.touch = std::clamp (velocity, 0.01f, 1.0f); v.born = ++count; heldNow[(size_t) key] = true;
        const float t = std::clamp ((v.touch - 0.15f) / 0.85f, 0.0f, 1.0f) * (numTouches - 1); v.layer = std::min (numTouches - 2, (int) t); v.between = t - (float) v.layer;
        v.zone = Rack::zoneOf (key); v.inc = (float) (keyHz (key) * frameSize / fs);
        for (int s = 0; s < 2; ++s)
        {
            v.rack[s] = slots[s].now.get(); const auto& k = keyboards()[(size_t) v.rack[s]->keyboard];
            const float up = std::clamp (((float) key - 28.0f) / 72.0f, 0.0f, 1.0f);
            v.fall[s] = 6.91f / (k.decayLow * std::pow (k.decayHigh / k.decayLow, up) * (1 + 0.15f * quirk (key, 3)));
            v.loud[s] = std::pow (v.touch, 1.25f * k.touch) * std::pow (10.0f, (k.trimDb + 0.8f * quirk (key, 4)) / 20.0f) * std::pow (10.0f, -4.0f * up / 20.0f);
            for (int i = 0; i < 2; ++i)
            {   // softer keys ring less, and nothing may ring above what the converter can carry
                const double hz = keyHz (key) * k.spark[i].ratio * (1 + 0.02 * quirk (key, 5 + i)); auto& q = v.spark[s][i]; if (hz > 0.42 * fs || hz > 15000) continue;
                const double w = 2 * pi * hz / fs; q.c = (float) std::cos (w); q.s = (float) std::sin (w);
                q.x = 0; q.y = 0.35f * k.spark[i].level * std::pow (v.touch, 0.9f) * std::min (1.0f, (float) std::sqrt (5000.0 / hz)); q.r = (float) std::exp (-6.91 / (k.spark[i].decay * std::pow (261.6 / keyHz (key), 0.4) * fs));
            }
            v.knock[s] = k.click * v.touch * 0.9f; v.knockTone[s] = k.clickTone;
        }
        v.knockFall = (float) std::exp (-1.0 / (0.007 * fs));
        v.at = 0; v.grain = hop; v.wait = 0.0f; v.bounce = 0.42f; pickFrames (v);  for (int s = 0; s < 2; ++s) v.old[s] = v.now[s];
    }
    void noteOff (int key) { heldNow[(size_t) key] = false; for (auto& v : voices) if (v.on && v.held && v.key == key) { v.held = false; v.pedalled = pedal; } }
    void setPedal (bool down) { pedal = down; if (! down) for (auto& v : voices) v.pedalled = false; }
    void setBend (float semitones) { bend = (float) std::pow (2.0, semitones / 12.0); }
    void setWheel (float w) { wheel = w; }

    // ---- sound. Adds nothing: writes left and right ----
    template <typename OnPop> void render (float* left, float* right, int n, const Settings& p, OnPop&& onPop)
    {
        for (int at = 0; at < n; at += chunk)
        {
            const int m = std::min (chunk, n - at); std::array<float, chunk> l {}, r {};
            const double beatNow = p.playing ? p.beat + at / fs * p.bpm / 60 : song; if (! p.playing) song += m / fs * p.bpm / 60; else song = beatNow;
            for (auto& v : voices) if (v.on) runVoice (v, l.data(), r.data(), m, p, beatNow, onPop);
            for (auto& k : kernels) if (k.on) runKernel (k, l.data(), r.data(), m);
            lastBeat = beatNow; finish (l.data(), r.data(), m, p);
            std::copy_n (l.data(), m, left + at); std::copy_n (r.data(), m, right + at);
        }
    }

private:
    struct Frames { const float* f[4] {}; float g[4] {}; };                    // two moments by two touches, and how much of each
    struct Ring { float x = 0, y = 0, c = 1, s = 0, r = 0; };
    struct Voice
    {
        bool on = false, held = false, pedalled = false, quick = false; int key = 0, zone = 0, layer = 0; float touch = 0, between = 0; std::uint64_t born = 0;
        const Rack* rack[2] {}; Frames old[2], now[2]; float inc = 0; double phase = 0, at = 0; int grain = 0;
        float loud[2] {}, fall[2] {}, env = 0, gate = 1, rise = 0, gain[2] {}, after = 1; bool begun = false; Ring spark[2][2]; float knock[2] {}, knockTone[2] {}, knockLow = 0, knockFall = 0;
        float wait = 0, bounce = 0; int step = 0; long long tick = -1;
    };
    struct Kernel { bool on = false; const Rack* rack = nullptr; Frames fr; double phase = 0; float inc = 0; int delay = 0, pos = 0, len = 1; float l = 0, r = 0, snap = 0; };
    struct Slot { std::shared_ptr<const Rack> now, before; };
    static constexpr size_t windowSize = 1024; static constexpr int mask = 8191;

    static Frames framesAt (const Rack* r, int zone, int layer, float between, float t)
    {
        int i = numFrames - 2; while (i > 0 && frameTime[(size_t) i] > t) --i;
        const float a = std::clamp ((t - frameTime[(size_t) i]) / (frameTime[(size_t) i + 1] - frameTime[(size_t) i]), 0.0f, 1.0f);
        return { { r->frame (zone, layer, i), r->frame (zone, layer, i + 1), r->frame (zone, layer + 1, i), r->frame (zone, layer + 1, i + 1) }, { (1 - between) * (1 - a), (1 - between) * a, between * (1 - a), between * a } };
    }
    static void pickFrames (Voice& v) { for (int s = 0; s < 2; ++s) v.now[s] = framesAt (v.rack[s], v.zone, v.layer, v.between, (float) v.at + 0.012f); }
    static float read (const Frames& f, int i, float a)
    {
        float y = 0; for (size_t q = 0; q < 4; ++q) { const float* d = f.f[q] + i; y += f.g[q] * (d[0] + a * (d[1] - d[0])); } return y;
    }
    float random() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (float) (seed & 0xffffffu) / 16777216.0f; }

    template <typename OnPop> void runVoice (Voice& v, float* l, float* r, int m, const Settings& p, double beatNow, OnPop&& onPop)
    {
        const float dt = (float) (m / fs), full = 4.0f * 0.22f;                 // the frames are at 0.25, so this is the level of one full note
        const bool down = v.held || v.pedalled;
        v.rise = p.attack < 0.002f ? 1.0f : std::min (1.0f, v.rise + dt / p.attack);
        v.gate = v.quick ? v.gate * std::exp (-dt / 0.006f) : down ? v.gate : v.gate * std::exp (-dt * 4.0f / std::max (0.01f, p.release));
        if (! down) v.after *= std::exp (-dt * 3.5f / std::max (0.02f, p.linger));
        if (v.quick) v.after *= std::exp (-dt / 0.01f);
        const float mix[2] { std::cos (p.blend * 1.5707963f), std::sin (p.blend * 1.5707963f) }, steady = std::cos (p.toss * 1.5707963f); float target[2], env = 0;
        for (int s = 0; s < 2; ++s) { const float e = v.loud[s] * std::exp (-v.fall[s] * (float) v.at); env += e * mix[s]; target[s] = full * e * v.rise * v.gate * mix[s] * steady; if (! v.begun) v.gain[s] = p.attack < 0.002f ? target[s] : 0; }
        v.begun = true; v.env = env * std::max (v.gate, v.after * p.toss);

        // the steady part: two grains always overlap, and together their windows make one
        const float slope[2] { (target[0] - v.gain[0]) / (float) m, (target[1] - v.gain[1]) / (float) m }, step = v.inc * bend;
        const bool heard = target[0] + target[1] + v.gain[0] + v.gain[1] > 1e-6f;
        const float strike = steady * v.gate * 0.88f;
        for (int n = 0; n < m; ++n)
        {
            if (--v.grain <= 0) { v.grain = hop; for (int s = 0; s < 2; ++s) v.old[s] = v.now[s]; v.at += (n + 1) / fs; pickFrames (v); v.at -= (n + 1) / fs; }
            if (heard)
            {
                const int i = (int) v.phase; const float a = (float) (v.phase - i), w = window[(size_t) (v.grain * (int) (windowSize / 2) / hop)]; float y = 0;
                for (int s = 0; s < 2; ++s) { v.gain[s] += slope[s]; if (v.gain[s] < 1e-6f) continue; y += v.gain[s] * (w * read (v.old[s], i, a) + (1 - w) * read (v.now[s], i, a)); }
                for (int s = 0; s < 2; ++s)
                {
                    if (mix[s] < 0.001f) continue;
                    float ring = 0; for (auto& q : v.spark[s]) { if (q.r == 0) continue; const float x = q.x * q.c + q.y * q.s; q.y = (q.y * q.c - q.x * q.s) * q.r; q.x = x * q.r; ring += q.x; }
                    v.knock[s] *= v.knockFall; v.knockLow += (v.knock[s] * (random() * 2 - 1) - v.knockLow) * (0.03f + 0.35f * v.knockTone[s]); y += (ring + v.knockLow * 0.8f) * mix[s] * strike;
                }
                l[n] += y; r[n] += y;
            }
            v.phase += step; while (v.phase >= frameSize) v.phase -= frameSize;
        }
        v.at += dt;
        for (auto& two : v.spark) for (auto& q : two) if (q.x * q.x + q.y * q.y < 1e-13f) q.r = 0;          // rung out
        for (auto& q : v.knock) if (q < 1e-7f) q = 0;
        if (std::abs (v.knockLow) < 1e-9f) v.knockLow = 0;

        // the kernels
        if (p.toss > 0.001f && v.after > 0.003f && ! v.quick)
        {
            const bool grid = p.timing != freeTime && p.pattern != bouncingBall;
            if (grid)
            {
                static constexpr double perBeat[numTimings] { 1, 1, 2, 3, 4, 6, 8 };
                const auto tick = (long long) std::floor (beatNow * perBeat[p.timing] + 1e-6);
                if (tick != v.tick) { if (v.tick >= 0 || v.at < 0.05) pop (v, p, onPop); v.tick = tick; }
            }
            else if ((v.wait -= dt) <= 0)
            {
                pop (v, p, onPop);
                if (p.pattern == bouncingBall) { v.bounce *= 0.80f; if (v.bounce < 0.022f) v.bounce = 0.42f; v.wait = v.bounce * 14.0f / std::max (1.0f, p.kernels); }
                else { const float even = 1.0f / std::max (0.5f, p.kernels); v.wait += even * (1 + p.scatter * (-std::log (std::max (0.02f, random())) - 1)); }
            }
        }
        if ((v.gate < 0.0008f && (v.after < 0.003f || p.toss < 0.001f || v.quick)) || (env < 2e-5f && v.at > 0.5)) v.on = false;
    }

    template <typename OnPop> void pop (Voice& v, const Settings& p, OnPop&& onPop)
    {
        Kernel* k = nullptr; for (auto& q : kernels) if (! q.on) { k = &q; break; }
        if (k == nullptr) return;                                              // the kettle is full
        static constexpr int notes[numHarmonies][7] { { 0 }, { 0, 12, -12, 24 }, { 0, 7, 12, 19, 24 }, { 0, 4, 7, 12, 16, 19, 24 }, { 0, 3, 7, 12, 15, 19, 24 }, { 0, 2, 4, 7, 9, 12, 14 }, { 0 } };
        static constexpr int upward[4] { -12, 0, 12, 24 }, many[numHarmonies] { 1, 4, 5, 7, 7, 7, 1 };
        const int s = random() < p.blend ? 1 : 0, places = many[p.harmony], step = v.step++; int key = v.key;
        auto place = [&] (int of) { return p.pattern == escalator ? step % of : p.pattern == slide ? of - 1 - step % of : p.pattern == ferrisWheel ? std::abs ((step + of - 1) % std::max (1, 2 * of - 2) - (of - 1)) : (int) (random() * (float) of) % of; };
        if (p.harmony == heldKeys)
        {
            int held[16], n = 0; for (int q = 0; q < 128 && n < 16; ++q) if (heldNow[(size_t) q]) held[n++] = q;
            if (n > 0) { const int at = place (n * 2); key = held[at % n] + 12 * (at / n); }
        }
        else if (p.harmony == octaves && p.pattern != popcornPop) key += upward[place (4)];
        else key += notes[p.harmony][p.pattern == popcornPop && random() < 0.4f ? 0 : place (places)];      // free popping keeps coming back to the key itself
        while (key > 112) key -= 12;
        while (key < 21) key += 12;

        const float env = v.loud[s] * std::exp (-0.55f * v.fall[s] * (float) v.at);                       // the kernels outlive the note a little
        const float moment = (float) v.at * (1 - 0.9f * p.scatter * random()), together = std::max (1.0f, (p.timing == freeTime ? p.kernels : 6.0f) * p.sizeMs * 0.001f);
        k->on = true; k->rack = v.rack[s]; k->fr = framesAt (k->rack, Rack::zoneOf (key), v.layer, v.between, moment); k->phase = random() * (frameSize - 1);
        k->inc = (float) (keyHz (key + p.wander * 0.01 * (random() * 2 - 1)) * frameSize / fs) * bend;
        k->len = std::max (64, (int) (p.sizeMs * 0.001 * fs * (1 + 0.4 * p.scatter * (random() - 0.5)))); k->pos = 0;
        k->delay = p.timing == freeTime ? 0 : (int) (p.scatter * p.scatter * random() * 0.06 * fs); k->snap = p.snap;
        const float pan = p.spread * (p.pattern == ferrisWheel ? (float) std::sin (step * pi / 6) : random() * 2 - 1);
        const float g = 1.15f * env * v.after * std::max (0.25f, v.rise) * std::sin (p.toss * 1.5707963f) / std::sqrt (together) * (1 - 0.35f * p.scatter * random());
        k->l = g * std::cos ((pan + 1) * 0.7853982f) * 1.41421356f; k->r = g * std::sin ((pan + 1) * 0.7853982f) * 1.41421356f;
        onPop (Pop { (std::uint8_t) key, (std::uint8_t) s, (std::int8_t) (pan * 100), (std::uint8_t) std::min (255.0f, 40 + 215 * env) });
    }

    void runKernel (Kernel& k, float* l, float* r, int m)
    {
        for (int n = 0; n < m; ++n)
        {
            if (k.delay > 0) { --k.delay; continue; }
            if (k.pos >= k.len) { k.on = false; return; }
            // smooth in and out; Snap moves the top of the hill towards the front, so the kernel lands with a knock
            const float x = (float) k.pos / (float) k.len, peak = 0.5f - 0.48f * k.snap, h = x < peak ? 0.5f * x / peak : 0.5f + 0.5f * (x - peak) / (1 - peak);
            float w = window[(size_t) (h * (float) windowSize)]; if (h > 0.5f && k.snap > 0) w *= 1 - k.snap * 0.6f * (h * 2 - 1);
            const int i = (int) k.phase; const float y = w * read (k.fr, i, (float) (k.phase - i));
            l[n] += y * k.l; r[n] += y * k.r; k.phase += k.inc; while (k.phase >= frameSize) k.phase -= frameSize; ++k.pos;
        }
    }

    // ---- amplifier, motion, room ----
    float tap (int c, float back) const
    {
        const float at = (float) write - back; const int i = (int) std::floor (at); const float a = at - (float) i;
        return line[(size_t) c][(size_t) (i & mask)] * (1 - a) + line[(size_t) c][(size_t) ((i + 1) & mask)] * a;
    }
    static double softly (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2 * a)) - 0.6931471805599453; }        // the integral of tanh
    float valve (float x, int c)                                                // tanh, averaged between samples, which keeps the folding down
    {
        const double d = x - last[(size_t) c], y = std::abs (d) < 1e-4 ? std::tanh (0.5 * (x + last[(size_t) c])) : (softly (x) - softly (last[(size_t) c])) / d;
        last[(size_t) c] = x; return (float) y;
    }
    void finish (float* l, float* r, int m, const Settings& p)
    {
        if (volume < 0) { volume = p.level; push = p.drive; shine = p.bright; wet = p.room; deep = 0; sum = p.motion; last = { 0.18f * push, 0.18f * push }; }
        const float ease = (float) (1 - std::exp (-m / (0.02 * fs))); volume += (p.level - volume) * ease; push += (p.drive - push) * ease; shine += (p.bright - shine) * ease; wet += (p.room - wet) * ease;
        const float deepTo = p.motion == sum ? std::min (1.0f, p.depth + wheel * (1 - p.depth)) * (p.motion == still ? 0.0f : 1.0f) : 0.0f; deep += (deepTo - deep) * ease;     // a new kind of motion fades in from none
        if (p.motion != sum && deep < 0.004f) sum = p.motion;
        const float g = 1 + 7 * push * push, back = 1 / (1 + (g - 1) * 0.72f), lean = 0.18f * push, high = std::pow (10.0f, shine / 20.0f) - 1, corner = (float) (1 - std::exp (-2 * pi * 1800 / fs));
        const double turn = p.speed / fs; const float rt = std::pow (10.0f, -3.0f * 0.048f / 1.5f), soft = (float) (1 - std::exp (-2 * pi * 4200 / fs));
        for (int n = 0; n < m; ++n)
        {
            float y[2] { l[n], r[n] };
            for (int c = 0; c < 2; ++c)
            {
                const auto q = (size_t) c;
                y[c] = (valve (y[c] * g + lean, c) - std::tanh (lean)) * back;
                tilt[q] += (y[c] - tilt[q]) * corner; y[c] += high * (y[c] - tilt[q]);
            }
            lfo += turn; if (lfo >= 1) lfo -= 1;
            const float wave = (float) std::sin (2 * pi * lfo);
            line[0][(size_t) (write & mask)] = y[0]; line[1][(size_t) (write & mask)] = y[1];
            if (sum == tremolo) { const float a = 1 - deep * 0.75f * (0.5f + 0.5f * wave); y[0] *= a; y[1] *= a; }
            else if (sum == swing) { const float s = std::tanh (wave * 1.8f) / 0.9468f; y[0] *= 1 - deep * 0.8f * (0.5f - 0.5f * s); y[1] *= 1 - deep * 0.8f * (0.5f + 0.5f * s); }
            else if (sum == chorus)
            {
                const float ms = (float) fs * 0.001f, w = (float) (lfo < 0.5 ? 4 * lfo - 1 : 3 - 4 * lfo), a = tap (0, ms * (5.5f + 1.9f * w)), b = tap (1, ms * (5.5f - 1.9f * w)), dry = 1 - 0.3f * deep;
                y[0] = dry * y[0] + 0.7f * deep * a; y[1] = dry * y[1] + 0.7f * deep * b;
            }
            write = (write + 1) & mask;

            // a small room: eight echoes that feed each other
            float o[8], total = 0; for (size_t i = 0; i < 8; ++i) { o[i] = hall[i][(size_t) hallAt[i]]; damp[i] += (o[i] - damp[i]) * soft; o[i] = damp[i] * rt; total += o[i]; }
            total *= 0.25f;
            for (size_t i = 0; i < 8; ++i) { hall[i][(size_t) hallAt[i]] = (i % 2 ? y[1] : y[0]) * 0.35f + o[i] - total; if (++hallAt[i] >= (int) hall[i].size()) hallAt[i] = 0; }
            y[0] += wet * (o[0] - o[2] + o[4] - o[6]); y[1] += wet * (o[1] - o[3] + o[5] - o[7]);
            for (int c = 0; c < 2; ++c)
            {   // no standing voltage, and a ceiling that only the loudest moments touch
                const auto q = (size_t) c; dc[q] += (y[c] - dc[q]) * (float) (2 * pi * 8 / fs); float z = (y[c] - dc[q]) * volume;
                const float a = std::abs (z); if (a > 0.7f) z = std::copysign (0.7f + 0.29f * std::tanh ((a - 0.7f) / 0.29f), z);
                (c ? r : l)[n] = z;
            }
        }
    }

    double fs = 48000; int hop = 576; std::array<float, windowSize + 2> window {};
    std::array<Voice, numVoices> voices; std::array<Kernel, numKernels> kernels; std::array<Slot, 2> slots; std::array<bool, 128> heldNow {};
    std::uint64_t count = 0; std::uint32_t seed = 0x2545F491u; bool pedal = false; float bend = 1, wheel = 0; double song = 0, lastBeat = 0;
    std::array<std::vector<float>, 2> line; int write = 0, sum = 0; double lfo = 0;
    std::array<std::vector<float>, 8> hall; std::array<int, 8> hallAt {}; std::array<float, 8> damp {};
    std::array<float, 2> swell {}, tilt {}, dc {}; std::array<double, 2> last {}; float volume = -1, push = 0, shine = 0, wet = 0, deep = 0;
};
}
