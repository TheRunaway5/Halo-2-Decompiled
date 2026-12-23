#pragma once

#include "gameplay/weapons/native_tu15_projectile_impact_presentation.hpp"
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_move_queries.hpp"

namespace halo2::native_update_common::actions::impact {
namespace presentation = native_projectile_impact_presentation;

// Seven arguments plus the caller's return and three preserved registers
// remain observable to the effect emitter. On unobserved frames, hand off
// the two arguments used by the prologue directly and publish the residue
// once. An invalid input or output span leaves the entire call untouched.
struct Presentation {
    using Word = std::uint32_t;
    static constexpr Word frame_size = 44;
    static constexpr Word resume = 0x100192;
    Word material, object, source, effect, contact;

    template<class State, class Emit>
    static bool submit(State &s, Word response, Emit emit) {
        const auto *owner = native_frame_stores::Provider::current;
        if (!owner || s.observe || s.active_mmx || s.image != SourcePhysicsContactImage::TitleUpdate15)
            return false;
        const auto *policy = s.live_instruction_cursor();
        if (!policy || !State::has_literal_service_sites(*policy) ||
            (policy->first_trace && *policy->first_trace) || (policy->second_trace && *policy->second_trace))
            return false;
        for (Word pc : policy->service_sites)
            if ((pc >= 0x10014a && pc <= 0x10018d) || (pc >= 0x1027d0 && pc <= 0x1027d7))
                return false;

        auto &g = s.gp;
        const Word top = g[4];
        if (top < frame_size || std::uint64_t(top) + 0x230 > 0x100000000ull) return false;
        const Word base = top - frame_size;
        // One interval excludes aliasing through separately mapped stack
        // pages. No source word can be changed by a preceding push.
        const native_move_queries::Fields range(s.memory, base, frame_size + 0x230);
        if (range.bytes.size() != frame_size + 0x230) return false;
        const auto local = [&](Word offset) {
            Word bits;
            std::memcpy(&bits, range.bytes.data() + frame_size + offset, sizeof bits);
            return bits;
        };
        const Presentation args{local(0x44), local(0x22c), g[5] + 8, local(0x24), top + 0xe8};
        using native_frame_stores::Field;
        const std::array<Field, 11> fields{{
            {0x100151, 40, 4, top + 0xf0}, {0x100159, 36, 4, top + 0xec},
            {0x100165, 32, 4, args.contact}, {0x100166, 28, 4, args.material},
            {0x100167, 24, 4, response}, {0x10016c, 20, 4, args.effect},
            {0x100177, 16, 4, args.source}, {0x10018d, 12, 4, resume},
            {0x1027d0, 8, 4, g[3]}, {0x1027d1, 4, 4, g[5]}, {0x1027d6, 0, 4, g[6]}
        }};
        if (!owner->publish(owner->context, s, base, fields)) return false;
        g[4] = base;
        g[0] = args.object;
        g[1] = top + 0xf4;
        g[2] = top + 0xf8;
        g[7] = top + 0xfc;
        g[5] = args.contact;
        g[6] = args.effect;
        presentation::detail::Request<State>(s).present(emit);
        return true;
    }
};
} // namespace halo2::native_update_common::actions::impact
