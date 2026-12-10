#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <array>
#include <bit>
#include <cstdlib>

namespace halo2::native_e82a0_ray_result {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;

inline bool reference_enabled() {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_RAY_RESULT");
        return value && *value;
    }();
    return reference;
}

template<class Cast>
bool cast_first_ray(WorldState &state, Cast cast) {
    if (reference_enabled() || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return false;

    state.instruction_literal(0xe844bu);
    native_two_bone_solve::push_word(state, 0xe844bu, 0xe8450u);
    cast();
    return true;
}

struct Resume { std::uint32_t site; };

class ResultPosition {
    WorldState &state;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    void at(std::uint32_t site) {
        if (provider_returned && !quiet())
            throw Resume{site};
        provider_returned = false;
        if (position)
            *position = site;
    }

    std::uint32_t local(std::uint32_t offset) const { return state.gp[esp] + offset; }

    std::uint32_t read(std::uint32_t site, std::uint32_t address) {
        at(site);
        const auto bits = physics_step_detail::r(state.memory, address, 4);
        provider_returned = true;
        return bits;
    }

    __m128 read_scalar(std::uint32_t site, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(site, address))));
    }

    void write(std::uint32_t site, std::uint32_t address, std::uint32_t bits) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, site, address, 4, bits);
        provider_returned = true;
    }

    struct HitAxis {
        std::uint32_t offset;
        std::uint32_t load, scale, add, store;
    };
    static constexpr std::array hit_axes{
        HitAxis{0x0u, 0xe8465u, 0xe846bu, 0xe846fu, 0xe8475u},
        HitAxis{0x4u, 0xe847bu, 0xe8481u, 0xe8485u, 0xe848bu},
        HitAxis{0x8u, 0xe8491u, 0xe8497u, 0xe849bu, 0xe84a1u},
    };

    void hit_position() {
        auto &xmm = state.xmm;
        xmm[0] = read_scalar(0xe8454u, local(0x80u));
        xmm[0] = ordered_mul_ss(xmm[0], read_scalar(0xe845du, 0x46a194u));
        for (const auto &axis : hit_axes) {
            xmm[1] = read_scalar(axis.load, local(0x44u + axis.offset));
            at(axis.scale);
            xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
            xmm[1] = ordered_add_ss(xmm[1], read_scalar(axis.add, local(0x28u + axis.offset)));
            const auto bits = std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(xmm[1])));
            write(axis.store, local(0x34u + axis.offset), bits);
        }
        at(0xe84a7u);
    }

    void miss_position() {
        auto &gp = state.gp;
        gp[ecx] = read(0xe84a9u, local(0x84u));
        gp[edx] = read(0xe84b0u, local(0x88u));
        gp[eax] = read(0xe84b7u, local(0x8cu));
        write(0xe84beu, local(0x34u), gp[ecx]);
        write(0xe84c2u, local(0x38u), gp[edx]);
        write(0xe84c6u, local(0x3cu), gp[eax]);
    }

public:
    explicit ResultPosition(WorldState &s) : state(s) {}

    bool quiet() const {
        if (state.active_mmx || (_mm_getcsr() & 0x1f80u) != 0x1f80u)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t run() {
        at(0xe8450u);
        state.flags.logic(state.reg(0, 1, 0), 1);
        at(0xe8452u);
        if (state.flags.zf)
            miss_position();
        else
            hit_position();
        return 0xe84cau;
    }
};

inline std::uint32_t position(WorldState &state) {
    if (reference_enabled() || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    ResultPosition result(state);
    if (!result.quiet())
        return 0;
    try {
        return result.run();
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_e82a0_ray_result
