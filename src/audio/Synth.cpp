#include "audio/Synth.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "core/MathUtil.h"
#include "core/Random.h"

namespace hm::synth {
namespace {

constexpr float kDt = 1.0f / static_cast<float>(kSampleRate);

std::vector<float> buffer(float seconds) {
    return std::vector<float>(static_cast<std::size_t>(seconds * static_cast<float>(kSampleRate)), 0.0f);
}

float sawWave(float phase) { return 2.0f * (phase - std::floor(phase + 0.5f)); }
float squareWave(float phase) { return std::fmod(phase, 1.0f) < 0.5f ? 1.0f : -1.0f; }
float triWave(float phase) { return 4.0f * std::abs(phase - std::floor(phase + 0.5f)) - 1.0f; }

/// One-pole low-pass filter.
struct LowPass {
    float y = 0.0f;
    float process(float x, float cutoffHz) {
        const float a = 1.0f - std::exp(-kTau * cutoffHz * kDt);
        y += a * (x - y);
        return y;
    }
};

/// Band-limited-ish voice shaping: low-pass then subtract a lower low-pass.
struct BandPass {
    LowPass hi, lo;
    float process(float x, float lowHz, float highHz) { return hi.process(x, highHz) - lo.process(x, lowHz); }
};

float attackDecay(float t, float attack, float decayTau) {
    return t < attack ? t / attack : std::exp(-(t - attack) / decayTau);
}

/// Attack / sustain / release envelope over a known duration.
float asr(float t, float duration, float attack, float release) {
    if (t < attack) return t / attack;
    if (t > duration - release) return std::max(0.0f, (duration - t) / release);
    return 1.0f;
}

void normalize(std::vector<float>& s, float peak = 0.9f) {
    float m = 0.0f;
    for (float v : s) m = std::max(m, std::abs(v));
    if (m > 0.0f) {
        for (float& v : s) v *= peak / m;
    }
}

/// Mixes `src` into `dst` starting at time `at` seconds.
void mixAt(std::vector<float>& dst, const std::vector<float>& src, float at, float gain = 1.0f) {
    const auto offset = static_cast<std::size_t>(at * static_cast<float>(kSampleRate));
    for (std::size_t i = 0; i < src.size() && offset + i < dst.size(); ++i) dst[offset + i] += src[i] * gain;
}

/// Crossfades the tail into the head so the buffer loops seamlessly.
std::vector<float> makeLoop(std::vector<float> s, float fadeSeconds) {
    const auto fade = static_cast<std::size_t>(fadeSeconds * static_cast<float>(kSampleRate));
    if (s.size() <= fade * 2) return s;
    const std::size_t n = s.size() - fade;
    for (std::size_t i = 0; i < fade; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(fade);
        s[i] = s[i] * t + s[n + i] * (1.0f - t);
    }
    s.resize(n);
    return s;
}

std::vector<float> bark() {
    Random rng(11);
    auto out = buffer(0.42f);
    for (float start : {0.0f, 0.2f}) {
        auto woof = buffer(0.2f);
        BandPass bp;
        float phase = 0.0f;
        for (std::size_t i = 0; i < woof.size(); ++i) {
            const float t = static_cast<float>(i) * kDt;
            const float f = 230.0f + 420.0f * std::exp(-t * 18.0f) + 90.0f * std::sin(kPi * std::min(t / 0.05f, 1.0f));
            phase += f * kDt;
            const float growl = 0.75f + 0.25f * std::sin(kTau * 68.0f * t);
            const float x = (0.7f * sawWave(phase) + 0.5f * rng.range(-1.0f, 1.0f)) * growl;
            woof[i] = bp.process(x, 260.0f, 2200.0f) * attackDecay(t, 0.006f, 0.055f);
        }
        mixAt(out, woof, start, start > 0.0f ? 0.8f : 1.0f);
    }
    normalize(out);
    return out;
}

std::vector<float> baa() {
    auto out = buffer(0.75f);
    BandPass bp;
    float phase = 0.0f;
    const float dur = 0.75f;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = static_cast<float>(i) * kDt;
        const float f = 310.0f - 40.0f * t + 22.0f * std::sin(kTau * 7.0f * t);
        phase += f * kDt;
        const float bleat = 0.6f + 0.4f * std::sin(kTau * 7.0f * t);
        out[i] = bp.process(sawWave(phase), 380.0f, 1700.0f) * bleat * asr(t, dur, 0.05f, 0.25f);
    }
    normalize(out, 0.8f);
    return out;
}

std::vector<float> moo() {
    const float dur = 1.4f;
    auto out = buffer(dur);
    LowPass lp, lp2;
    float phase = 0.0f;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = static_cast<float>(i) * kDt;
        const float u = t / dur;
        const float f = 118.0f + 22.0f * std::sin(kPi * std::min(u * 1.6f, 1.0f)) - 25.0f * u * u;
        phase += f * kDt;
        const float cutoff = 350.0f + 800.0f * std::sin(kPi * std::min(u * 1.3f, 1.0f));
        out[i] = lp2.process(lp.process(sawWave(phase), cutoff), cutoff * 1.4f) * asr(t, dur, 0.18f, 0.35f);
    }
    normalize(out, 0.85f);
    return out;
}

std::vector<float> oink() {
    Random rng(5);
    auto out = buffer(0.38f);
    for (float start : {0.0f, 0.19f}) {
        auto grunt = buffer(0.15f);
        LowPass lp;
        float phase = 0.0f;
        for (std::size_t i = 0; i < grunt.size(); ++i) {
            const float t = static_cast<float>(i) * kDt;
            phase += (210.0f - 380.0f * t) * kDt;
            const float rough = 0.6f + 0.4f * squareWave(t * 45.0f);
            const float x = (squareWave(phase) * 0.6f + rng.range(-1.0f, 1.0f) * 0.4f) * rough;
            grunt[i] = lp.process(x, 1100.0f) * asr(t, 0.15f, 0.01f, 0.06f);
        }
        mixAt(out, grunt, start);
    }
    normalize(out, 0.8f);
    return out;
}

std::vector<float> cluck() {
    Random rng(9);
    auto out = buffer(0.55f);
    const struct { float at, len, f0, f1; } notes[] = {
        {0.0f, 0.06f, 760.0f, 520.0f}, {0.12f, 0.06f, 760.0f, 520.0f}, {0.25f, 0.22f, 980.0f, 640.0f}};
    for (const auto& n : notes) {
        auto blip = buffer(n.len);
        BandPass bp;
        float phase = 0.0f;
        for (std::size_t i = 0; i < blip.size(); ++i) {
            const float t = static_cast<float>(i) * kDt;
            phase += (n.f0 + (n.f1 - n.f0) * t / n.len) * kDt;
            const float x = triWave(phase) * 0.8f + rng.range(-1.0f, 1.0f) * 0.25f;
            blip[i] = bp.process(x, 400.0f, 3000.0f) * asr(t, n.len, 0.004f, n.len * 0.5f);
        }
        mixAt(out, blip, n.at);
    }
    normalize(out, 0.7f);
    return out;
}

std::vector<float> squawk() {
    Random rng(13);
    const float dur = 0.5f;
    auto out = buffer(dur);
    BandPass bp;
    float phase = 0.0f;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = static_cast<float>(i) * kDt;
        phase += (1300.0f - 900.0f * t / dur + 80.0f * std::sin(kTau * 30.0f * t)) * kDt;
        const float x = sawWave(phase) * 0.7f + rng.range(-1.0f, 1.0f) * 0.4f;
        out[i] = bp.process(x, 500.0f, 3500.0f) * asr(t, dur, 0.01f, 0.2f);
    }
    normalize(out, 0.75f);
    return out;
}

std::vector<float> foxYip() {
    const float dur = 0.3f;
    auto out = buffer(dur);
    BandPass bp;
    float phase = 0.0f;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = static_cast<float>(i) * kDt;
        const float u = t / dur;
        phase += (650.0f + 900.0f * std::sin(kPi * u)) * kDt;
        out[i] = bp.process(sawWave(phase), 500.0f, 3200.0f) * asr(t, dur, 0.01f, 0.12f);
    }
    normalize(out, 0.75f);
    return out;
}

std::vector<float> thunder() {
    Random rng(77);
    const float dur = 3.5f;
    auto out = buffer(dur);
    LowPass rumble, rumble2, crack, mod;
    float brown = 0.0f;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = static_cast<float>(i) * kDt;
        const float white = rng.range(-1.0f, 1.0f);
        brown = std::clamp(brown + white * 0.05f, -1.0f, 1.0f) * 0.999f;
        const float roll = 0.55f + 0.45f * mod.process(rng.range(-1.0f, 1.0f) * 12.0f, 3.0f);
        float x = rumble2.process(rumble.process(brown, 180.0f), 120.0f) * 6.0f * roll;
        x += crack.process(white, 2500.0f) * std::exp(-t * 14.0f) * 0.8f;
        out[i] = x * attackDecay(t, 0.03f, 1.1f);
    }
    normalize(out, 0.95f);
    return out;
}

std::vector<float> arpeggio(std::initializer_list<float> freqs, float step, float noteTau, float total,
                            bool triangle) {
    auto out = buffer(total);
    float at = 0.0f;
    for (float f : freqs) {
        auto note = buffer(total - at);
        for (std::size_t i = 0; i < note.size(); ++i) {
            const float t = static_cast<float>(i) * kDt;
            const float p = f * t;
            const float tone = triangle ? triWave(p) : std::sin(kTau * p) + 0.3f * std::sin(kTau * 2.0f * p);
            note[i] = tone * attackDecay(t, 0.005f, noteTau);
        }
        mixAt(out, note, at);
        at += step;
    }
    normalize(out, 0.6f);
    return out;
}

std::vector<float> noiseLoop(float seconds, float lowHz, float highHz, bool brownian, float modRate, std::uint64_t seed) {
    Random rng(seed);
    auto out = buffer(seconds + 0.5f);
    BandPass bp;
    float brown = 0.0f;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = static_cast<float>(i) * kDt;
        float x = rng.range(-1.0f, 1.0f);
        if (brownian) {
            brown = std::clamp(brown + x * 0.04f, -1.0f, 1.0f) * 0.998f;
            x = brown;
        }
        const float swell = modRate > 0.0f ? 0.6f + 0.4f * std::sin(kTau * modRate * t) : 1.0f;
        out[i] = bp.process(x, lowHz, highHz) * swell;
    }
    normalize(out, 0.7f);
    return makeLoop(std::move(out), 0.5f);
}

/// A gentle pentatonic farm tune: pad + bass + plucked melody over I-V-vi-IV.
std::vector<float> music() {
    constexpr float kBeat = 60.0f / 104.0f;
    constexpr int kBars = 8;
    const float total = kBeat * 4.0f * kBars;
    auto out = buffer(total + 1.0f);
    auto midi = [](int note) { return 440.0f * std::pow(2.0f, static_cast<float>(note - 69) / 12.0f); };

    const int chords[4][3] = {{60, 64, 67}, {55, 59, 62}, {57, 60, 64}, {53, 57, 60}};  // C G Am F
    const int roots[4] = {48, 43, 45, 41};
    const int scale[] = {60, 62, 64, 67, 69, 72, 74, 76};  // C major pentatonic
    Random rng(2024);

    for (int bar = 0; bar < kBars; ++bar) {
        const int c = bar % 4;
        const float barStart = static_cast<float>(bar) * 4.0f * kBeat;
        // Pad.
        for (int note : chords[c]) {
            auto pad = buffer(4.0f * kBeat + 0.4f);
            LowPass lp;
            for (std::size_t i = 0; i < pad.size(); ++i) {
                const float t = static_cast<float>(i) * kDt;
                const float tone = triWave(midi(note) * t) + 0.5f * triWave(midi(note) * 1.003f * t);
                pad[i] = lp.process(tone, 900.0f) * asr(t, 4.0f * kBeat + 0.4f, 0.4f, 0.6f) * 0.09f;
            }
            mixAt(out, pad, barStart);
        }
        // Bass on beats 1 and 3.
        for (int beat : {0, 2}) {
            auto bass = buffer(1.5f * kBeat);
            for (std::size_t i = 0; i < bass.size(); ++i) {
                const float t = static_cast<float>(i) * kDt;
                bass[i] = std::sin(kTau * midi(roots[c]) * t) * attackDecay(t, 0.01f, 0.35f) * 0.35f;
            }
            mixAt(out, bass, barStart + static_cast<float>(beat) * kBeat);
        }
        // Melody: eighth notes walking the pentatonic scale, favouring chord tones.
        int idx = 2 + (c % 3);
        for (int eighth = 0; eighth < 8; ++eighth) {
            if (rng.chance(0.3f) && eighth != 0) continue;
            idx = std::clamp(idx + rng.rangeInt(-2, 2), 0, 7);
            const float f = midi(scale[idx]);
            auto pluck = buffer(0.6f);
            for (std::size_t i = 0; i < pluck.size(); ++i) {
                const float t = static_cast<float>(i) * kDt;
                const float tone = std::sin(kTau * f * t) + 0.35f * std::sin(kTau * 2.0f * f * t) +
                                   0.12f * std::sin(kTau * 3.0f * f * t);
                pluck[i] = tone * attackDecay(t, 0.004f, 0.18f) * 0.22f;
            }
            mixAt(out, pluck, barStart + static_cast<float>(eighth) * kBeat * 0.5f);
        }
    }
    // Wrap the ringing tail back to the start so the loop is seamless.
    const auto n = static_cast<std::size_t>(total * static_cast<float>(kSampleRate));
    for (std::size_t i = n; i < out.size(); ++i) out[i - n] += out[i];
    out.resize(n);
    normalize(out, 0.55f);
    return out;
}

}  // namespace

std::vector<float> generate(Sfx sfx) {
    switch (sfx) {
        case Sfx::Bark: return bark();
        case Sfx::Baa: return baa();
        case Sfx::Moo: return moo();
        case Sfx::Oink: return oink();
        case Sfx::Cluck: return cluck();
        case Sfx::FoxYip: return foxYip();
        case Sfx::Thunder: return thunder();
        case Sfx::Squawk: return squawk();
        case Sfx::Chime: return arpeggio({523.25f, 659.25f, 783.99f}, 0.07f, 0.25f, 0.8f, false);
        case Sfx::DayStart: return arpeggio({392.0f, 523.25f, 659.25f, 783.99f}, 0.12f, 0.3f, 1.2f, true);
        case Sfx::DayWin: return arpeggio({523.25f, 659.25f, 783.99f, 1046.5f, 1318.5f}, 0.1f, 0.5f, 1.6f, true);
        case Sfx::DayLose: return arpeggio({392.0f, 349.2f, 311.1f, 261.6f}, 0.28f, 0.45f, 1.9f, true);
        case Sfx::Count: break;
    }
    return {};
}

std::vector<float> generate(Loop loop) {
    switch (loop) {
        case Loop::Music: return music();
        case Loop::Wind: return noiseLoop(8.0f, 60.0f, 500.0f, true, 0.25f, 3);
        case Loop::Rain: return noiseLoop(4.0f, 900.0f, 7000.0f, false, 0.0f, 4);
        case Loop::Count: break;
    }
    return {};
}

}  // namespace hm::synth
