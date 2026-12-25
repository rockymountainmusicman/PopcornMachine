#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <memory>
#include <vector>

// The keyboards, without a single recording. Each one is a short recipe for how the instrument makes its wave: a tine in front of a
// magnetic pickup, or a reed beside a charged plate. From that
// recipe a Rack works out single cycles ("frames") for every key, three strengths of touch and twelve moments in the life
// of a note. That takes a fraction of a second, and the grain engine (Popper.h) reads its grains from them.
namespace popcorn
{
constexpr double pi = 3.14159265358979323846;
constexpr int frameSize = 2048, numFrames = 12, numTouches = 3, lowKey = 20, keyStep = 1, numZones = 100;

// when in a note each frame is taken, in seconds
constexpr std::array<float, numFrames> frameTime { 0.0f, 0.012f, 0.03f, 0.065f, 0.13f, 0.25f, 0.45f, 0.8f, 1.5f, 2.8f, 5.0f, 9.0f };

enum Motion { still, tremolo, swing, chorus, numMotions };
enum Kind { tine, reed };

struct Spark { float ratio, level, decay; };                        // a ringing overtone that belongs to no harmonic, or a percussion tone

struct Keyboard
{
    const char* name; const char* era; const char* about;
    Kind kind; float a, b, c;                                       // the recipe's own numbers
    float attack, release;                                          // seconds
    float decayLow, decayHigh, sustain;                             // time to fall 60 dB at the lowest and highest keys (0 = holds), and the level it falls to
    int streams; float cents;                                       // how many strings or oscillators, and how far apart
    float touch;                                                    // 0: every note as loud, 1: full piano touch
    Spark spark[2]; float click, clickTone;                         // the knock of the key: level, brightness
    Motion motion; float speed, depth, drive;                       // how it is usually heard
    float trimDb;
};

constexpr int numKeyboards = 4;
// Decay times follow the Q measured on a 1974 instrument (G. Shear, UC Santa Barbara, 2011), somewhat shortened for the pull of the pickup.
// The tines' ringing overtones sit at 7.11 and 20.25 times the note, as measured by others and quoted by T. Soenderbo (Aalborg, 2024).
inline const std::array<Keyboard, numKeyboards>& keyboards()
{
    static const std::array<Keyboard, numKeyboards> k { {
      { "Rhodeo Suitcase '71", "The Rhodeo", "Tine piano: warm and round, with its stereo tremolo",
        tine, 0.27f, 0.62f, 1.0f,  0.0012f, 0.11f, 20, 2.4f, 0,  1, 0, 0.9f,  { { 7.11f, 0.13f, 0.40f }, { 20.25f, 0.030f, 0.05f } }, 0.10f, 0.10f,  swing, 4.2f, 0.55f, 0.15f, -2.1f },
      { "Rhodeo Stage '75", "The Rhodeo", "Tine piano straight from the pickups: more bell, more bark",
        tine, 0.27f, 0.85f, 0.95f,  0.0009f, 0.09f, 18, 2.0f, 0,  1, 0, 0.95f, { { 7.11f, 0.19f, 0.34f }, { 20.25f, 0.060f, 0.05f } }, 0.08f, 0.16f,  still, 4.0f, 0.3f, 0.10f, -1.7f },
      { "Whirly Bird '62", "The Whirly Bird", "Reed piano, the early kind: dark, thick and a little dirty",
        reed, 0.52f, 0, 3200,  0.0012f, 0.08f, 11, 1.2f, 0,  1, 0, 0.9f,  { { 6.3f, 0.07f, 0.09f }, { 17.6f, 0.015f, 0.03f } }, 0.10f, 0.12f,  tremolo, 5.4f, 0.25f, 0.50f, -0.9f },
      { "Whirly Bird '74", "The Whirly Bird", "Reed piano, the famous one: bright, hollow and quick to growl",
        reed, 0.62f, 0, 6500,  0.0008f, 0.07f, 10, 1.0f, 0,  1, 0, 0.95f, { { 6.3f, 0.09f, 0.08f }, { 17.6f, 0.025f, 0.03f } }, 0.08f, 0.20f,  tremolo, 5.6f, 0.45f, 0.20f, -0.4f },
    } };
    return k;
}

// ---------------------------------------------------------------- a small FFT
class Fft
{
public:
    using C = std::complex<float>;
    explicit Fft (int size) : n (size), turn ((size_t) size), rev ((size_t) size)
    {
        for (int len = 2; len <= n; len <<= 1) for (int k = 0; k < len / 2; ++k) turn[(size_t) (len / 2 + k)] = C ((float) std::cos (2 * pi * k / len), (float) std::sin (2 * pi * k / len));
        for (int i = 0, j = 0; i < n; ++i) { rev[(size_t) i] = j; int m = n / 2; while (m >= 1 && (j & m)) { j ^= m; m >>= 1; } j |= m; }
    }
    void run (C* x, bool inverse) const
    {
        const float sign = inverse ? 1.0f : -1.0f;
        for (int i = 0; i < n; ++i) if (i < rev[(size_t) i]) std::swap (x[i], x[rev[(size_t) i]]);
        for (int len = 2; len <= n; len <<= 1)
        {
            const C* w = turn.data() + len / 2;
            for (int i = 0; i < n; i += len)
                for (int k = 0; k < len / 2; ++k)
                {
                    const C a = x[i + k], q = x[i + k + len / 2]; const float wr = w[k].real(), wi = sign * w[k].imag();
                    const C t (q.real() * wr - q.imag() * wi, q.real() * wi + q.imag() * wr); x[i + k] = a + t; x[i + k + len / 2] = a - t;
                }
        }
    }
private:
    int n; std::vector<C> turn; std::vector<int> rev;
};

inline double keyHz (double key) { return 440.0 * std::pow (2.0, (key - 69.0) / 12.0); }

inline float quirk (int key, int salt) { auto h = (std::uint32_t) (key * 7349 + salt * 91193); h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return (float) (h % 2001) / 1000.0f - 1.0f; }   // -1 to 1, always the same for the same key

// ---------------------------------------------------------------- one keyboard, worked out
struct Rack
{
    int keyboard = 0; double rate = 48000;
    std::vector<float> data;                                        // [zone][touch][frame][frameSize + 1]
    static constexpr size_t stride = frameSize + 1;
    const float* frame (int zone, int touch, int f) const { return data.data() + (size_t) (((zone * numTouches) + touch) * numFrames + f) * stride; }
    static int zoneOf (double key) { return std::clamp ((int) std::lround ((key - lowKey) / keyStep), 0, numZones - 1); }

    static std::shared_ptr<const Rack> make (int which, double rate)
    {
        constexpr int cycle = 512; static const Fft in (cycle), out (frameSize);          // a cycle is worked out in 512 points: 255 harmonics are plenty here
        auto r = std::make_shared<Rack>(); r->keyboard = std::clamp (which, 0, numKeyboards - 1); r->rate = rate;
        r->data.resize ((size_t) (numZones * numTouches * numFrames) * stride);
        const auto& k = keyboards()[(size_t) r->keyboard];
        std::array<float, cycle> sine, cosine; for (int i = 0; i < cycle; ++i) { sine[(size_t) i] = (float) std::sin (2 * pi * i / cycle); cosine[(size_t) i] = (float) std::cos (2 * pi * i / cycle); }
        std::array<Fft::C, cycle> x; std::array<Fft::C, frameSize> y; std::array<float, cycle / 2> pass {};
        for (int z = 0; z < numZones; ++z)
        {
            const int key = lowKey + z * keyStep; const double hz = keyHz (key);
            // room for two semitones of bend, below what the converter can carry
            const int top = std::clamp ((int) (std::min (19000.0, rate * 0.46) / (hz * 1.13)), 1, cycle / 2 - 1);
            for (int n = 1; n <= top; ++n) pass[(size_t) n] = (float) (colour (k, hz * n) * (n > top * 0.85 ? 0.5 + 0.5 * std::cos (pi * (n - top * 0.85) / (top * 0.15 + 1)) : 1.0));
            for (int t = 0; t < numTouches; ++t)
                for (int f = 0; f < numFrames; f += 2)                             // two frames at a time, one in the real half and one in the imaginary
                {
                    cook (k, key, 0.15 + 0.85 * t / (numTouches - 1.0), frameTime[(size_t) f], frameTime[(size_t) f + 1], sine, cosine, x); in.run (x.data(), false);
                    double p1 = 0, p2 = 0; y.fill ({}); std::array<Fft::C, cycle / 2> a, b;
                    for (int n = 1; n <= top; ++n)
                    {
                        const Fft::C u = x[(size_t) n], v = std::conj (x[(size_t) (cycle - n)]), d = u - v; const float g = pass[(size_t) n];
                        a[(size_t) n] = (u + v) * (0.5f * g); b[(size_t) n] = Fft::C (d.imag(), -d.real()) * (0.5f * g); p1 += 2 * std::norm (a[(size_t) n]); p2 += 2 * std::norm (b[(size_t) n]);
                    }
                    const float g1 = (float) (0.25 / std::sqrt (p1 + 1e-20)), g2 = (float) (0.25 / std::sqrt (p2 + 1e-20));       // every frame equally strong: loudness is the engine's job
                    for (int n = 1; n <= top; ++n)
                    {
                        const Fft::C u = a[(size_t) n] * g1, v = b[(size_t) n] * g2, iv (-v.imag(), v.real()), cu = std::conj (u), cv = std::conj (v), icv (-cv.imag(), cv.real());
                        y[(size_t) n] = u + iv; y[(size_t) (frameSize - n)] = cu + icv;
                    }
                    out.run (y.data(), true);
                    auto* one = r->data.data() + (size_t) (((z * numTouches) + t) * numFrames + f) * stride; auto* two = one + stride;
                    for (int n = 0; n < frameSize; ++n) { one[n] = y[(size_t) n].real(); two[n] = y[(size_t) n].imag(); }
                    one[frameSize] = one[0]; two[frameSize] = two[0];
                }
        }
        return r;
    }

private:
    // One cycle of the pickup's voltage at two moments in the note. No two keys are set up quite alike, as on the real thing.
    static void cook (const Keyboard& k, int key, double touch, double t1, double t2, const std::array<float, 512>& sine, const std::array<float, 512>& cosine, std::array<Fft::C, 512>& x)
    {
        const double hz = keyHz (key), low = std::clamp (std::log2 (2400.0 / hz) / 5.5, 0.0, 1.0);           // 1 in the bass, 0 at the top
        const double odd = quirk (key, 1), strong = 1 + 0.07 * quirk (key, 2);
        if (k.kind == tine)
        {   // voltage = change of flux. The field weakens with the cube of the distance; the tine rests a little off the pickup's axis (a), at a distance c
            const double fast = 0.30 + 1.0 * (1 - low), most = k.b * strong * (0.06 + 0.94 * std::pow (touch, 1.3)) * (0.10 + 1.0 * low);
            const auto rest = (float) (k.a * (1 + 0.16 * odd) / k.c), s1 = (float) ((most * std::exp (-t1 * fast) + 0.01) / k.c), s2 = (float) ((most * std::exp (-t2 * fast) + 0.01) / k.c);
            auto volt = [] (float u, float c) { const float q = 1 + u * u; return u / (q * q * std::sqrt (q)) * c; };
            for (size_t i = 0; i < x.size(); ++i) x[i] = { volt (rest + s1 * sine[i], cosine[i]), volt (rest + s2 * sine[i], cosine[i]) };
        }
        else
        {   // voltage = change of capacitance, which rises steeply as the reed nears its plate. a is how near it may come
            const double most = std::min (0.86, k.a * strong * (0.08 + 1.05 * std::pow (touch, 1.2)) * (0.30 + 0.85 * low)), fast = 0.5 + 1.3 * (1 - low);
            const auto s1 = (float) (most * std::exp (-t1 * fast) + 0.02 + 0.01 * odd), s2 = (float) (most * std::exp (-t2 * fast) + 0.02 + 0.01 * odd);
            auto volt = [] (float s, float y, float c) { const float gap = 1 - s * y; return c / (gap * gap); };
            for (size_t i = 0; i < x.size(); ++i) x[i] = { volt (s1, sine[i], cosine[i]), volt (s2, sine[i], cosine[i]) };
        }
    }
    // what the amplifier behind it lets through
    static double colour (const Keyboard& k, double f)
    {
        const double lows = k.kind == reed ? f * f / (f * f + 110.0 * 110.0) : f / std::sqrt (f * f + 45.0 * 45.0), top = k.kind == reed ? k.c : 7500.0;
        return lows / std::sqrt (1 + std::pow (f / top, 4));
    }
};
}
