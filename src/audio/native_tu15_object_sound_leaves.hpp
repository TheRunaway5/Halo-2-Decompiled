#pragma once

#include "audio/native_tu15_object_sound_transfer.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "rendering/native_observed_object_root_location.hpp"
#include "rendering/effects/native_tu15_packed_color.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_object_sound_transfer::leaves {
using Flags = physics_contact_runtime_detail::Flags;

inline bool reference() {
    static const bool disabled = std::getenv("HALO2_REFERENCE_FRAME_OBJECT_LEAVES") != nullptr;
    return disabled;
}

inline bool reference_direction() {
    return reference() || !native_packed_color_detail::backend ||
           native_packed_color_detail::reference_mode() || native_packed_color_detail::verify_mode();
}

inline bool reference_location() {
    static const bool disabled = std::getenv("HALO2_REFERENCE_OBJECT_ROOT") ||
                                 std::getenv("HALO2_VERIFY_OBJECT_ROOT");
    return reference() || disabled;
}

struct Counts {
    unsigned long long calls{}, direction{}, location{}, stores{}, inputs{}, spills{}, declined{}, faults{};
    ~Counts() {
        std::fprintf(stderr, "Native frame object leaves: calls=%llu direction=%llu location=%llu stores=%llu "
                     "inputs=%llu spills=%llu declined=%llu faults=%llu\n",
                     calls, direction, location, stores, inputs, spills, declined, faults);
    }
};

inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// BC330 never touches the FP register file. Its instruction cursor and
// register writes stay live even when traversing a missing parent row.
struct Root {
    Memory &memory;
    Abi &abi;
    Word &cursor;
    std::array<Word, 8> &gp = abi.gp;
    const Observer observe{};
    Flags flags{};
    void instruction_literal(Word pc) { cursor = pc; }
    Word pop() {
        const auto result = physics_step_detail::r(memory, gp[4]);
        gp[4] += 4u;
        return result;
    }
    ~Root() { abi.eflags = (abi.eflags & ~0x8d5u) | flags.bits(); }
};

inline void locate(Memory &memory, Abi &abi, Word &cursor, Location input) {
    Root frame{memory, abi, cursor};
    native_observed_object_root_location::run<true>(frame, input.object, input.destination);
}

// 18BBC0 has no child calls. Reuse the exact packed-colour role methods,
// including MXCSR-sensitive comparisons, x87 rounding and branch coverage.
// Only XMM0-XMM4 and one (initially empty) logical x87 lane can change.
struct DirectionState {
    Memory &memory;
    std::array<Word, 8> &gp;
    const Observer observe{};
    Flags flags{};
    physics_contact_runtime_detail::ExtendedStack fp{};
    __m128 xmm[5]{};
};
using Pack = native_packed_color_detail::Pack<DirectionState>;
struct Scratch {
    using Access = native_packed_color::packed_color::Access;
    Pack &frame;
    Counts *counts;
    native_object_tick_detail::boundary::Memory<Pack> ordinary{frame};
    std::array<Word, 4> words{};

    Word load32(Access role, Word address) {
        if (role != Access::spill_x87 && role != Access::rounded_read)
            return ordinary.load32(role, address);
        frame.at(frame.instruction(role, address));
        const Word value = words[(address - frame.gp[4]) / 4u];
        frame.loaded(role, address, value);
        if (counts) ++counts->spills;
        return value;
    }
    void store32(Access role, Word address, Word value) {
        ordinary.store32(role, address, value);
        words[(address - frame.gp[4]) / 4u] = value;
    }
};

inline Word pack(Memory &memory, Abi &abi, Word &cursor, Direction input, Counts *counts) {
    physics_step_detail::FpScope scope(*abi.floating_point);
    // No instruction in 18BBC0 branches on x87 exception flags. Keep
    // incoming sticky bits in the ABI and merge them at both exits. Only
    // host exceptions absent from the ABI require replacing the flags.
    const auto sticky = abi.x87_status & 0x3fu;
    if (physics_contact_runtime_detail::source_x87_exception_flags() & ~sticky)
        physics_contact_runtime_detail::source_load_x87_exception_flags(abi.x87_status);
    DirectionState state{memory, abi.gp};
    state.fp.status = abi.x87_status;
    state.fp.top = (abi.x87_status >> 11u) & 7u;
    std::memcpy(&state.fp.lanes[0], &abi.x87[0], sizeof(long double));
    std::memcpy(state.xmm, abi.xmm.data(), sizeof(state.xmm));
    const auto publish_fp = [&] {
        std::memcpy(abi.xmm.data(), state.xmm, sizeof(state.xmm));
        std::memcpy(&abi.x87[0], &state.fp.lanes[0], sizeof(long double));
        abi.x87_depth = state.fp.count;
        abi.x87_status = state.fp.word() | sticky;
        abi.floating_point->mxcsr = _mm_getcsr();
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("fnstcw %0" : "=m"(abi.floating_point->x87_control_word));
#endif
    };
    Pack frame(state, &cursor, nullptr);
    frame.gp[4] = abi.gp[4];
    Scratch local{frame, counts};
    Word result;
    try {
        result = native_packed_color::packed_color::pack(local, frame, input.source);
        frame.gp[4] = frame.flags.plus(frame.gp[4], 16u, 4u);
        frame.ret(0x18bc84u, 0u);
    } catch (...) {
        // Pack publishes its GP registers and flags only after the RET.
        // Its FP changes and any real spill stores are already observable.
        publish_fp();
        throw;
    }
    publish_fp();
    abi.gp[0] = result;
    abi.gp[1] = frame.gp[1];
    abi.gp[4] = frame.gp[4];
    abi.eflags = (abi.eflags & ~0x8d5u) | frame.flags.bits();
    native_packed_color_detail::coverage().fetch_or(frame.hit, std::memory_order_relaxed);
    return result;
}
} // namespace halo2::native_object_sound_transfer::leaves
