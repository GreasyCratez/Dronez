// Dronez probe: runs the real plugin class with no host.   build/probe <test> [...]
//   rules   silent on load, keys and Hold, the three key modes, Still, pedal, loads, Ratio Set, Root
//   tune    ratios in cents, every kind's pitch, beat rates in Hz at three pitches
//   alias   what is not a harmonic, at full Cross, root C3 and C5
//   feed    Cross and Feed at 100 % for a minute: bounded, free of DC
//   season  the same Season gives the same samples
//   still   silence after Still and after all-sound-off; how long a tail costs
//   screen  how often the lamps report
//   parts0..2  every knob changes the sound
//   bank0..3   every program: audible, balanced, peak with everything down (writes build/levels*.txt)
//   long0..4   ten programs for five minutes each: no growth, still changing
//   stress  random knobs, keys and programs     speed  CPU     show  values for the skin's previews    demo  a WAV
#define GC_PLUGIN_ENTRY(X)
#include "../src/Dronez.cpp"
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstdlib>
using E = mpc::MidiEvent;
using Stamp = std::chrono::steady_clock;

static void check(bool ok, const char* label) { if (!ok) { std::fflush(stdout); std::fprintf(stderr, "FAIL %s\n", label); std::exit(1); } }
static Dronez* plugin;
static float L[512], R[512], *out[] = { L, R };
static double rate = 44100, spent = 0;
static long rendered = 0, reports = 0;
static std::vector<float> tape;
static bool record = false;
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { if (op == audioMasterAutomate) reports++; return op == audioMasterVersion ? 2400 : 0; }
static AEffect fxe;

static void block(int n, std::initializer_list<E> events = {}) {
    mpc::ProcessContext c;
    c.outputs = out; c.numOutputs = 2; c.numFrames = n; c.midi = events.begin(); c.numMidiEvents = int(events.size()); c.sampleRate = rate;
    auto start = Stamp::now();
    plugin->process(c);
    spent += std::chrono::duration<double>(Stamp::now() - start).count(); rendered += n;
    for (int j = 0; j < n; j++) {
        check(std::isfinite(L[j]) && std::isfinite(R[j]), "finite");
        check(std::fabs(L[j]) <= 0.9001f && std::fabs(R[j]) <= 0.9001f, "never over 0.9");
        if (record) { tape.push_back(L[j]); tape.push_back(R[j]); }
    }
}
static void run(double seconds) { for (long s = 0; s < long(seconds * rate); s += 128) block(128); }
static void fresh(int program) {
    delete plugin;
    plugin = new Dronez();
    plugin->effect_ = &fxe; plugin->host_ = &host;
    plugin->prepare(rate, 512);
    plugin->loading(); plugin->setProgram(program); plugin->loading();
    plugin->reset();
    block(128);
}
static void setp(int id, float v) { plugin->set(id, v); }
static int prog(const char* name) { for (int i = 0; i < plugin->numPrograms(); i++) if (!std::strcmp(plugin->programName(i), name)) return i; check(false, name); return 0; }
static void key(int n, int vel = 100) { block(128, { E::noteOn(0, n, vel) }); }
static void up(int n) { block(128, { E::noteOff(0, n) }); }
struct Lv { double rms = -200, peak = 0, l = 0, r = 0, dc = 0; };
static Lv loud(double seconds) {
    Lv v; double s = 0, dl = 0, dr = 0; long n = 0;
    for (long k = 0; k < long(seconds * rate); k += 128) { block(128); for (int i = 0; i < 128; i++) { s += L[i] * L[i] + R[i] * R[i]; v.l += L[i] * L[i]; v.r += R[i] * R[i]; dl += L[i]; dr += R[i]; n += 2; v.peak = std::max(v.peak, double(std::max(std::fabs(L[i]), std::fabs(R[i])))); } }
    v.rms = 10 * std::log10(s / double(n) + 1e-20); v.dc = std::max(std::fabs(dl), std::fabs(dr)) / double(n / 2); return v;
}
static std::vector<double> capture(int N) { std::vector<double> x(size_t(N), 0.0); for (int s = 0; s < N; s += 128) { block(128); for (int i = 0; i < 128 && s + i < N; i++) x[size_t(s + i)] = 0.5 * (L[i] + R[i]); } return x; }
static void fft(std::vector<std::complex<double>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j |= bit; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) { const std::complex<double> w = std::polar(1.0, -2 * 3.14159265358979323846 / double(len)); for (size_t i = 0; i < n; i += len) { std::complex<double> z = 1; for (size_t k = 0; k < len / 2; k++) { auto u = a[i + k], v = a[i + k + len / 2] * z; a[i + k] = u + v; a[i + k + len / 2] = u - v; z *= w; } } }
}
static std::vector<double> spectrum(const std::vector<double>& x) {          // power, Blackman-Harris, length a power of two
    std::vector<std::complex<double>> a(x.size());
    const double N = double(x.size());
    for (size_t i = 0; i < x.size(); i++) { const double t = 2 * 3.14159265358979323846 * double(i) / N; a[i] = x[i] * (0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t)); }
    fft(a);
    std::vector<double> p(x.size() / 2); for (size_t i = 0; i < p.size(); i++) p[i] = std::norm(a[i]); return p;
}
static double peakHz(const std::vector<double>& p, double lo, double hi) {   // the strongest line between lo and hi, parabolic
    const double step = rate / double(p.size() * 2); size_t a = size_t(std::max(1.0, lo / step)), b = std::min(p.size() - 2, size_t(hi / step) + 1), at = a;
    for (size_t i = a; i <= b; i++) if (p[i] > p[at]) at = i;
    const double m = std::log(p[at - 1] + 1e-30), c = std::log(p[at] + 1e-30), n = std::log(p[at + 1] + 1e-30), d = (m - n) / (2 * (m - 2 * c + n) - 1e-12);
    return (double(at) + (std::fabs(d) <= 1 ? d : 0)) * step;
}
static void wav(const char* path) {
    FILE* f = std::fopen(path, "wb"); check(f, "wav file");
    uint32_t bytes = uint32_t(tape.size() * 2), sr = uint32_t(rate);
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); }; auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 4, 1, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 8, 1, f); u32(16); u16(1); u16(2); u32(sr); u32(sr * 4); u16(4); u16(16); std::fwrite("data", 4, 1, f); u32(bytes);
    for (float s : tape) { int16_t v = int16_t(std::lround(clampf(s, -1, 1) * 32767)); std::fwrite(&v, 2, 1, f); }
    std::fclose(f);
}
// one bare reed pair on station A: no weather, no effects
static void bare() {
    fresh(0);
    for (int k : { kon_b, kon_c, kon_d }) setp(k, 0);
    for (int k : { kwdrift, ktide, kwander, ktalk, kbellows, kdelay, khall, khaze, kdrive, kfold, krust, kthroat, kswdepth, kcross, kfeed, kreso, kvelo, ktone }) setp(k, 0);
    setp(kgather, 0); setp(ktop, 100); setp(kcutoff, 18000); setp(klowcut, 15); setp(kshape, 0); setp(kwidth, 100); setp(ksplit, 100); setp(krise, 0.01f); setp(kfall, 0.05f);
    setp(ksrc_a, REED); setp(kratio_a, 5); setp(koct_a, 0); setp(kbeat_a, 0.02f); setp(kcol_a, 0); setp(klvl_a, 100); setp(kdr_a, 0); setp(kfloor_a, 0); setp(kset, 0);
    setp(kvolume, -6);
}
static double hzOf(int note) { return 440 * std::pow(2.0, (note - 69) / 12.0); }

static void rules() {
    fresh(0); check(loud(2).peak == 0, "silent on load");
    key(48); check(loud(3).rms > -35, "a key starts it"); up(48); check(loud(3).rms > -35, "Hold: letting go of the key changes nothing");
    check(plugin->getInt(kroot) == 48 - kRootLo, "the Root knob follows the key");
    key(55); run(2); check(plugin->getInt(kroot) == 55 - kRootLo && plugin->engine().anyGate(), "another key moves it");
    setp(kfall, 0.3f); key(55); up(55); run(1); check(!plugin->engine().anyGate(), "the same key lets it go");
    setp(khold, 0); key(50); check(plugin->engine().anyGate(), "Hold off: down"); up(50); check(!plugin->engine().anyGate(), "Hold off: up");
    block(128, { E::cc(0, 64, 127) }); key(50); up(50); check(plugin->engine().anyGate(), "the pedal holds"); block(128, { E::cc(0, 64, 0) }); check(!plugin->engine().anyGate(), "the pedal lets go");
    // chord mode
    fresh(prog("Chord Cloud")); for (int n : { 48, 52, 55, 59 }) key(n);
    { auto& e = plugin->engine(); check(e.gate[0] && e.gate[1] && e.gate[2] && e.gate[3], "four keys, four stations"); check(e.key[0] == 48 && e.key[3] == 59, "in turn"); key(52); check(!e.gate[1] && e.gate[0], "the same key lets its station go"); }
    // stations mode
    fresh(prog("Four Lamps")); key(50); { auto& e = plugin->engine(); check(e.gate[1] && !e.gate[0] && !e.gate[2], "C3 is station B"); key(74); check(e.gate[3], "D5 is station D"); }
    // Still
    fresh(0); key(48); run(2); setp(kfall, 1.0f); block(128); setp(kstill, 1); run(1.6); check(!plugin->engine().anyGate(), "Still closes every station"); check(loud(1).peak == 0, "and ends in silence");
    key(48); check(loud(2).rms > -35, "a key starts again after Still");
    block(128, { E::cc(0, 123, 0) }); run(8); check(loud(1).peak == 0, "all notes off ends it");
    key(48); run(1); block(128, { E::cc(0, 120, 0) }); run(0.2); check(loud(0.5).peak == 0, "all sound off ends it at once");
    // floor
    fresh(0); for (int k : { kfloor_a, kfloor_b, kfloor_c, kfloor_d }) setp(k, 70); setp(khold, 0); setp(kfall, 0.2f); key(48); run(2); up(48); run(3); check(loud(2).rms > -40, "Floor keeps it sounding"); setp(kstill, 1); run(2); check(loud(1).peak == 0, "Still ends the floor too");
    // a program pick keeps droning, a project load is silent
    fresh(0); key(48); run(2); plugin->loading(); plugin->setProgram(1); plugin->reset(); plugin->loading(); run(3); check(loud(1).rms > -40, "a program pick keeps droning");
    plugin->loading(); plugin->projectLoaded(); plugin->loading(); run(1); check(loud(1).peak == 0, "a project load starts silent");
    // Ratio Set
    fresh(0); setp(kset, 8); block(128); check(plugin->getInt(kratio_a) == kSetRatio[8][0] && plugin->getInt(kratio_d) == kSetRatio[8][3], "a Ratio Set writes the four ratios");
    // velocity: how far and how fast
    fresh(0); setp(kvelo, 100); key(48, 20); run(3); const double soft_ = loud(2).rms; fresh(0); setp(kvelo, 100); key(48, 127); run(3); const double hard_ = loud(2).rms;
    std::printf("rules: velocity 20 is %.1f dB under velocity 127 after 3 s\n", hard_ - soft_); check(hard_ - soft_ > 3, "velocity");
    // a tube switched off
    fresh(0); for (int k : { kon_a, kon_b, kon_c, kon_d }) setp(k, 0); key(48); check(loud(1).peak == 0, "all tubes off is silence");
    std::printf("rules: load, keys, Hold, pedal, Chord, Stations, Still, Floor, loads, Ratio Set: fine\n");
}

static void tune() {
    double worst = 0;
    for (int ratio = 0; ratio < kRatios; ratio++) {
        bare(); setp(kratio_a, float(ratio)); key(48); run(0.5);
        const double want = hzOf(48) * kRatioValue[ratio];
        const auto p = spectrum(capture(1 << 17)); const double got = peakHz(p, want * 0.97, want * 1.03);
        worst = std::max(worst, std::fabs(1200 * std::log2(got / want)));
    }
    std::printf("tune: 29 ratios against C3, worst %.2f cents\n", worst); check(worst < 2.0, "ratios in tune");
    static const char* names[] = { "Reed", "Hum", "Pipe", "String", "Wheel", "Bowl", "Wind", "Swarm", "Endless", "Under" };
    std::printf("tune: cents off at A2 / A3 / A4:");
    for (int src = 0; src < kSources; src++) {
        std::printf("  %s", names[src]);
        for (int note : { 45, 57, 69 }) {
            bare(); setp(ksrc_a, float(src)); setp(kspread, 0); setp(kstair, 0); setp(kfocus, 80); setp(kbuzz, 30); setp(kpluck, 2); key(note); run(1.0);
            const double f = hzOf(note); auto p = spectrum(capture(1 << 17)); double got = peakHz(p, f * 0.96, f * 1.04);
            if (src == WIND) {                                            // noise: the middle of the band over twelve takes
                for (int k = 0; k < 11; k++) { const auto q = spectrum(capture(1 << 17)); for (size_t i = 0; i < p.size(); i++) p[i] += q[i]; }
                double w = 0, m = 0; const double step = rate / double(1 << 17); for (size_t i = size_t(f * 0.94 / step); i <= size_t(f * 1.06 / step); i++) { w += p[i]; m += p[i] * double(i) * step; } got = m / w;
            }
            const double c = 1200 * std::log2(got / f);
            std::printf(" %+.0f", c); std::fflush(stdout); check(std::fabs(c) < (src == WIND || src == STRING || src == SWARM ? 10 : 4), "in tune");
        }
    }
    std::printf("\n");
    std::printf("tune: beat set / heard, in Hz:");
    for (int note : { 36, 48, 72 }) for (float beat : { 0.5f, 2.0f, 7.0f }) {
        bare(); setp(kbeat_a, beat); setp(kwidth, 0); key(note); run(0.5);
        // turn the fundamental down to 0 Hz, average, and time the swell of what is left
        const double w = 2 * 3.14159265358979323846 * (hzOf(note) + 0.5 * beat) / rate; const int step = 441;
        const auto x = capture(1024 * step); std::vector<double> env;
        for (int k = 0; k < 1024; k++) { std::complex<double> z = 0; for (int i = 0; i < step * 3 && k * step + i < int(x.size()); i++) { const int at = k * step + i; const double h = 0.5 - 0.5 * std::cos(2 * 3.14159265358979323846 * i / (step * 3)); z += h * x[size_t(at)] * std::polar(1.0, -w * at); } env.push_back(std::abs(z)); }
        env.resize(1000); double mean = 0; for (double v : env) mean += v / 1000.0;
        std::vector<std::complex<double>> a(1 << 16); for (int k = 0; k < 1000; k++) a[size_t(k)] = (env[size_t(k)] - mean) * (0.5 - 0.5 * std::cos(2 * 3.14159265358979323846 * k / 1000));
        fft(a); const double bin = rate / step / double(1 << 16); size_t at = size_t(0.2 / bin); for (size_t i = at; i < size_t(12.0 / bin); i++) if (std::abs(a[i]) > std::abs(a[at])) at = i;
        const double heard = double(at) * bin;
        std::printf("  C%d %.1f/%.2f", note / 12 - 1, beat, heard); std::fflush(stdout); check(std::fabs(heard - beat) < 0.06, "beat in Hz");
    }
    std::printf("\n");
}

static void alias() {
    for (int note : { 48, 72 }) for (int kind = 0; kind < 4; kind++) {
        bare(); for (int k : { kon_b, kon_c, kon_d }) setp(k, 1);
        for (int i = 0; i < 4; i++) { const int a = 4 * i; setp(ksrc_a + a, REED); setp(kratio_a + a, 5); setp(koct_a + a, 0); setp(kbeat_a + a, 0.02f); setp(kcol_a + a, kind == 1 ? 100 : 0); setp(klvl_a + a, 80); setp(kdr_a + a, 0); setp(kfm_a + i, 0); }
        // 0: a sine-like reed into another, one way. 1: the same with square reeds. 2, 3: the closed ring and the pairs, everything full
        setp(kcross, 100); if (kind < 2) { setp(kfm_b, 100); setp(klvl_c, 0); setp(klvl_d, 0); } else for (int i = 0; i < 4; i++) setp(kfm_a + i, 100);
        setp(kroute, kind == 3 ? 1.0f : 0.0f); key(note); run(1.5);
        const auto x = capture(1 << 16); const auto p = spectrum(x); const double f = hzOf(note), step = rate / double(1 << 16);
        double on = 0, off = 0, high = 0;
        for (size_t i = 4; i < p.size(); i++) {
            const double hz = double(i) * step; if (hz > 16000) { high += p[i]; continue; }
            const double k = std::max(1.0, std::floor(hz / f + 0.5)); if (std::fabs(hz - k * f) < 5 * step + 0.0002 * k * f) on += p[i]; else off += p[i];
        }
        static const char* what[] = { "full Cross one way, soft reeds", "full Cross one way, square reeds", "the whole ring full", "both pairs full" };
        std::printf("alias: C%d %-34s off the harmonics %6.1f dB, above 16 kHz %6.1f dB\n", note / 12 - 1, what[kind], 10 * std::log10(off / (on + off) + 1e-20), 10 * std::log10(high / (on + off + high) + 1e-20));
        std::fflush(stdout); if (kind == 0) check(off < on * 0.01, "one-way FM stays clean");
    }
}

static void feed() {
    for (int shape = 0; shape < 3; shape++) {
        fresh(0); setp(kcross, 100); setp(kfeed, 100); for (int i = 0; i < 4; i++) setp(kfm_a + i, 100); setp(kdfeed, 100); setp(kdelay, 100); setp(khaze, 100); setp(khlong, 100); setp(kreso, 100); setp(kdrive, 100); setp(kshape, float(shape)); setp(khall, 100); setp(ksize, 100); setp(kvolume, 6);
        key(36, 127); run(30); const Lv v = loud(30);
        std::printf("feed: everything at 100 %% (shape %d): %.1f dB, peak %.2f, DC %.4f\n", shape, v.rms, v.peak, v.dc); std::fflush(stdout);
        check(v.dc < 0.01, "no DC"); check(v.rms > -40 && v.rms < 0, "bounded and alive");
        setp(kstill, 1); run(10); check(loud(1).peak == 0, "Still ends even that");
    }
}

static void season() {
    auto take = [&](int s, int blk) {
        fresh(prog("Chaos Garden")); setp(kseason, float(s)); plugin->reset(); block(128); std::vector<float> v;
        block(64, { E::noteOn(0, 45, 100) });
        for (long k = 0; k < long(8 * rate); k += blk) { block(blk); v.insert(v.end(), L, L + blk); }
        return v;
    };
    const auto a = take(321, 128), b = take(321, 128), c = take(322, 128), d = take(321, 512);
    double same = 0, other = 0, size = 0, blocks = 0; const size_t n = std::min(a.size(), d.size());
    for (size_t i = 0; i < a.size(); i++) { same += std::fabs(a[i] - b[i]); other += std::fabs(a[i] - c[i]); size += std::fabs(a[i]); }
    for (size_t i = 0; i < n; i++) blocks += std::fabs(a[i] - d[i]);
    std::printf("season: same Season twice differs by %.6f, another Season by %.3f, the same in blocks of 512 by %.4f (of the signal)\n", same / size, other / size, blocks / size);
    check(same == 0, "same Season, same result"); check(other > 0.2 * size, "another Season, another weather");
}

static void still() {
    for (const char* name : { "First Light", "Frozen Lake", "Howling Wire", "Cave Mouth", "Submarine", "Temple Lute" }) {
        fresh(prog(name)); key(43, 120); run(6); setp(kfall, 2.0f); block(128); setp(kstill, 1); run(3.0);
        check(loud(1).peak == 0, "silent after Still");
    }
    std::printf("still: six long-tailed programs are silent within 4 s of Still (Fall 2 s)\n");
    // a long quiet tail must not get dearer (denormals)
    fresh(prog("Frost Bowl")); key(60); run(3); spent = 0; rendered = 0; run(10); const double active = 100 * spent / (double(rendered) / rate);
    setp(kfall, 0.5f); key(60); run(20); spent = 0; rendered = 0; run(60); const double tail = 100 * spent / (double(rendered) / rate);
    std::printf("still: %.2f %% of a PC core while playing, %.2f %% over a minute of tail\n", active, tail); check(tail < active * 1.5 + 0.3, "no denormals");
}

static void screen() {
    fresh(0); reports = 0; block(128, { E::noteOn(0, 48, 100) }); run(1.8); check(reports <= 1, "quiet for two seconds after a load");
    run(1); reports = 0; run(10); const double a = double(reports) / 10; std::printf("screen: droning: %.0f reports a second\n", a); check(a > 5 && a <= 310, "never over ten a look");
    block(128, { E::cc(0, 120, 0) }); run(8); reports = 0; run(3); check(reports == 0, "a silent plugin reports nothing");
    for (int i = 0; i < 8; i++) check(plugin->getInt(kfil1 + i) == 0, "the filaments go out");
}

static void parts(int shard) {
    int bad = 0, done = 0;
    auto go = [&](int id, float v) {
        fresh(0);
        const int kinds[4] = { id == kunder ? UNDER : id == kbuzz || id == kpluck ? STRING : id == kstrike ? BOWL : id == kstair ? ENDLESS : id == kspread ? SWARM : id == kfocus ? WIND : REED, HUM, PIPE, REED };
        for (int i = 0; i < 4; i++) { setp(ksrc_a + 4 * i, float(kinds[i])); setp(klvl_a + 4 * i, 80); setp(kfm_a + i, 40); setp(kdr_a + 4 * i, 50); }
        setp(kcross, 30); setp(kfeed, 30); setp(kwdrift, 40); setp(ktide, 40); setp(kwander, 40); setp(ktalk, 40); setp(kdelay, 40); setp(khall, 40); setp(khaze, 30); setp(kswdepth, 40); setp(kthroat, 30); setp(kbdepth, 40); setp(kdrive, 20); setp(kpace, 4); setp(krise, 0.5f); setp(kfall, 1.0f); setp(kbellows, 40); setp(kvelo, 50); setp(kswrate, 0.5f); setp(ktime_a, 0.2f); setp(ktime_b, 0.31f);
        if (id == kglide) setp(khold, 0);
        if (id == kreso || id == ksplit || id == kshape) setp(kcutoff, 1200);
        if (id == kkeys) setp(kglide, 0.01f);
        setp(id, v); block(128);
        std::vector<float> all;
        auto take = [&](double sec) { for (long k = 0; k < long(sec * rate); k += 128) { block(128); all.insert(all.end(), L, L + 128); all.insert(all.end(), R, R + 128); } };
        E bend; bend.size = 3; bend.data[0] = 0xE0; bend.data[1] = 0; bend.data[2] = 90; bend.sampleOffset = 0;
        block(128, { bend, E::noteOn(0, 43, 70), E::cc(0, 1, 90) }); if (id == kroot) setp(id, v); take(2.5);
        E at; at.size = 2; at.data[0] = 0xD0; at.data[1] = 100; at.data[2] = 0; at.sampleOffset = 0;
        block(128, { at, E::noteOn(0, 67, 110) }); take(2.5); block(128, { E::noteOff(0, 67), E::noteOff(0, 43) }); take(2.0);
        if (id == kkeys || id == khold || id == kfall || id >= kfloor_a) { block(128, { E::noteOn(0, 67, 100) }); take(1.0); block(128, { E::noteOff(0, 67) }); take(3.0); }
        if (id == kfreeze || id == khlong) { setp(kfall, 0.01f); setp(kstill, 0); key(67); up(67); key(67); take(4.0); }
        return all;
    };
    for (int j = shard; j < kSound; j += 3) {
        if (j == kstill || j == kseason) continue;
        const auto d = plugin->param(j);
        float lo = d.min, hi = d.max;
        if (j == kroot) { lo = 6; hi = 30; }
        if (j == kup) setp(j, 0);
        std::vector<float> a, b;
        if (j == kup) { auto with = [&](float v) { fresh(0); setp(kup, v); setp(klift, 80); setp(kcross, 0); setp(kfeed, 0); for (int i = 0; i < 4; i++) setp(kfm_a + i, 60); std::vector<float> all; key(43); for (int k = 0; k < 700; k++) { block(128); all.insert(all.end(), L, L + 128); } return all; }; a = with(0); b = with(1); }
        else { a = go(j, lo); b = go(j, hi); }
        double df = 0, s = 0; for (size_t i = 0; i < std::min(a.size(), b.size()); i++) { df += double(a[i] - b[i]) * (a[i] - b[i]); s += double(a[i]) * a[i] + double(b[i]) * b[i]; }
        done++;
        if (df < 2e-4 * s) { std::printf("parts: dead knob: %s (%.2g)\n", d.name.c_str(), df / (s + 1e-20)); bad++; }
    }
    std::printf("parts%d: %d knobs tried, %d dead\n", shard, done, bad); check(bad == 0, "every knob does something");
}

static void bank(int shard) {
    FILE* lv = std::fopen(("build/levels" + std::to_string(shard) + ".txt").c_str(), "w"); check(lv, "build/levels.txt");
    double hot = 0; int clipped = 0;
    for (int pr = shard; pr < plugin->numPrograms(); pr += 4) {
        fresh(pr);
        const int root = kRootLo + plugin->getInt(kroot), mode = plugin->getInt(kkeys);
        const double rise = plugin->get(krise);
        const std::initializer_list<int> chord = { root, root + 7, root + 12, root + 16 };
        auto play = [&](int vel) { if (mode == 0) key(root, vel); else if (mode == 1) for (int n : chord) key(n, vel); else for (int n : { 36, 48, 60, 72 }) key(n, vel); };
        play(100); const Lv early = loud(2.0); run(std::max(0.5, rise * 1.6 - 2.0)); const Lv v = loud(10);
        // everything down as hard as it goes
        fresh(pr); setp(krise, 0.01f); play(127); const Lv h = loud(12);
        const double lr = 10 * std::log10((v.l + 1e-12) / (v.r + 1e-12)), peak = std::max(v.peak, h.peak);
        std::fprintf(lv, "LEVEL\t%s\t%.2f\t%.4f\n", plugin->programName(pr), v.rms, peak);
        std::printf("%3d %-20s %6.1f dB  first 2 s %6.1f  peak %.2f  L-R %+4.1f  DC %.4f\n", pr + 1, plugin->programName(pr), v.rms, early.rms, peak, lr, v.dc);
        std::fflush(stdout);
        hot = std::max(hot, peak); clipped += peak > 0.85;
        check(v.rms > -45, "a program is audible"); check(std::fabs(lr) < 4.5, "balanced"); check(v.dc < 0.01, "no DC");
    }
    std::fclose(lv); std::printf("bank%d: highest peak %.2f, %d programs over 0.85\n", shard, hot, clipped);
}

static void longRun(int shard) {                           // five minutes of one key: no growth, and still changing
    static const char* names[10] = { "First Light", "Living Circuit", "Storm Front", "No Input", "Howling Wire", "Frozen Lake", "Chaos Garden", "Cluster Glow", "Cave Mouth", "Slow Organ" };
    for (int i = shard; i < 10; i += 5) {
        fresh(prog(names[i])); key(kRootLo + plugin->getInt(kroot)); run(30);
        double level[10]; std::vector<std::vector<double>> shape;
        for (int m = 0; m < 10; m++) {
            double s = 0; long n = 0; std::vector<double> bands(24, 0.0);
            for (int w = 0; w < 4; w++) {
                run(6.0); const auto x = capture(1 << 16); for (double v : x) { s += v * v; n++; }
                const auto p = spectrum(x);
                for (size_t b = 3; b < p.size(); b++) { const int k = int(std::log2(double(b) * rate / 65536.0 / 30.0) * 2.6); if (k >= 0 && k < 24) bands[size_t(k)] += p[b]; }
            }
            double total = 1e-20; for (double b : bands) total += b; for (double& b : bands) b = 10 * std::log10(b / total + 1e-5);
            level[m] = 10 * std::log10(s / double(n) + 1e-20); shape.push_back(bands);
        }
        double first = -200, late = -200, lo = 0, hi = -200;
        for (int m = 0; m < 10; m++) { if (m < 3) first = std::max(first, level[m]); if (m >= 7) late = std::max(late, level[m]); hi = std::max(hi, level[m]); lo = std::min(lo, level[m]); }
        auto diff = [&](int a, int b) { double d = 0, w = 0; for (int k = 0; k < 24; k++) { const double weight = std::pow(10.0, std::max(shape[size_t(a)][size_t(k)], shape[size_t(b)][size_t(k)]) / 20.0); d += weight * std::fabs(shape[size_t(a)][size_t(k)] - shape[size_t(b)][size_t(k)]); w += weight; } return d / w; };
        const double moved = std::max(diff(8, 9), diff(7, 9));
        std::printf("long: %-16s 5 min: %.1f .. %.1f dB, last third against first %+.1f dB, spectrum between minutes 4 and 5 differs by %.1f dB\n", names[i], lo, hi, late - first, moved);
        std::fflush(stdout);
        check(late < first + 4.0, "no runaway"); check(late > first - 12.0, "does not die"); check(moved > 0.25 || std::fabs(level[9] - level[8]) > 0.25, "still changing");
    }
}

static void stress() {
    Rng g; g.seed(5);
    for (double sr : { 44100.0, 48000.0, 96000.0 }) {
        rate = sr; fresh(0); int held[8] = { 0 };
        for (int b = 0; b < 2500; b++) {
            if (g.uni() < 0.3f) for (int k = 0; k < 6; k++) { const int j = int(g.uni() * kLive0); const auto& d = plugin->param(j); setp(j, d.min + (d.max - d.min) * g.uni()); }
            if (g.uni() < 0.02f) { plugin->loading(); plugin->setProgram(int(g.next() % uint32_t(plugin->numPrograms()))); plugin->loading(); plugin->reset(); }
            const int slot = int(g.next() % 8), n = 1 + int(g.uni() * g.uni() * 511); E ev[3]; int ne = 0;
            if (g.uni() < 0.4f) { if (held[slot]) { ev[ne++] = E::noteOff(0, held[slot], 0); held[slot] = 0; } else { held[slot] = 1 + int(g.next() % 126); ev[ne++] = E::noteOn(0, held[slot], 1 + int(g.next() % 126), int(g.next() % uint32_t(n))); } }
            if (g.uni() < 0.1f) ev[ne++] = E::cc(0, g.uni() < 0.5f ? 1 : g.uni() < 0.8f ? 64 : 123, int(g.next() % 127), n - 1);
            mpc::ProcessContext c; c.outputs = out; c.numOutputs = 2; c.numFrames = n; c.midi = ev; c.numMidiEvents = ne; c.sampleRate = rate;
            plugin->process(c);
            for (int j = 0; j < n; j++) check(std::isfinite(L[j]) && std::isfinite(R[j]) && std::fabs(L[j]) <= 0.9001f && std::fabs(R[j]) <= 0.9001f, "stress: finite and bounded");
        }
    }
    rate = 44100; std::printf("stress: random knobs, programs and keys at 44.1, 48 and 96 kHz, blocks of 1 to 512: fine\n");
}

static void speed() {
    auto time = [&](const char* what, double s = 8) { spent = 0; rendered = 0; run(s); std::printf("speed: %-44s %.2f %% of one core of this PC\n", what, 100 * spent / (double(rendered) / rate)); };
    fresh(0); time("silent, before the first key"); key(36); run(1); time("first program");
    static const char* names[] = { "Reed", "Hum", "Pipe", "String", "Wheel", "Bowl", "Wind", "Swarm", "Endless", "Under" };
    for (int s = 0; s < kSources; s++) {
        fresh(0); for (int i = 0; i < 4; i++) { setp(ksrc_a + 4 * i, float(s)); setp(klvl_a + 4 * i, 80); } setp(kcross, 40); setp(kfeed, 30); setp(kthroat, 50); setp(kdelay, 50); setp(khaze, 50); setp(kdrive, 40); setp(krust, 20); key(48); run(2);
        char b[60]; std::snprintf(b, sizeof b, "four %s stations, every effect on", names[s]); time(b);
    }
}
static void show() {                                       // what the skin's previews need: real values in the middle of a drone
    fresh(0); key(36, 110); run(7);
    FILE* f = std::fopen("build/show.json", "wb"); check(f, "show file"); std::fprintf(f, "{");
    for (int k = 0; k < Count; k++) std::fprintf(f, "%s\"%d\": [%.6f, \"%s\"]", k ? ", " : "", k, plugin->getNormalised(k), plugin->displayText(k).c_str());
    std::fprintf(f, "}\n"); std::fclose(f);
}
static void demo() {
    tape.clear(); fresh(0); record = true;
    for (const char* want : { "First Light", "Dawn Strings", "Living Circuit", "Frost Bowl", "Choir Fog", "Storm Front" }) {
        const int pr = prog(want); plugin->loading(); plugin->setProgram(pr); plugin->loading(); plugin->reset(); block(128);
        key(kRootLo + plugin->getInt(kroot), 105); run(14);
    }
    block(128, { E::cc(0, 123, 0) }); run(6); record = false; wav("build/Dronez-demo.wav");
}

int main(int argc, char** argv) {
    plugin = new Dronez();
    for (int i = 1; i < argc; i++) {
        const std::string t = argv[i];
        if (t == "rules") rules();
        else if (t == "tune") tune();
        else if (t == "alias") alias();
        else if (t == "feed") feed();
        else if (t == "season") season();
        else if (t == "still") still();
        else if (t == "screen") screen();
        else if (t.rfind("parts", 0) == 0) parts(t.back() - '0');
        else if (t.rfind("bank", 0) == 0) bank(t.back() - '0');
        else if (t.rfind("long", 0) == 0) longRun(t.back() - '0');
        else if (t == "stress") stress();
        else if (t == "speed") speed();
        else if (t == "show") show();
        else if (t == "demo") demo();
        else check(false, "no such test");
    }
    std::printf("probe: all checks passed\n");
    return 0;
}
