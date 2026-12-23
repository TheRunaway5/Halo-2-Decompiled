#pragma once
#include "physics/runtime/physics_instruction_remap_tu15.hpp"
#include "physics/vehicles/physics_vehicle_motion_math_internal.hpp"

namespace halo2::native_frame_lift {
using Word = std::uint32_t;
using State = physics_vehicle_motion_math_detail::MathState;
using Binding = PhysicsInstructionRemapTu15::Binding;
using Identity = std::span<const Binding>;
using Spill = Word (*)(State &);

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*run)(const void *, State &, const SourcePhysicsContactRuntimeServices &, Word &, Spill);
};

inline bool reference() {
    static const bool original = [] {
        const auto *v = std::getenv("HALO2_REFERENCE_FRAME_LIFT");
        return v && *v;
    }();
    return original;
}

// The Phantom adapter owns an ordered table. Require the exact identity
// mapping of every possible executed instruction in each contiguous range.
// A second table with the same address can have different contents.
inline bool identity(const PhysicsInstructionRemapTu15 &map, Identity sequence) {
    static_assert(sizeof(Binding) == 8);
    if (sequence.empty()) return false;
    const auto *row = map.find(sequence.front().key);
    if (!row || std::size_t(map.bindings.data() + map.bindings.size() - row) < sequence.size()) return false;
    return !std::memcmp(row, sequence.data(), sequence.size_bytes());
}

// A scene call can enter the selected TU1.5 service directly. The
// force dispatcher only changes its required-owner route. Bind to the
// original sealed table at that exact boundary, before the private
// copy loses the seal. A remapped call still requires every identity row.
inline bool selected(State &s, const SourcePhysicsContactRuntimeServices &source, Spill spill) {
    const auto *p = Provider::current;
    if (!p || reference() || s.image != SourcePhysicsContactImage::TitleUpdate15 || s.observe ||
        s.active_mmx || s.fp.count > 6 || std::endian::native != std::endian::little ||
        !source.immutable_instruction_cursor.identifies(source)) return false;
    const auto *pc = PhysicsInstructionRemapTu15{&source, {}}.live_cursor();
    if (!pc || (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace))
        return false;
    // The source is a sealed world table and the provider also checks
    // table identity. Reject any instruction override on the local copy.
    if (s.services.instruction.target_type() != source.instruction.target_type() ||
        s.services.instruction_cursor.position != pc->position) return false;
    return p->run(p->context, s, source, *pc->position, spill);
}

inline bool attempt(State &s, Spill spill, std::span<const Identity> groups) {
    const auto *p = Provider::current;
    if (!p || reference() || s.image != SourcePhysicsContactImage::TitleUpdate15 || s.observe ||
        s.active_mmx || s.fp.count > 6 || std::endian::native != std::endian::little)
        return false;
    const auto *map = s.services.instruction.target<PhysicsInstructionRemapTu15>();
    if (!map) return false;
    const auto *cursor = map->live_cursor();
    if (!cursor || (cursor->first_trace && *cursor->first_trace) ||
        (cursor->second_trace && *cursor->second_trace)) return false;
    for (auto site : cursor->service_sites)
        if (site >= 0x1da750 && site <= 0x1db7f0) return false;
    for (const auto group : groups) if (!identity(*map, group)) return false;
    return p->run(p->context, s, *map->source, *cursor->position, spill);
}
} // namespace halo2::native_frame_lift
