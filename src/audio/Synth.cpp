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
std::vector<float> musicClassic() {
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


float midiHz(int note) { return 440.0f * std::pow(2.0f, static_cast<float>(note - 69) / 12.0f); }

/// Plucked string (Karplus-Strong flavoured additive) with optional pitch slide (meend).
void pluck(std::vector<float>& out, float at, float freq, float gain, float decay, float bendSemis = 0.0f,
           float brightness = 0.35f, float buzz = 0.0f) {
    auto note = buffer(decay * 4.0f);
    float phase = 0.0f;
    for (std::size_t i = 0; i < note.size(); ++i) {
        const float t = static_cast<float>(i) * kDt;
        const float bend = bendSemis * (1.0f - std::exp(-t * 18.0f));
        phase += freq * std::pow(2.0f, bend / 12.0f) * kDt;
        float tone = std::sin(kTau * phase) + brightness * std::sin(kTau * 2.0f * phase) +
                     brightness * 0.5f * std::sin(kTau * 3.0f * phase);
        if (buzz > 0.0f) tone += buzz * sawWave(phase * 2.0f) * std::exp(-t * 6.0f);  // sitar jawari buzz
        note[i] = tone * attackDecay(t, 0.003f, decay) * gain;
    }
    mixAt(out, note, at);
}

/// Long breathy tone (shakuhachi / bansuri) with vibrato.
void breathy(std::vector<float>& out, float at, float freq, float length, float gain, std::uint64_t seed) {
    Random rng(seed);
    auto note = buffer(length);
    LowPass air;
    float phase = 0.0f;
    for (std::size_t i = 0; i < note.size(); ++i) {
        const float t = static_cast<float>(i) * kDt;
        const float vib = 1.0f + 0.006f * std::sin(kTau * 5.0f * t) * std::min(1.0f, t * 2.0f);
        phase += freq * vib * kDt;
        const float tone = std::sin(kTau * phase) + 0.15f * std::sin(kTau * 2.0f * phase);
        const float noise = air.process(rng.range(-1.0f, 1.0f), freq * 2.0f) * 0.6f;
        note[i] = (tone + noise) * asr(t, length, 0.12f, length * 0.4f) * gain;
    }
    mixAt(out, note, at);
}

/// Indian village: tanpura drone (Sa-Pa), sitar-like plucks in raag Bhupali, tabla-ish taal.
std::vector<float> musicIndian() {
    constexpr float kBeat = 60.0f / 92.0f;
    constexpr int kBeats = 32;
    const float total = kBeat * kBeats;
    auto out = buffer(total + 2.0f);
    const int sa = 50;  // D3
    // Tanpura: cycle Pa Sa Sa Sa' with long buzzy decays.
    const int tanpura[4] = {sa + 7, sa + 12, sa + 12, sa};
    for (int i = 0; i < kBeats; ++i) {
        pluck(out, static_cast<float>(i) * kBeat, midiHz(tanpura[i % 4] - 12), 0.12f, 1.4f, 0.0f, 0.6f, 0.25f);
    }
    // Melody in Bhupali (S R G P D), with meend slides into notes.
    const int scale[] = {0, 2, 4, 7, 9, 12, 14, 16};
    Random rng(91);
    int idx = 2;
    for (int i = 0; i < kBeats * 2; ++i) {
        if (rng.chance(0.35f) && i % 4 != 0) continue;
        idx = std::clamp(idx + rng.rangeInt(-2, 2), 0, 7);
        const float bend = rng.chance(0.3f) ? -2.0f : 0.0f;
        pluck(out, static_cast<float>(i) * kBeat * 0.5f, midiHz(sa + 12 + scale[idx]) * (bend < 0 ? 1.12246f : 1.0f),
              0.18f, 0.5f, bend, 0.5f, 0.35f);
    }
    // Tabla: "dha" (bass with pitch bend) and "na" (bright ring) in keherwa-ish pattern.
    const char* pattern = "DdNnNdDn";
    for (int i = 0; i < kBeats * 2; ++i) {
        const char c = pattern[i % 8];
        const float at = static_cast<float>(i) * kBeat * 0.5f;
        if (c == 'D' || c == 'd') pluck(out, at, 90.0f, c == 'D' ? 0.35f : 0.2f, 0.18f, 3.0f, 0.1f);
        if (c == 'N' || c == 'n' || c == 'D') pluck(out, at, 520.0f, c == 'N' ? 0.12f : 0.07f, 0.09f, 0.0f, 0.8f);
    }
    const auto n = static_cast<std::size_t>(total * static_cast<float>(kSampleRate));
    for (std::size_t i = n; i < out.size(); ++i) out[i - n] += out[i];
    out.resize(n);
    normalize(out, 0.55f);
    return out;
}

/// French countryside: accordion musette waltz in 3/4.
std::vector<float> musicFrench() {
    constexpr float kBeat = 60.0f / 168.0f;
    constexpr int kBars = 16;
    const float total = kBeat * 3.0f * kBars;
    auto out = buffer(total + 1.0f);
    // Musette accordion: two reeds detuned for the classic wobble, square-ish timbre.
    const auto accordion = [&](float at, float freq, float length, float gain) {
        auto note = buffer(length + 0.05f);
        LowPass lp;
        float p1 = 0.0f, p2 = 0.0f;
        for (std::size_t i = 0; i < note.size(); ++i) {
            const float t = static_cast<float>(i) * kDt;
            p1 += freq * kDt;
            p2 += freq * 1.006f * kDt;
            const float reed = 0.5f * (squareWave(p1) + squareWave(p2)) * 0.6f + 0.4f * sawWave(p1);
            note[i] = lp.process(reed, 2400.0f) * asr(t, length + 0.05f, 0.02f, 0.06f) * gain;
        }
        mixAt(out, note, at);
    };
    const int chords[4][3] = {{57, 61, 64}, {52, 56, 59}, {57, 61, 64}, {50, 54, 57}};  // A E A D (major)
    const int roots[4] = {45, 40, 45, 38};
    const int melody[] = {69, 71, 73, 76, 73, 71, 69, 68, 69, 73, 76, 78, 76, 74, 73, 71,
                          69, 71, 73, 74, 76, 74, 73, 71, 73, 71, 69, 68, 69, 64, 66, 68};
    int m = 0;
    for (int bar = 0; bar < kBars; ++bar) {
        const int c = (bar / 2) % 4;
        const float start = static_cast<float>(bar) * 3.0f * kBeat;
        pluck(out, start, midiHz(roots[c]), 0.35f, 0.35f, 0.0f, 0.2f);  // oom
        for (int beat = 1; beat < 3; ++beat) {                            // pah-pah
            for (int note : chords[c]) accordion(start + static_cast<float>(beat) * kBeat, midiHz(note), kBeat * 0.45f, 0.05f);
        }
        for (int k = 0; k < 2; ++k) {
            const float len = k == 0 ? kBeat * 2.0f : kBeat;
            accordion(start + static_cast<float>(k) * 2.0f * kBeat, midiHz(melody[m++ % 32]), len * 0.92f, 0.16f);
        }
    }
    const auto n = static_cast<std::size_t>(total * static_cast<float>(kSampleRate));
    for (std::size_t i = n; i < out.size(); ++i) out[i - n] += out[i];
    out.resize(n);
    normalize(out, 0.5f);
    return out;
}

/// Japanese village: koto plucks in the miyako-bushi (in) scale with a shakuhachi line.
std::vector<float> musicJapanese() {
    constexpr float kBeat = 60.0f / 72.0f;
    constexpr int kBeats = 24;
    const float total = kBeat * kBeats;
    auto out = buffer(total + 3.0f);
    const int scale[] = {52, 53, 57, 59, 60, 64, 65, 69, 71, 72};  // E F A B C ...
    Random rng(7);
    int idx = 4;
    for (int i = 0; i < kBeats * 2; ++i) {
        if (rng.chance(0.45f)) continue;
        idx = std::clamp(idx + rng.rangeInt(-2, 2), 0, 9);
        const float at = static_cast<float>(i) * kBeat * 0.5f;
        pluck(out, at, midiHz(scale[idx]), 0.22f, 0.7f, rng.chance(0.15f) ? 1.0f : 0.0f, 0.25f);
        if (i % 8 == 0) pluck(out, at, midiHz(scale[0] - 12), 0.2f, 1.2f, 0.0f, 0.15f);
    }
    const int flute[] = {64, 65, 69, 71, 69, 65};
    for (int i = 0; i < 6; ++i) {
        breathy(out, static_cast<float>(i) * kBeat * 4.0f + kBeat, midiHz(flute[i]), kBeat * 3.2f, 0.12f,
                static_cast<std::uint64_t>(i + 3));
    }
    const auto n = static_cast<std::size_t>(total * static_cast<float>(kSampleRate));
    for (std::size_t i = n; i < out.size(); ++i) out[i - n] += out[i];
    out.resize(n);
    normalize(out, 0.5f);
    return out;
}

std::vector<float> crickets() {
    Random rng(33);
    const float seconds = 6.0f;
    auto out = buffer(seconds + 0.5f);
    for (int c = 0; c < 9; ++c) {
        const float freq = rng.range(4200.0f, 5600.0f);
        const float rate = rng.range(2.5f, 4.5f);   // chirps per second
        const float pan = rng.range(0.3f, 1.0f);
        const float offset = rng.range(0.0f, 1.0f);
        for (std::size_t i = 0; i < out.size(); ++i) {
            const float t = static_cast<float>(i) * kDt;
            const float cycle = std::fmod(t * rate + offset, 1.0f);
            const float chirp = cycle < 0.18f ? std::sin(kPi * cycle / 0.18f) : 0.0f;
            const float pulses = 0.5f + 0.5f * std::sin(kTau * 45.0f * t);  // the wing "trill"
            out[i] += std::sin(kTau * freq * t) * chirp * pulses * 0.12f * pan;
        }
    }
    normalize(out, 0.5f);
    return makeLoop(std::move(out), 0.5f);
}

std::vector<float> birds() {
    Random rng(55);
    const float seconds = 9.0f;
    auto out = buffer(seconds + 0.5f);
    for (int b = 0; b < 14; ++b) {
        const float at = rng.range(0.0f, seconds);
        const float base = rng.range(2200.0f, 4200.0f);
        const int notes = rng.rangeInt(2, 5);
        for (int k = 0; k < notes; ++k) {
            auto tweet = buffer(0.09f);
            float phase = 0.0f;
            const float sweep = rng.range(-1600.0f, 1600.0f);
            for (std::size_t i = 0; i < tweet.size(); ++i) {
                const float t = static_cast<float>(i) * kDt;
                phase += (base + sweep * t / 0.09f) * kDt;
                tweet[i] = std::sin(kTau * phase) * std::sin(kPi * t / 0.09f) * 0.3f;
            }
            mixAt(out, tweet, at + static_cast<float>(k) * 0.12f);
        }
    }
    normalize(out, 0.45f);
    return makeLoop(std::move(out), 0.5f);
}

std::vector<float> jumpSound() {
    const float dur = 0.18f;
    auto out = buffer(dur);
    float phase = 0.0f;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = static_cast<float>(i) * kDt;
        phase += (300.0f + 900.0f * t / dur) * kDt;
        out[i] = triWave(phase) * asr(t, dur, 0.005f, 0.1f);
    }
    normalize(out, 0.45f);
    return out;
}

/// Dragon breath: a cartoon "RAWR" (a growling sawtooth sweeping down, with vibrato and a
/// vowel-ish filter) over a whoosh of flame and crackles.
std::vector<float> fireSound() {
    Random rng(17);
    const float dur = 1.1f;
    auto out = buffer(dur);
    LowPass vowel, whoosh, crackle;
    float phase = 0.0f;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = static_cast<float>(i) * kDt;
        // Growl: pitch leaps up then slides down ("rAAWWrr"), rough with fast vibrato.
        const float pitch = 150.0f + 160.0f * std::exp(-t * 4.0f) - 40.0f * t;
        phase += pitch * (1.0f + 0.04f * std::sin(kTau * 28.0f * t)) * kDt;
        const float rough = 1.0f + 0.5f * std::sin(kTau * 55.0f * t);
        const float growl = vowel.process(sawWave(phase) * rough, 900.0f + 700.0f * std::exp(-t * 3.0f)) *
                            asr(t, 0.75f, 0.03f, 0.3f);
        // Whoosh of flame and wood-fire crackles.
        const float fire = whoosh.process(rng.range(-1.0f, 1.0f), 700.0f + 1500.0f * std::exp(-t * 2.5f)) *
                           asr(t, dur, 0.02f, 0.45f);
        const float pop = rng.chance(0.003f) ? rng.range(0.5f, 1.0f) : 0.0f;
        out[i] = growl * 1.1f + fire * 1.6f + crackle.process(pop, 3500.0f) * 2.5f;
    }
    normalize(out, 0.85f);
    return out;
}

/// Roasted! A sizzle plus a falling slide-whistle "pfffiuuu" and a little "poof".
std::vector<float> sizzleSound() {
    Random rng(23);
    const float dur = 0.8f;
    auto out = buffer(dur);
    LowPass poof;
    float phase = 0.0f;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = static_cast<float>(i) * kDt;
        const float sizzle = rng.range(-1.0f, 1.0f) * attackDecay(t, 0.005f, 0.25f) * 0.5f;
        phase += (1400.0f * std::exp(-t * 2.8f) + 250.0f) * kDt;
        const float whistle = std::sin(kTau * phase) * asr(t, 0.6f, 0.02f, 0.2f) * 0.45f;
        const float thump = poof.process(rng.range(-1.0f, 1.0f), 400.0f) * attackDecay(t - 0.55f, 0.005f, 0.08f) *
                            (t > 0.55f ? 2.0f : 0.0f);
        out[i] = sizzle + whistle + thump;
    }
    normalize(out, 0.6f);
    return out;
}

std::vector<float> landSound() {
    Random rng(3);
    const float dur = 0.16f;
    auto out = buffer(dur);
    LowPass lp;
    float phase = 0.0f;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = static_cast<float>(i) * kDt;
        phase += (120.0f - 300.0f * t) * kDt;
        out[i] = (std::sin(kTau * phase) * 0.7f + lp.process(rng.range(-1.0f, 1.0f), 900.0f) * 0.8f) *
                 attackDecay(t, 0.002f, 0.04f);
    }
    normalize(out, 0.6f);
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
        case Sfx::Jump: return jumpSound();
        case Sfx::Land: return landSound();
        case Sfx::Click: return arpeggio({880.0f}, 0.0f, 0.04f, 0.1f, false);
        case Sfx::Fire: return fireSound();
        case Sfx::Sizzle: return sizzleSound();
        case Sfx::Count: break;
    }
    return {};
}

std::vector<float> generateMusic(MusicStyle style) {
    switch (style) {
        case MusicStyle::Classic: return musicClassic();
        case MusicStyle::Indian: return musicIndian();
        case MusicStyle::French: return musicFrench();
        case MusicStyle::Japanese: return musicJapanese();
    }
    return musicClassic();
}

std::vector<float> generate(Loop loop) {
    switch (loop) {
        case Loop::Music: return musicClassic();
        case Loop::Crickets: return crickets();
        case Loop::Birds: return birds();
        case Loop::Wind: return noiseLoop(8.0f, 60.0f, 500.0f, true, 0.25f, 3);
        case Loop::Rain: return noiseLoop(4.0f, 900.0f, 7000.0f, false, 0.0f, 4);
        case Loop::Count: break;
    }
    return {};
}

}  // namespace hm::synth
