#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace aether {
constexpr float kPi = 3.14159265f;
enum { SPACE, DENSITY, MOTION, WIDTH, DISTANCE, CHARACTER, REFLECTION, MIX, MODE, PREDELAY, EARLY_ON, DIFF_ON, DIFFDENS, SMOOTHING, MOD_ON, RATE, DEPTH, GAIN, F1, G1, F2, G2, F3, G3, NUM };

inline juce::IIRCoefficients band(int i, double sr, float f, float dB) {
    const float g = juce::Decibels::decibelsToGain(dB);
    f = std::min(f, (float) sr * 0.45f);
    return i == 0 ? juce::IIRCoefficients::makeLowShelf(sr, f, 0.7, g)
         : i == 1 ? juce::IIRCoefficients::makePeakFilter(sr, f, 0.7, g)
                  : juce::IIRCoefficients::makeHighShelf(sr, f, 0.7, g);
}

struct Delay {
    std::vector<float> b; int w = 0;
    void prepare(int n) { b.assign((size_t) n, 0.0f); w = 0; }
    void push(float x) { b[(size_t) w] = x; if (++w == (int) b.size()) w = 0; }
    float read(float d) const {               // d >= 1 samples
        const int n = (int) b.size();
        float p = (float) w - d; while (p < 0) p += (float) n;
        int i = (int) p; const float f = p - (float) i; i %= n;
        return b[(size_t) i] + f * (b[(size_t) ((i + 1) % n)] - b[(size_t) i]);
    }
};

struct OnePole {
    float z = 0;
    float lp(float x, float a) { z += a * (x - z); return z; }
};

class Engine {
public:
    void prepare(double rate) {
        sr = (float) rate;
        for (auto& d : lines) d.prepare((int) (sr * 0.25f));
        for (auto& c : ap) for (auto& d : c) d.prepare((int) (sr * 0.03f));
        pre.prepare((int) (sr * 0.4f));
        for (auto& f : damp) f = {};
        for (auto& f : lowCut) f = {};
        dryL = dryR = sideLo = sideHi = {};
        phase = 0; first = true;
        for (auto& c : eq) for (auto& f : c) f.reset();
    }

    // p: all values 0..1
    void process(float* L, float* R, int num, const float (&p)[NUM]) {
        if (first) { std::copy(p, p + NUM, s); first = false; }
        for (int c = 0; c < 2; ++c) for (int b = 0; b < 3; ++b) eq[c][b].setCoefficients(band(b, sr, p[F1 + 2 * b], p[G1 + 2 * b]));
        static const float modes[4][4] = { {1,1,1,1}, {0.55f,0.5f,0.9f,1.4f}, {0.7f,0.85f,1.5f,0.3f}, {1.3f,1.8f,0.8f,0.5f} };
        const float* target = modes[juce::jlimit(0, 3, (int) p[MODE])];
        const float smooth = 1.0f - std::exp(-1.0f / (0.08f * sr));
        const float ms = sr * 0.001f;
        static const float len[8] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.0f, 59.9f, 67.7f, 73.1f };
        static const float apLen[4] = { 4.3f, 7.1f, 11.3f, 16.9f };
        static const float tapMs[6] = { 7.0f, 13.0f, 19.0f, 29.0f, 41.0f, 57.0f };
        static const float tapPan[6] = { -0.6f, 0.7f, -0.9f, 0.45f, -0.35f, 1.0f };

        for (int n = 0; n < num; ++n) {
            for (int i = 0; i < NUM; ++i) s[i] += smooth * (p[i] - s[i]);
            for (int i = 0; i < 4; ++i) m[i] += smooth * (target[i] - m[i]);
            const float size = (0.5f + 1.5f * s[SPACE]) * m[0];
            const float dist = s[DISTANCE];
            const float inL = L[n], inR = R[n];
            phase += s[RATE] / sr; if (phase >= 8.0f) phase -= 8.0f;

            // Early reflections: distant sources get a shorter pre-delay gap
            pre.push(0.5f * (inL + inR));
            const float preD = (1.0f + s[PREDELAY]) * ms;
            float erL = 0, erR = 0;
            for (int t = 0; t < 6; ++t) {
                const float v = pre.read(preD + tapMs[t] * size * ms) * (0.5f - 0.05f * (float) t);
                const float angle = (1.0f + tapPan[t] * s[REFLECTION] * (1.0f - 0.3f * s[MOTION] * (0.5f + 0.5f * std::sin(2 * kPi * 0.25f * phase + (float) t)))) * kPi * 0.25f;
                erL += v * std::cos(angle); erR += v * std::sin(angle);
            }

            // Input diffusion (modulated all-pass chain)
            float diff[2] = { pre.read(preD), pre.read(preD + 0.6f * ms) };
            diff[0] = 0.5f * (diff[0] + inL * 0.5f); diff[1] = 0.5f * (diff[1] + inR * 0.5f);
            const float g = 0.2f + 0.55f * s[DIFFDENS];
            const float raw[2] = { diff[0], diff[1] };
            for (int c = 0; c < 2; ++c)
                for (int a = 0; a < 4; ++a) {
                    const float mod = s[MOTION] * 0.35f * ms
                        * std::sin(2 * kPi * (0.5f + 0.25f * (float) a) * phase + (float) c * 1.7f);
                    const float d = ap[c][a].read((apLen[a] * (0.6f + 0.8f * s[SMOOTHING]) + 0.4f * (float) c) * ms + mod);
                    const float v = diff[c] - g * d;
                    ap[c][a].push(v);
                    diff[c] = d + g * v;
                }

            for (int c = 0; c < 2; ++c) diff[c] = raw[c] + s[DIFF_ON] * (diff[c] - raw[c]);

            // 8-line FDN
            const float rt60 = (0.4f + 7.0f * s[SPACE] * s[SPACE]) * m[1];
            const float cutoff = std::min(0.45f * sr, 2000.0f * std::pow(7.0f, s[CHARACTER]) * m[2]);
            const float dampA = 1.0f - std::exp(-2 * kPi * cutoff / sr);
            const float lowA = 1.0f - std::exp(-2 * kPi * (60.0f + 140.0f * s[CHARACTER]) / sr);
            float x[8], extra[2] = {};
            for (int i = 0; i < 8; ++i) {
                const float mod = s[DEPTH] * s[MOD_ON] * 3.0f * ms
                    * std::sin(2 * kPi * (1.0f + 0.125f * (float) i) * phase + (float) i * 0.785f);
                float v = lines[i].read(len[i] * size * ms + mod);
                extra[i & 1] += lines[i].read(len[i] * size * ms * 0.618f);
                v = damp[i].lp(v, dampA);
                v -= lowCut[i].lp(v, lowA);
                x[i] = v * std::pow(10.0f, -3.0f * len[i] * size * 0.001f / rt60);
            }
            const float lateL = 0.2f * s[DENSITY] * extra[0] + 0.35f * (x[0] - x[1] + x[2] - x[3] + x[4] - x[5] + x[6] - x[7]);
            const float lateR = 0.2f * s[DENSITY] * extra[1] + 0.35f * (x[0] + x[1] - x[2] - x[3] + x[4] + x[5] - x[6] - x[7]);
            for (int h = 1; h < 8; h *= 2)            // fast Hadamard
                for (int i = 0; i < 8; i += h * 2)
                    for (int j = i; j < i + h; ++j) {
                        const float a = x[j], b = x[j + h];
                        x[j] = a + b; x[j + h] = a - b;
                    }
            for (int i = 0; i < 8; ++i) lines[i].push(x[i] * 0.35355339f + diff[i & 1]);

            // Depth: early/late balance
            const float eg = (1.0f - 0.6f * dist) * m[3] * s[EARLY_ON], lg = 0.7f + 0.6f * dist;
            float wetL = erL * eg + lateL * lg, wetR = erR * eg + lateR * lg;

            // Frequency dependent width; reduced wet mid keeps the vocal centred
            const float w = s[WIDTH];
            const float mid = 0.5f * (wetL + wetR) * (1.0f - 0.15f * s[WIDTH]);
            const float side = 0.5f * (wetL - wetR);
            const float lo = sideLo.lp(side, 1.0f - std::exp(-2 * kPi * 250.0f / sr));
            const float upTo4k = sideHi.lp(side, 1.0f - std::exp(-2 * kPi * 4000.0f / sr));
            const float so = lo * std::min(w, 0.3f) + (upTo4k - lo) * w + (side - upTo4k) * w * 1.3f;
            wetL = mid + so; wetR = mid - so;

            for (int b = 0; b < 3; ++b) { wetL = eq[0][b].processSingleSampleRaw(wetL); wetR = eq[1][b].processSingleSampleRaw(wetR); }

            // Direct path: farther = quieter and darker
            const float dA = 1.0f - std::exp(-2 * kPi * 4000.0f / sr);
            const float darkL = dryL.lp(inL, dA), darkR = dryR.lp(inR, dA);
            const float dg = 1.0f - 0.5f * dist;
            const float dL = (inL + dist * (darkL - inL)) * dg;
            const float dR = (inR + dist * (darkR - inR)) * dg;

            const float dry = std::cos(s[MIX] * kPi * 0.5f), wet = std::sin(s[MIX] * kPi * 0.5f);
            const float out = std::pow(10.0f, s[GAIN] * 0.05f);
            L[n] = (dL * dry + wetL * wet) * out;
            R[n] = (dR * dry + wetR * wet) * out;
        }
    }
private:
    float sr = 44100, phase = 0, s[NUM] = {};
    bool first = true;
    float m[4] = { 1, 1, 1, 1 };
    juce::IIRFilter eq[2][3];
    Delay lines[8], ap[2][4], pre;
    OnePole damp[8], lowCut[8], dryL, dryR, sideLo, sideHi;
};
}
