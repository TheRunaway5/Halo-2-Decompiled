#pragma once

#include "halo2/source_physics_store_observers_tu15.hpp"

#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_projectile_contact_endpoint {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;

constexpr std::uint32_t special_contact = 0xfe969u;
constexpr std::uint32_t skip_query = 0xfe991u;
constexpr std::uint32_t begin_query = 0xfe82eu;
struct Resume { std::uint32_t pc; };

class Endpoint {
    WorldState &state;
    decltype(WorldState::xmm) &x = state.xmm;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    std::uint32_t local(unsigned offset) const { return state.gp[4] + offset; }
    std::uint32_t projectile(unsigned offset) const { return state.gp[5] + offset; }

    void at(std::uint32_t pc) {
        if (provider_returned && !quiet())
            throw Resume{pc};
        provider_returned = false;
        if (position)
            *position = pc;
    }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width) {
        at(pc);
        const auto value = physics_step_detail::r(state.memory, address, width);
        provider_returned = true;
        return value;
    }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(physics_step_detail::f(read(pc, address, 4)));
    }

    void publish(std::uint32_t pc, unsigned offset, __m128 value) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, local(offset), 4,
            physics_step_detail::u(_mm_cvtss_f32(value)));
        provider_returned = true;
    }

public:
    explicit Endpoint(WorldState &s) : state(s) {}

    bool quiet() const {
        if ((_mm_getcsr() & 0x1f80u) != 0x1f80u)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) &&
            (cursor->observation_only_stores || source_physics_store_observer_is_read_only_tu15(state.observe)) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t execute() {
        const auto kind = read(0xfe7d9u, local(0x44u), 2);
        state.flags.minus(kind, 10u, 2);
        at(0xfe7dfu);
        x[0] = ordered_mul_ss(x[0], x[2]);

        at(0xfe7e3u);
        x[2] = x[0];
        x[2] = ordered_mul_ss(x[2], scalar(0xfe7e6u, local(0x48u)));
        x[2] = ordered_add_ss(x[2], scalar(0xfe7ecu, projectile(0x64u)));

        at(0xfe7f1u);
        x[1] = x[0];
        x[1] = ordered_mul_ss(x[1], scalar(0xfe7f4u, local(0x4cu)));
        x[1] = ordered_add_ss(x[1], scalar(0xfe7fau, projectile(0x68u)));

        at(0xfe7ffu);
        x[0] = ordered_mul_ss(x[0], x[4]);
        x[0] = ordered_add_ss(x[0], scalar(0xfe803u, projectile(0x6cu)));

        publish(0xfe808u, 0x54u, x[2]);
        publish(0xfe80eu, 0x58u, x[1]);
        publish(0xfe814u, 0x5cu, x[0]);
        at(0xfe81au);
        if (state.flags.zf)
            return special_contact;
        const auto phase = read(0xfe820u, projectile(0x130u), 2);
        state.flags.minus(phase, 2u, 2);
        at(0xfe828u);
        return state.flags.zf ? skip_query : begin_query;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_ENDPOINT");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    Endpoint endpoint(state);
    if (!endpoint.quiet())
        return 0;
    try {
        return endpoint.execute();
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_contact_endpoint
