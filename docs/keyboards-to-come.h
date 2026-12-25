#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <memory>
#include <vector>

// The keyboards, without a single recording. Each one is a short recipe for how the instrument makes its wave: a tine in front of a
// pickup, a reed beside a charged plate, drawbars, a string struck against an anvil, oscillators through a falling filter. From that
// recipe a Rack works out single cycles ("frames") for every second key, three strengths of touch and twelve moments in the life
// of a note. That takes a fraction of a second, and the grain engine (Popper.h) reads its grains from them.
namespace popcorn
{
constexpr double pi = 3.14159265358979323846;
constexpr int frameSize = 2048, numFrames = 12, numTouches = 3, lowKey = 12, keyStep = 2, numZones = 55;
constexpr int half = frameSize / 2;

// when in a note each frame is taken, in seconds
constexpr std::array<float, numFrames> frameTime { 0.0f, 0.012f, 0.03f, 0.065f, 0.13f, 0.25f, 0.45f, 0.8f, 1.5f, 2.8f, 5.0f, 9.0f };

enum Motion { still, tremolo, swing, chorus, ensemble, rotary, vibrato, numMotions };
enum Kind { harpsichord, pipes, grand, celesta, novachord, tonewheel, reed, tine, transistor, tapeFlute, clavinet, ladder, strings, brass, junoPoly, fm, airPad, housePiano, superSaw };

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

constexpr int numKeyboards = 25;
inline const std::array<Keyboard, numKeyboards>& keyboards()
{
    static const std::array<Keyboard, numKeyboards> k { {
      // name                    era                    about
      { "Antwerp 1640",        "Before Electricity", "Harpsichord: two sets of plucked strings",      harpsichord, 0.12f, 0, 0,      0.0008f, 0.07f, 9, 1.6f, 0,     2, 1.0f, 0.10f, { {}, {} }, 0.10f, 0.7f,                         still, 0, 0, 0, 0 },
      { "Leipzig 1720",        "Before Electricity", "Pipe organ: a full principal chorus",          pipes, 0, 0, 0,                0.045f, 0.16f, 0, 0, 1,        2, 2.2f, 0.0f, { {}, {} }, 0.05f, 0.4f,                          still, 0, 0, 0, 0 },
      { "Paris 1886",          "Before Electricity", "Celesta: small hammers on steel plates",       celesta, 0, 0, 0,              0.0012f, 0.35f, 5, 1.2f, 0,    1, 0, 0.8f, { { 4.02f, 0.25f, 0.35f }, { 10.4f, 0.06f, 0.05f } }, 0.03f, 0.3f, still, 0, 0, 0, 0 },
      { "Vienna 1890",         "Before Electricity", "Concert grand piano",                          grand, 0.125f, 1, 0,           0.0014f, 0.14f, 16, 1.6f, 0,   3, 0.9f, 1.0f, { {}, {} }, 0.05f, 0.15f,                          still, 0, 0, 0, 0 },
      { "Chicago '39",         "Tubes and Wheels",   "The first big tube synthesizer",               novachord, 0, 0, 0,            0.03f, 0.35f, 14, 7, 0.25f,    2, 3, 0.2f, { {}, {} }, 0, 0,                                    vibrato, 5.6f, 0.35f, 0.1f, 0 },
      { "Chicago '55 Jazz",    "Tubes and Wheels",   "Tonewheel organ: three drawbars and percussion", tonewheel, 0, 0, 0,          0.002f, 0.02f, 0, 0, 1,        1, 0, 0.0f, { { 3.0f, 0.8f, 0.45f }, {} }, 0.07f, 0.8f,           rotary, 0.8f, 0.7f, 0.15f, 0 },
      { "Chicago '55 Full",    "Tubes and Wheels",   "Tonewheel organ: every drawbar pulled out",    tonewheel, 1, 0, 0,            0.002f, 0.02f, 0, 0, 1,        1, 0, 0.0f, { {}, {} }, 0.08f, 0.8f,                              rotary, 6.7f, 0.8f, 0.4f, 0 },
      { "Corinth '56",         "Electric Pianos",    "Reed piano with a tube amplifier",             reed, 0.62f, 0.30f, 0,         0.0010f, 0.09f, 9, 1.3f, 0,    1, 0, 0.9f, { { 6.3f, 0.10f, 0.10f }, {} }, 0.03f, 0.2f,            tremolo, 5.2f, 0.25f, 0.45f, 0 },
      { "Corinth '74",         "Electric Pianos",    "Reed piano with its own vibrato",              reed, 0.80f, 0.10f, 0,         0.0008f, 0.08f, 8, 1.1f, 0,    1, 0, 0.9f, { { 6.3f, 0.12f, 0.08f }, {} }, 0.03f, 0.3f,            tremolo, 5.8f, 0.45f, 0.2f, 0 },
      { "Fullerton Suitcase '71", "Electric Pianos", "Tine piano, warm, swaying from side to side",  tine, 0.34f, 0.55f, 0.35f,     0.0012f, 0.13f, 14, 2.4f, 0,   1, 0, 0.9f, { { 6.27f, 0.16f, 0.32f }, { 17.5f, 0.03f, 0.04f } }, 0.02f, 0.15f, swing, 4.2f, 0.55f, 0.15f, 0 },
      { "Fullerton Stage '75", "Electric Pianos",    "Tine piano straight from the pickups",         tine, 0.24f, 0.75f, 0.55f,     0.0010f, 0.11f, 13, 2.2f, 0,   1, 0, 0.95f, { { 6.27f, 0.20f, 0.28f }, { 17.5f, 0.04f, 0.04f } }, 0.02f, 0.2f, still, 0, 0, 0.1f, 0 },
      { "Fullerton 88 '77",    "Electric Pianos",    "The full 88 keys, deep lows and a hard bark",  tine, 0.20f, 0.95f, 0.65f,     0.0010f, 0.12f, 16, 2.0f, 0,   1, 0, 1.0f, { { 6.27f, 0.18f, 0.30f }, { 17.5f, 0.05f, 0.05f } }, 0.025f, 0.2f, chorus, 0.5f, 0.35f, 0.25f, 0 },
      { "Fullerton Two '80",   "Electric Pianos",    "The second series: glassy and bell-like",      tine, 0.10f, 0.70f, 0.45f,     0.0008f, 0.11f, 12, 2.4f, 0,   1, 0, 0.9f, { { 6.27f, 0.34f, 0.42f }, { 17.5f, 0.08f, 0.06f } }, 0.02f, 0.25f, chorus, 0.7f, 0.45f, 0.05f, 0 },
      { "Trossingen '72",      "Electric Pianos",    "Strings slapped on an anvil: all funk",        clavinet, 0.17f, 0.08f, 0,     0.0006f, 0.035f, 7, 1.4f, 0,   1, 0, 0.7f, { {}, {} }, 0.06f, 0.5f,                                 still, 0, 0, 0.3f, 0 },
      { "Dartford '62",        "Combo Organs and Tape", "Transistor organ, bright and reedy",        transistor, 0, 0, 0,           0.002f, 0.015f, 0, 0, 1,       1, 0, 0.0f, { {}, {} }, 0.04f, 0.9f,                              vibrato, 6.4f, 0.3f, 0.2f, 0 },
      { "Ancona '65",          "Combo Organs and Tape", "Italian combo organ with a nasal edge",     transistor, 1, 0, 0,           0.002f, 0.015f, 0, 0, 1,       1, 0, 0.0f, { {}, {} }, 0.03f, 0.9f,                              vibrato, 6.8f, 0.45f, 0.25f, 0 },
      { "Birmingham '63",      "Combo Organs and Tape", "Tape keyboard: three breathy flutes",       tapeFlute, 0, 0, 0,            0.05f, 0.12f, 0, 0, 1,         3, 7, 0.0f, { {}, {} }, 0.05f, 0.35f,                             vibrato, 4.6f, 0.3f, 0.1f, 0 },
      { "Trumansburg '70",     "Synthesizers",       "Three fat oscillators through a ladder filter", ladder, 0.55f, 0.35f, 4.2f,   0.002f, 0.12f, 0, 0, 1,        3, 5, 0.5f, { {}, {} }, 0, 0,                                    still, 0, 0, 0.25f, 0 },
      { "Bodegraven '74",      "Synthesizers",       "The string machine of disco and soft rock",    strings, 0, 0, 0,              0.12f, 0.6f, 0, 0, 1,          2, 4, 0.0f, { {}, {} }, 0, 0,                                    ensemble, 0.6f, 0.8f, 0, 0 },
      { "San Jose '78",        "Synthesizers",       "Five-voice brass with a slow swell",           brass, 0.8f, 0.4f, 0.8f,       0.015f, 0.25f, 0, 0, 1,        2, 9, 0.4f, { {}, {} }, 0, 0,                                    still, 0, 0, 0.1f, 0 },
      { "Osaka '82",           "Synthesizers",       "One oscillator, one sub, one famous chorus",   junoPoly, 0.6f, 0.2f, 1.5f,    0.004f, 0.4f, 0, 0, 1,         1, 0, 0.2f, { {}, {} }, 0, 0,                                    chorus, 0.51f, 0.8f, 0, 0 },
      { "Hamamatsu '83",       "Synthesizers",       "The digital electric piano of every ballad",   fm, 1.5f, 1.1f, 0,             0.001f, 0.18f, 12, 2.2f, 0,    2, 3, 0.9f, { {}, {} }, 0, 0,                                    chorus, 0.6f, 0.4f, 0, 0 },
      { "Osaka '87",           "Synthesizers",       "Breathy attack, then a wide digital pad",      airPad, 0, 0, 0,               0.06f, 0.9f, 0, 0, 1,          3, 8, 0.3f, { { 4.0f, 0.12f, 0.6f }, {} }, 0.16f, 0.5f,           chorus, 0.4f, 0.6f, 0, 0 },
      { "Tokyo '88",           "Synthesizers",       "The bright piano of early house records",      housePiano, 0.10f, 1.8f, 0,    0.0008f, 0.09f, 7, 1.2f, 0,    2, 2.5f, 0.6f, { {}, {} }, 0.05f, 0.4f,                         still, 0, 0, 0.1f, 0 },
      { "Osaka '96",           "Synthesizers",       "Seven saws side by side: the trance lead",     superSaw, 0, 0, 0,             0.003f, 0.25f, 0, 0, 1,        7, 22, 0.2f, { {}, {} }, 0, 0,                                   still, 0, 0, 0, 0 },
    } };
    return k;
}

// ---------------------------------------------------------------- a small FFT
class Fft
{
public:
    using C = std::complex<float>;
    Fft() { for (int i = 0; i < half; ++i) turn[(size_t) i] = C ((float) std::cos (2 * pi * i / frameSize), (float) std::sin (2 * pi * i / frameSize));
            for (int i = 0, j = 0; i < frameSize; ++i) { rev[(size_t) i] = j; int m = half; while (m >= 1 && (j & m)) { j ^= m; m >>= 1; } j |= m; } }
    void run (std::array<C, frameSize>& x, bool inverse) const
    {
        for (int i = 0; i < frameSize; ++i) if (i < rev[(size_t) i]) std::swap (x[(size_t) i], x[(size_t) rev[(size_t) i]]);
        for (int len = 2; len <= frameSize; len <<= 1)
            for (int i = 0; i < frameSize; i += len)
                for (int k = 0, step = frameSize / len; k < len / 2; ++k)
                {
                    const C w = inverse ? turn[(size_t) (k * step)] : std::conj (turn[(size_t) (k * step)]);
                    const C a = x[(size_t) (i + k)], q = x[(size_t) (i + k + len / 2)], b (q.real() * w.real() - q.imag() * w.imag(), q.real() * w.imag() + q.imag() * w.real());
                    x[(size_t) (i + k)] = a + b; x[(size_t) (i + k + len / 2)] = a - b;
                }
    }
private:
    std::array<C, half> turn; std::array<int, frameSize> rev;
};

inline double keyHz (double key) { return 440.0 * std::pow (2.0, (key - 69.0) / 12.0); }

// The organs and some synths have tones an octave below the key, so their cycle is two periods of the key long.
inline double periodsPerCycle (Kind k) { return k == pipes || k == tonewheel || k == transistor || k == ladder || k == junoPoly || k == novachord ? 2.0 : 1.0; }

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
        static const Fft fft;
        auto r = std::make_shared<Rack>(); r->keyboard = std::clamp (which, 0, numKeyboards - 1); r->rate = rate;
        r->data.resize ((size_t) (numZones * numTouches * numFrames) * stride);
        std::array<Fft::C, frameSize> x;
        for (int z = 0; z < numZones; ++z)
        {
            const double key = lowKey + z * keyStep, hz = keyHz (key), base = hz / periodsPerCycle (keyboards()[(size_t) r->keyboard].kind);
            // room for the higher key of the pair and a whole step of bend, below what the converter can carry
            const int top = std::clamp ((int) (std::min (19000.0, rate * 0.46) / (base * 1.19)), 1, half - 1);
            for (int t = 0; t < numTouches; ++t)
                for (int f = 0; f < numFrames; ++f)
                {
                    const bool spectrum = cook (keyboards()[(size_t) r->keyboard], hz, 0.15 + 0.85 * t / (numTouches - 1.0), frameTime[(size_t) f], x);
                    if (! spectrum) { fft.run (x, false); for (auto& v : x) v /= (float) frameSize; }
                    x[0] = 0; x[half] = 0; double power = 0;
                    for (int n = 1; n < half; ++n)
                    {
                        const double fade = n > top ? 0.0 : n > top * 0.85 ? 0.5 + 0.5 * std::cos (pi * (n - top * 0.85) / (top * 0.15 + 1)) : 1.0;
                        x[(size_t) n] *= (float) fade; x[(size_t) (frameSize - n)] = std::conj (x[(size_t) n]); power += 2.0 * std::norm (x[(size_t) n]);
                    }
                    const float g = power > 1e-18 ? (float) (0.25 / std::sqrt (power)) : 0.0f;         // every frame equally strong: loudness is the engine's job
                    fft.run (x, true);
                    auto* out = r->data.data() + (size_t) (((z * numTouches) + t) * numFrames + f) * stride;
                    for (int n = 0; n < frameSize; ++n) out[n] = x[(size_t) n].real() * g;
                    out[frameSize] = out[0];
                }
        }
        return r;
    }

private:
    // One cycle at a moment in the note. Fills x with the wave (returns false) or its harmonics (true, with x[n] for n < half).
    static bool cook (const Keyboard& k, double hz, double touch, double t, std::array<Fft::C, frameSize>& x)
    {
        const double low = std::clamp (std::log2 (2000.0 / hz) / 5.0, 0.0, 1.0);           // 1 in the bass, 0 at the top
        x.fill ({});
        auto put = [&] (int n, double amp, double phase = -pi / 2) { if (n > 0 && n < half) x[(size_t) n] += Fft::C ((float) (amp * std::cos (phase)), (float) (amp * std::sin (phase))); };
        auto wave = [&] (auto&& fn) { for (int i = 0; i < frameSize; ++i) x[(size_t) i] = (float) fn (2 * pi * i / frameSize); return false; };
        // a four-pole lowpass with resonance, as loud as it lets each harmonic through
        auto filter = [] (double f, double cut, double q) { const double w = f / cut; const std::complex<double> s (1, w), s4 = s * s * s * s; return std::abs ((1.0 + 0.5 * q) / (s4 + q)); };
        const int most = (int) std::min (900.0, 20000.0 / (hz / periodsPerCycle (k.kind)));

        switch (k.kind)
        {
            case tine:                                              // the tine swings past the pickup, off centre by a, as wide as the touch and the bass allow
            {
                const double swingBy = (k.b * (0.18 + 0.82 * touch) * (0.35 + 0.95 * low)) * std::exp (-t * (0.35 + 1.1 * (1 - low))) + 0.02, w = k.c;
                return wave ([&] (double p) { const double y = k.a + swingBy * std::sin (p), u = 1 + y * y / (w * w); return y / (u * u) * std::cos (p); });
            }
            case reed:                                              // the reed comes close to its plate: the nearer, the sharper the peak
            {
                const double s = std::min (0.93, k.a * (0.22 + 0.86 * touch) * (0.55 + 0.6 * low)) * std::exp (-t * (0.7 + 1.4 * (1 - low))) + 0.05, soft = k.b;
                return wave ([&] (double p) { const double y = std::sin (p); return 1.0 / (1.0 - s * y) + soft * y; });
            }
            case fm:                                                // two pairs of sine waves, the second fourteen times as fast
            {
                const double body = k.a * (0.25 + 0.9 * touch) * std::exp (-t * 1.1) * (0.5 + 0.6 * low), ting = k.b * touch * std::exp (-t * 7.0) * (0.4 + 0.6 * low);
                return wave ([&] (double p) { return std::sin (p + body * std::sin (p)) + 0.55 * std::sin (p + ting * std::sin (14 * p)); });
            }
            case tonewheel:
            {
                static constexpr int at[9] { 1, 3, 2, 4, 6, 8, 10, 12, 16 };            // 16, 5 1/3, 8, 4, 2 2/3, 2, 1 3/5, 1 1/3 and 1 foot
                static constexpr double jazz[9] { 1, 1, 1, 0.02, 0.02, 0.01, 0.01, 0.005, 0.005 }, full[9] { 1, 0.8, 1, 0.8, 0.7, 0.65, 0.5, 0.5, 0.75 };
                for (int i = 0; i < 9; ++i)
                {
                    double f = hz * at[i] / 2; int n = at[i]; while (f > 5900) { f /= 2; if (n % 2) break; n /= 2; }      // the wheels end at 5.9 kHz and fold back
                    const double amp = (k.a > 0.5 ? full : jazz)[i]; put (n, amp, 0.7 * i); put (n * 2, amp * 0.02, i); put (n * 3, amp * 0.012, 2.0 * i);
                }
                return true;
            }
            case transistor:
            {
                const bool nasal = k.a > 0.5;
                for (int foot = 0; foot < (nasal ? 3 : 4); ++foot)
                {
                    const int step = foot == 3 ? 6 : 1 << foot; const double mix = nasal ? (foot == 0 ? 0.5 : foot == 1 ? 1.0 : 0.6) : (foot == 0 ? 0.7 : foot == 1 ? 1.0 : foot == 2 ? 0.7 : 0.45);
                    for (int m = 1; m * step < most; ++m)
                    {
                        const double f = hz * 0.5 * m * step, square = m % 2 ? 1.0 / m : 0.12 / m, saw = 1.0 / m, band = nasal ? 0.35 + 1.3 * std::exp (-std::pow (std::log2 (f / 1700), 2)) : 1.0;
                        put (m * step, mix * (nasal ? saw : square) * band / std::sqrt (1 + std::pow (f / (nasal ? 5200 : 6500), 4)));
                    }
                }
                return true;
            }
            case pipes:
            {
                static constexpr int at[7] { 1, 2, 4, 6, 8, 12, 16 }; static constexpr double mix[7] { 0.55, 1, 0.75, 0.35, 0.5, 0.25, 0.22 };
                const double speak = std::min (1.0, 0.35 + t * 9);
                for (int i = 0; i < 7; ++i) for (int m = 1; m < 12 && m * at[i] < most; ++m) put (m * at[i], mix[i] * std::pow (m, -1.7) * (m == 1 ? speak : 1.0) / (1 + std::pow (hz * at[i] * m / 2 / 6500, 2)), 1.3 * i + m * 0.8);
                return true;
            }
            case harpsichord:
                for (int n = 1; n < most; ++n)
                {
                    const double f = hz * n, fall = std::exp (-t * (0.3 + f * 0.0011)), shape = std::pow (n, -0.62) * std::abs (std::sin (n * pi * k.a)) / std::sqrt (1 + std::pow (f / 7000, 4));
                    put (n, shape * fall, 2.4 * n); if (n % 2 == 0) put (n, 0.5 * std::pow (n / 2, -0.62) * std::abs (std::sin (n * pi * 0.07)) * fall / std::sqrt (1 + std::pow (f / 7000, 4)), 1.1 * n);
                }
                return true;
            case clavinet:
                for (int n = 1; n < most; ++n)
                {
                    const double f = hz * n, pick = std::abs (std::sin (n * pi * k.a) + 0.8 * std::sin (n * pi * k.b)), hit = 1 / (1 + std::pow (f / (1500 + 6500 * touch * touch), 2));
                    put (n, std::pow (n, -0.75) * pick * hit * std::exp (-t * (0.35 + f * 0.0016)), 1.9 * n);
                }
                return true;
            case grand: case housePiano:
                for (int n = 1; n < most; ++n)
                {
                    const double f = hz * n, felt = (k.kind == grand ? 420 + 2300 * touch * touch : 2600 + 2600 * touch) * (1.6 - 0.6 * low) * k.b, hammer = 0.12 + std::abs (std::sin (n * pi * k.a));
                    const double board = f < 90 ? std::pow (f / 90, 1.6) : 1.0;                     // the soundboard cannot carry the deepest tones
                    put (n, std::pow (n, -0.55) * hammer * board * std::exp (-std::pow (f / felt, 0.85)) * std::exp (-t * (0.12 + std::pow (f, 0.85) * 0.0022)), n * n * 0.37);
                }
                return true;
            case celesta: put (1, 1); put (2, 0.10 * touch * std::exp (-t * 3)); put (3, 0.05 * touch * std::exp (-t * 5)); return true;
            case tapeFlute:
            {
                const double air = std::min (1.0, 0.4 + t * 8);
                put (1, 1.0); put (2, 0.42 * air * (0.4 + 0.6 * low), 0.6); put (3, 0.20 * air * low, 1.9); put (4, 0.07 * low, 2.2); put (5, 0.03 * low, 0.3); return true;
            }
            case novachord:
                for (int n = 1; n < most; ++n)
                {
                    const double f = hz * n / 2, body = 0.5 + std::exp (-std::pow (std::log2 (f / 500), 2) * 1.4) + 0.5 * std::exp (-std::pow (std::log2 (f / 1500), 2) * 4);
                    put (n, (n % 2 ? 0.25 : 1.0) / n * 2 * body * filter (f, 1900 * std::exp (-t * 0.4) + 500, 0.2));
                }
                return true;
            case strings:
                for (int n = 1; n < most; ++n)
                {
                    const double f = hz * n; const double up = n % 2 == 0 ? 0.8 / (n / 2) : 0.0;          // the key and the octave above it
                    put (n, (0.8 / n + up) * (f / std::sqrt (f * f + 260.0 * 260.0)) / std::sqrt (1 + std::pow (f / 4800, 4)), n % 2 ? -pi / 2 : 0.4);
                }
                return true;
            case ladder: case brass: case junoPoly:
            {
                const bool sub = periodsPerCycle (k.kind) > 1; const double open = k.a, env = k.b, speed = k.c;
                const double contour = k.kind == brass ? std::min (1.0, t * 14 + 0.12) * (0.55 + 0.45 * std::exp (-t * speed)) : std::exp (-t * speed);
                const double cut = 180 * std::pow (2.0, 3.2 * open + 4.6 * env * contour * (0.4 + 0.6 * touch) + 1.4 * touch) * std::pow (hz / 261.6, 0.45), q = k.kind == ladder ? 1.4 : k.kind == junoPoly ? 0.7 : 0.4;
                for (int n = 1; n < most; ++n)
                {
                    double amp;
                    if (! sub) amp = 1.0 / n;
                    else if (k.kind == ladder) amp = (n % 2 == 0 ? 2.0 / n : 0.0) + 0.55 / n;
                    else amp = (n % 2 == 0 ? 2.0 / n * (1 + 0.6 * std::abs (std::sin (n / 2 * pi * 0.3))) : 0.0) + (n % 2 ? 0.55 / n : 0.0);
                    put (n, amp * filter (hz * n / (sub ? 2 : 1), cut, q));
                }
                return true;
            }
            case airPad:
                for (int n = 1; n < most; ++n)
                {
                    const double f = hz * n, bloom = std::min (1.0, 0.25 + t * 1.2);
                    put (n, 1.0 / n * filter (f, 900 + 1500 * bloom + 900 * touch, 0.3) * (1 + 1.2 * std::exp (-std::pow (std::log2 (f / 3200), 2) * 3)), 0.9 * n * n);
                }
                return true;
            case superSaw:
                for (int n = 1; n < most; ++n) { const double f = hz * n; put (n, 1.0 / n * filter (f, 5200 + 5000 * touch + 5000 * std::exp (-t * 5), 0.1)); }
                return true;
        }
        return true;
    }
};
}
