#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace halo2 {
// A palette can be accepted more than once before the resident vertices
// change. Count the published and consumed banks independently. Accumulate
// per thread because selection can run on the display or a scene worker.
struct SourceSceneSkinStats {
    const char* label;
    std::uint64_t evaluated{}, admitted{}, delayed{}, vertices{}, consumed{}, consumed_vertices{};

    void consider(bool accepted) noexcept {
        ++evaluated;
        admitted += accepted;
    }
    void defer(std::size_t count) noexcept {
        ++delayed;
        vertices += count;
    }
    void consume(std::size_t count) noexcept {
        ++consumed;
        consumed_vertices += count;
    }
    ~SourceSceneSkinStats() {
        if (evaluated || delayed || consumed)
            std::fprintf(stderr, "%s skin selection: evaluated=%llu admitted=%llu delayed=%llu "
                                 "vertices=%llu consumed=%llu consumed_vertices=%llu\n", label,
                         (unsigned long long)evaluated, (unsigned long long)admitted,
                         (unsigned long long)delayed, (unsigned long long)vertices,
                         (unsigned long long)consumed, (unsigned long long)consumed_vertices);
    }
};

enum class SourceSceneSkin : std::uint8_t { other, prop, scenery };
inline SourceSceneSkinStats* skin_selection_stats(SourceSceneSkin kind) {
    if (kind == SourceSceneSkin::other) return nullptr;
    static const bool enabled = std::getenv("HALO2_LOCAL_PUBLICATION_STATS") != nullptr;
    if (!enabled) return nullptr;
    if (kind == SourceSceneSkin::prop) {
        thread_local SourceSceneSkinStats prop{"Prop"};
        return &prop;
    }
    thread_local SourceSceneSkinStats scenery{"Scenery"};
    return &scenery;
}
} // namespace halo2
