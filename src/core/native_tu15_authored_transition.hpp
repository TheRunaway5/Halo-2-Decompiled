#pragma once
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"

namespace halo2::native_authored_transition {
using Word = std::uint32_t;
enum class Next { original, after_base, after_blend, clamp };

// Kind 2 selects one or two authored transitions. Each child reads AX
// and XMM0. It can rewrite the endpoints and even the blend flag, so no
// header or endpoint view may survive the call.
template<class State>
struct Transition {
    State &s;
    Word *cursor{};

    bool active() {
        const auto *policy = s.live_instruction_cursor();
        return !s.active_mmx && (!s.services.instruction ||
            (policy && State::has_literal_service_sites(*policy))) &&
            native_object_tick_detail::admitted(s, 0x13dee5, 0x13e0cf, cursor, false);
    }
    Word read(Word pc, Word address, unsigned width = 4) const {
        if (cursor) *cursor = pc;
        return physics_step_detail::r(s.memory, address, width);
    }
    __m128 scalar(Word pc, Word address) const {
        return _mm_set_ss(std::bit_cast<float>(read(pc, address)));
    }
    void save(Word pc, __m128 value) const {
        if (cursor) *cursor = pc;
        physics_step_detail::w(s.memory, s.observe, pc, s.gp[4] + 12, 4,
                               std::bit_cast<Word>(_mm_cvtss_f32(value)));
    }

    template<bool Second, class Sample>
    bool sample(Sample &evaluate) {
        using native_tu15_leaves::ordered_mul_ss;
        using native_world_leaves_detail::ordered_add_ss;
        auto &g = s.gp;
        auto &x = s.xmm;
        s.set(0, read(Second ? 0x13df16 : 0x13dee5, g[3] + (Second ? 3 : 2), 1), 2);
        x[0] = scalar(Second ? 0x13df1b : 0x13deea, g[4] + 32);
        if constexpr (Second) g[6] = s.flags.plus(g[6], 8, 4);
        constexpr Word pc = Second ? 0x13df24 : 0x13def0;
        if (cursor) *cursor = pc;
        s.push(pc, pc + 5);
        evaluate(s);
        if (!active()) return false;

        // Read both endpoints through one contiguous view if available.
        // Individual reads retain their precise site and exception state.
        constexpr Word high = Second ? 0x13df29 : 0x13def5;
        constexpr Word low = Second ? 0x13df2e : 0x13defa;
        constexpr Word repeat = Second ? 0x13df36 : 0x13df06;
        if (const auto view = g[6] <= ~0u - 7u ? s.memory.try_read_view(g[6], 8) : std::nullopt;
            view && view->size() == 8) {
            struct Range { float minimum, maximum; } range;
            static_assert(sizeof(Range) == 8);
            std::memcpy(&range, view->data(), sizeof range);
            x[1] = _mm_sub_ss(_mm_set_ss(range.maximum), _mm_set_ss(range.minimum));
            if constexpr (Second) {
                x[1] = ordered_add_ss(ordered_mul_ss(x[1], x[0]), _mm_set_ss(range.minimum));
                if (cursor) *cursor = repeat;
                return true;
            }
        } else {
            x[1] = scalar(high, g[6] + 4);
            x[1] = _mm_sub_ss(x[1], scalar(low, g[6]));
        }
        // The flag read can invoke a device. Reload the base endpoint
        // afterwards in case the backing or its value changed.
        if constexpr (!Second) s.flags.logic(read(0x13defe, g[3] + 1, 1) & 1, 1);
        x[1] = ordered_mul_ss(x[1], x[0]);
        x[1] = ordered_add_ss(x[1], scalar(repeat, g[6]));
        return true;
    }

    template<class Sample>
    Next run(Sample evaluate) {
        using native_tu15_leaves::ordered_mul_ss;
        using native_world_leaves_detail::ordered_add_ss;
        if (!active()) return Next::original;
        auto &x = s.xmm;
        if (!sample<false>(evaluate)) return Next::after_base;
        save(0x13df0a, x[1]);
        if (!s.flags.zf) {
            if (!sample<true>(evaluate)) return Next::after_blend;
            x[0] = scalar(0x13e0a9, s.gp[4] + 36);
            x[2] = scalar(0x13e0af, 0x46a0d0);
            x[2] = _mm_sub_ss(x[2], x[0]);
            x[2] = ordered_mul_ss(x[2], scalar(0x13e0bb, s.gp[4] + 12));
            x[1] = ordered_mul_ss(x[1], x[0]);
            x[1] = ordered_add_ss(x[1], x[2]);
            save(0x13e0c9, x[1]);
        }
        x[5] = _mm_setzero_ps();
        if (cursor) *cursor = 0x13e0cf;
        return Next::clamp;
    }
};

template<class State, class Sample>
Next evaluate(State &s, Sample sample) {
    static const bool reference = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_AUTHORED_TRANSITION");
        return p && *p;
    }();
    if (reference) return Next::original;
    return Transition<State>{s}.run(sample);
}
} // namespace halo2::native_authored_transition
