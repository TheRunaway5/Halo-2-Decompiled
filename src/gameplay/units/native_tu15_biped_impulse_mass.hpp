#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"

namespace halo2::native_tu15_biped_impulse_mass {

template<class State>
struct AttachedImpulse {
    State &state;
    using Frame = native_frame_callbacks::Boundary<State>;

    void scale() {
        Frame frame{{state, nullptr, 0x1cd8ae, 0x1cd95b, 0}};
        if (frame.admitted()) {
            scale_attached_vectors(frame);
            return;
        }

        using namespace physics_step_detail;
        enum Register { eax, ecx, edx, esp = 4 };
        constexpr std::uint32_t impulse_scale_offset = 0x14u;
        auto &gp = state.gp;
        auto &xmm = state.xmm;

        state.instruction_literal(0x1cd8aeu);
        gp[ecx] = r(state.memory, 0x4f0414u);
        state.instruction_literal(0x1cd8b4u);
        gp[eax] = state.flags.logic(gp[eax] & 0xffffu, 4);
        state.instruction_literal(0x1cd8b9u);
        gp[eax] = state.flags.shift(gp[eax], 4, 4);
        state.instruction_literal(0x1cd8bcu);
        gp[eax] = r(state.memory, gp[ecx] + gp[eax] + 8u);
        state.instruction_literal(0x1cd8c0u);
        xmm[0] = _mm_set_ss(f(r(state.memory, gp[eax] + impulse_scale_offset)));
        state.instruction_literal(0x1cd8c5u);
        state.flags.scalar_compare(xmm[0], _mm_set_ss(f(r(state.memory, 0x46a180u))), false);
        state.instruction_literal(0x1cd8ccu);
        if (state.flags.cf || state.flags.zf) return;

        state.instruction_literal(0x1cd8d2u);
        gp[edx] = r(state.memory, gp[edx]);
        state.instruction_literal(0x1cd8d4u);
        gp[edx] = state.flags.logic(gp[edx] & 0xffffu, 4);
        state.instruction_literal(0x1cd8dau);
        gp[edx] = state.flags.shift(gp[edx], 4, 4);
        state.instruction_literal(0x1cd8ddu);
        gp[ecx] = r(state.memory, gp[ecx] + gp[edx] + 8u);
        state.instruction_literal(0x1cd8e1u);
        xmm[0] = _mm_set_ss(f(r(state.memory, gp[ecx] + impulse_scale_offset)));
        state.instruction_literal(0x1cd8e6u);
        xmm[0] = _mm_div_ss(xmm[0], _mm_set_ss(f(r(state.memory, gp[eax] + impulse_scale_offset))));

        state.instruction_literal(0x1cd8ebu);
        gp[eax] = r(state.memory, gp[esp] + 0x144u);
        state.instruction_literal(0x1cd8f2u);
        state.flags.logic(gp[eax], 4);
        state.instruction_literal(0x1cd8f4u);
        if (!state.flags.zf) scale_vector(gp[esp] + 0x18u, 0x1cd8f6u);

        state.instruction_literal(0x1cd926u);
        gp[eax] = r(state.memory, gp[esp] + 0x148u);
        state.instruction_literal(0x1cd92du);
        state.flags.logic(gp[eax], 4);
        state.instruction_literal(0x1cd92fu);
        if (!state.flags.zf) scale_vector(gp[esp] + 0x24u, 0x1cd931u);
    }

private:
    void scale_attached_vectors(Frame &frame) {
        using namespace native_frame_callbacks;
        auto &receiver = state.gp[0];
        auto &table = state.gp[1];
        auto &source = state.gp[2];
        auto &x = state.xmm;
        constexpr Word mass = 0x14;
        table = frame.read(0x1cd8ae, definitions);
        receiver = frame.tag(receiver);
        receiver = frame.read(0x1cd8bc, table + receiver + 8);
        x[0] = sse::scalar(frame.read(0x1cd8c0, receiver + mass));
        state.flags.scalar_compare(x[0], sse::scalar(frame.read(0x1cd8c5, 0x46a180)), false);
        if (state.flags.cf || state.flags.zf) {
            frame.at(0x1cd8cc);
            return;
        }

        source = frame.tag(frame.read(0x1cd8d2, source));
        table = frame.read(0x1cd8dd, table + source + 8);
        x[0] = sse::scalar(frame.read(0x1cd8e1, table + mass));
        // The original reads the receiver again after resolving the source.
        x[0] = _mm_div_ss(x[0], sse::scalar(frame.read(0x1cd8e6, receiver + mass)));
        struct Vector { Word argument, offset, test_pc, first_load; };
        constexpr Vector vectors[]{
            {0x144, 0x18, 0x1cd8eb, 0x1cd8f6},
            {0x148, 0x24, 0x1cd926, 0x1cd931},
        };
        for (const auto &vector : vectors) {
            receiver = frame.slot(vector.test_pc, vector.argument);
            if (!frame.test(receiver)) {
                frame.at(vector.first_load - 2);
                continue;
            }
            for (Word i = 0; i != 3; ++i) {
                const auto pc = vector.first_load + i * 16;
                const auto offset = vector.offset + i * 4;
                x[1] = sse::scalar(frame.slot(pc, offset));
                x[1] = native_tu15_leaves::ordered_mul_ss(x[1], x[0]);
                frame.save(pc + 10, offset, sse::bits(x[1]));
            }
        }
    }

    void scale_vector(std::uint32_t address, std::uint32_t load_pc) {
        using namespace physics_step_detail;
        auto &xmm = state.xmm;
        for (unsigned lane = 0; lane != 3; ++lane, address += 4, load_pc += 0x10) {
            state.instruction_literal(load_pc);
            xmm[1] = _mm_set_ss(f(r(state.memory, address)));
            state.instruction_literal(load_pc + 6u);
            xmm[1] = native_tu15_leaves::ordered_mul_ss(xmm[1], xmm[0]);
            const auto store_pc = load_pc + 10u;
            state.instruction_literal(store_pc);
            w(state.memory, state.observe, store_pc, address, 4, u(_mm_cvtss_f32(xmm[1])));
        }
    }
};

} // namespace halo2::native_tu15_biped_impulse_mass
