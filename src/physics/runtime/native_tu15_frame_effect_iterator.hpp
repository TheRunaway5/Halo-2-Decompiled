#pragma once

#include "physics/runtime/native_tu15_frame_effect_systems.hpp"
#include "physics/runtime/native_tu15_frame_effect_transfer.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include <array>

namespace halo2::native_frame_effect_transfer {
// 17DCE0 is an integer-only selector. The owner's XMM, x87 and MMX files
// stay in place. A failed read still publishes its live GPRs and flags.
struct Iterator {
    using Registers = std::array<Word, 8>;
    using Input = native_frame_effect_systems::Inputs;
    using Run = Word (*)(Memory &, Registers &, Word &, const Services &, const Observer &, const Input &);
    static Word run(Memory &, Registers &, Word &, const Services &, const Observer &, const Input &);
    inline static thread_local const Iterator *current{};
    const void *context;
    bool (*invoke)(const void *, Memory &, Registers &, Word &, const Services &, const Observer &, Word,
                   const native_frame_tick::Owner *);

    template<class State, class Flags>
    static bool select(State &s, Registers &gp, Flags &flags, Word site) {
        const auto *provider = current;
        if (!provider || s.active_mmx || s.fp.count || !s.literal_service_sites ||
            s.live_instruction_cursor() != &s.services.instruction_cursor) return false;
        if constexpr (requires { s.partial_valid; }) if (s.partial_valid) return false;
        auto bits = s.other_flags | flags.bits();
        try {
            if (!provider->invoke(provider->context, s.memory, gp, bits, s.services, s.observe, site, nullptr))
                return false;
        } catch (...) {
            flags.load(bits);
            throw;
        }
        flags.load(bits);
        return true;
    }
    static bool sound(Memory &m, Abi &a, const Services &s, const Observer &o,
                      const native_frame_tick::Owner *creation = nullptr) {
        const auto *provider = current;
        return provider && !a.active_mmx && !a.x87_depth &&
            provider->invoke(provider->context, m, a.gp, a.eflags, s, o, 0x17a20fu, creation);
    }
};
} // namespace halo2::native_frame_effect_transfer
