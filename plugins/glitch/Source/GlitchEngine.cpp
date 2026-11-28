// SPDX-License-Identifier: GPL-3.0-only
//
// GPLv3 as a combined work with GlitchVoice.h; see ../NOTICE.md.
#include "GlitchEngine.h"

#include "engine/Dsp.h"

#include <algorithm>
#include <cmath>

namespace glitch {

static constexpr float OCTAVES = 4.0f;  // the pitch range across 0..1

void GlitchEngine::prepare(float sampleRate, int) {
    static constexpr uint32_t seed[DECKS] = { 0x12345678u, 0x2545F491u };  // decorrelates the decks
    for (int d = 0; d < DECKS; d++) {
        dk_[d].voice.init(sampleRate, seed[d]);
        dk_[d].algo = -1;  // re-apply everything on the next block
        dk_[d].p1 = dk_[d].p2 = dk_[d].pitch = -1.0f;
    }
}

void GlitchEngine::setCrossfade(float x) {
    xfade_ = x;
}

void GlitchEngine::setRoute(Route r) {
    mix_.setRoute(r);
}

// Pushes changed controls into the voice; each setter recomputes the algorithm's coefficients.
void GlitchEngine::apply(int d, const float* const* cv, const float* regen, int n) {
    auto& k = dk_[d];
    auto& c = ctl_[d];
    int algo = std::clamp(c.algo, 0, kAlgoCount - 1);
    if (algo != k.algo) {
        k.voice.set_algo(Algo(algo));
        k.algo = algo;
        shown_[d].store(algo, std::memory_order_relaxed);
    }
    float p1 = std::clamp(c.p1 + cv[I_P1][n - 1], 0.0f, 1.0f);
    float p2 = std::clamp(c.p2 + cv[I_P2][n - 1], 0.0f, 1.0f);
    float pitch = std::clamp(c.pitch + cv[I_PITCH][n - 1] / ssp::engine::CV_PER_VOLT / OCTAVES, 0.0f, 1.0f);
    moved_.set(d * M_PER_DECK + M_P1, p1);
    moved_.set(d * M_PER_DECK + M_P2, p2);
    moved_.set(d * M_PER_DECK + M_PITCH, pitch);
    if (p1 != k.p1) k.voice.set_p1(k.p1 = p1);
    if (p2 != k.p2) k.voice.set_p2(k.p2 = p2);
    if (pitch != k.pitch) k.voice.set_pitch(k.pitch = pitch);
    bool regenIn = k.regenIn.rose(regen, n);
    if ((c.regen && !k.regenHigh) || regenIn) k.voice.regen();
    k.regenHigh = c.regen;
}

void GlitchEngine::process(const float* const* in, float* const* out, int n) {
    for (int d = 0; d < DECKS; d++) apply(d, in + d * I_PER_DECK, in[I_REGEN + d], n);
    float x = std::clamp(xfade_ + in[I_XFADE][n - 1], 0.0f, 1.0f);
    moved_.set(M_XFADE, x);
    mix_.setCrossfade(x);

    auto& a = dk_[0];
    auto& b = dk_[1];
    float ta = ctl_[0].tone * ctl_[0].tone, tb = ctl_[1].tone * ctl_[1].tone;  // as sk-engines: 0 dark, 1 open
    float la = ctl_[0].level + in[I_LEVEL][n - 1], lb = ctl_[1].level + in[I_LEVEL + 1][n - 1];
    moved_.set(M_LEVEL, la);
    moved_.set(M_PER_DECK + M_LEVEL, lb);
    la = std::clamp(la, 0.0f, 1.0f), lb = std::clamp(lb, 0.0f, 1.0f);
    for (int i = 0; i < n; i++) {
        a.lp += ta * (a.voice.process() - a.lp);
        b.lp += tb * (b.voice.process() - b.lp);
        float A = a.lp * la, B = b.lp * lb;
        out[O_A][i] = A;
        out[O_B][i] = B;
        mix_.mix(A, B, out[O_L][i], out[O_R][i]);
    }
}

}  // namespace glitch
