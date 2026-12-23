#pragma once

#include "halo2/physics_contact_record.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <utility>

namespace halo2::native_collision_ray_detail {
struct Arguments {
    std::uint32_t entry_esp, mask, origin, displacement, ignore_first, ignore_second, result;
};

// Keep the public scalar bridge and the typed handoff distinct. A caller can
// pass the typed form only while delivering a validated, committed packet.
// Writes (including the CALL return address) can be observed or redirected,
// so validate *after* them, and release any borrowed storage before entering
// the actual query. Device-backed and wrapping stacks take the scalar route.
class PreparedArguments {
    const Arguments packet;
    explicit PreparedArguments(const Arguments& a) : packet(a) {}

    static bool committed(const SourcePhysicsContactMemory& memory, const Arguments& a) {
        if constexpr (std::endian::native != std::endian::little) return false;
        const std::array words{a.mask, a.origin, a.displacement, a.ignore_first, a.ignore_second, a.result};
        if (a.entry_esp > UINT32_MAX - (sizeof(words) + 3u)) return false;
        const auto first = a.entry_esp + 4u;
        if (const auto* page = memory.direct_page(first, sizeof(words)))
            return !std::memcmp(words.data(), page->bytes + (first & 4095u), sizeof(words));
        const auto bytes = memory.try_read_view(first, sizeof(words));
        return bytes && bytes->size() == sizeof(words) && !std::memcmp(words.data(), bytes->data(), sizeof(words));
    }

public:
    PreparedArguments(const PreparedArguments&) = delete;
    PreparedArguments& operator=(const PreparedArguments&) = delete;
    const Arguments& value() const { return packet; }

    // One entry on this LiveState, consumed before the bridge can call a
    // service or reenter for verification. A copied state has no pending call.
    class Slot {
        friend class PreparedArguments;
        const PreparedArguments* pending{};
    public:
        Slot() = default;
        Slot(const Slot&) noexcept {}
        const PreparedArguments* take() noexcept { return std::exchange(pending, nullptr); }
    };

    template<class State, class Target>
    static bool try_deliver(State& state, const Arguments& candidate, Target&& target) {
        if (state.gp[4] != candidate.entry_esp || !committed(state.memory, candidate))
            return false;
        const PreparedArguments ready(candidate);
        auto& slot = state.primary_ray.pending;
        struct Restore {
            const PreparedArguments*& slot;
            const PreparedArguments* saved;
            ~Restore() { slot = saved; }
        } restore{slot, std::exchange(slot, &ready)};
        target(state);
        return true;
    }

    template<class State, class Target>
    static void deliver(State& state, const Arguments& candidate, Target target) {
        if (!try_deliver(state, candidate, target)) target(state);
    }
};
} // namespace halo2::native_collision_ray_detail
