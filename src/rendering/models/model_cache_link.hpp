#pragma once

#include "model_page_reads.hpp"
#include "halo2/source_presented_model_pose_tu15.hpp"
#include <cstdio>
#include <cstdlib>

namespace halo2::model_cache {

// This specific observer only checks immutable frame membership. An arbitrary
// cache_acquired callback can change the bank or the binding on each call.
struct FrameCheck {
    const SourcePhysicsContactMemory& memory;
    std::uint32_t frame;

    void operator()(std::uint32_t owner, std::uint32_t) const {
        source_validate_presented_model_frame_tu15(memory, owner, frame);
    }
};

inline bool reference() {
    static const bool value = std::getenv("HALO2_REFERENCE_MODEL_CACHE_LINKS") != nullptr;
    return value;
}

struct Counts {
    unsigned long long contexts{}, checks{}, tables{}, stamps{}, repeated{};
    ~Counts() {
        std::fprintf(stderr, "Model cache links: contexts=%llu checks=%llu tables=%llu stamps=%llu repeated=%llu\n",
            contexts, checks, tables, stamps, repeated);
    }
};

inline Counts* counts() {
    static const bool enabled = std::getenv("HALO2_MODEL_SCALAR_STORE_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts result;
    return &result;
}

// 4B5D0 checks the same resident owner three times. The first check precedes
// the LOD read and can throw. Only a direct, ordinary load can separate it
// from the other two without invoking any new code in the owner.
inline std::int8_t prior(const SourceModelResourceWorld& w, std::uint32_t owner,
                         std::uint32_t token, std::uint32_t at) {
    const auto* check = w.cache_acquired.target<FrameCheck>();
    const bool stable = check && &check->memory == w.direct_memory &&
                        check->frame == w.render_frame && !reference();
    if (w.cache_acquired) w.cache_acquired(owner, token);
    bool direct;
    const auto value = model_page_reads::read<std::int8_t>(
        w, at, "source model build reader absent", "source model build input truncated", &direct);
    if (stable && direct) {
        if (auto* stats = counts()) {
            ++stats->contexts;
            stats->checks += 2;
        }
    } else if (w.cache_acquired) {
        w.cache_acquired(owner, token);
        w.cache_acquired(owner, token);
        if (auto* stats = counts()) ++stats->repeated;
    }
    return value;
}

} // namespace halo2::model_cache
