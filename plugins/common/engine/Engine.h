#pragma once

// DSP core of an engine plugin, hosted by EngineProcessor. Engines do not include JUCE, so their
// tests build natively with the host compiler.

#include <atomic>
#include <limits>

namespace ssp::engine {

// SSP CV inputs read 0.2 per volt (1.0 = 5 V).
static constexpr float CV_PER_VOLT = 0.2f;

// N controls as CV moved them, in the controls' own units, for the editor's markers: the audio thread
// sets each once a block, any thread reads. NaN, not moved, until the first block.
template <int N>
class Moved {
public:
    Moved() {
        for (auto& v : v_) v.store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed);
    }
    void set(int k, float v) { v_[k].store(v, std::memory_order_relaxed); }
    float operator[](int k) const { return v_[k].load(std::memory_order_relaxed); }

private:
    std::atomic<float> v_[N];
};

class Engine {
public:
    virtual ~Engine() = default;

    // Message thread, audio and idle() stopped. Called again on a rate or block-size change.
    virtual void prepare(float sampleRate, int maxBlock) = 0;

    // Audio thread. `in` holds a copy of the inputs, so writing `out` does not disturb them.
    virtual void process(const float* const* in, float* const* out, int n) = 0;

    // Worker thread, every EngineProcessor::IDLE_MS: file I/O, compiles, anything that blocks.
    virtual void idle() {}
};

}  // namespace ssp::engine
