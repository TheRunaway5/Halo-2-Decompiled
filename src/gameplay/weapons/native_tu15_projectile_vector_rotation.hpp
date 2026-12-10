#pragma once

#include "halo2/source_physics_store_observers_tu15.hpp"

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_vector_rotation {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::ordered_add_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_difference_ss;
using physics_step_detail::f;
using physics_step_detail::r;
using physics_step_detail::u;
using physics_step_detail::w;

constexpr std::uint32_t continuation = 0xfeef3u;
struct Resume { std::uint32_t pc; };

class Rotation {
    WorldState &state;
    decltype(WorldState::xmm) &lanes = state.xmm;
    const WorldState::InstructionCursor *cursor;
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    std::uint32_t local(std::uint32_t offset) const { return state.gp[4] + offset; }
    std::uint32_t rotation(std::uint32_t offset) const { return state.gp[5] + offset; }

    void at(std::uint32_t pc) {
        if (provider_returned && !quiet()) throw Resume{pc};
        provider_returned = false;
        if (position) *position = pc;
    }

    __m128 load(std::uint32_t address) {
        const auto value = r(state.memory, address, 4);
        provider_returned = true;
        return _mm_set_ss(f(value));
    }

    void publish(std::uint32_t pc, std::uint32_t address, __m128 value) {
        at(pc);
        w(state.memory, state.observe, pc, address, 4, u(_mm_cvtss_f32(value)));
        provider_returned = true;
    }

    // The first vector leaves two operands of the second in XMM5 and XMM2.
    // Dot and cross products preserve the original operand order and reloads.
    void rotate_first_vector() {
        at(0xfecd3u); lanes[1] = load(local(0x38u));
        at(0xfecd9u); lanes[2] = load(local(0x34u));
        at(0xfecdfu); lanes[5] = load(local(0x30u));
        at(0xfece5u); lanes[6] = load(rotation(0x184u));
        at(0xfecedu); lanes[4] = load(rotation(0x17cu));
        at(0xfecf5u); lanes[0] = lanes[1];
        at(0xfecf8u); lanes[0] = ordered_mul_ss(lanes[0], load(rotation(0x17cu)));
        at(0xfed00u); lanes[3] = lanes[2];
        at(0xfed03u); lanes[3] = ordered_mul_ss(lanes[3], load(rotation(0x178u)));
        at(0xfed0bu); lanes[0] = ordered_add_ss(lanes[0], lanes[3]);
        at(0xfed0fu); lanes[3] = load(rotation(0x174u));
        at(0xfed17u); lanes[3] = ordered_mul_ss(lanes[3], lanes[5]);
        at(0xfed1bu); lanes[0] = ordered_add_ss(lanes[0], lanes[3]);
        at(0xfed1fu); lanes[3] = load((0x46a0d0u));
        at(0xfed27u); lanes[3] = ordered_difference_ss(lanes[3], lanes[6]);
        at(0xfed2bu); lanes[0] = ordered_mul_ss(lanes[0], lanes[3]);
        at(0xfed2fu); lanes[4] = ordered_mul_ss(lanes[4], lanes[5]);
        at(0xfed33u); lanes[3] = lanes[1];
        at(0xfed36u); lanes[3] = ordered_mul_ss(lanes[3], load(rotation(0x174u)));
        at(0xfed3eu); lanes[3] = ordered_difference_ss(lanes[3], lanes[4]);
        at(0xfed42u); lanes[4] = load(rotation(0x178u));
        at(0xfed4au); lanes[4] = ordered_mul_ss(lanes[4], lanes[5]);
        at(0xfed4eu); lanes[6] = ordered_mul_ss(lanes[6], lanes[5]);
        at(0xfed52u); lanes[7] = lanes[2];
        at(0xfed55u); lanes[7] = ordered_mul_ss(lanes[7], load(rotation(0x174u)));
        at(0xfed5du); lanes[4] = ordered_difference_ss(lanes[4], lanes[7]);
        at(0xfed61u); lanes[7] = load(rotation(0x174u));
        at(0xfed69u); lanes[7] = ordered_mul_ss(lanes[7], lanes[0]);
        at(0xfed6du); lanes[7] = ordered_add_ss(lanes[7], lanes[6]);
        at(0xfed71u); lanes[6] = lanes[2];
        at(0xfed74u); lanes[6] = ordered_mul_ss(lanes[6], load(rotation(0x17cu)));
        at(0xfed7cu); lanes[5] = lanes[1];
        at(0xfed7fu); lanes[5] = ordered_mul_ss(lanes[5], load(rotation(0x178u)));
        at(0xfed87u); lanes[6] = ordered_difference_ss(lanes[6], lanes[5]);
        at(0xfed8bu); lanes[5] = load(rotation(0x180u));
        at(0xfed93u); lanes[3] = ordered_mul_ss(lanes[3], lanes[5]);
        at(0xfed97u); lanes[6] = ordered_mul_ss(lanes[6], lanes[5]);
        at(0xfed9bu); lanes[7] = ordered_difference_ss(lanes[7], lanes[6]);
        at(0xfed9fu); lanes[6] = load(rotation(0x184u));
        publish(0xfeda7u, local(0x30u), lanes[7]);
        at(0xfedadu); lanes[7] = lanes[0];
        at(0xfedb0u); lanes[7] = ordered_mul_ss(lanes[7], load(rotation(0x178u)));
        at(0xfedb8u); lanes[0] = ordered_mul_ss(lanes[0], load(rotation(0x17cu)));
        at(0xfedc0u); lanes[4] = ordered_mul_ss(lanes[4], lanes[5]);
        at(0xfedc4u); lanes[5] = load(local(0x24u));
        at(0xfedcau); lanes[2] = ordered_mul_ss(lanes[2], lanes[6]);
        at(0xfedceu); lanes[2] = ordered_add_ss(lanes[2], lanes[7]);
        at(0xfedd2u); lanes[2] = ordered_difference_ss(lanes[2], lanes[3]);
        at(0xfedd6u); lanes[1] = ordered_mul_ss(lanes[1], lanes[6]);
        at(0xfeddau); lanes[1] = ordered_add_ss(lanes[1], lanes[0]);
        at(0xfeddeu); lanes[1] = ordered_difference_ss(lanes[1], lanes[4]);
        publish(0xfede2u, local(0x34u), lanes[2]);
        at(0xfede8u); lanes[2] = load(local(0x28u));
        publish(0xfedeeu, local(0x38u), lanes[1]);
    }

    void rotate_second_vector() {
        at(0xfedf4u); lanes[1] = load(local(0x2cu));
        at(0xfedfau); lanes[0] = lanes[1];
        at(0xfedfdu); lanes[0] = ordered_mul_ss(lanes[0], load(rotation(0x17cu)));
        at(0xfee05u); lanes[3] = lanes[2];
        at(0xfee08u); lanes[3] = ordered_mul_ss(lanes[3], load(rotation(0x178u)));
        at(0xfee10u); lanes[0] = ordered_add_ss(lanes[0], lanes[3]);
        at(0xfee14u); lanes[3] = load(rotation(0x174u));
        at(0xfee1cu); lanes[3] = ordered_mul_ss(lanes[3], lanes[5]);
        at(0xfee20u); lanes[0] = ordered_add_ss(lanes[0], lanes[3]);
        at(0xfee24u); lanes[3] = load((0x46a0d0u));
        at(0xfee2cu); lanes[3] = ordered_difference_ss(lanes[3], lanes[6]);
        at(0xfee30u); lanes[0] = ordered_mul_ss(lanes[0], lanes[3]);
        at(0xfee34u); lanes[3] = lanes[1];
        at(0xfee37u); lanes[3] = ordered_mul_ss(lanes[3], load(rotation(0x174u)));
        at(0xfee3fu); lanes[4] = lanes[5];
        at(0xfee42u); lanes[4] = ordered_mul_ss(lanes[4], load(rotation(0x17cu)));
        at(0xfee4au); lanes[3] = ordered_difference_ss(lanes[3], lanes[4]);
        at(0xfee4eu); lanes[4] = lanes[5];
        at(0xfee51u); lanes[4] = ordered_mul_ss(lanes[4], load(rotation(0x178u)));
        at(0xfee59u); lanes[7] = lanes[2];
        at(0xfee5cu); lanes[7] = ordered_mul_ss(lanes[7], load(rotation(0x174u)));
        at(0xfee64u); lanes[4] = ordered_difference_ss(lanes[4], lanes[7]);
        at(0xfee68u); lanes[7] = load(rotation(0x174u));
        at(0xfee70u); lanes[6] = ordered_mul_ss(lanes[6], lanes[5]);
        at(0xfee74u); lanes[7] = ordered_mul_ss(lanes[7], lanes[0]);
        at(0xfee78u); lanes[7] = ordered_add_ss(lanes[7], lanes[6]);
        at(0xfee7cu); lanes[6] = lanes[2];
        at(0xfee7fu); lanes[6] = ordered_mul_ss(lanes[6], load(rotation(0x17cu)));
        at(0xfee87u); lanes[5] = lanes[1];
        at(0xfee8au); lanes[5] = ordered_mul_ss(lanes[5], load(rotation(0x178u)));
        at(0xfee92u); lanes[6] = ordered_difference_ss(lanes[6], lanes[5]);
        at(0xfee96u); lanes[5] = load(rotation(0x180u));
        at(0xfee9eu); lanes[6] = ordered_mul_ss(lanes[6], lanes[5]);
        at(0xfeea2u); lanes[7] = ordered_difference_ss(lanes[7], lanes[6]);
        at(0xfeea6u); lanes[6] = load(rotation(0x184u));
        publish(0xfeeaeu, local(0x24u), lanes[7]);
        at(0xfeeb4u); lanes[7] = lanes[0];
        at(0xfeeb7u); lanes[7] = ordered_mul_ss(lanes[7], load(rotation(0x178u)));
        at(0xfeebfu); lanes[0] = ordered_mul_ss(lanes[0], load(rotation(0x17cu)));
        at(0xfeec7u); lanes[2] = ordered_mul_ss(lanes[2], lanes[6]);
        at(0xfeecbu); lanes[1] = ordered_mul_ss(lanes[1], lanes[6]);
        at(0xfeecfu); lanes[2] = ordered_add_ss(lanes[2], lanes[7]);
        at(0xfeed3u); lanes[3] = ordered_mul_ss(lanes[3], lanes[5]);
        at(0xfeed7u); lanes[1] = ordered_add_ss(lanes[1], lanes[0]);
        at(0xfeedbu); lanes[4] = ordered_mul_ss(lanes[4], lanes[5]);
        at(0xfeedfu); lanes[2] = ordered_difference_ss(lanes[2], lanes[3]);
        at(0xfeee3u); lanes[1] = ordered_difference_ss(lanes[1], lanes[4]);
        publish(0xfeee7u, local(0x28u), lanes[2]);
        publish(0xfeeedu, local(0x2cu), lanes[1]);
    }

public:
    explicit Rotation(WorldState &initial) : state(initial), cursor(initial.live_instruction_cursor()) {}

    bool quiet() const {
        if ((_mm_getcsr() & 0x1f80u) != 0x1f80u) return false;
        if (!state.services.instruction) return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) &&
            (cursor->observation_only_stores || source_physics_store_observer_is_read_only_tu15(state.observe)) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t execute() {
        rotate_first_vector();
        rotate_second_vector();
        return continuation;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_VECTOR_ROTATION");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx) return 0;
    Rotation rotation{state};
    if (!rotation.quiet()) return 0;
    try { return rotation.execute(); }
    catch (const Resume &resume) { return resume.pc; }
}
} // namespace halo2::native_projectile_vector_rotation
