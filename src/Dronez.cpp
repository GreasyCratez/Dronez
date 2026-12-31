// GreasyCratez Dronez: a drone machine you can play like a weather system. SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
//
// Signal flow:
//   a key (or the Root knob) -> a root note for each of four stations -> x the station's just ratio and octave
//   -> two reeds per station, Beat Hz apart (src/dz_sources.h, ten kinds), worked at twice the sample rate
//   -> each station's envelope (Rise / Fall / Floor) x Level, moved by the Weather (src/dz_weather.h)
//   -> Cross: the station before (Ring) or the partner (Pairs) modulates the pitch; Feed: the finished sound does too
//   -> half-band back to the sample rate -> src/dz_fx.h: filter pair -> throat -> two bending delays -> drive / fold /
//      rust -> hall -> haze -> low cut, tone, width -> volume -> out
//
// The parameters, group by group (list, order and ids live in tools/panel.py, which writes src/dz_params.h):
//   Volume            parameter 0, harmless (the MPC nudges it on every load)
//   PLAY              Root (the drone's note), Ratio Set (writes the four Ratios), Rise, Fall, Colour (all stations)
//   TUNE              per station: Source, Ratio, Octave, Beat (how far apart, in Hz, its two reeds are)
//   REEDS             per station: Colour, Level, Drift, Floor (how loud it stays once it has been let go)
//   CROSS             how hard each station is modulated, Cross (all of it), Feed, Routing; then what only some kinds
//                     use: Buzz (String, Wheel), Pluck Cycle (String), Strikes (Bowl), Stair (Endless), Swarm Spread,
//                     Under (the divisor), Wind Focus, and Bellows (a slow push on the blown kinds)
//   WEATHER           Season (the seed), Drift (pitch), Tide (levels), Wander (colour), Gather (breathe together, or
//                     push apart), Pace (seconds for one change), Cross Talk (stations move each other), Swell (how much
//                     aftertouch does)
//   FILTER, DELAY, SPACE   as their names say
//   KEYS              Keys (Root: a key moves everything; Chord: keys take the stations in turn; Stations: four key
//                     ranges, one a station), Glide, Bend, Hold (a key starts it, the same key lets it go), Velocity,
//                     Mod Wheel, Glass Up (what moving up the weather glass adds to), Still
//   touch             Station A to D On (tap a tube), Glass Lift (the weather glass up and down)
//   written by us     8 filament lamps, the glass needle and the mist: reported only when they change, never in the two
//                     seconds after a load. Nothing in the sound reads them. A key press also writes Root, and a Ratio
//                     Set pick the four Ratios, so the knobs follow.
//
// Silent on load. All-notes-off and all-sound-off always end the drone.
//
// Realtime: no allocation, locks, files or logging in process(). Everything is built in the constructor.
#include "dz_params.h"
#include "gc_levels.h"
#include "dz_sources.h"
#include "dz_weather.h"
#include "dz_fx.h"
#include "dz_bank.h"
#include "gc_preset_report.h"

#include <atomic>
#include <memory>

using namespace dz;

namespace dz {
struct Engine {
    Station st[4];
    Weather weather;
    Fx fx;
    Half halfL, halfR;
    // keys and gates
    bool gate[4] = {}, used[4] = {};                       // used: has been started since the last Still (Floor applies)
    int key[4] = { -1, -1, -1, -1 };                       // the key that holds the station
    float note[4] = { 36, 36, 36, 36 }, noteNow[4] = { 36, 36, 36, 36 }, vel[4] = { 1, 1, 1, 1 };
    bool held[128] = {};
    int turn = 0;
    bool pedal = false, pedalOwes[4] = {};
    float bendNow = 0, press = 0, pressNow = 0, wheel = 0;
    // smoothed per station
    float env[4] = {}, amp[4] = {}, ampStep[4] = {}, colourNow[4] = {}, fmI[4] = {}, fmF[4] = {}, gain[4] = {};
    int kind[4] = { 0, 1, 0, 1 };
    float modOut[4] = {}, fed = 0, feedSig = 0, feedAmt = 0;
    Dc feedDc; Lp feedLp; float feedA = 0.5f;
    float lamp[8] = {}, beatPh[4] = {}, needle = 0, mist = 0, mistPh = 0;
    float bellowsPh = 0, sweepPh = 0, follow[4] = {};
    float vol = 0, volT = 0, fade = 1, fadeStep = 0, hush = 0;
    bool stilling = false;
    int tickAt = 0, sleepFor = 0; bool sleeping = true, snap = true;
    int season = -1;
    Rng rng;

    bool anyGate() const { return gate[0] || gate[1] || gate[2] || gate[3]; }
    bool running() const { return anyGate() || env[0] > 1e-4f || env[1] > 1e-4f || env[2] > 1e-4f || env[3] > 1e-4f; }

    void clear(float sr, int seasonNow) {
        season = seasonNow;
        for (int i = 0; i < 4; i++) {
            st[i].prepare(sr); st[i].clear(uint32_t(seasonNow) * 131u + uint32_t(i) + 1u);
            gate[i] = used[i] = pedalOwes[i] = false; key[i] = -1; env[i] = amp[i] = ampStep[i] = modOut[i] = gain[i] = follow[i] = beatPh[i] = 0; vel[i] = 1;
        }
        for (auto& h : held) h = false;
        for (auto& l : lamp) l = 0;
        weather.reset(seasonNow); rng.seed(uint32_t(seasonNow));
        fx.prepare(sr); halfL.clear(); halfR.clear(); feedDc.clear(); feedLp.clear();
        turn = 0; pedal = false; bendNow = press = pressNow = wheel = fed = feedSig = 0; bellowsPh = sweepPh = mistPh = 0;
        fade = 1; fadeStep = 0; hush = 0; stilling = false; tickAt = 0; sleeping = true; sleepFor = 0; snap = true;
    }
    void still(float seconds, float sr) {
        for (int i = 0; i < 4; i++) { gate[i] = used[i] = pedalOwes[i] = false; key[i] = -1; }
        for (auto& h : held) h = false;
        stilling = true; fadeStep = 1.0f / std::max(1.0f, seconds * sr);
    }
    void wake() { sleeping = false; sleepFor = 0; stilling = false; hush = 0; }
};
}  // namespace dz

class Dronez : public mpc::Plugin {
    std::unique_ptr<Engine> eng;
    std::atomic<bool> hardLoad{true}, softLoad{false};
    std::atomic<uint32_t> loads{0};                        // odd while a program or a project is being written
    float sr = 44100;
    // what was last seen, to act on a change (audio thread)
    int lastRoot = -1, lastSet = -1, lastStill = 0;
    int reportRoot = 0, reportSet = 0;
    float p[kLive0] = {};
    FxSet fxs;
    int liveClock = 0, quiet = 88200, nextShow = 0;
    int want[Count - kLive0] = {}, shown[Count - kLive0] = {};

    static mpc::PluginInfo infoForHost() {
        mpc::PluginInfo i;
        i.name = "Dronez";
        i.vendor = "GreasyCratez";
        i.isInstrument = true;
        i.uniqueId = MPC_FOURCC('D', 'r', 'n', 'z');       // == "uid" in plugin.json
        i.version = 1020;                                  // 0.1.2 = X*10000 + Y*1000 + Z*10
        i.numInputs = 0;
        i.numOutputs = 2;
        i.tailSamples = 1764000;
        return i;
    }
    static int pick(float x, int n) { return std::min(n - 1, std::max(0, int(x + 0.5f))); }
    static int whole(float x) { return int(std::floor(x + 0.5f)); }
    float pc(int k) const { return p[k] * 0.01f; }
    bool on(int station) const { return p[kon_a + station] > 0.5f; }

    // ---- keys -----------------------------------------------------------------------------------------------------------
    void start(int i, int n, float v) {
        Engine& g = *eng;
        if (!g.running()) { g.noteNow[i] = float(n); }
        g.wake();
        g.note[i] = float(n); g.vel[i] = v; g.key[i] = n; g.gate[i] = g.used[i] = true; g.pedalOwes[i] = false;
        if (on(i)) g.st[i].strikeNow(0.3f + 0.6f * v);
    }
    void release(int i) {
        Engine& g = *eng;
        if (g.pedal) { g.pedalOwes[i] = true; return; }
        g.gate[i] = false;
    }
    void noteOn(int n, float v) {
        Engine& g = *eng;
        g.held[n] = true;
        const bool hold = p[khold] > 0.5f;
        const int mode = pick(p[kkeys], 3);
        if (mode == 0) {
            if (hold && g.anyGate() && g.key[0] == n) { for (int i = 0; i < 4; i++) release(i); return; }
            const bool was = g.anyGate() || g.running();
            for (int i = 0; i < 4; i++) { if (!was) g.noteNow[i] = float(n); start(i, n, v); if (!was) g.noteNow[i] = float(n); }
            // the knob follows the key
            const int r = std::min(48, std::max(0, n - kRootLo));
            set(kroot, float(r)); p[kroot] = float(r); lastRoot = r; reportRoot = 1;
            return;
        }
        if (mode == 1) {
            if (hold) for (int i = 0; i < 4; i++) if (g.gate[i] && g.key[i] == n) { for (int j = 0; j < 4; j++) if (g.key[j] == n) release(j); return; }
            int s = -1;
            for (int k = 0; k < 4 && s < 0; k++) { const int i = (g.turn + k) % 4; if (!g.gate[i] && on(i)) s = i; }
            if (s < 0) s = g.turn % 4;
            g.turn = (s + 1) % 4;
            start(s, n, v);
            return;
        }
        const int s = n < 48 ? 0 : n < 60 ? 1 : n < 72 ? 2 : 3;
        if (hold && g.gate[s] && g.key[s] == n) { release(s); return; }
        start(s, n, v);
    }
    void noteOff(int n) {
        Engine& g = *eng;
        g.held[n] = false;
        if (p[khold] > 0.5f) return;
        if (pick(p[kkeys], 3) == 0) {
            int other = -1; for (int k = 127; k >= 0 && other < 0; k--) if (g.held[k]) other = k;
            for (int i = 0; i < 4; i++) if (g.key[i] == n) { if (other >= 0) { g.note[i] = float(other); g.key[i] = other; } else release(i); }
        } else for (int i = 0; i < 4; i++) if (g.key[i] == n) release(i);
    }
    void midi(const mpc::MidiEvent& e) {
        Engine& g = *eng;
        if (e.isNoteOn()) { noteOn(e.note() & 127, float(e.velocity()) / 127.0f); return; }
        if (e.isNoteOff()) { noteOff(e.note() & 127); return; }
        if (e.isPitchBend()) { g.bendNow = float(e.pitchBend()) / 8192.0f; return; }
        if (e.isAftertouch()) { g.press = float(e.data[1] & 127) / 127.0f; return; }
        if (e.status() == 0xA0) { g.press = float(e.data[2] & 127) / 127.0f; return; }        // poly aftertouch: the same push
        if (!e.isController()) return;
        const int cc = e.controller(), v = e.controllerValue();
        if (cc == 1) g.wheel = float(v) / 127.0f;
        else if (cc == 64) { g.pedal = v >= 64; if (!g.pedal) for (int i = 0; i < 4; i++) if (g.pedalOwes[i]) { g.pedalOwes[i] = false; g.gate[i] = false; } }
        else if (cc == 121) { g.bendNow = g.wheel = g.press = 0; g.pedal = false; for (int i = 0; i < 4; i++) if (g.pedalOwes[i]) { g.pedalOwes[i] = false; g.gate[i] = false; } }
        else if (cc == 123) { g.pedal = false; g.still(std::min(3.0f, std::max(0.3f, p[kfall])), sr); }
        else if (cc == 120) { g.pedal = false; g.still(0.03f, sr); }
    }

    // ---- once a tick ------------------------------------------------------------------------------------------------------
    void tick() {
        Engine& g = *eng;
        const float dt = float(TICK) / sr;
        const bool snap = g.snap; g.snap = false;
        const float k30 = snap ? 1.0f : 1.0f - std::exp(-dt / 0.03f);
        g.pressNow += (snap ? 1.0f : 1.0f - std::exp(-dt / 0.15f)) * (g.press - g.pressNow);
        const float press = g.pressNow * pc(kswell), wheel = g.wheel;
        const int wd = pick(p[kwheel], 6);
        auto wh = [&](int d) { return wd == d ? wheel : 0.0f; };
        const float lift = pc(klift); const bool upFeed = pick(p[kup], 2) == 1;
        float cross = pc(kcross); if (!upFeed) cross += lift * (1 - cross); cross += wh(1) * (1 - cross);
        float feed = pc(kfeed); if (upFeed) feed += lift * (1 - feed); feed += wh(0) * (1 - feed);
        const float tide = std::min(1.0f, pc(ktide) + wh(3)), wdrift = pc(kwdrift), wander = pc(kwander), talk = pc(ktalk);
        g.weather.run(dt, p[kpace], pc(kgather));
        g.bellowsPh += dt / 5.3f; g.bellowsPh -= std::floor(g.bellowsPh);
        const float bel = sine()(g.bellowsPh), belB = pc(kbellows);
        const float bendMul = g.bendNow * float(whole(p[kbend]));
        const float glideK = snap ? 1.0f : 1.0f - std::exp(-dt * 4.0f / p[kglide]);
        const float rise = p[krise], fall = p[kfall], velo = pc(kvelo);
        if (g.stilling) g.hush = std::min(1.0f, g.hush + dt / 2.0f);
        static const float order[4] = { 1.0f, 1.18f, 1.4f, 1.65f };
        for (int i = 0; i < 4; i++) {
            const int a = i * 4;                                              // the station's four TUNE / REEDS knobs
            const int src = pick(p[ksrc_a + a], kSources);
            // ---- envelope ----
            const float v = g.vel[i];
            float target = 0;
            if (on(i)) target = g.gate[i] ? 1.0f - velo * (1.0f - v) * 0.75f : (g.used[i] ? pc(kfloor_a + a) : 0.0f);
            const bool up = target > g.env[i];
            float T = up ? rise * (1.0f + velo * (1.0f - v) * 2.0f) * order[i] : fall * order[i];
            if (!on(i)) T = std::min(T, 0.6f);
            g.env[i] += (1.0f - std::exp(-dt * 3.0f / std::max(0.008f, T))) * (target - g.env[i]);
            if (g.env[i] < 2e-4f && target == 0) g.env[i] = 0;
            // ---- level, moved by the tide ----
            const float walkL = g.weather.walkLevel(i), slow = g.weather.slow[(i + 1) % 5];
            const float tm = clampf(1.0f + tide * (0.5f * g.weather.breathe[i] + 0.4f * walkL + 0.2f * slow), 0.05f, 1.8f);
            const float lv = pc(klvl_a + a);
            float am = g.env[i] * lv * lv * tm * (1.0f + press * 0.8f);
            if (src == REED || src == HUM || src == PIPE) am *= 1.0f + 0.16f * belB * bel;
            // a change of kind: down to nothing over one tick, then the new one comes up
            if (g.kind[i] != src) { if (g.amp[i] < 0.002f) g.kind[i] = src; else am = 0; }
            g.ampStep[i] = (am - g.amp[i]) / float(TICK * 2);
            if (snap) { g.amp[i] = am; g.ampStep[i] = 0; }
            // ---- pitch ----
            g.noteNow[i] += glideK * (g.note[i] - g.noteNow[i]);
            const float cents = wdrift * pc(kdr_a + a) * 3.3f * (7.0f * g.weather.walkPitch(i) + 3.0f * g.weather.slow[i] + (i & 1 ? 2.0f : -2.0f) * g.weather.cx)
                              + talk * 5.0f * (g.follow[(i + 3) % 4] - 0.3f) * wdrift + (src == REED || src == HUM || src == PIPE ? belB * 3.0f * bel : 0.0f);
            const float semis = g.noteNow[i] - 69.0f + 12.0f * float(whole(p[koct_a + a])) + bendMul + cents * 0.01f;
            const float f = 440.0f * std::exp2(semis / 12.0f) * kRatioValue[pick(p[kratio_a + a], kRatios)];
            // ---- colour ----
            const float walkC = g.weather.walkColour(i), slowC = g.weather.slow[(i + 2) % 5];
            const float col = clampf(pc(kcol_a + a) + pc(kcolour) * 0.6f + wander * (0.45f * walkC + 0.3f * slowC + 0.2f * g.weather.cy)
                                     + talk * 0.5f * (g.follow[(i + 3) % 4] - 0.3f) + press * 0.45f + wh(2) * 0.6f, 0.0f, 1.0f);
            g.colourNow[i] += k30 * (col - g.colourNow[i]);
            Voicing vc;
            const float beat = p[kbeat_a + a];
            vc.f1 = f; vc.f2 = f + beat;
            vc.colour = g.colourNow[i]; vc.buzz = clampf(pc(kbuzz) + press * 0.6f, 0, 1); vc.pluck = p[kpluck]; vc.strike = pc(kstrike);
            vc.stair = pc(kstair); vc.spread = pc(kspread); vc.focus = pc(kfocus); vc.under = whole(p[kunder]);
            if (g.env[i] > 0 || g.amp[i] > 1e-5f) g.st[i].set(g.kind[i], vc, dt);
            // ---- how hard it is modulated ----
            const float fm = pc(kfm_a + i), bright = std::min(1.0f, 500.0f / std::max(60.0f, f));
            const float I = fm * cross * cross * 3.2f * bright, F = feed * feed * 2.2f * bright * (1.0f - g.hush);
            g.fmI[i] += k30 * (I - g.fmI[i]); g.fmF[i] += k30 * (F - g.fmF[i]);
            // ---- lamps ----
            const float r0 = g.st[i].level(0), r1 = g.st[i].level(1);
            g.beatPh[i] += dt * std::min(9.0f, beat); g.beatPh[i] -= std::floor(g.beatPh[i]);
            const float sh = 0.3f * sine()(g.beatPh[i] + 0.25f);
            const float base = g.amp[i] * 1.6f;
            const float l0 = base * std::min(1.0f, r0 * 2.5f) * (0.72f + sh), l1 = base * std::min(1.0f, r1 * 2.5f) * (0.72f - sh);
            g.lamp[2 * i] += 0.25f * (std::min(1.0f, l0) - g.lamp[2 * i]); g.lamp[2 * i + 1] += 0.25f * (std::min(1.0f, l1) - g.lamp[2 * i + 1]);
            g.follow[i] += (1.0f - std::exp(-dt / 0.6f)) * (std::min(1.0f, g.env[i] * (0.4f + 0.6f * std::max(r0, r1))) - g.follow[i]);
        }
        // ---- the finished sound back in ----
        g.feedA = onepole(150.0f * std::exp2(pc(kfeedtone) * 6.5f), sr);
        // ---- filters, delays, hall, haze ----
        FxSet& x = fxs;
        g.sweepPh += dt * p[kswrate]; g.sweepPh -= std::floor(g.sweepPh);
        const float sd = pc(kswdepth);
        const float sweep = sd * sd * 2.5f * sine()(g.sweepPh) + wander * 0.35f * g.weather.cz + wh(5) * 3.0f + g.pressNow * pc(kswell) * 0.8f;
        x.cutoff = p[kcutoff]; x.reso = pc(kreso); x.split = pc(ksplit); x.shape = pick(p[kshape], 3);
        x.throat = pc(kthroat); x.vowel = clampf(pc(kvowel) + wander * 0.25f * g.weather.slow[4], 0, 1);
        x.timeA = p[ktime_a]; x.timeB = p[ktime_b]; x.repeats = pc(kdfeed); x.delay = pc(kdelay); x.bend = pc(kbdepth); x.bendRate = p[kbrate];
        x.crossFeed = pc(kdcross); x.delayTone = pc(kdtone);
        x.drive = pc(kdrive); x.fold = pc(kfold); x.rust = pc(krust); x.top = pc(ktop);
        x.hall = pc(khall); x.size = pc(ksize); x.damp = pc(kdamp); x.pre = p[kpre] * 0.001f;
        x.haze = std::min(1.0f, pc(khaze) + wh(4)); x.hazeLong = pc(khlong); x.hazeTone = pc(khtone); x.freeze = p[kfreeze] > 0.5f;
        x.lowcut = p[klowcut]; x.tone = pc(ktone); x.width = pc(kwidth); x.hush = g.hush;
        g.fx.set(x, sweep, dt, snap);
        g.volT = p[kvolume] <= -39.9f ? 0.0f : std::pow(10.0f, p[kvolume] * 0.05f) * 3.2f;
        if (snap) g.vol = g.volT;
        // ---- the glass ----
        g.needle = g.weather.cx;
        g.mistPh += dt * 6.0f / p[kpace] + dt * 0.05f; g.mistPh -= std::floor(g.mistPh);
        g.mist = g.mistPh + 0.2f * g.weather.cy;
    }

    void render(float* outL, float* outR, int n) {
        Engine& g = *eng;
        static const float panL[4] = { 0.85f, 0.66f, 0.81f, 0.64f }, panR[4] = { 0.64f, 0.81f, 0.66f, 0.85f };
        for (int s = 0; s < n; s++) {
            if (g.tickAt == 0) tick();
            g.tickAt = (g.tickAt + 1) % TICK;
            float xl[2], xr[2];
            const bool pairs = p[kroute] > 0.5f;
            const float fed = g.fed;
            for (int sub = 0; sub < 2; sub++) {
                float l = 0, r = 0, m[4];
                for (int i = 0; i < 4; i++) m[i] = g.modOut[i];
                for (int i = 0; i < 4; i++) {
                    g.amp[i] += g.ampStep[i];
                    if (g.env[i] <= 0 && g.amp[i] <= 1e-5f) { g.modOut[i] = 0; continue; }
                    Station& st = g.st[i];
                    const int from = pairs ? (i ^ 1) : ((i + 3) & 3);
                    const float fm = clampf(1.0f + g.fmI[i] * m[from] + g.fmF[i] * fed, -4.0f, 5.0f);
                    st.run(fm);
                    const float a = st.out[0], b = st.out[1], amp = g.amp[i];
                    g.modOut[i] = soft(1.1f * (a + b)) * std::min(1.0f, amp * 3.0f);
                    l += amp * (a * panL[i] + b * panR[i] * 0.55f);
                    r += amp * (b * panR[i] + a * panL[i] * 0.55f);
                }
                xl[sub] = soft(l * 0.42f); xr[sub] = soft(r * 0.42f);
            }
            float L = g.halfL.run(xl[0], xl[1]), R = g.halfR.run(xr[0], xr[1]), back = 0;
            g.fx.run(L, R, back);
            if (!std::isfinite(L) || !std::isfinite(R) || !std::isfinite(back)) { g.fx.clear(); g.feedDc.clear(); g.feedLp.clear(); g.halfL.clear(); g.halfR.clear(); L = R = back = 0; }
            g.fed = g.feedLp.run(soft(g.feedDc.run(back, 0.998f) * 3.0f), g.feedA);
            if (g.stilling) { g.fade -= g.fadeStep; if (g.fade < 0) g.fade = 0; }
            else if (g.fade < 1) g.fade = std::min(1.0f, g.fade + 1.0f / (0.02f * sr));
            g.vol += 0.0015f * (g.volT - g.vol);
            const float out = g.vol * g.fade;
            outL[s] = guard(L * out); outR[s] = guard(R * out);
            if (g.stilling && g.fade <= 0) {          // gone: wipe the loops, and sleep
                const int season = g.season; const float wheel = g.wheel, bend = g.bendNow;
                g.fx.clear(); g.feedDc.clear(); g.feedLp.clear(); g.halfL.clear(); g.halfR.clear(); g.fed = 0;
                for (int i = 0; i < 4; i++) g.st[i].clear(uint32_t(season) * 131u + uint32_t(i) + 1u);
                for (int i = 0; i < 4; i++) g.env[i] = g.amp[i] = g.ampStep[i] = g.modOut[i] = g.follow[i] = g.lamp[2 * i] = g.lamp[2 * i + 1] = 0;
                g.wheel = wheel; g.bendNow = bend; g.stilling = false; g.hush = 0; g.fade = 1; g.sleeping = true; g.tickAt = 0;
                for (int k = s + 1; k < n; k++) outL[k] = outR[k] = 0;
                return;
            }
        }
        // nothing sounding and nothing left ringing for a while: stop working
        float peak = 0;
        for (int s = 0; s < n; s++) peak = std::max(peak, std::max(std::fabs(outL[s]), std::fabs(outR[s])));
        if (!g.running() && peak < 2e-5f && !(p[kfreeze] > 0.5f)) { g.sleepFor += n; if (g.sleepFor > int(3 * sr)) g.sleeping = true; }
        else g.sleepFor = 0;
    }

    // ---- the screen -------------------------------------------------------------------------------------------------------
    void show(int frames) {
        if ((liveClock -= frames) > 0) { if (quiet > 0) quiet -= frames; return; }
        liveClock = std::max(1, int(sr / 30));
        // the knobs a key or a set has moved
        if (reportRoot) { reportRoot = 0; notifyHostParameterChanged(kroot); }
        if (reportSet) { reportSet = 0; for (int i = 0; i < 4; i++) notifyHostParameterChanged(kratio_a + 4 * i); }
        if (quiet > 0) { quiet -= frames; return; }
        Engine& g = *eng;
        for (int i = 0; i < 8; i++) want[i] = std::min(kFilF - 1, int(std::sqrt(std::max(0.0f, g.sleeping ? 0.0f : g.lamp[i])) * float(kFilF - 1) + 0.5f));
        if (!g.sleeping) {
            want[kneedle - kLive0] = std::min(kNeedleF - 1, std::max(0, int((g.needle * 0.5f + 0.5f) * float(kNeedleF - 1) + 0.5f)));
            want[kmist - kLive0] = int((g.mist - std::floor(g.mist)) * float(kMistF)) % kMistF;
        }
        int sent = 0;
        for (int i = 0; i < Count - kLive0 && sent < 10; i++) {
            const int j = (nextShow + i) % (Count - kLive0);
            if (want[j] == shown[j]) continue;
            shown[j] = want[j];
            set(kLive0 + j, float(want[j]));
            notifyHostParameterChanged(kLive0 + j);
            if (++sent == 10) nextShow = (j + 1) % (Count - kLive0);
        }
    }

  public:
    Dronez() : mpc::Plugin(infoForHost()), eng(std::make_unique<Engine>()) {
        std::vector<float> seed(Count);
        for (int j = 0; j < Count; j++) {
            auto d = descriptor(j);
            if (j == kstill || j >= kLive0) d.automatable = false;
            addParam(d);
            seed[size_t(j)] = d.def;
        }
        for (const auto& program : factoryBank) {
            std::vector<float> v = seed;
            for (int j = 0; j < program.count; j++) v[size_t(program.values[j].id)] = program.values[j].value;
            addProgram(program.name, gclev::level(program.name, v));
        }
        sine();
        eng->clear(sr, 7);
    }

    bool formatValue(int index, float value, std::string& out) override {
        char b[48];
        const int n = whole(value);
        if (index >= kLive0) { out.clear(); return true; }
        switch (index) {
            case koct_a: case koct_b: case koct_c: case koct_d: std::snprintf(b, sizeof b, n ? "%+d" : "0", n); out = b; return true;
            case kcolour: case kgather: case kstair: case ktone: {
                static const char* words[4][3] = { { "Darker", "Brighter", "As Set" }, { "Apart", "Together", "Free" }, { "Fall", "Rise", "Held" }, { "Dark", "Clear", "Even" } };
                const int w = index == kcolour ? 0 : index == kgather ? 1 : index == kstair ? 2 : 3;
                if (n == 0) out = words[w][2]; else { std::snprintf(b, sizeof b, "%s %d", words[w][n < 0 ? 0 : 1], std::abs(n)); out = b; }
                return true;
            }
            case kunder: std::snprintf(b, sizeof b, "/%d", n); out = b; return true;
            case kbend: if (n == 0) { out = "Off"; return true; } break;
            case krise: case kfall: case kglide: case ktime_a: case ktime_b:
                if (value < 0.9995f) { std::snprintf(b, sizeof b, "%d ms", int(value * 1000 + 0.5f)); out = b; return true; } break;
            case kpace: if (value >= 90) { std::snprintf(b, sizeof b, "%.1f min", value / 60.0f); out = b; return true; } break;
            default: break;
        }
        const char* u = kUnit[index];
        if (!*u) return false;
        out = param(index).display(value) + " " + u;                             // the MPC shows only this text, so the unit goes in it
        return true;
    }

    // The MPC may call these while process() runs: they only leave a note.
    void prepare(double, int) override { hardLoad.store(true, std::memory_order_release); }
    void reset() override { (loads.load(std::memory_order_acquire) & 1u ? softLoad : hardLoad).store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override {
        if (ctx.numOutputs < 1) return;
        mpc::ScopedDenormalsOff noDenormals;
        const float rate = ctx.sampleRate >= 16000 && ctx.sampleRate <= 100000 ? float(ctx.sampleRate) : 44100.0f;
        const bool writing = (loads.load(std::memory_order_acquire) & 1u) != 0;
        if (!writing) for (int j = 0; j < kLive0; j++) { const float x = get(j); p[j] = std::isfinite(x) ? x : param(j).def; }
        Engine& g = *eng;
        g.fx.tend(ctx.numFrames);
        const bool h = hardLoad.exchange(false, std::memory_order_acq_rel) || sr != rate;
        const bool s = softLoad.exchange(false, std::memory_order_acq_rel);
        const int season = std::max(1, whole(p[kseason]));
        if (h) { sr = rate; g.clear(sr, season); }
        else if (season != g.season) { g.season = season; g.weather.reset(season); }
        if (h || s) {                                                          // the knobs and the screen start from what was loaded
            quiet = int(2 * sr); for (int& x : shown) x = -1;
            lastRoot = pick(p[kroot], 49); lastSet = pick(p[kset], kSets); lastStill = pick(p[kstill], 2); reportRoot = reportSet = 0;
            if (h) for (int i = 0; i < 4; i++) { g.note[i] = g.noteNow[i] = float(kRootLo + lastRoot); g.kind[i] = pick(p[ksrc_a + 4 * i], kSources); }
            else for (int i = 0; i < 4; i++) if (!g.gate[i] || pick(p[kkeys], 3) == 0) g.note[i] = float(kRootLo + lastRoot);
        }
        // a knob moved since the last block
        const int root = pick(p[kroot], 49);
        if (root != lastRoot) { lastRoot = root; for (int i = 0; i < 4; i++) g.note[i] = float(kRootLo + root); }
        const int set_ = pick(p[kset], kSets);
        if (set_ != lastSet) {
            lastSet = set_;
            if (set_ > 0) { for (int i = 0; i < 4; i++) { const int k = kratio_a + 4 * i; set(k, float(kSetRatio[set_][i])); p[k] = float(kSetRatio[set_][i]); } reportSet = 1; }
        }
        if (pick(p[kstill], 2) != lastStill) { lastStill = pick(p[kstill], 2); g.still(std::min(8.0f, std::max(0.2f, p[kfall])), sr); }

        int event = 0, done = 0;
        while (done < ctx.numFrames) {
            while (event < ctx.numMidiEvents && ctx.midi[event].sampleOffset <= done) midi(ctx.midi[event++]);
            int n = std::min(256, ctx.numFrames - done);
            if (event < ctx.numMidiEvents) n = std::min(n, std::max(1, ctx.midi[event].sampleOffset - done));
            float l[256], r[256];
            if (g.sleeping) { std::memset(l, 0, sizeof(float) * size_t(n)); std::memset(r, 0, sizeof(float) * size_t(n)); }
            else render(l, r, n);
            for (int i = 0; i < n; i++) { ctx.outputs[0][done + i] = l[i]; if (ctx.numOutputs > 1) ctx.outputs[1][done + i] = r[i]; }
            done += n;
        }
        while (event < ctx.numMidiEvents) midi(ctx.midi[event++]);
        show(ctx.numFrames);
    }
    static float guard(float v) {                                                // untouched up to -2.5 dB, never over 0.9
        const float a = std::fabs(v);
        if (!(a > 0.75f)) return a == a ? v : 0.0f;
        const float x = (std::min(a, 4.0f) - 0.75f) * 7.0f, o = 0.75f + 0.149f * (x / (1.0f + x));
        return v < 0 ? -o : o;
    }

    // host threads: called by the entry point below
    void loading() { loads.fetch_add(1, std::memory_order_acq_rel); }
    void projectLoaded() { hardLoad.store(true, std::memory_order_release); }

    Engine& engine() { return *eng; }                                            // for the probe
};

// The entry point: GC_PLUGIN_ENTRY's (gc_preset_report.h), with one small addition in front of it: it notes a load.
namespace {
Dronez* self(AEffect* e) { return e != nullptr && e->object != nullptr ? static_cast<Dronez*>(static_cast<mpc::Plugin*>(e->object)) : nullptr; }
VstIntPtr dronezDispatcher(AEffect* e, VstInt32 opcode, VstInt32 index, VstIntPtr value, void* ptr, float opt) {
    Dronez* p = self(e);
    const bool load = p != nullptr && (opcode == effSetProgram || opcode == effSetChunk);
    if (load) p->loading();
    const VstIntPtr r = gc::PresetReporting<Dronez>::dispatcher(e, opcode, index, value, ptr, opt);
    if (load) { if (opcode == effSetChunk) p->projectLoaded(); p->loading(); }
    return r;
}
}  // namespace
namespace gc {
template <> AEffect* PresetReporting<Dronez>::create(audioMasterCallback host) {
    if (host != nullptr && host(nullptr, audioMasterVersion, 0, 0, nullptr, 0.0f) == 0) return nullptr;
    AEffect* e = mpc::detail::createEffect(new PresetReporting(), host);
    if (e != nullptr) e->dispatcher = &dronezDispatcher;
    return e;
}
}  // namespace gc
GC_PLUGIN_ENTRY(Dronez)
