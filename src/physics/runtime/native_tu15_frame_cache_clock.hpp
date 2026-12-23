#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace halo2::native_frame_cache_clock {

// The cache's 12F124 test compares the external millisecond sample with
// its own 200 ms deadline. Replay one sample per 30 Hz update so a slower
// instrumented run exercises the same branch on both Worlds. The second
// 33B590 read still occurs on the due path. Ordinary runs use the live
// clock and execution journals continue to own their inputs.
inline bool requested() {
    static const bool value = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_CACHE_CLOCK");
        return p && p[0] == '1' && p[1] == '\0';
    }();
    return value;
}

class Samples {
    std::uint64_t steps_{}, reads_{};
    std::uint32_t milliseconds_{};
    bool active_{};
public:
    ~Samples() {
        if (steps_)
            std::fprintf(stderr, "Replay texture clock: steps=%llu reads=%llu\n",
                         static_cast<unsigned long long>(steps_), static_cast<unsigned long long>(reads_));
    }
    template<class Action> void at_step(Action &&action) {
        // A nested service belongs to the same update, even on unwind.
        if (active_) {
            std::forward<Action>(action)();
            return;
        }
        struct Reset {
            bool &active;
            ~Reset() { active = false; }
        } release{active_};
        milliseconds_ = std::uint32_t(1 + steps_++ * 1000 / 30);
        active_ = true;
        std::forward<Action>(action)();
    }
    template<class Read> std::uint32_t sample(Read &&read) {
        if (!active_) return std::forward<Read>(read)();
        ++reads_;
        return milliseconds_;
    }
};
} // namespace halo2::native_frame_cache_clock
