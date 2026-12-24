// dz_dsp.h - the small building blocks of Dronez: a seeded random source, a sine table, polyBLEP, filters.
// Nothing here allocates; no transcendental function is used per sample.
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace dz {

constexpr int TICK = 32;                                   // control rate: everything slow moves once per TICK samples
constexpr float kPi = 3.14159265358979f, kTau = 6.28318530717959f;

static inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
static inline float flush(float x) { return std::fabs(x) < 1e-15f ? 0.0f : x; }
static inline float soft(float x) { x = clampf(x, -3.0f, 3.0f); return x * (27.0f + x * x) / (27.0f + 9.0f * x * x); }   // |slope| <= 1

struct Rng {
    uint32_t s = 0x9e3779b9u;
    void seed(uint32_t v) { s = v * 2654435761u + 0x6d2b79f5u; if (!s) s = 1; for (int i = 0; i < 4; i++) next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return float(next() >> 8) * (1.0f / 16777216.0f); }
    float bi() { return uni() * 2.0f - 1.0f; }
};

struct Sine {                                              // phase 0..1
    static constexpr int N = 4096;
    float t[N + 1];
    Sine() { for (int i = 0; i <= N; i++) t[i] = float(std::sin(double(i) * 6.283185307179586 / N)); }
    float operator()(float p) const { p -= std::floor(p); const float x = p * N; const int i = std::min(N - 1, int(x)); return t[i] + (x - float(i)) * (t[i + 1] - t[i]); }
    float u(uint32_t p) const { const uint32_t i = p >> 20; return t[i] + float(p & 0xfffffu) * (1.0f / 1048576.0f) * (t[i + 1] - t[i]); }
};
inline const Sine& sine() { static const Sine s; return s; }

// the step correction of a band-limited edge at t = 0 (t in 0..1, dt = the step in t, never negative)
static inline float blep(float t, float dt) {
    if (t < dt) { const float x = t / dt; return x + x - x * x - 1.0f; }
    if (t > 1.0f - dt) { const float x = (t - 1.0f) / dt; return x * x + x + x + 1.0f; }
    return 0.0f;
}
static inline float ph(uint32_t p) { return float(p >> 8) * (1.0f / 16777216.0f); }
static inline float saw(uint32_t p, float dt) { const float t = ph(p); return 2.0f * t - 1.0f - blep(t, dt); }
static inline float pulse(uint32_t p, float dt, float w) {
    const float t = ph(p); float u = t + 1.0f - w; if (u >= 1.0f) u -= 1.0f;
    return (t < w ? 1.0f : -1.0f) + blep(t, dt) - blep(u, dt) - (2.0f * w - 1.0f);
}

// trapezoidal state-variable filter; k = 1/Q
struct Svf {
    float a1 = 0, a2 = 0, a3 = 0, k = 1.4f, s1 = 0, s2 = 0;
    void set(float hz, float q, float fs) {
        const float g = std::tan(kPi * clampf(hz, 8.0f, 0.45f * fs) / fs); k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void clear() { s1 = s2 = 0; }
    void tick(float x, float& lp, float& bp) {
        const float v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = flush(2.0f * v1 - s1); s2 = flush(2.0f * v2 - s2); lp = v2; bp = v1;
        if (!(std::fabs(s1) < 64.0f && std::fabs(s2) < 64.0f)) clear();                  // never let a filter run away
    }
    float low(float x) { float l, b; tick(x, l, b); return l; }
    float band(float x) { float l, b; tick(x, l, b); return b * k; }                     // unity at the centre
    float high(float x) { float l, b; tick(x, l, b); return x - k * b - l; }
};
struct Dc { float x = 0, y = 0; float run(float in, float r) { y = flush(in - x + r * y); x = in; return y; } void clear() { x = y = 0; } };
struct Lp { float z = 0; float run(float in, float a) { z = flush(z + a * (in - z)); return z; } void clear() { z = 0; } };
static inline float onepole(float hz, float fs) { return 1.0f - std::exp(-kTau * clampf(hz, 1.0f, 0.45f * fs) / fs); }

// 2x down: a 23-tap half-band (windowed sinc), 6 multiplies a sample
struct Half {
    float h[6] = {}, z[32] = {}; int w = 0;
    Half() { for (int i = 0; i < 6; i++) { const int k = 2 * i + 1; const double x = 3.14159265358979 * k, n = 0.5 + 0.5 * k / 12.0;
             h[i] = float(std::sin(x / 2) / x * (0.42 - 0.5 * std::cos(6.283185307179586 * n) + 0.08 * std::cos(12.566370614359172 * n))); }
             float s = 0.5f; for (float v : h) s += 2 * v; for (float& v : h) v /= s; half = 0.5f / s; }
    float half = 0.5f;
    void clear() { std::memset(z, 0, sizeof z); }
    float run(float a, float b) {
        z[w] = a; w = (w + 1) & 31; z[w] = b; w = (w + 1) & 31;
        const int c = w - 13;
        float y = half * z[c & 31];
        for (int i = 0; i < 6; i++) { const int k = 2 * i + 1; y += h[i] * (z[(c - k) & 31] + z[(c + k) & 31]); }
        return y;
    }
};

}  // namespace dz
