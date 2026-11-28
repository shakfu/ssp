// Native test of glitch::GlitchEngine; built and run by test_glitch.py.

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>

#include "GlitchEngine.h"
#include "../../common/tests/EngineTest.h"


using namespace glitch;

static constexpr int BLOCK = 128;
static constexpr int NIN = GlitchEngine::I_MAX;

struct Rig : Buffers<NIN, GlitchEngine::O_MAX> {
    GlitchEngine e;
    float sr;

    explicit Rig(float rate = 48000.0f) : Buffers(BLOCK), sr(rate) {
        e.prepare(sr, BLOCK);
    }
    void cv(int deck, int input, float v) {
        auto& b = in[deck * GlitchEngine::I_PER_DECK + input];
        std::fill(b.begin(), b.end(), v);
    }
    // runs `secs`, returning output channel `ch`
    std::vector<float> run(float secs, int ch) {
        std::vector<float> rec;
        for (int b = 0; b < int(secs * sr / BLOCK); b++) {
            e.process(ip, op, BLOCK);
            rec.insert(rec.end(), out[ch].begin(), out[ch].end());
        }
        return rec;
    }
};

static double meanAbs(const std::vector<float>& v) {
    double a = 0.0;
    for (float x : v) a += std::fabs(x);
    return v.empty() ? 0.0 : a / double(v.size());
}

static int crossings(const std::vector<float>& v) {
    int n = 0;
    for (size_t i = 1; i < v.size(); i++) n += (v[i - 1] < 0.0f) != (v[i] < 0.0f);
    return n;
}

static void testEveryAlgoSounds() {
    for (float rate : { 48000.0f, 44100.0f }) {
        for (int a = 0; a < kAlgoCount; a++) {
            Rig r(rate);
            r.e.controls(0).algo = a;
            r.e.controls(1).level = 0.0f;
            auto v = r.run(1.0f, GlitchEngine::O_A);
            bool finite = true;
            float peak = 0.0f;
            for (float x : v) finite = finite && std::isfinite(x), peak = std::max(peak, std::fabs(x));
            CHECK(finite);
            CHECK(meanAbs(v) > 1e-4);
            CHECK(peak <= 1.0f);  // the voice emits 10-bit values over 512
            CHECK(r.e.algo(0) == a);
        }
    }
}

static void testOutputsAndRoute() {
    Rig r;
    r.e.controls(1).level = 0.0f;
    r.e.setRoute(Route::Split);
    r.run(0.2f, 0);
    CHECK(meanAbs(r.out[GlitchEngine::O_B]) == 0.0);
    CHECK(meanAbs(r.out[GlitchEngine::O_R]) == 0.0);  // split: A is left only
    r.e.controls(0).algo = 3;
    auto left = r.run(0.2f, GlitchEngine::O_L);
    CHECK(meanAbs(left) > 1e-3);
    // tone 0 holds the low-pass shut
    Rig q;
    q.e.controls(0).tone = q.e.controls(1).tone = 0.0f;
    CHECK(meanAbs(q.run(0.2f, GlitchEngine::O_L)) == 0.0);
}

// 1 V on the pitch input raises the pitch an octave: ring mod of two triangles crosses zero twice as often
static void testPitchCv() {
    auto count = [](float volts) {
        Rig r;
        r.e.controls(0).algo = int(Algo::RingMod);
        r.e.controls(0).p1 = 0.3f;
        r.e.controls(0).p2 = 0.6f;
        r.cv(0, GlitchEngine::I_PITCH, volts * ssp::engine::CV_PER_VOLT);
        return crossings(r.run(1.0f, GlitchEngine::O_A));
    };
    int base = count(0.0f), up = count(1.0f);
    CHECK(base > 100);
    CHECK(std::fabs(double(up) / base - 2.0) < 0.05);
    // the P1 input adds to P1: 5 V spans the range
    Rig r, s;
    r.e.controls(0).algo = s.e.controls(0).algo = int(Algo::RingMod);
    r.e.controls(0).p1 = 1.0f;
    s.e.controls(0).p1 = 0.0f;
    s.cv(0, GlitchEngine::I_P1, 1.0f);
    CHECK(r.run(0.5f, GlitchEngine::O_A) == s.run(0.5f, GlitchEngine::O_A));
}

// a rising edge on regen refills the buffer; holding it high does not refill again
static void testRegen() {
    Rig a, b;
    a.run(0.1f, 0);
    b.run(0.1f, 0);
    b.e.controls(0).regen = true;
    b.run(0.1f, 0);
    a.run(0.1f, 0);
    CHECK(a.run(0.5f, GlitchEngine::O_A) != b.run(0.5f, GlitchEngine::O_A));
    // same seeds, same controls: the same output
    Rig c, d;
    CHECK(c.run(0.5f, GlitchEngine::O_L) == d.run(0.5f, GlitchEngine::O_L));
}

// the UI thread reads the algorithm while the audio thread changes it
static void testThreads() {
    Rig r;
    std::atomic<bool> done{ false };
    std::thread ui([&] {
        int sum = 0;
        while (!done.load()) sum += r.e.algo(0) + r.e.algo(1);
        (void)sum;
    });
    for (int i = 0; i < 200; i++) {
        r.e.controls(i & 1).algo = i % kAlgoCount;
        r.run(float(BLOCK) / r.sr, 0);
    }
    done = true;
    ui.join();
}

// moved(): P1, P2 and Pitch plus their CV, clamped; NaN before a block
static void testMoved() {
    Rig r;
    CHECK(std::isnan(r.e.moved(0, GlitchEngine::M_P1)));
    r.e.controls(0).p1 = 0.5f;
    r.e.controls(0).p2 = 0.9f;
    r.e.controls(0).pitch = 0.5f;
    r.cv(0, GlitchEngine::I_P1, 0.2f);
    r.cv(0, GlitchEngine::I_P2, 0.4f);     // past the top: held at 1
    r.cv(0, GlitchEngine::I_PITCH, 0.2f);  // 1 V: a quarter of the 4-octave range
    r.run(2.0f * BLOCK / 48000.0f, 0);
    NEAR(r.e.moved(0, GlitchEngine::M_P1), 0.7f, 1e-6);
    NEAR(r.e.moved(0, GlitchEngine::M_P2), 1.0f, 1e-6);
    NEAR(r.e.moved(0, GlitchEngine::M_PITCH), 0.75f, 1e-6);
}

// A/B adds to the crossfade, A Level to deck A's level; A Regen refills the buffer, as the button does
static void testXfadeLevelAndRegenCv() {
    Rig r;
    r.e.setCrossfade(0.5f);
    r.e.controls(0).level = 0.5f;
    r.in[GlitchEngine::I_XFADE].assign(BLOCK, -0.3f);
    r.in[GlitchEngine::I_LEVEL].assign(BLOCK, 0.6f);  // past the top: held at 1
    r.run(2.0f * BLOCK / 48000.0f, 0);
    NEAR(r.e.movedCrossfade(), 0.2f, 1e-6);
    NEAR(r.e.moved(0, GlitchEngine::M_LEVEL), 1.1f, 1e-6);  // the mark's value; the knob clamps it

    // silent level, then the CV alone opens deck A
    r.e.controls(0).level = 0.0f;
    r.in[GlitchEngine::I_LEVEL].assign(BLOCK, 0.0f);
    auto quiet = r.run(0.2f, GlitchEngine::O_A);
    double q = 0;
    for (float v : quiet) q = std::max(q, double(std::fabs(v)));
    CHECK(q == 0.0);
    r.in[GlitchEngine::I_LEVEL].assign(BLOCK, 1.0f);
    auto loud = r.run(0.2f, GlitchEngine::O_A);
    double l = 0;
    for (float v : loud) l = std::max(l, double(std::fabs(v)));
    CHECK(l > 0.01);

    // A Regen refills deck A's buffer, as testRegen's button does: the output parts from an untouched twin
    Rig a, b;
    a.run(0.1f, 0);
    b.run(0.1f, 0);
    b.in[GlitchEngine::I_REGEN].assign(BLOCK, 1.0f);
    b.run(0.1f, 0);
    a.run(0.1f, 0);
    CHECK(a.run(0.5f, GlitchEngine::O_A) != b.run(0.5f, GlitchEngine::O_A));
}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "threads") == 0) {
        testThreads();
    } else {
        testEveryAlgoSounds();
        testOutputsAndRoute();
        testPitchCv();
        testRegen();
        testMoved();
        testXfadeLevelAndRegenCv();
    }
    if (failures) std::fprintf(stderr, "%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
