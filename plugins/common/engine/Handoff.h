#pragma once

#include <atomic>

namespace ssp::engine {

// Passes objects the worker thread makes to the audio thread, and back for the worker to free, so the
// audio thread never allocates or frees. One slot each way: audio retires an object only while the
// worker has freed the last, and the worker's next publish replaces one audio has not taken.
template <typename T>
class Handoff {
public:
    Handoff() = default;
    Handoff(const Handoff&) = delete;
    Handoff& operator=(const Handoff&) = delete;
    ~Handoff() {
        delete next_.load();
        delete retired_.load();
    }

    // Worker: `t` is the next object; one audio has not taken is freed.
    void publish(T* t) { delete next_.exchange(t, std::memory_order_acq_rel); }
    // Worker: frees what audio retired.
    void reap() { delete retired_.exchange(nullptr, std::memory_order_acq_rel); }

    // Audio: true while a retired object waits for the worker
    bool busy() const { return retired_.load(std::memory_order_acquire) != nullptr; }
    // Audio, while !busy(): hands `old` back for the worker to free.
    void retire(T* old) { retired_.store(old, std::memory_order_release); }
    // Audio: the published object, or null
    T* take() { return next_.exchange(nullptr, std::memory_order_acq_rel); }

private:
    std::atomic<T*> next_{ nullptr };
    std::atomic<T*> retired_{ nullptr };
};

}  // namespace ssp::engine
