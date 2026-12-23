#pragma once

#include "halo2/source_runtime_write_protection.hpp"
#include <utility>

namespace halo2::detail {

// For observers interested only in writes touching a small set of 32-bit
// words. Register std::ref(watch) for the lifetime of the registration.
// The bank owner updates the set at the same boundaries as the observed
// state. A page collision only invokes the original exact check more often.
class SourceRuntimeWordWatch {
    SourceRuntimeWriteGuard notify_;
    std::atomic<std::uint64_t> pages_{};

    static constexpr std::uint64_t bit(std::uint32_t p) noexcept {
        return std::uint64_t{1} << ((p >> 12) & 63u);
    }
public:
    explicit SourceRuntimeWordWatch(SourceRuntimeWriteGuard notify):notify_(std::move(notify)) {}

    void reset(std::span<const std::uint32_t> words = {}) noexcept {
        std::uint64_t mask{};
        for(auto p : words)mask |= bit(p) | bit(p + 3u);
        pages_.store(mask, std::memory_order_release);
    }
    bool disjoint(std::uint32_t p, std::size_t n) const noexcept {
        // Keep cross-page writes on the full observer path.
        return n <= 4096u - (p & 4095u) && !(pages_.load(std::memory_order_acquire) & bit(p));
    }
    void operator()(std::uint32_t p, std::size_t n) const { notify_(p,n); }
};
} // namespace halo2::detail
