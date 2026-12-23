#pragma once
#include "physics/runtime/native_tu15_frame_effect_transfer.hpp"
#include <array>

namespace halo2::native_frame_effect_transfer {
// The first owner test takes EAX and the current ESI mask. The light
// test pushes -1 before copying the new owner from ESI to EAX.
struct BodyQuery {
    bool light;
    Word handle, mask;
    const std::array<Word, 8> &gp;
    Word ecx, edx, tested{}, body{};
    struct Provider {
        inline static thread_local const Provider *current{};
        const void *context;
        bool (*run)(const void *, Memory &, Word, const Observer &, const Services &, BodyQuery &);
    };
};

template<class Frame>
bool effect_body(Frame &frame, Word object, bool light) {
    const auto *provider = BodyQuery::Provider::current;
    if (!provider || !frame.cursor || frame.trace || frame.watched) return false;
    auto &s = frame.s;
    const auto *cursor = s.live_instruction_cursor();
    if (!cursor || cursor->position != frame.cursor || !s.has_literal_service_sites(*cursor) ||
        s.image != SourcePhysicsContactImage::TitleUpdate15 || s.active_mmx || s.fp.count) return false;
    auto &g = frame.gp;
    if (g[6] != object) return false;
    BodyQuery query{light, light ? object : g[0], light ? 0xffffffffu : object, g, g[1], g[2]};
    if (!provider->run(provider->context, s.memory, s.other_flags, s.observe, s.services, query)) return false;

    g[0] = query.body;
    g[1] = query.ecx;
    g[2] = query.edx;
    // Publish the actual BCDF0 exit before the caller's TEST EAX,EAX.
    // An intervening fault must still expose this most recent child.
    frame.flags.logic(query.tested, 4);
    frame.previous = light ? 0x17c55cu : 0x17c3b7u;
    s.gp = g;
    s.flags = frame.flags;
    return true;
}
} // namespace halo2::native_frame_effect_transfer
