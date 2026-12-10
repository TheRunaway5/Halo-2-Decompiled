#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_vector_source {
using physics_world_runtime_detail::WorldState;

constexpr std::uint32_t continuation = 0xdebddu;
struct Resume { std::uint32_t pc; };

class VectorSource {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::xmm) &x = state.xmm;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    void at(std::uint32_t pc) {
        if (provider_returned && !quiet())
            throw Resume{pc};
        provider_returned = false;
        if (position)
            *position = pc;
    }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        const auto value = physics_step_detail::r(state.memory, address, width);
        provider_returned = true;
        return value;
    }

    __m128 scalar(std::uint32_t pc, unsigned offset) {
        return _mm_set_ss(physics_step_detail::f(read(pc, gp[0] + offset)));
    }

    void publish(std::uint32_t pc, unsigned offset, std::uint32_t value) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, gp[4] + offset, 4, value);
        provider_returned = true;
    }

public:
    explicit VectorSource(WorldState &s) : state(s) {}

    bool quiet() const {
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t execute() {
        gp[0] = read(0xdeb90u, gp[7] + 0x70u);
        gp[0] = read(0xdeb93u, gp[0] + 0x40u);
        state.set(1, read(0xdeb96u, gp[0] + 0x40u, 1), 1, 0);
        at(0xdeb99u);
        state.flags.logic(state.reg(1, 1, 0), 1);
        at(0xdeb9bu);
        if (state.flags.zf) {
            gp[0] = read(0xdeb9du, gp[0] + 0x3cu);
            x[0] = scalar(0xdeba0u, 0x48u);
            x[1] = scalar(0xdeba5u, 0x44u);
            x[2] = scalar(0xdebaau, 0x40u);
            publish(0xdebafu, 0x3cu, physics_step_detail::u(_mm_cvtss_f32(x[2])));
            publish(0xdebb5u, 0x40u, physics_step_detail::u(_mm_cvtss_f32(x[1])));
            publish(0xdebbbu, 0x44u, physics_step_detail::u(_mm_cvtss_f32(x[0])));
            at(0xdebc1u);
        } else {
            gp[1] = read(0xdebc3u, 0x474d04u);
            gp[2] = read(0xdebc9u, gp[1]);
            gp[0] = read(0xdebcbu, gp[1] + 4u);
            gp[1] = read(0xdebceu, gp[1] + 8u);
            publish(0xdebd1u, 0x3cu, gp[2]);
            publish(0xdebd5u, 0x40u, gp[0]);
            publish(0xdebd9u, 0x44u, gp[1]);
        }
        return continuation;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_VECTOR_SOURCE");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    VectorSource source(state);
    if (!source.quiet())
        return 0;
    try {
        return source.execute();
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_deae0_vector_source
