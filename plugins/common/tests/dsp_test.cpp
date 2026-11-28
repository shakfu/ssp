// ssp::engine's Dsp.h pieces alone; built and run by test_dsp.py.

#include "engine/Dsp.h"

#include "Check.h"

using ssp::engine::Schmitt;

int main() {
    Schmitt s;
    CHECK(!s.step(0.39f) && !s.high);       // below 2 V
    CHECK(s.step(0.41f) && s.high);         // a rising edge past 2 V
    CHECK(!s.step(0.5f));                   // still high: no second edge
    CHECK(!s.step(0.25f) && s.high);        // 1.25 V: inside the band, stays high
    CHECK(!s.step(0.45f));                  // so this is not an edge
    CHECK(!s.step(0.19f) && !s.high);       // below 1 V: low
    CHECK(s.step(0.41f));                   // the next edge

    // noise around 2.5 V fires once
    Schmitt n;
    int edges = 0;
    for (int i = 0; i < 1000; i++) edges += n.step(0.5f + (i % 2 ? 0.05f : -0.05f));
    CHECK(edges == 1);

    // over a block: true if it rose anywhere, and the state carries to the next block
    float up[4] = { 0.0f, 0.0f, 1.0f, 1.0f }, hold[4] = { 1.0f, 0.3f, 1.0f, 0.3f }, down[4] = { 0.0f };
    Schmitt b;
    CHECK(b.rose(up, 4) && b.high);
    CHECK(!b.rose(hold, 4) && b.high);
    CHECK(!b.rose(down, 4) && !b.high);
    CHECK(b.rose(up, 4));

    // DeckMix: the crossfade is full for both at 0.5 and silences one deck at either end
    ssp::engine::DeckMix m;
    float l, r;
    const float c = 0.70710678f, k = ssp::engine::softLimit(0.25f * c);
    m.mix(0.25f, 0.0f, l, r);  // Stereo: centred
    NEAR(l, k, 1e-6);
    NEAR(r, k, 1e-6);
    m.setCrossfade(1.0f);
    m.mix(0.25f, 0.0f, l, r);
    NEAR(l, 0.0f, 1e-6);
    m.setCrossfade(0.75f);  // A at half, B full
    m.mix(0.25f, 0.25f, l, r);
    NEAR(l, ssp::engine::softLimit(0.25f * 0.5f * c + 0.25f * c), 1e-6);
    m.setCrossfade(0.5f);
    m.setRoute(ssp::engine::Route::Split);  // A left, B right
    m.mix(0.25f, -0.25f, l, r);
    NEAR(l, ssp::engine::softLimit(0.25f), 1e-6);
    NEAR(r, ssp::engine::softLimit(-0.25f), 1e-6);
    m.setRoute(ssp::engine::Route::Random);  // equal power: A alone at 0.1 gives l^2 + r^2 = 0.01, near enough
    m.mix(0.1f, 0.0f, l, r);
    NEAR(double(l) * l + double(r) * r, 0.01, 1e-4);
    CHECK(m.route() == ssp::engine::Route::Random);

    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
