#pragma once

#include "physics/runtime/native_tu15_codec_format_four_math.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"
#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_convex_extents {

// 303E30 / 307E30. The centered shape supplies its authored center and
// extents to the shared bounds kernel, after rounding the combined margin.
template<class State, class Extents>
void calculate_centered(State &state, Extents extents) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    using namespace physics_step_detail;
    auto &output = state.gp[0], &shape = state.gp[1], &center = state.gp[2];
    auto &stack = state.gp[4];
    const bool title = state.image == SourcePhysicsContactImage::TitleUpdate15;
    const auto entry = title && state.selected_observation_pcs ? 0x307e30u : 0x303e30u;
    const auto at = [&](unsigned offset) {
        if (state.services.instruction) state.services.instruction(entry + offset);
    };
    const auto word = [&](unsigned offset, std::uint32_t address) {
        at(offset);
        return r(state.memory, address, 4);
    };
    const auto push = [&](unsigned offset, std::uint32_t value) {
        at(offset);
        native_crt_stack::push(state, entry + offset, value);
    };

    output = word(0x00u, stack + 12u);
    state.require_x87();
    {
        native_raw_x87_detail::Scope fp{state};
        std::uint32_t margin{};
        fp.io([&] { margin = word(0x04u, stack + 8u); });
        fp.require_capacity(1u);
        asm volatile("flds %0"::"m"(margin):"st");
        fp.io([&] { margin = word(0x08u, shape + 12u); });
        asm volatile("fadds %0"::"m"(margin):"st");
        fp.io([&] {
            push(0x0bu, output);
            output = word(0x0cu, stack + 8u);
            push(0x10u, shape);
            at(0x11u); center = shape + 32u;
            at(0x14u);
        });
        const auto radius = fp.stage_single(true);
        const auto site = entry + 0x14u;
        if (state.observe) {
            SourcePhysicsContactRecordStore record{site, stack, std::vector<std::byte>(4), {}};
            const auto bytes = std::as_bytes(std::span(&radius.bits, 1));
            record.written.assign(bytes.begin(), bytes.end());
            fp.io([&] {
                state.memory.read(record.address, record.before);
                state.memory.write(record.address, record.written);
            });
            fp.commit(radius);
            fp.io([&] { state.observe(record); });
        } else {
            fp.io([&] { w(state.memory, state.observe, site, stack, 4, radius.bits); });
            fp.commit(radius);
        }
    }

    push(0x17u, center);
    at(0x18u); shape = state.flags.plus(shape, 16u, 4);
    push(0x1bu, shape);
    push(0x1cu, output);
    push(0x1du, title ? 0x307e52u : 0x303e52u);
    extents(state);
    at(0x22u); stack = state.flags.plus(stack, 20u, 4);
    at(0x25u); state.pop(); stack += 12u;
#else
    (void)state; (void)extents;
    throw std::runtime_error("Native centered convex bound arithmetic backend unavailable");
#endif
}

// 1D1C00 / 1D64C0. A transformed convex center is added to the signed
// extents only after both extents have been published. Keep the intervening
// reloads because the center, matrix and output may alias.
template<bool Literal, bool RelocateObservations, class State>
void calculate(State &state) {
    using native_codec_format_four_math_detail::add_packed;
    using native_codec_format_four_math_detail::multiply_packed;
    using namespace physics_step_detail;
    auto &x = state.xmm;
    auto &matrix = state.gp[0], &output = state.gp[1], &center = state.gp[2];
    auto &stack = state.gp[4], &frame = state.gp[5];
    const bool title = state.image == SourcePhysicsContactImage::TitleUpdate15;
    auto pc = [&](unsigned offset) {
        if constexpr (RelocateObservations)
            if (state.selected_observation_pcs && title) return 0x1d64c0u + offset;
        return 0x1d1c00u + offset;
    };
    auto at = [&](unsigned offset) {
        if constexpr (Literal && !RelocateObservations) state.instruction_literal(pc(offset));
        else if (state.services.instruction) state.services.instruction(pc(offset));
    };
    auto word = [&](unsigned offset, std::uint32_t address) {
        at(offset);
        return r(state.memory, address, 4);
    };
    auto vector = [&](unsigned offset, std::uint32_t address) {
        at(offset);
        return v(state.memory, address);
    };
    auto publish = [&](unsigned offset, std::uint32_t address, __m128 value) {
        at(offset);
        vw(state.memory, state.observe, pc(offset), address, value);
    };
    auto splat = []<int Lane>(__m128 value) {
        return _mm_shuffle_ps(value, value, _MM_SHUFFLE(Lane, Lane, Lane, Lane));
    };

    at(0x00u); state.push(pc(0x00u), frame);
    at(0x01u); frame = stack;
    at(0x03u); stack = state.flags.logic(stack & ~15u, 4);
    matrix = word(0x06u, frame + 8u);
    center = word(0x09u, frame + 12u);
    x[0] = vector(0x0cu, center);
    x[3] = vector(0x0fu, title ? 0x461950u : 0x45cac0u);
    x[2] = vector(0x16u, matrix + 32u);
    x[1] = _mm_set_ss(f(word(0x1au, frame + 20u)));
    output = word(0x1fu, frame + 24u);
    center = word(0x22u, frame + 16u);

    at(0x25u); x[4] = x[0];
    at(0x28u); x[4] = splat.template operator()<2>(x[4]);
    at(0x2cu); x[1] = splat.template operator()<0>(x[1]);
    at(0x30u); x[4] = multiply_packed(x[4], x[2]);
    at(0x33u); x[5] = x[0];
    at(0x36u); x[5] = splat.template operator()<0>(x[5]);
    at(0x3au); x[2] = x[4];
    at(0x3du); x[4] = x[0];
    at(0x40u); x[4] = splat.template operator()<1>(x[4]);
    at(0x44u); x[2] = _mm_and_ps(x[2], x[3]);
    at(0x47u); x[2] = add_packed(x[2], x[1]);
    x[1] = vector(0x4au, matrix + 16u);
    at(0x4eu); x[4] = multiply_packed(x[4], x[1]);
    x[1] = vector(0x51u, matrix);
    at(0x54u); x[5] = multiply_packed(x[5], x[1]);
    at(0x57u); x[5] = _mm_and_ps(x[5], x[3]);
    at(0x5au); x[4] = _mm_and_ps(x[4], x[3]);
    at(0x5du); x[0] = x[5];
    at(0x60u); x[0] = add_packed(x[0], x[4]);
    at(0x63u); x[0] = add_packed(x[0], x[2]);
    publish(0x66u, output + 16u, x[0]);
    x[1] = vector(0x6au, title ? 0x461960u : 0x418ae0u);
    at(0x71u); x[0] = _mm_xor_ps(x[0], x[1]);
    publish(0x74u, output, x[0]);

    x[0] = vector(0x77u, center);
    x[1] = vector(0x7au, matrix + 48u);
    x[3] = vector(0x7eu, matrix + 32u);
    at(0x82u); x[2] = x[0];
    at(0x85u); x[2] = splat.template operator()<2>(x[2]);
    at(0x89u); x[3] = multiply_packed(x[3], x[2]);
    x[2] = vector(0x8cu, matrix + 16u);
    at(0x90u); x[3] = add_packed(x[3], x[1]);
    at(0x93u); x[1] = x[0];
    at(0x96u); x[1] = splat.template operator()<1>(x[1]);
    at(0x9au); x[2] = multiply_packed(x[2], x[1]);
    at(0x9du); x[1] = x[0];
    at(0xa0u); x[1] = splat.template operator()<0>(x[1]);
    x[0] = vector(0xa4u, matrix);
    at(0xa7u); x[0] = multiply_packed(x[0], x[1]);
    x[1] = vector(0xaau, output + 16u);
    at(0xaeu); x[0] = add_packed(x[0], x[2]);
    at(0xb1u); x[0] = add_packed(x[0], x[3]);
    at(0xb4u); x[1] = add_packed(x[1], x[0]);
    publish(0xb7u, output + 16u, x[1]);
    x[1] = vector(0xbbu, output);
    at(0xbeu); x[1] = add_packed(x[1], x[0]);
    publish(0xc1u, output, x[1]);
    at(0xc4u); stack = frame;
    at(0xc6u); frame = state.pop();
    at(0xc7u); state.pop();
}

} // namespace halo2::native_convex_extents
