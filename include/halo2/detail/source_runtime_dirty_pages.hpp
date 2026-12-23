#pragma once

#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <memory>

namespace halo2::detail {

// Conservative page hints for a private presentation copy. Like a mutable
// span, a native write window can touch any part of its declared extents.
// Mark the entire admission and compare actual bytes at a quiescent boundary.
// Hints neither replace write observers nor authorize or perform a store.
class SourceRuntimeDirtyPages final {
    static constexpr unsigned page_shift = 12;
    static constexpr unsigned word_shift = 6;
    using Word = std::uint64_t;
    static constexpr unsigned words = 1u << (32 - page_shift - word_shift);
    struct Table {
        std::array<std::atomic<Word>, words> pages{};
        // One bit per nonempty 64-page group. Avoid walking the complete
        // 4 GiB address directory at every command and display boundary.
        std::array<std::atomic<Word>, (words >> word_shift)> active{};
    };
    std::unique_ptr<Table> pages_ = std::make_unique<Table>();
    const SourceRuntimeMemory &memory_;
public:
    explicit SourceRuntimeDirtyPages(const SourceRuntimeMemory &memory) : memory_(memory) {
        source_runtime_register_write_observer(memory_, this, std::ref(*this));
    }
    SourceRuntimeDirtyPages(const SourceRuntimeDirtyPages &) = delete;
    SourceRuntimeDirtyPages &operator=(const SourceRuntimeDirtyPages &) = delete;
    ~SourceRuntimeDirtyPages() { source_runtime_unregister_write_observer(memory_, this); }

    void operator()(std::uint32_t address, std::size_t bytes) noexcept { mark(address, bytes); }
    void mark(std::uint32_t address, std::size_t bytes) noexcept {
        if (!bytes) return;
        const auto first = address >> page_shift;
        const auto last = bytes > 0x100000000ull - address ? 0xfffffu :
            std::uint32_t((address + std::uint64_t(bytes - 1)) >> page_shift);
        for (auto page = first; page <= last; ++page) {
            const auto index = page >> word_shift;
            auto &word = pages_->pages[index];
            const Word bit = Word{1} << (page & 63u);
            if (!(word.load(std::memory_order_relaxed) & bit) &&
                !word.fetch_or(bit, std::memory_order_relaxed))
                pages_->active[index >> word_shift].fetch_or(Word{1} << (index & 63u), std::memory_order_relaxed);
        }
    }

    // No span, lease or writer may straddle this handoff. The owner supplies
    // synchronization for the bytes themselves. Revisit the same group if
    // a consumer throws before it can prepare the complete delta.
    template<class Visit> void drain(Visit visit) {
        for (std::uint32_t i = 0; i < pages_->active.size(); ++i) {
            auto &summary = pages_->active[i];
            if (!summary.load(std::memory_order_relaxed)) continue;
            auto groups = summary.exchange(0, std::memory_order_relaxed);
            while (groups) {
                const auto index = (i << word_shift) + std::countr_zero(groups);
                auto &slot = pages_->pages[index];
                const Word pages = slot.exchange(0, std::memory_order_relaxed);
                try {
                    for (auto mask = pages; mask; mask &= mask - 1) {
                        const auto page = (index << word_shift) + std::countr_zero(mask);
                        visit(page << page_shift);
                    }
                } catch (...) {
                    // Replay the entire failed word, including its visited
                    // prefix. Completed lower words stay retired.
                    slot.fetch_or(pages, std::memory_order_relaxed);
                    summary.fetch_or(groups, std::memory_order_relaxed);
                    throw;
                }
                groups &= groups - 1;
            }
        }
    }
};
} // namespace halo2::detail
