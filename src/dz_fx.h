// dz_fx.h - everything after the four stations, one sample at a time at the sample rate:
//   filter pair (with its slow sweep) -> throat (three vowel peaks) -> two cross-fed delays whose times bend themselves
//   -> drive / fold / rust / top -> hall -> haze (a loop that can be frozen and then loses nothing) -> low cut, tilt, width.
// Every loop passes a saturator and a DC blocker, or is orthogonal (the frozen haze).
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
#pragma once
#include <vector>
#include "gc_memory.h"
#include "dz_dsp.h"

namespace dz {

struct FxSet {
    float cutoff = 3500, reso = 0.2f, split = 0.35f; int shape = 0;
    float throat = 0, vowel = 0.3f;
    float timeA = 0.37f, timeB = 0.53f, repeats = 0.45f, delay = 0.25f, bend = 0.2f, bendRate = 0.07f, crossFeed = 0.5f, delayTone = 0.5f;
    float drive = 0.15f, fold = 0, rust = 0, top = 0.75f;
    float hall = 0.35f, size = 0.7f, damp = 0.4f, pre = 0.03f;
    float haze = 0.2f, hazeLong = 0.6f, hazeTone = 0.55f; bool freeze = false;
    float lowcut = 25, tone = 0, width = 1;
    float hush = 0;                                        // 0..1 after Still: the loops let go
};

class Fx {
    static constexpr int kDelay = 1 << 18, kLine = 1 << 14, kPre = 1 << 15, kDiff = 1 << 11, kHaze = 1 << 17, N = 8;
    gc::Twin<float> da_, db_, pre_, line_[N], diff_[4], hz_[4];      // two copies: a preset pick swaps them, it wipes nothing
    Svf f1l_, f1r_, f2l_, f2r_, vl_[3], vr_[3];
    Dc dcl_, dcr_, dal_, dbl_;
    Lp lpa_, lpb_, topl_, topr_, tl_, tr_, hcl_, hcr_, lp_[N], hlp_[4], flw_;
    float st_[8] = {}, prevL_ = 0, prevR_ = 0, holdL_ = 0, holdR_ = 0, rustAt_ = 0;
    float len_[N] = {}, g_[N] = {}, mod_[N] = {}, modStep_[N] = {}, lfo_[N] = {};
    int hzLen_[4] = {}, dlen_[4] = {}, wd_ = 0, wl_ = 0, wp_ = 0, wx_ = 0, wh_ = 0;
    float fs_ = 44100, ta_ = 16000, tb_ = 23000, taT_ = 16000, tbT_ = 23000, bendPh_ = 0;
    // smoothed amounts
    float thr_ = 0, dly_ = 0, drv_ = 0, fld_ = 0, rst_ = 0, hall_ = 0, haze_ = 0, wid_ = 1, ton_ = 0, fb_ = 0, xf_ = 0.5f, hg_ = 0.99f, hin_ = 1;
    // per tick coefficients
    float dA_ = 0.5f, topA_ = 1, hcK_ = 0.99f, dampA_ = 0.6f, hzA_ = 0.6f, preN_ = 1000, t60_ = -1, fbT_ = 0, hgT_ = 0.99f, hinT_ = 1;
    FxSet s_;

    static float read(const gc::Twin<float>& b, int w, float d) {
        const int m = int(b.size()) - 1, i = int(d); const float f = d - float(i);
        const float a = b[size_t((w - i) & m)], c = b[size_t((w - i - 1) & m)];
        return a + f * (c - a);
    }

  public:
    Fx() {
        da_.assign(kDelay, 0); db_.assign(kDelay, 0); pre_.assign(kPre, 0);
        for (auto& b : line_) b.assign(kLine, 0);
        for (auto& b : diff_) b.assign(kDiff, 0);
        for (auto& b : hz_) b.assign(kHaze, 0);
    }
    void prepare(float fs) {
        fs_ = fs;
        static const float ms[N] = { 48.9f, 57.1f, 66.3f, 73.7f, 83.1f, 91.9f, 101.3f, 113.9f }, hm[4] = { 313.7f, 431.9f, 577.3f, 709.1f }, dm[4] = { 5.9f, 8.7f, 12.3f, 17.9f };
        for (int k = 0; k < N; k++) len_[k] = std::min(float(kLine - 64), ms[k] * 0.001f * fs);
        for (int k = 0; k < 4; k++) { hzLen_[k] = std::min(kHaze - 1, int(hm[k] * 0.001f * fs)) | 1; dlen_[k] = std::min(kDiff - 1, int(dm[k] * 0.001f * fs)); }
        clear();
    }
    // once a block, before run()
    void tend(int n) {
        for (auto* b : { &da_, &db_, &pre_ }) b->tend(n);
        for (auto& b : line_) b.tend(n);
        for (auto& b : diff_) b.tend(n);
        for (auto& b : hz_) b.tend(n);
    }
    void clear() {
        for (auto* b : { &da_, &db_, &pre_ }) b->clear();
        for (auto& b : line_) b.clear();
        for (auto& b : diff_) b.clear();
        for (auto& b : hz_) b.clear();
        for (Svf* f : { &f1l_, &f1r_, &f2l_, &f2r_, &vl_[0], &vl_[1], &vl_[2], &vr_[0], &vr_[1], &vr_[2] }) f->clear();
        for (Dc* d : { &dcl_, &dcr_, &dal_, &dbl_ }) d->clear();
        for (Lp* l : { &lpa_, &lpb_, &topl_, &topr_, &tl_, &tr_, &hcl_, &hcr_, &flw_ }) l->clear();
        for (auto& l : lp_) l.clear();
        for (auto& l : hlp_) l.clear();
        std::memset(st_, 0, sizeof st_); prevL_ = prevR_ = holdL_ = holdR_ = rustAt_ = 0; wd_ = wl_ = wp_ = wx_ = wh_ = 0; t60_ = -1;
        static const float start[N] = { 0, .13f, .29f, .41f, .53f, .67f, .79f, .91f }; for (int k = 0; k < N; k++) lfo_[k] = start[k];
        bendPh_ = 0;
    }

    // once a tick. sweep = octaves added to the filter's cut-off. snap = take every value at once
    void set(const FxSet& s, float sweep, float dt, bool snap) {
        s_ = s;
        const float cut = clampf(s.cutoff * std::exp2(sweep), 30.0f, 19000.0f), q = 0.6f + s.reso * s.reso * 11.0f;
        const float open = std::exp2(s.split * 3.0f);
        if (s.shape == 1) { f1l_.set(cut * (1 + s.split * 1.5f), q, fs_); f1r_.set(cut * (1 + s.split * 1.5f) * 1.012f, q, fs_); f2l_.set(cut / open, 0.7f, fs_); f2r_.set(cut / open * 1.012f, 0.7f, fs_); }
        else if (s.shape == 2) { f1l_.set(cut, 1.0f + q, fs_); f1r_.set(cut * 1.012f, 1.0f + q, fs_); f2l_.set(cut * std::exp2(0.6f + s.split * 3.0f), 1.0f + q, fs_); f2r_.set(cut * std::exp2(0.6f + s.split * 3.0f) * 0.988f, 1.0f + q, fs_); }
        else { f1l_.set(cut, q, fs_); f1r_.set(cut * 1.012f, q, fs_); f2l_.set(cut * open, 0.75f, fs_); f2r_.set(cut * open * 0.988f, 0.75f, fs_); }
        static const float vow[5][3] = { { 700, 1100, 2600 }, { 500, 1800, 2500 }, { 300, 2300, 3000 }, { 450, 800, 2600 }, { 325, 700, 2500 } };
        const float at = clampf(s.vowel, 0, 1) * 4.0f; const int i = std::min(3, int(at)); const float f = at - float(i);
        for (int k = 0; k < 3; k++) { const float hz = vow[i][k] + f * (vow[i + 1][k] - vow[i][k]); vl_[k].set(hz, 7.0f + 2.0f * float(k), fs_); vr_[k].set(hz * 1.015f, 7.0f + 2.0f * float(k), fs_); }
        bendPh_ += dt * s.bendRate; bendPh_ -= std::floor(bendPh_);
        const float b = s.bend * s.bend * 0.035f, env = std::min(1.0f, flw_.z * 2.0f) * s.bend * 0.012f;
        taT_ = clampf(s.timeA * fs_ * (1.0f + b * sine()(bendPh_) + env), 32.0f, float(kDelay - 8));
        tbT_ = clampf(s.timeB * fs_ * (1.0f + b * sine()(bendPh_ * 1.0f + 0.37f) - env), 32.0f, float(kDelay - 8));
        dA_ = onepole(700.0f * std::exp2(s.delayTone * 4.5f), fs_);
        topA_ = s.top > 0.995f ? 1.0f : onepole(900.0f * std::exp2(s.top * 4.5f), fs_);
        hcK_ = std::exp(-kTau * clampf(s.lowcut, 15.0f, 300.0f) / fs_);
        const float t60 = 0.8f * std::exp2(s.size * 4.6f);
        if (std::fabs(t60 - t60_) > 0.002f * t60) { t60_ = t60; for (int j = 0; j < N; j++) g_[j] = std::exp(-6.908f * len_[j] / (t60 * fs_)); }
        dampA_ = 1.0f - (0.08f + 0.68f * s.damp);
        preN_ = clampf(s.pre * fs_, 1.0f, float(kPre - 4));
        for (int j = 0; j < N; j++) {
            lfo_[j] += (0.09f + 0.037f * float(j)) * dt; lfo_[j] -= std::floor(lfo_[j]);
            const float next = sine()(lfo_[j]) * 0.00033f * fs_; modStep_[j] = (next - mod_[j]) / float(TICK);
        }
        const bool fr = s.freeze && s.hush < 0.01f;
        const float hz60 = 2.0f * std::exp2(s.hazeLong * 5.0f);
        hgT_ = fr ? 1.0f : std::exp(-6.908f * 0.5f / hz60) * (1.0f - 0.35f * s.hush);
        hinT_ = fr ? 0.0f : 1.0f;
        hzA_ = fr ? 1.0f : onepole(600.0f * std::exp2(s.hazeTone * 4.6f), fs_);
        fbT_ = s.repeats * 0.97f * (1.0f - 0.85f * s.hush);
        if (snap) { ta_ = taT_; tb_ = tbT_; thr_ = s.throat; dly_ = s.delay; drv_ = s.drive; fld_ = s.fold; rst_ = s.rust; hall_ = s.hall; haze_ = s.haze; wid_ = s.width; ton_ = s.tone; fb_ = fbT_; xf_ = s.crossFeed; hg_ = hgT_; hin_ = hinT_; for (int j = 0; j < N; j++) { mod_[j] = 0; modStep_[j] = 0; } }
    }

    // one sample in and out; feed = what goes back to the reeds
    void run(float& L, float& R, float& feed) {
        const float k = 0.0015f;
        thr_ += k * (s_.throat - thr_); dly_ += k * (s_.delay - dly_); drv_ += k * (s_.drive - drv_); fld_ += k * (s_.fold - fld_); rst_ += k * (s_.rust - rst_);
        hall_ += k * (s_.hall - hall_); haze_ += k * (s_.haze - haze_); wid_ += k * (s_.width - wid_); ton_ += k * (s_.tone - ton_); xf_ += k * (s_.crossFeed - xf_);
        fb_ += k * (fbT_ - fb_); hg_ += 0.004f * (hgT_ - hg_); hin_ += 0.002f * (hinT_ - hin_);

        float l = dcl_.run(L, 0.9988f), r = dcr_.run(R, 0.9988f);
        // ---- filter pair ----
        const float rq = 1.0f / (1.0f + 1.4f * s_.reso), band = 1.7f / (1.0f + 0.5f * s_.reso);
        if (s_.shape == 1) { l = f2l_.high(f1l_.low(l)); r = f2r_.high(f1r_.low(r)); l *= band; r *= band; }
        else if (s_.shape == 2) { const float a = f1l_.band(l), b = f2l_.band(l), c = f1r_.band(r), d = f2r_.band(r); l = 0.12f * l + 0.9f * a + 0.7f * b; r = 0.12f * r + 0.9f * c + 0.7f * d; }
        else { l = f2l_.low(f1l_.low(l)) * rq; r = f2r_.low(f1r_.low(r)) * rq; }
        // ---- throat ----
        if (thr_ > 0.001f) {
            const float a = vl_[0].band(l) + 0.75f * vl_[1].band(l) + 0.45f * vl_[2].band(l), b = vr_[0].band(r) + 0.75f * vr_[1].band(r) + 0.45f * vr_[2].band(r);
            l += thr_ * (3.6f * a - l); r += thr_ * (3.6f * b - r);
        }
        flw_.run(std::fabs(l) + std::fabs(r), 0.0006f);
        // ---- delays ----
        ta_ += 0.00012f * (taT_ - ta_); tb_ += 0.00012f * (tbT_ - tb_);
        const float a = read(da_, wd_, ta_), b = read(db_, wd_, tb_);
        const float fa = lpa_.run((1.0f - xf_) * a + xf_ * b, dA_), fbb = lpb_.run((1.0f - xf_) * b + xf_ * a, dA_);
        da_[size_t(wd_)] = dal_.run(soft(0.85f * l + 0.15f * r + fa * fb_), 0.9975f);
        db_[size_t(wd_)] = dbl_.run(soft(0.15f * l + 0.85f * r + fbb * fb_), 0.9975f);
        wd_ = (wd_ + 1) & (kDelay - 1);
        l += a * dly_ * 0.9f; r += b * dly_ * 0.9f;
        // ---- dirt, shaped twice a sample ----
        if (drv_ > 0.001f || fld_ > 0.001f) {
            const float g = 1.0f + 11.0f * drv_ * drv_, make = 1.0f / (1.0f + 3.2f * drv_ * drv_);
            auto shape = [&](float x) {
                float y = soft(x * g) * make;
                if (fld_ > 0.001f) y += fld_ * (0.6f * sine()(y * (0.25f + 0.9f * fld_)) - y);
                return y;
            };
            const float x = 0.5f * (shape(0.5f * (l + prevL_)) + shape(l)), y = 0.5f * (shape(0.5f * (r + prevR_)) + shape(r));
            prevL_ = l; prevR_ = r; l = x; r = y;
        } else { prevL_ = l; prevR_ = r; }
        if (rst_ > 0.001f) {
            rustAt_ += 1.0f; const float every = 1.0f + 14.0f * rst_ * rst_;
            if (rustAt_ >= every) { rustAt_ -= every; holdL_ = l; holdR_ = r; }
            const float m = std::min(1.0f, rst_ * 3.0f); l += m * (holdL_ - l); r += m * (holdR_ - r);
        }
        l = topl_.run(l, topA_); r = topr_.run(r, topA_);

        // ---- hall ----
        pre_[size_t(wp_)] = 0.5f * (l + r);
        float x = read(pre_, wp_, preN_); wp_ = (wp_ + 1) & (kPre - 1);
        for (int j = 0; j < 4; j++) { const float z = diff_[j][size_t((wx_ - dlen_[j]) & (kDiff - 1))], v = x + 0.6f * z; diff_[j][size_t(wx_)] = v; x = z - 0.6f * v; }
        wx_ = (wx_ + 1) & (kDiff - 1);
        float o[N];
        for (int j = 0; j < N; j++) { mod_[j] += modStep_[j]; o[j] = lp_[j].run(read(line_[j], wl_, len_[j] + mod_[j]) * g_[j], dampA_); }
        const float wetL = o[0] + o[2] - o[4] + o[6] - 0.5f * o[1] + 0.5f * o[5], wetR = o[1] + o[3] + o[5] - o[7] - 0.5f * o[0] + 0.5f * o[4];
        for (int h = 1; h < N; h <<= 1)
            for (int p = 0; p < N; p += h << 1)
                for (int q = p; q < p + h; q++) { const float m = o[q], z = o[q + h]; o[q] = m + z; o[q + h] = m - z; }
        for (int j = 0; j < N; j++) line_[j][size_t(wl_)] = clampf(o[j] * 0.35355339f + ((j & 2) ? -x : x) * 0.35f, -4.0f, 4.0f);
        wl_ = (wl_ + 1) & (kLine - 1);
        const float hg = hall_ * 0.55f;
        l = l * (1.0f - 0.35f * hall_) + wetL * hg; r = r * (1.0f - 0.35f * hall_) + wetR * hg;

        // ---- haze ----
        {
            float q[4];
            for (int j = 0; j < 4; j++) { q[j] = hz_[j][size_t((wh_ - hzLen_[j]) & (kHaze - 1))]; if (hzA_ < 0.999f) q[j] = hlp_[j].run(q[j], hzA_); else hlp_[j].z = q[j]; }
            const float hl = q[0] + q[2], hr = q[1] + q[3];
            const float s0 = q[0] + q[1], s1 = q[0] - q[1], s2 = q[2] + q[3], s3 = q[2] - q[3];
            const float m[4] = { 0.5f * (s0 + s2), 0.5f * (s1 + s3), 0.5f * (s0 - s2), 0.5f * (s1 - s3) };
            const float inL = l * 0.3f * hin_, inR = r * 0.3f * hin_;
            for (int j = 0; j < 4; j++) hz_[j][size_t(wh_)] = flush(clampf(m[j] * hg_ + ((j & 1) ? inR : inL), -2.0f, 2.0f));
            wh_ = (wh_ + 1) & (kHaze - 1);
            l += hl * haze_ * 0.9f; r += hr * haze_ * 0.9f;
        }
        feed = 0.5f * (l + r);
        // ---- out: low cut, tilt, width ----
        st_[0] = flush(hcK_ * (st_[0] + l - st_[1])); st_[1] = l; st_[2] = flush(hcK_ * (st_[2] + st_[0] - st_[3])); st_[3] = st_[0];
        st_[4] = flush(hcK_ * (st_[4] + r - st_[5])); st_[5] = r; st_[6] = flush(hcK_ * (st_[6] + st_[4] - st_[7])); st_[7] = st_[4];
        l = st_[2]; r = st_[6];
        const float lowL = tl_.run(l, 0.11f), lowR = tr_.run(r, 0.11f);
        const float gl = ton_ < 0 ? 1.0f - 0.3f * ton_ : 1.0f - 0.55f * ton_, gh = ton_ < 0 ? 1.0f + 0.8f * ton_ : 1.0f + 1.0f * ton_;
        l = lowL * gl + (l - lowL) * gh; r = lowR * gl + (r - lowR) * gh;
        const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * wid_;
        L = mid + side; R = mid - side;
    }
};

}  // namespace dz
