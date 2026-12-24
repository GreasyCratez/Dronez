// dz_weather.h - what keeps a drone alive: random walks, five unrelated slow waves, a chaotic attractor run very slowly,
// and four breathing phases that pull together or push apart. All seeded by the Season number and moved once per tick,
// so the same Season gives the same weather whatever the block size.
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
#pragma once
#include "dz_dsp.h"

namespace dz {

class Weather {
    struct Walk {
        float target = 0, a = 0, value = 0, left = 0;
        void run(Rng& g, float dt, float pace) {
            if ((left -= dt) <= 0) { left = pace * (0.12f + 0.3f * g.uni()); target = g.bi(); }
            const float k = std::min(1.0f, dt / (pace * 0.09f));
            a += k * (target - a); value += k * (a - value);
        }
    } pitch_[4], level_[4], colour_[4];
    Rng rng;
    float slowPhase[5] = {}, theta[4] = {};
    float lx = 1, ly = 1, lz = 20;

  public:
    float slow[5] = {}, cx = 0, cy = 0, cz = 0;            // the attractor, -1..1
    float breathe[4] = {};
    float walkPitch(int i) const { return pitch_[i].value; }
    float walkLevel(int i) const { return level_[i].value; }
    float walkColour(int i) const { return colour_[i].value; }

    void reset(int season) {
        rng.seed(uint32_t(season) * 977u + 11u);
        for (int i = 0; i < 4; i++) { pitch_[i] = level_[i] = colour_[i] = Walk(); theta[i] = rng.uni() * kTau; }
        for (auto& p : slowPhase) p = rng.uni();
        lx = 1 + rng.bi() * 6; ly = 1 + rng.bi() * 6; lz = 18 + rng.uni() * 14;
        for (int k = 0; k < 400; k++) orbit(0.008f);       // onto the attractor
        run(0.0001f, 25.0f, 0.0f);
    }
    void orbit(float h) {
        const float dx = 10.0f * (ly - lx), dy = lx * (28.0f - lz) - ly, dz_ = lx * ly - 2.6666667f * lz;
        lx += h * dx; ly += h * dy; lz += h * dz_;
        if (!(std::fabs(lx) < 60 && std::fabs(ly) < 80 && lz > -10 && lz < 90)) { lx = 1; ly = 1; lz = 20; }
    }
    void run(float dt, float pace, float gather) {
        static const float period[5] = { 11, 17, 29, 47, 71 };
        const float stretch = pace / 25.0f;
        for (int i = 0; i < 5; i++) { slowPhase[i] += dt / (period[i] * stretch); slowPhase[i] -= std::floor(slowPhase[i]); slow[i] = sine()(slowPhase[i]); }
        for (int i = 0; i < 4; i++) { pitch_[i].run(rng, dt, pace); level_[i].run(rng, dt, pace); colour_[i].run(rng, dt, pace); }
        orbit(std::min(0.008f, dt * 3.0f / pace));
        cx = clampf(lx / 18.0f, -1, 1); cy = clampf(ly / 24.0f, -1, 1); cz = clampf((lz - 25.0f) / 22.0f, -1, 1);
        static const float spread[4] = { 1.0f, 1.13f, 0.87f, 1.29f };
        const float w = kTau / pace, K = gather * 1.5f * w;
        float d[4];
        for (int i = 0; i < 4; i++) {
            float pull = 0;
            for (int j = 0; j < 4; j++) if (j != i) pull += sine()((theta[j] - theta[i]) * (1.0f / kTau));
            d[i] = w * spread[i] + K * 0.25f * pull;
        }
        for (int i = 0; i < 4; i++) { theta[i] += d[i] * dt; if (theta[i] > kTau) theta[i] -= kTau; if (theta[i] < 0) theta[i] += kTau; breathe[i] = sine()(theta[i] * (1.0f / kTau) + 0.25f); }
    }
};

}  // namespace dz
