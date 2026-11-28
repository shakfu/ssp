#pragma once

#include <cmath>
#include <cstdint>

// Small DSP pieces the engine plugins share. No JUCE, like Engine.h.

namespace ssp::engine {

// DaisySP's SoftLimit: unity near 0, approaching +/-1 smoothly up to |x| = 3.
inline float softLimit(float x) {
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

// A gate or trigger input: high above 2 V, low again below 1 V (0.4 and 0.2 at 0.2 a volt).
struct Schmitt {
    static constexpr float ON = 0.4f, OFF = 0.2f;
    bool high = false;

    // one sample; true at a rising edge
    bool step(float v) {
        if (!high && v > ON) return high = true;
        if (high && v < OFF) high = false;
        return false;
    }
    // a block; true if it rose anywhere in it
    bool rose(const float* x, int n) {
        bool up = false;
        for (int i = 0; i < n; i++) up = step(x[i]) || up;
        return up;
    }
};

// How the two-deck engines put decks A and B on L and R.
enum class Route { Stereo, Split, Random };

// The two-deck engines' L/R bus: A and B crossfaded, routed and soft-limited. Stereo puts both in the
// centre (-3 dB each), Split A left and B right, Random each at an equal-power pan drawn on entering it.
class DeckMix {
public:
    // 0 A only, 0.5 both at full, 1 B only
    void setCrossfade(float x) {
        gA_ = x <= 0.5f ? 1.0f : 2.0f * (1.0f - x);
        gB_ = x >= 0.5f ? 1.0f : 2.0f * x;
    }
    void setRoute(Route r) {
        if (r == route_) return;
        route_ = r;
        switch (r) {
            case Route::Split: lA_ = 1.0f, rA_ = 0.0f, lB_ = 0.0f, rB_ = 1.0f; break;
            case Route::Random: pan(lA_, rA_), pan(lB_, rB_); break;
            default: lA_ = rA_ = lB_ = rB_ = CENTRE;
        }
    }
    Route route() const { return route_; }
    // one frame of A and B to L and R
    void mix(float a, float b, float& l, float& r) const {
        l = softLimit(a * gA_ * lA_ + b * gB_ * lB_);
        r = softLimit(a * gA_ * rA_ + b * gB_ * rB_);
    }

private:
    static constexpr float CENTRE = 0.70710678f;
    void pan(float& l, float& r) {
        rng_ = rng_ * 1664525u + 1013904223u;
        float p = float(rng_ >> 8) * (1.0f / 16777216.0f);
        l = std::cos(p * 1.5707963f);
        r = std::sin(p * 1.5707963f);
    }

    float gA_ = 1.0f, gB_ = 1.0f;
    float lA_ = CENTRE, rA_ = CENTRE, lB_ = CENTRE, rB_ = CENTRE;
    Route route_ = Route::Stereo;
    uint32_t rng_ = 0x9e3779b9u;
};

// One biquad section in transposed direct form II, with infrasonic's coefficients (as sk-engines).
struct Biquad {
    enum Type { LowPass, HighPass, BandPass };

    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, s1 = 0, s2 = 0;

    void set(Type type, float sr, float fc, float q) {
        const float K = std::tan(3.14159265358979f * fc / sr), Ksq = K * K;
        const float norm = 1.0f / (1.0f + K / q + Ksq);
        switch (type) {
            case HighPass: b0 = norm, b1 = -2.0f * b0, b2 = b0; break;
            case BandPass: b0 = K / q * norm, b1 = 0.0f, b2 = -b0; break;
            default: b0 = Ksq * norm, b1 = 2.0f * b0, b2 = b0;
        }
        a1 = 2.0f * (Ksq - 1.0f) * norm;
        a2 = (1.0f - K / q + Ksq) * norm;
    }
    float process(float in) {
        float y = b0 * in + s1;
        s1 = s2 + in * b1 - a1 * y;
        s2 = b2 * in - a2 * y;
        return y;
    }
};

}  // namespace ssp::engine
