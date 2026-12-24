// dz_sources.h - one station: two reeds of one of ten kinds. Both reeds run at twice the sample rate (the strings, bowls
// and winds at the sample rate, read twice). Pitch can be modulated per sample (cross FM and feed); the kinds that have no
// phase to push (String, Bowl, Wind) are moved in loudness by the same signal instead.
//
//   Reed    triangle to square            Hum     two warm saws through a low-pass
//   Pipe    narrow pulse, two fixed peaks String  plucked waveguide, grazing bridge, slow four-pluck cycle
//   Wheel   bowed saw, buzz past a push   Bowl    eight long modes, struck again by chance
//   Wind    noise through two bands       Swarm   seven detuned saws
//   Endless octave stack that only rises or only falls       Under   squares and their undertones /1 to /8
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
#pragma once
#include "dz_dsp.h"

namespace dz {

enum Source { REED, HUM, PIPE, STRING, WHEEL, BOWL, WIND, SWARM, ENDLESS, UNDER };

struct Voicing {                                           // what a station is asked to do for the next tick
    float f1 = 110, f2 = 110.2f;                           // Hz
    float colour = 0.3f, buzz = 0.4f, pluck = 4, strike = 0.4f, stair = 0.3f, spread = 0.3f, focus = 0.6f;
    int under = 2;
};

class Station {
    static constexpr int kLine = 1 << 13, kModes = 4, kStack = 6;
    struct Reed {
        uint32_t p = 0, p2 = 0, sw[4] = {}, st[kStack] = {};
        float inc = 0, inc2 = 0, dsw[4] = {}, dst[kStack] = {}, ast[kStack] = {};
        Lp lp; Svf b1, b2;
        float line[kLine] = {}; int w = 0; float len = 200, lenNow = 200, ap_x = 0, ap_y = 0, loss = 0, excite = 0; Lp exl; Dc dc;
        float re[kModes] = {}, im[kModes] = {}, mc[kModes] = {}, ms[kModes] = {};
        float hold = 0, last = 0, peak = 0;
    } reed[2];
    Svf pipeA, pipeB;
    Rng rng;
    float fs = 44100, fs2 = 88200, sr2u = 1;
    int type = -1;
    float colour = 0.3f, lpA = 0.3f, wg = 1, width = 0.2f, stairAt = 0, cycle = 0, dcR = 0.999f, buzz = 0.4f, under = 2;
    float windMix = 0;
    int substep = 0;

  public:
    float out[2] = {};                                     // the two reeds, last sample
    void prepare(float rate) { fs = rate; fs2 = rate * 2; sr2u = float(4294967296.0 / double(fs2)); dcR = 1.0f - kTau * 4.0f / fs; }
    void clear(uint32_t seed) {
        for (auto& r : reed) {
            std::memset(r.line, 0, sizeof r.line); r.w = 0; r.ap_x = r.ap_y = r.excite = r.hold = r.last = r.peak = 0; r.lp.clear(); r.b1.clear(); r.b2.clear(); r.exl.clear(); r.dc.clear();
            for (int k = 0; k < kModes; k++) r.re[k] = r.im[k] = 0;
        }
        pipeA.clear(); pipeB.clear();
        rng.seed(seed);
        for (auto& r : reed) { r.p = rng.next(); r.p2 = rng.next(); for (auto& x : r.sw) x = rng.next(); for (auto& x : r.st) x = rng.next(); }
        stairAt = 0; cycle = 0; substep = 0; type = -1; out[0] = out[1] = 0;
    }
    int kind() const { return type; }
    float level(int r) { const float x = reed[r].peak; reed[r].peak = 0; return x; }

    void strikeNow(float amount) {                          // a bowl is struck, a string plucked
        if (type == BOWL) for (auto& r : reed) for (int k = 0; k < kModes; k++) {
            r.re[k] += amount * (0.55f + 0.45f * rng.uni()) * (k == 0 ? 0.75f : k == 1 ? 0.45f * (0.5f + colour) : (k == 2 ? 0.28f : 0.15f) * (0.2f + colour * 1.4f));
            const float m = std::fabs(r.re[k]) + std::fabs(r.im[k]); if (m > 1.3f) { r.re[k] *= 1.3f / m; r.im[k] *= 1.3f / m; }
        }
    }

    // once a tick: the kind, the pitches and everything derived from them
    void set(int newType, const Voicing& v, float dt) {
        const bool fresh = newType != type;
        if (fresh) {
            type = newType;
            for (auto& r : reed) { std::memset(r.line, 0, sizeof r.line); r.ap_x = r.ap_y = r.excite = 0; r.lp.clear(); r.b1.clear(); r.b2.clear(); r.dc.clear(); for (int k = 0; k < kModes; k++) r.re[k] = r.im[k] = 0; }
            cycle = 0;
        }
        colour = clampf(v.colour, 0, 1); buzz = clampf(v.buzz, 0, 1); under = float(v.under);
        const float f[2] = { clampf(v.f1, 8.0f, 0.2f * fs), clampf(v.f2, 8.0f, 0.2f * fs) };
        for (int n = 0; n < 2; n++) {
            Reed& r = reed[n];
            r.inc = f[n] * sr2u;
            switch (type) {
                case HUM: r.inc2 = r.inc * 1.0021f; lpA = 0; break;
                case UNDER: r.inc2 = r.inc / float(std::min(8, v.under + n)); break;
                case SWARM: {
                    static const float d[2][4] = { { -1.0f, -0.37f, 0.41f, 0.93f }, { -0.71f, 0.05f, 0.66f, 0 } };
                    for (int k = 0; k < (n ? 3 : 4); k++) r.dsw[k] = r.inc * (1.0f + d[n][k] * v.spread * v.spread * 0.018f + d[n][k] * 0.0006f);
                    break;
                }
                default: r.inc2 = r.inc; break;
            }
        }
        if (type == HUM || type == WHEEL || type == UNDER) {
            const float c = colour;
            lpA = onepole(f[0] * (type == HUM ? 1.6f + 22.0f * c * c : type == WHEEL ? 3.0f + 26.0f * c * c : 3.0f + 14.0f * c) + 120.0f, fs2);
        }
        if (type == PIPE) { width = 0.27f - 0.21f * colour; pipeA.set(880.0f + 120.0f * colour, 6.0f, fs2); pipeB.set(2350.0f + 500.0f * colour, 7.0f, fs2); }
        if (type == STRING) {
            const float am = 0.12f * buzz, t60 = 9.0f;
            for (int n = 0; n < 2; n++) {
                Reed& r = reed[n];
                r.len = clampf(fs / f[n] - 0.22f - (1.0f - am) / (1.0f + am) + 4.0f * fs / (kTau * f[n] * f[n]), 2.0f, float(kLine - 4));   // the last term undoes the DC blocker's lead
                if (fresh) r.lenNow = r.len;
                r.loss = std::exp(-6.908f / std::max(1.0f, f[n] * t60));
            }
            const float period = clampf(v.pluck, 1.0f, 20.0f), was = cycle;
            cycle += dt / period; if (cycle >= 1) cycle -= 1;
            static const float at[4] = { 0.0f, 0.333f, 0.5f, 0.667f };      // two plucks each, the four of a drone lute
            for (int k = 0; k < 4; k++) {
                const bool crossed = fresh ? k == 0 : (was <= at[k] && cycle > at[k]) || (cycle < was && (at[k] >= was || at[k] < cycle));
                if (crossed) { Reed& r = reed[k & 1]; r.excite = r.len; }
            }
        }
        if (type == BOWL) {
            static const float ratio[kModes] = { 1.0f, 2.76f, 5.40f, 8.93f };
            for (auto& r : reed) for (int k = 0; k < kModes; k++) {
                const float hz = f[&r - reed] * ratio[k];
                const float t60 = (22.0f - 9.0f * colour) / (1.0f + 0.55f * float(k));
                const float radius = hz < 0.42f * fs ? std::exp(-6.908f / (t60 * fs)) : 0.0f, w = kTau * hz / fs;
                r.mc[k] = radius * std::cos(w); r.ms[k] = radius * std::sin(w);
            }
            const float p = dt * (0.02f + 0.9f * v.strike * v.strike);
            if (fresh) strikeNow(0.8f); else if (rng.uni() < p) strikeNow(0.25f + 0.55f * rng.uni());
        }
        if (type == WIND) {
            const float q = 6.0f + 90.0f * v.focus * v.focus;
            for (int n = 0; n < 2; n++) { reed[n].b1.set(f[n], q, fs); reed[n].b2.set(f[n] * 2.003f, q, fs); }
            wg = std::min(40.0f, 0.55f * std::sqrt(q * fs / (kPi * f[0])) * 0.55f);
            windMix = colour;
        }
        if (type == ENDLESS) {
            stairAt += dt * v.stair * std::fabs(v.stair) * 0.06f; stairAt -= std::floor(stairAt);
            for (int n = 0; n < 2; n++) {
                Reed& r = reed[n];
                float norm = 0;
                for (int k = 0; k < kStack; k++) {
                    float x = (float(k) + stairAt) / float(kStack); x -= std::floor(x);
                    const float hz = f[n] * 0.125f * std::exp2(x * float(kStack));
                    r.dst[k] = std::min(hz, 0.22f * fs2) * sr2u;
                    const float s = sine()(x * 0.5f);
                    r.ast[k] = hz < 0.3f * fs ? s * s * (1.0f - (1.0f - colour) * 0.8f * x) : 0.0f;
                    norm += r.ast[k] * r.ast[k];
                }
                norm = 0.75f / std::sqrt(std::max(0.2f, norm));
                for (int k = 0; k < kStack; k++) r.ast[k] *= norm;
            }
        }
    }

    // one sample at 2x. fm = factor on the pitch (1 = untouched), may be negative: the reed then runs backwards
    void run(float fm) {
        const bool low = (substep ^= 1) != 0;              // the resonant kinds work every second substep
        auto step = [fm](float inc) { return uint32_t(int32_t(clampf(inc * fm, -1.9e9f, 1.9e9f))); };
        for (int n = 0; n < 2; n++) {
            Reed& r = reed[n];
            const float dt = std::min(0.45f, std::fabs(r.inc * fm) * (1.0f / 4294967296.0f));
            float y = 0;
            switch (type) {
                case REED: {
                    r.p += step(r.inc);
                    const float t = ph(r.p), tri = 4.0f * std::fabs(t - 0.5f) - 1.0f;
                    y = 0.9f * tri;
                    if (colour > 0.001f) y += colour * (0.55f * pulse(r.p + 0xC0000000u, dt, 0.5f) - 0.9f * tri * 0.75f);
                    break;
                }
                case HUM: {
                    r.p += step(r.inc); r.p2 += step(r.inc2);
                    y = 0.8f * r.lp.run(0.5f * (saw(r.p, dt) + saw(r.p2, dt)) , lpA);
                    break;
                }
                case PIPE: {
                    r.p += step(r.inc);
                    y = 0.38f * pulse(r.p, dt, width);
                    break;
                }
                case WHEEL: {
                    r.p += step(r.inc);
                    const float t = ph(r.p);
                    float x = saw(r.p, dt) + (rng.bi()) * 0.06f;
                    y = 0.75f * r.lp.run(x, lpA);
                    if (buzz > 0.35f && t < 0.16f) { const float e = (buzz - 0.35f) * 1.54f, env = 1.0f - t * 6.25f; y += e * env * env * (0.55f * rng.bi() + 0.35f); }
                    break;
                }
                case SWARM: {
                    const int m = n ? 3 : 4;
                    float s = 0;
                    for (int k = 0; k < m; k++) { r.sw[k] += step(r.dsw[k]); s += saw(r.sw[k], std::min(0.45f, std::fabs(r.dsw[k] * fm) * (1.0f / 4294967296.0f))); }
                    y = s * (n ? 0.42f : 0.36f);
                    break;
                }
                case ENDLESS: {
                    for (int k = 0; k < kStack; k++) { r.st[k] += step(r.dst[k]); y += r.ast[k] * sine().u(r.st[k]); }
                    break;
                }
                case UNDER: {
                    r.p += step(r.inc); r.p2 += step(r.inc2);
                    const float x = (1.0f - 0.75f * colour) * pulse(r.p, dt, 0.5f) + (0.25f + 0.75f * colour) * pulse(r.p2, std::max(1e-6f, dt / under), 0.5f);
                    y = 0.45f * r.lp.run(x, lpA);
                    break;
                }
                case STRING: {
                    if (low) {
                        r.lenNow += 0.002f * (r.len - r.lenNow);
                        float d = r.lenNow; const int i = int(d); d -= float(i);
                        const float a = r.line[(r.w - i) & (kLine - 1)], b = r.line[(r.w - i - 1) & (kLine - 1)];
                        float x = a + d * (b - a);
                        const float g = buzz * (x > 0 ? 0.42f : -0.14f);              // the bridge: the loop is shorter on one side
                        const float z = g * x + r.ap_x - g * r.ap_y; r.ap_x = x; r.ap_y = flush(z);
                        float v = r.loss * (0.78f * r.ap_y + 0.22f * r.hold); r.hold = r.ap_y;
                        v = r.dc.run(v, dcR);
                        if (r.excite > 0) { r.excite -= 1; v += r.exl.run(rng.bi(), 0.12f + 0.75f * colour) * 0.55f; }
                        r.line[r.w] = clampf(v, -2.0f, 2.0f); r.w = (r.w + 1) & (kLine - 1);
                        r.last = v * 2.8f;
                    }
                    y = r.last * (1.0f + 0.6f * (fm - 1.0f));
                    break;
                }
                case BOWL: {
                    if (low) {
                        float s = 0;
                        for (int k = 0; k < kModes; k++) {
                            const float a = r.re[k], b = r.im[k];
                            r.re[k] = flush(r.mc[k] * a - r.ms[k] * b); r.im[k] = flush(r.ms[k] * a + r.mc[k] * b);
                            s += r.im[k];
                        }
                        r.last = s * 0.95f;
                    }
                    y = r.last * (1.0f + 0.6f * (fm - 1.0f));
                    break;
                }
                case WIND: {
                    if (low) {
                        const float x = rng.bi();
                        r.last = wg * (r.b1.band(x) + windMix * 0.7f * r.b2.band(x));
                    }
                    y = r.last * (1.0f + 0.6f * (fm - 1.0f));
                    break;
                }
                default: break;
            }
            if (!(std::fabs(y) < 8.0f)) y = 0;
            out[n] = y;
            reed[n].peak = std::max(reed[n].peak, std::fabs(y));
        }
        if (type == PIPE) {                                  // the fixed peaks of a pipe's chamber, one pair per station
            const float m = out[0] + out[1], a = pipeA.band(m) * 0.55f, b = pipeB.band(m) * 0.4f;
            out[0] += a + b; out[1] += a - b;
        }
    }
};

}  // namespace dz
