#pragma once

#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <optional>
#include <thread>

namespace halo2::native_motion_transfer {
// The live bank can mount adjacent literals as independent allocations.
// Prove each real input disjoint from the caller's writes and cursor.
template<std::uint32_t... Address>
auto constants(const SourceRuntimeMemory &bank, std::span<const std::byte> frame, std::uint32_t *pc)
    -> std::optional<std::array<std::uint32_t, sizeof...(Address)>> {
    using Bytes = std::span<const std::byte>;
    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data()+b.size()) && before(b.data(), a.data()+a.size());
    };
    const auto cursor = std::as_bytes(std::span(pc, 1));
    if (overlaps(cursor, frame)) return std::nullopt;
    std::array<std::uint32_t, sizeof...(Address)> values;
    constexpr std::array addresses{Address...};
    for (std::size_t i = 0; i < addresses.size(); ++i) {
        const auto word = bank.try_read_view(addresses[i], sizeof(values[i]));
        if (!word || overlaps(frame, *word) || overlaps(cursor, *word)) return std::nullopt;
        std::memcpy(&values[i], word->data(), sizeof(values[i]));
    }
    return values;
}

inline bool reference() {
    static const bool value = [] {
        for (const auto *key : {"HALO2_REFERENCE_NATIVE_FRAME_TICK", "HALO2_REFERENCE_OBJECT_MOTION_TAIL",
                "HALO2_VERIFY_OBJECT_MOTION_TAIL", "HALO2_REFERENCE_INSTRUCTION_CALLBACKS",
                "HALO2_REFERENCE_LITERAL_INSTRUCTIONS", "HALO2_INSTRUCTION_CENSUS"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return false;
    }();
    return value;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
inline SourcePhysicsFactoryFloatingPoint controls() {
    std::uint16_t control;
    asm volatile("fnstcw %0" : "=m"(control) :: "memory");
    return {control, _mm_getcsr()};
}

// Preceding motion and body callbacks can republish the row, change the
// observer policy or retire the entire World. Revalidate at the actual CALL.
template<class World, std::size_t Depth = 1, unsigned X87Depth = 0>
std::optional<SourcePhysicsFactoryFloatingPoint> admit(
        const World &world, const native_frame_tick::Owner &owner, const SourcePhysicsWorldRuntimeServices &services,
        const physics_world_runtime_detail::WorldState &s, std::uint32_t *cursor) {
    static_assert(Depth == 1 || Depth == 2);
    static_assert(X87Depth == 0 || X87Depth == 2);
    const auto *pc = s.immutable_cursor.cursor;
    if (&s.memory != &owner.bank || &s.services != &services || s.observe || s.active_mmx ||
        s.fp.count != X87Depth || s.image != SourcePhysicsContactImage::TitleUpdate15 || cursor != &owner.cursor ||
        pc != &services.instruction_cursor || pc->position != cursor || !s.has_literal_service_sites(*pc) ||
        (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
        !services.instruction || !pc->callback_type || pc->executor != std::this_thread::get_id() ||
        services.instruction.target_type() != *pc->callback_type ||
        !services.required_owner || !owner.receipts || !owner.unwatched ||
        world.execution_depth != Depth || world.nested_caller_frame || !world.vehicle_input_resets.empty() ||
        !World::valid_frame_transfer(&world, owner, services) ||
        !native_required_owner_policy_detail::preserves_instruction_policy(services))
        return {};
    const auto entry = controls();
    std::uint16_t status;
    asm volatile("fnstsw %0" : "=m"(status) :: "memory");
    if ((entry.x87_control_word & 63u) != 63u || (entry.mxcsr & 0x1f80u) != 0x1f80u || (status & 0x80u))
        return {};
    return entry;
}

template<class World, unsigned X87Depth = 0>
std::optional<SourcePhysicsFactoryFloatingPoint> admit_depths(
        const World &world, const native_frame_tick::Owner &owner, const SourcePhysicsWorldRuntimeServices &services,
        const physics_world_runtime_detail::WorldState &s, std::uint32_t *cursor) {
    static_assert(X87Depth == 0 || X87Depth == 2);
    if (world.execution_depth == 1)
        return admit<World, 1, X87Depth>(world, owner, services, s, cursor);
    if (world.execution_depth == 2)
        return admit<World, 2, X87Depth>(world, owner, services, s, cursor);
    return {};
}

template<class World, unsigned MaxX87Depth>
std::optional<SourcePhysicsFactoryFloatingPoint> admit_depths_upto(
        const World &world, const native_frame_tick::Owner &owner, const SourcePhysicsWorldRuntimeServices &services,
        const physics_world_runtime_detail::WorldState &s, std::uint32_t *cursor) {
    static_assert(MaxX87Depth <= 7);
    const auto *pc = s.live_instruction_cursor();
    if (&s.memory != &owner.bank || &s.services != &services || s.observe || s.active_mmx ||
        s.fp.count > MaxX87Depth || s.image != SourcePhysicsContactImage::TitleUpdate15 || cursor != &owner.cursor ||
        pc != &services.instruction_cursor || pc->position != cursor || !s.has_literal_service_sites(*pc) ||
        (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
        !services.instruction || !pc->callback_type || pc->executor != std::this_thread::get_id() ||
        services.instruction.target_type() != *pc->callback_type ||
        !services.required_owner || !owner.receipts || !owner.unwatched ||
        (world.execution_depth != 1 && world.execution_depth != 2) ||
        world.nested_caller_frame || !world.vehicle_input_resets.empty() ||
        !World::valid_frame_transfer(&world, owner, services) ||
        !native_required_owner_policy_detail::preserves_instruction_policy(services))
        return {};
    const auto entry = controls();
    std::uint16_t status;
    asm volatile("fnstsw %0" : "=m"(status) :: "memory");
    if ((entry.x87_control_word & 63u) != 63u || (entry.mxcsr & 0x1f80u) != 0x1f80u || (status & 0x80u))
        return {};
    return entry;
}
#endif
} // namespace halo2::native_motion_transfer
