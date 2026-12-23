#pragma once

#include "halo2/physics_contact_runtime.hpp"
#include <bit>
#include <cstdint>
#include <cstdlib>

namespace halo2::native_indexed_gate_transfer {
using Word = std::uint32_t;
using Services = SourcePhysicsContactRuntimeServices;

// The datum is the only input to the predicate. Everything else is live
// residue at an original CALL, including CL when the datum is absent.
struct Query {
    Word datum, descriptor, saved_index, saved_row, stack, site;
};
struct Result {
    bool admitted{}, matched{};
    Word descriptor{}, row_count{};
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    Result (*run)(const void *, const SourcePhysicsContactMemory &, const Services &, Word *, Query) noexcept;
};
inline bool reference() {
    static const bool enabled = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_INDEXED_GATE_TRANSFER");
        return value && *value;
    }();
    return enabled;
}

// Every caller consumes AL with TEST AL,AL immediately after the return.
// Preserve the last child snapshot separately where a later caller fault
// exports that snapshot through the surrounding translation unit.
template<Word Site, class Frame>
Result attempt(Frame &frame, Word datum) {
    static_assert(Site == 0x177152u || Site == 0x17756eu || Site == 0x17b4bdu ||
                  Site == 0x17ba8eu || Site == 0x17c5ffu);
    const auto *provider = Provider::current;
    if (!provider || !frame.cursor || frame.trace || reference()) return {};
    if constexpr (requires { frame.watched; }) if (frame.watched) return {};
    const auto &state = frame.s;
    if (state.observe || state.active_mmx || state.fp.count > 8 ||
        state.image != SourcePhysicsContactImage::TitleUpdate15) return {};
    const auto *live = state.live_instruction_cursor();
    if (!live || frame.cursor != live->position || !state.has_literal_service_sites(*live) ||
        (live->first_trace && *live->first_trace) || (live->second_trace && *live->second_trace)) return {};

    auto &g = frame.gp;
    const auto result = provider->run(provider->context, state.memory, state.services, frame.cursor,
        {datum, g[1], g[6], g[7], g[4], Site});
    if (result.admitted) {
        frame.previous = Site;
        g[0] = (g[0] & 0xffffff00u) | Word(result.matched);
        g[1] = result.descriptor;
        g[2] = datum;
        if constexpr (Site == 0x177152u || Site == 0x17ba8eu || Site == 0x17c5ffu) {
            // These adapters export the last completed child until the next
            // call or RET. Exits before the count test have zero-result flags
            // from TEST 0 or CMP-equal. A positive count reaches CMP ECX,EDX.
            frame.s.gp = g;
            if (std::bit_cast<std::int32_t>(result.row_count) > 0)
                frame.s.flags.minus(result.descriptor, datum, 4);
            else frame.s.flags.logic(result.row_count, 4);
        }
    }
    return result;
}
} // namespace halo2::native_indexed_gate_transfer
