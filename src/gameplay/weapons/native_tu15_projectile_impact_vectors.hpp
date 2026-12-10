#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_impact_vectors {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;
using physics_step_detail::f;
using physics_step_detail::r;
using physics_step_detail::w;

constexpr std::uint32_t packet_entry = 0xfe3cau;
constexpr std::uint32_t form_entry = 0xfe417u;
constexpr std::uint32_t exit = 0xfe4b9u;

struct Resume { std::uint32_t pc; };

class Frame {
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

    std::uint32_t read(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        const auto word = r(state.memory,address);
        provider_returned = true;
        return word;
    }

    __m128 scalar(std::uint32_t pc, unsigned offset) {
        return _mm_set_ss(f(read(pc,gp[esp]+offset)));
    }

    void write(std::uint32_t pc, unsigned offset, std::uint32_t value) {
        at(pc);
        w(state.memory,state.observe,pc,gp[esp]+offset,4,value);
        provider_returned = true;
    }

    void publish(std::uint32_t pc, unsigned offset, __m128 value) {
        write(pc,offset,std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(value))));
    }

    template<class Invoke>
    std::uint32_t normalize(std::uint32_t pc, std::uint32_t continuation, Invoke &invoke) {
        at(pc);
        native_two_bone_solve::push_word(state,pc,continuation);
        invoke();
        return continuation;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    }

    template<class Invoke>
    std::uint32_t copy_packet(Invoke &invoke) {
        gp[eax] = read(packet_entry,gp[esp]+0x90u);
        gp[ecx] = read(0xfe3d1u,gp[esp]+0x94u);
        gp[edx] = read(0xfe3d8u,gp[esp]+0x98u);
        write(0xfe3dfu,0x84u,gp[eax]);
        at(0xfe3e6u); gp[eax] = gp[ebp]+0x7cu;
        write(0xfe3e9u,0x88u,gp[ecx]);
        gp[ecx] = read(0xfe3f0u,gp[eax]);
        write(0xfe3f2u,0x8cu,gp[edx]);
        gp[edx] = read(0xfe3f9u,gp[eax]+4u);
        gp[eax] = read(0xfe3fcu,gp[eax]+8u);
        write(0xfe3ffu,0x6cu,gp[eax]);
        at(0xfe403u); gp[eax] = gp[esp]+0x84u;
        write(0xfe40au,0x64u,gp[ecx]);
        write(0xfe40eu,0x68u,gp[edx]);
        return normalize(0xfe412u,form_entry,invoke);
    }

    template<class Invoke>
    std::uint32_t form_vector(Invoke &invoke) {
        x[2] = scalar(form_entry,0x8cu);
        x[5] = scalar(0xfe420u,0x6cu);
        x[1] = scalar(0xfe426u,0x88u);
        x[4] = scalar(0xfe42fu,0x68u);
        x[7] = scalar(0xfe435u,0x64u);
        x[6] = scalar(0xfe43bu,0x84u);
        at(0xfe444u); x[3] = x[5];
        at(0xfe447u); x[3] = ordered_mul_ss(x[3],x[1]);
        at(0xfe44bu); x[0] = x[2];
        at(0xfe44eu); x[0] = ordered_mul_ss(x[0],x[4]);
        at(0xfe452u); x[3] = ordered_difference_ss(x[3],x[0]);
        at(0xfe456u); x[5] = ordered_mul_ss(x[5],x[6]);
        at(0xfe45au); x[0] = x[2];
        at(0xfe45du); x[0] = ordered_mul_ss(x[0],x[7]);
        at(0xfe461u); x[0] = ordered_difference_ss(x[0],x[5]);
        at(0xfe465u); x[5] = x[1];
        at(0xfe468u); x[5] = ordered_mul_ss(x[5],x[7]);
        at(0xfe46cu); x[4] = ordered_mul_ss(x[4],x[6]);
        at(0xfe470u); x[4] = ordered_difference_ss(x[4],x[5]);
        at(0xfe474u); x[7] = x[4];
        at(0xfe477u); x[5] = x[0];
        at(0xfe47au); x[7] = ordered_mul_ss(x[7],x[1]);
        at(0xfe47eu); x[5] = ordered_mul_ss(x[5],x[2]);
        at(0xfe482u); x[4] = ordered_mul_ss(x[4],x[6]);
        at(0xfe486u); x[2] = ordered_mul_ss(x[2],x[3]);
        at(0xfe48au); x[1] = ordered_mul_ss(x[1],x[3]);
        at(0xfe48eu); x[0] = ordered_mul_ss(x[0],x[6]);
        at(0xfe492u); x[5] = ordered_difference_ss(x[5],x[7]);
        at(0xfe496u); x[4] = ordered_difference_ss(x[4],x[2]);
        at(0xfe49au); x[1] = ordered_difference_ss(x[1],x[0]);
        at(0xfe49eu); gp[eax] = gp[esp]+0x64u;
        publish(0xfe4a2u,0x64u,x[5]);
        publish(0xfe4a8u,0x68u,x[4]);
        publish(0xfe4aeu,0x6cu,x[1]);
        return normalize(0xfe4b4u,exit,invoke);
    }
};

template<class Invoke>
std::uint32_t run(WorldState &state, std::uint32_t entry, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_IMPACT_VECTORS");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return entry == packet_entry ? frame.copy_packet(invoke) : frame.form_vector(invoke);
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_impact_vectors
