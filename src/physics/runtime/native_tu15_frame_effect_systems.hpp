#pragma once

#include "halo2/physics_world_runtime.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <cstdint>
#include <span>
#include <stdexcept>

namespace halo2::native_frame_effect_systems {
using Word = std::uint32_t;
using Abi = SourcePhysicsWorldRuntimeAbi;
using Services = SourcePhysicsWorldRuntimeServices;
using Memory = SourcePhysicsContactMemory;
using Observer = SourcePhysicsContactRecordObserver;

struct Reads {
    std::uint64_t handles{}, cursors{}, modes{}, effects{};
};

// 179E51 passes the effect handle. The two iterator calls pass the resolved
// effect record, the address of a live local cursor and the current mode.
// Only these argument reads are replaceable. Keep the actual stack words.
struct Inputs {
    Word effect, cursor, mode;
    Reads *reads;
    SourceRuntimeNativeWriteWindow *sound_stack{};

    Word handle() const { if (reads) ++reads->handles; return effect; }
    Word cursor_address() const { if (reads) ++reads->cursors; return cursor; }
    Word filter() const { if (reads) ++reads->modes; return mode; }
    Word forwarded() const { if (reads) ++reads->effects; return effect; }
};

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*begin)(const void *, Memory &, Abi &, const Observer &, const Services &, Word, Inputs &);
};

inline bool enter(Memory &memory, Abi &abi, const Observer &observe, const Services &services,
                  Word site, Inputs &input) {
    const auto *provider = Provider::current;
    return provider && provider->begin(provider->context, memory, abi, observe, services, site, input);
}

// Any intervening policy callback could rewrite the pushed arguments.
// Refuse the typed reads before the first such store. Its ordinary path
// still owns the instruction, fault prefix, observers and any trace resume.
inline bool write(Memory &memory, const Inputs *&input, Word address, Word value) {
    if (!input) return false;
    const auto bytes = std::as_bytes(std::span(&value, 1));
    if (input->sound_stack) {
        if (!input->sound_stack->store(address, bytes))
            throw std::logic_error("TU1.5 sound selector escaped its admitted stack");
        return true;
    }
    if (memory.try_callback_free_write(address, bytes)) return true;
    input = nullptr;
    return false;
}
} // namespace halo2::native_frame_effect_systems
