#pragma once

#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_move_queries.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_frame_firing {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Field = native_frame_stores::Field;
using Provider = native_frame_stores::Provider;
namespace moves = native_move_queries;
namespace fp = physics_step_detail;
using enum native_object_tick_detail::boundary::Register;

inline bool enabled() {
    static const bool reference = native_small_queries_detail::flag("HALO2_REFERENCE_FRAME_FIRING");
    return !reference;
}

// The only fused callers are direct Sandbox TU1.5 edges. A trace, live
// instruction service or store observer retains the complete old call.
inline bool allowed(const State &s, Word first, Word last, Word *&cursor) {
    cursor = nullptr;
    if (!enabled() || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
        std::endian::native != std::endian::little || s.active_mmx || s.observe) return false;
    if (!s.services.instruction) return true;
    if (!s.instruction_cursor) return false;
    const auto *policy = s.live_instruction_cursor();
    return policy && State::has_literal_service_sites(*policy) &&
           native_object_tick_detail::admitted(s, first, last, cursor, false);
}

inline void reached(Word *cursor, Word site) {
    if (cursor) *cursor = site;
}

// Expose only a complete ordinary stack range. A second mapping can
// physically alias the stack even when its numerical address does not.
// All inputs are copied before any write. No span survives publication.
class Arguments {
    State &s;
    const Word top;
    const Provider *provider{};
    std::span<const std::byte> output;

    bool disjoint(Word address, std::span<const std::byte> bytes) const {
        if (address < top && std::uint64_t(address) + bytes.size() > base()) return false;
        const auto a = reinterpret_cast<std::uintptr_t>(bytes.data());
        const auto b = reinterpret_cast<std::uintptr_t>(output.data());
        return a < b ? b - a >= bytes.size() : a - b >= output.size();
    }
public:
    Arguments(State &s, Word bytes) : s(s), top(s.gp[esp]) {
        const auto *p = Provider::current;
        if (!p || !p->publish || top < bytes || (top & 3u)) return;
        const auto writable = s.memory.try_write_extent(top - bytes, bytes);
        if (!writable || writable->size() != bytes) return;
        const auto readable = s.memory.try_read_view(top - bytes, bytes);
        if (!readable || readable->size() != bytes || readable->data() != writable->data()) return;
        output = *writable;
        provider = p;
    }
    explicit operator bool() const { return provider != nullptr; }
    Word base() const { return top - Word(output.size()); }
    bool includes_stack(Word above) const {
        if (!provider || std::uint64_t(top) + above > (std::uint64_t{1} << 32)) return false;
        const auto size = output.size() + above;
        const auto readable = s.memory.try_read_view(base(), size);
        const auto writable = s.memory.try_write_extent(base(), size);
        return readable && writable && readable->size() == size && writable->size() == size &&
               readable->data() == output.data() && writable->data() == output.data();
    }
    bool load(Word address, Word &value, unsigned width = 4) const {
        if (!provider || std::uint64_t(address) + width > (std::uint64_t{1} << 32)) return false;
        const auto bytes = s.memory.try_read_view(address, width);
        if (!bytes || bytes->size() != width || !disjoint(address, *bytes)) return false;
        value = 0;
        std::memcpy(&value, bytes->data(), width);
        return true;
    }
    bool publish(std::span<const Field> stores) {
        const Word address = base();
        output = {};
        // The frame provider proves the live bank, executor, receipts,
        // page protections and complete write range before any mutation.
        return provider && provider == Provider::current &&
            provider->publish(provider->context, s, address, stores);
    }
};
} // namespace halo2::native_frame_firing
