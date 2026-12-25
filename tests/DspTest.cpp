// The engine by itself: loading time, tuning, loudness, clicks, silence after a note, folding, and that patterns keep time.
#include "Popper.h"
#include <chrono>
#include <cstdio>
#include <map>
#if defined(__SSE__)
 #include <xmmintrin.h>
#endif
#include <string>
using namespace popcorn;

static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); ++fails; } } while (0)
using Clock = std::chrono::steady_clock;
static double ms (Clock::time_point a) { return std::chrono::duration<double, std::milli> (Clock::now() - a).count(); }

static std::shared_ptr<const Rack> rack (int k, double rate)            // each worked out once
{
    static std::map<std::pair<int, int>, std::shared_ptr<const Rack>> made; auto& r = made[{ k, (int) rate }]; if (r == nullptr) r = Rack::make (k, rate); return r;
}
struct Rig
{
    Popper p; Settings s; double fs; std::vector<float> l, r; std::vector<std::pair<size_t, Pop>> pops;
    Rig (int a, int b, double rate) : fs (rate) { p.prepare (rate); auto x = rack (a, rate), y = rack (b, rate); p.offer (0, x); p.offer (1, y); s.room = 0; s.drive = 0; s.level = 1; }
    void run (double seconds, int block = 256) { for (int left = (int) (seconds * fs); left > 0; left -= block) { const int n = std::min (block, left); const size_t at = l.size(); l.resize (at + (size_t) n); r.resize (at + (size_t) n); p.render (&l[at], &r[at], n, s, [&] (Pop q) { pops.push_back ({ at, q }); }); if (s.playing) s.beat += n / fs * s.bpm / 60; } }
};
static double level (const std::vector<float>& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / (double) (b - a)); }
static double tone (const std::vector<float>& x, size_t a, size_t n, double hz, double fs)      // strength of one frequency, Hann windowed
{
    const double dr = std::cos (2 * pi / (double) n), di = std::sin (2 * pi / (double) n), er = std::cos (2 * pi * hz / fs), ei = std::sin (2 * pi * hz / fs); double c = 0, s = 0, wr = 1, wi = 0, qr = 1, qi = 0; for (size_t i = 0; i < n; ++i) { const double v = (0.5 - 0.5 * wr) * x[a + i]; c += v * qr; s += v * qi; double z = wr * dr - wi * di; wi = wr * di + wi * dr; wr = z; z = qr * er - qi * ei; qi = qr * ei + qi * er; qr = z; }
    return 4 * std::sqrt (c * c + s * s) / (double) n;
}

int main()
{
#if defined(__SSE__)
    _mm_setcsr (_mm_getcsr() | 0x8040);                                       // as the plugin runs: tiny numbers count as nothing
#endif
    { const auto t = Clock::now(); for (int k = 0; k < numKeyboards; ++k) Rack::make (k, 48000); std::printf ("a keyboard is ready in %.0f ms, and takes %.0f MB of memory\n", ms (t) / numKeyboards, Rack::stride * numZones * numTouches * numFrames * 4 / 1e6); }
    for (int k = 0; k < numKeyboards; ++k)
    {
        const auto* name = keyboards()[(size_t) k].name; double loud = 0;
        for (double rate : { 44100.0, 48000.0, 96000.0 }) for (int key : { 28, 48, 60, 72, 96 })
        {
            Rig q (k, k, rate); q.p.noteOn (key, 0.8f); q.run (1.2); const double hz = keyHz (key); const auto a = (size_t) (0.4 * rate), n = (size_t) (0.7 * rate); double best = 0, at = 0;
            for (double c = -6; c <= 6; c += 1) { const double v = tone (q.l, a, n, hz * std::pow (2.0, c / 1200), rate); if (v > best) { best = v; at = c; } }
            CHECK (std::abs (at) <= 1 && best > 0, "%s key %d at %.0f: %.0f cents off", name, key, rate, at);
            float top = 0; for (float x : q.l) { CHECK (std::isfinite (x), "not a number"); top = std::max (top, std::abs (x)); } CHECK (top < 1 && top > 0.02, "%s key %d peak %.3f", name, key, top);
        }
        for (int key : { 48, 60, 72 }) { Rig q (k, k, 48000); q.p.noteOn (key, 0.8f); q.run (0.5); loud += 20 * std::log10 (level (q.l, 0, 24000)) / 3; }
        double soft; { Rig q (k, k, 48000); q.p.noteOn (60, 0.25f); q.run (0.5); soft = 20 * std::log10 (level (q.l, 0, 24000)); }
        std::printf ("%-24s %6.1f dB, softly %6.1f dB\n", name, loud, soft);
        CHECK (std::abs (loud + 21) < 1.0, "%s is not as loud as the others: %.1f", name, loud);
        {   // how the harmonics go with touch and time: what makes it bark
            for (float t : { 0.25f, 0.6f, 1.0f }) { Rig q (k, k, 48000); q.p.noteOn (48, t); q.run (2.2); std::printf ("   touch %.2f, C3, harmonics 2 to 6:", t); for (size_t a : { (size_t) 2400, (size_t) 72000 }) { const double f = tone (q.l, a, 9600, keyHz (48), 48000); for (int h = 2; h <= 6; ++h) std::printf (" %5.0f", 20 * std::log10 (tone (q.l, a, 9600, keyHz (48) * h, 48000) / f + 1e-9)); std::printf (a < 9999 ? "  |" : "\n"); } }
        }
        {   // a released key goes quiet, and nothing stays stuck
            Rig q (k, k, 48000); q.p.noteOn (60, 0.9f); q.run (0.5); q.p.noteOff (60); q.run (1.5); CHECK (level (q.l, 72000, 96000) < 1e-5, "%s rings on", name); CHECK (q.p.sounding() == 0, "%s voice stuck", name);
            q.p.setPedal (true); q.p.noteOn (60, 0.9f); q.p.noteOff (60); q.run (0.5); CHECK (q.p.sounding() == 1, "pedal holds"); q.p.setPedal (false); q.run (1); CHECK (q.p.sounding() == 0, "pedal lets go");
        }
        {   // folding: the highest octave, everything that is not a harmonic
            Rig q (k, k, 48000); q.p.noteOn (100, 1.0f); q.run (1.2); double worst = 0; const double hz = keyHz (100);
            for (double f = 100; f < 20000; f += 90) { if (std::abs (f / hz - std::round (f / hz)) * hz < 60) continue; worst = std::max (worst, tone (q.l, 28800, 24000, f, 48000)); }
            const double d = 20 * std::log10 (worst / tone (q.l, 28800, 24000, hz, 48000)); CHECK (d < -70, "%s folds at %.0f dB", name, d);
        }
    }
    {   // the patterns, in time with the song, at every buffer size
        for (int block : { 64, 441, 1024 }) { Rig q (0, 2, 48000); q.s.toss = 1; q.s.timing = sixteenth; q.s.scatter = 0; q.s.pattern = escalator; q.s.harmony = majorChord; q.s.playing = true; q.p.noteOn (48, 0.8f); q.run (4, block);
            CHECK (q.pops.size() >= 32 && q.pops.size() <= 33, "%d sixteenths in two bars", (int) q.pops.size()); CHECK (q.pops[1].second.key == 52 && q.pops[2].second.key == 55, "the escalator goes up"); }
        Rig q (0, 2, 48000); q.s.toss = 1; q.s.kernels = 20; q.s.blend = 0.5f; q.p.noteOn (48, 0.8f); q.run (5); int second = 0; for (auto& x : q.pops) second += x.second.which; std::printf ("free popping: %.1f kernels a second (20 asked), %.0f%% from the second keyboard\n", q.pops.size() / 5.0, 100.0 * second / q.pops.size());
        CHECK (q.pops.size() > 70 && q.pops.size() < 130, "kernels a second"); q.p.noteOff (48); q.run (4); CHECK (q.p.sounding() == 0 && q.p.popping() == 0, "the kettle empties"); CHECK (level (q.l, q.l.size() - 9600, q.l.size()) < 1e-5, "silence at the end");
    }
    {   // loudness hardly moves from the instrument to the popcorn
        double d[3]; int i = 0; for (float t : { 0.0f, 0.5f, 1.0f }) { Rig q (1, 1, 48000); q.s.toss = t; for (int k : { 48, 55, 60, 64 }) q.p.noteOn (k, 0.7f); q.run (3); d[i++] = 10 * std::log10 (std::pow (level (q.l, 0, 144000), 2) + std::pow (level (q.r, 0, 144000), 2)); }
        std::printf ("Toss at 0, 50 and 100%%: %.1f, %.1f, %.1f dB\n", d[0], d[1], d[2]); CHECK (std::abs (d[1] - d[0]) < 4 && std::abs (d[2] - d[0]) < 4, "Toss changes the loudness");
    }
    {   // clicks: a slow, soft sine-like note must never jump, not on a repeated key, a stolen voice or a new keyboard
        Rig q (0, 0, 48000); q.s.toss = 0.5f; for (int i = 0; i < 60; ++i) { q.p.noteOn (36 + (i * 7) % 30, 0.5f); if (i % 3 == 0) q.p.noteOff (36 + ((i - 2) * 7) % 30); auto n = rack (i % 4, 48000); if (i % 10 == 9) q.p.offer (i % 2, n); q.run (0.07); }
        float jump = 0; for (size_t i = 1; i < q.l.size(); ++i) jump = std::max (jump, std::abs (q.l[i] - q.l[i - 1])); std::printf ("biggest step between two samples while everything changes: %.3f\n", jump); CHECK (jump < 0.25f, "a click");
    }
    for (float t : { 0.0f, 1.0f })
    {   // the cost
        Rig q (1, 3, 48000); q.s.toss = t; q.s.blend = 0.5f; q.s.kernels = 30; q.s.sizeMs = 300; q.s.motion = chorus; q.s.room = 0.3f; q.s.drive = 0.4f; for (int i = 0; i < 10; ++i) q.p.noteOn (40 + i * 4, 0.8f); q.l.reserve (500000); q.r.reserve (500000);
        const auto a = Clock::now(); q.run (8, 128); std::printf ("ten held notes from two keyboards, Toss at %.0f%%: %.2f%% of one core\n", t * 100, ms (a) / 80);
    }
    std::printf (fails ? "%d FAILURES\n" : "All engine tests passed\n", fails); return fails ? 1 : 0;
}
