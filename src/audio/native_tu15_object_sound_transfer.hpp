#pragma once

#include "halo2/physics_contact_runtime.hpp"
#include <optional>
#include <utility>

namespace halo2::native_object_sound_transfer {
using Word = std::uint32_t;
using Abi = SourcePhysicsContactRuntimeAbi;
using Services = SourcePhysicsContactRuntimeServices;
using Observer = SourcePhysicsContactRecordObserver;
using Memory = SourcePhysicsContactMemory;
enum class Call { channel, relation, marker };
struct Direction { Word source; };
struct Location { Word object, destination; };

// Only BAD65 precedes the parent/lookup calls. Drop the caller's proof at
// this read, even if a later service replaces the marker or capacity slots.
struct MarkerInput {
    Word object;
    void *reservation;
    void (*release)(void *) noexcept;
    unsigned long long *reads;
    Word consume() const noexcept {
        release(reservation);
        if (reads) ++*reads;
        return object;
    }
};
void marker_locations(Memory &, Abi &, const Services &, MarkerInput);

struct ChannelInputs {
    static constexpr Word secondary = 0;
    unsigned long long *reads;
    Word consume() const {
        if (reads) ++*reads;
        return secondary;
    }
};

// Only the initial optional index and flag pointer are stable at 18FD66.
// 158290 and both BCFE0 calls can affect every later argument reload.
struct RelationInputs {
    static constexpr Word index_out = 0;
    Word flag;
    unsigned long long *reads;
};

struct RelationEntry {
    const RelationInputs *initial{};

    // Preserve the instruction cursor, edge coverage and the load's
    // register/flag effects. The byte itself and all reloads stay live.
    template<class Base> struct InitialAccess : Base {
        const RelationInputs *inputs;
        template<class Access> Word load32(Access role, Word address) {
            if (!inputs || (role != Access::index_out_argument && role != Access::flag_argument))
                return Base::load32(role, address);
            auto &frame = this->b;
            frame.at(frame.instruction(role, address));
            const auto value = role == Access::index_out_argument ? inputs->index_out : inputs->flag;
            if (inputs->reads) ++*inputs->reads;
            if (role == Access::flag_argument) inputs = nullptr;
            frame.loaded(role, address, value);
            return value;
        }
    };
    template<class Base> auto memory(Base base) { return InitialAccess<Base>{base, std::exchange(initial, nullptr)}; }
};

void model_channel(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &,
                   const Observer &, ChannelInputs);

// Provided by the same prepared MapWorld unit that owns 1902E0, its local
// child routing and the three continuations after a change of service.
void map_relation(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &,
                  const Observer &, RelationInputs);

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, Memory &, const Services &, Abi &, Call);
    std::optional<Word> (*pack)(const void *, Memory &, const Services &, Abi &, Direction);
    bool (*locate)(const void *, Memory &, const Services &, Abi &, Location);
};

inline bool transfer(Memory &memory, const Services &services, Abi &abi, const Observer &observe, Call call) {
    const auto *provider = Provider::current;
    return provider && !observe && provider->invoke(provider->context, memory, services, abi, call);
}
inline std::optional<Word> pack(Memory &memory, const Services &services, Abi &abi,
                                const Observer &observe, Direction input) {
    const auto *provider = Provider::current;
    if (!provider || observe) return {};
    return provider->pack(provider->context, memory, services, abi, input);
}
inline bool locate(Memory &memory, const Services &services, Abi &abi, const Observer &observe, Location input) {
    const auto *provider = Provider::current;
    return provider && !observe && provider->locate(provider->context, memory, services, abi, input);
}
} // namespace halo2::native_object_sound_transfer
