#pragma once
#include "halo2/source_runtime_memory.hpp"
#include <cstring>
#include <functional>
#include <span>

namespace halo2::native_frame_inputs {
using Bytes = std::span<const std::byte>;

template<class T>
T load(Bytes view, std::size_t offset = 0) {
    T value;
    std::memcpy(&value, view.data() + offset, sizeof value);
    return value;
}

// The owner has already proved that no callback or topology change can
// occur during the read block. End the block before publishing its stores.
// Reject aliases of the delayed stack stores, including shared backing.
struct Inputs {
    const SourceRuntimeMemory &bank;
    Bytes stack;
    Bytes view(std::uint32_t address, std::size_t size) const {
        const auto region = bank.try_read_view(address, size);
        if (!region) return {};
        const std::less<const std::byte *> before;
        if (before(region->data(), stack.data() + stack.size()) &&
            before(stack.data(), region->data() + region->size())) return {};
        return *region;
    }
};
} // namespace halo2::native_frame_inputs
