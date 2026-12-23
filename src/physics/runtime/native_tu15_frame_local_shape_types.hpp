#pragma once
#include "physics/runtime/native_tu15_collection_exchange.hpp"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <thread>

namespace halo2::native_frame_local_shape_types {
using Word = std::uint32_t;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, other{}, collection{}, swept{}, cache{}, type_23{}, type_24{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native frame local shape types: calls=%llu direct=%llu policy=%llu "
            "inputs=%llu other=%llu collection=%llu swept=%llu cache=%llu type_23=%llu type_24=%llu\n",
            calls, direct, policy, inputs, other, collection, swept, cache, type_23, type_24);
    }
};
inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts totals;
    return &totals;
}
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_LOCAL_SHAPE_TYPES", "HALO2_REFERENCE_PHYSICS_WORLD_LEAVES",
                "HALO2_VERIFY_PHYSICS_WORLD_LEAVES", "HALO2_REFERENCE_COLLECTION_EXCHANGE",
                "HALO2_REFERENCE_COLLECTION_INPUTS", "HALO2_REFERENCE_OBJECT_QUERIES",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_NATIVE_FRAME_TICK", "HALO2_REFERENCE_INSTRUCTION_CALLBACKS",
                "HALO2_REFERENCE_LITERAL_INSTRUCTIONS", "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return disabled;
}

// Both type methods are local to World. The selected virtual call has
// already read its slot and pushed the original return word. Preserve that
// choice even when a stack alias or a synchronous observer changes the slot.
template<class Port>
bool complete(Port &port, Word site, Word target) {
    if constexpr (requires { port.s.selected_observation_pcs; port.s.immutable_cursor.cursor; }) {
        if (!port.s.selected_observation_pcs || reference()) return false;
        const auto *scope = native_collection_exchange::Scope::active(port, false);
        if (!scope || !scope->world_traversal()) return false;
        auto *stats = counts();
        if (stats) ++stats->calls;
        if (target != 0xa9520u && target != 0xab4b0u) {
            if (stats) ++stats->other;
            return false;
        }
        const auto *pc = port.s.immutable_cursor.cursor;
        const auto &services = port.s.services;
        if (!pc || port.s.image != SourcePhysicsContactImage::TitleUpdate15 || !pc->position ||
            *pc->position != site || !services.instruction || pc->callback_type != &services.instruction.target_type() ||
            pc->executor != std::this_thread::get_id() || !port.s.has_literal_service_sites(*pc) ||
            !services.immutable_instruction_cursor.identifies(services)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word slot = port.gp[4];
        const auto *page = port.s.memory.direct_page(slot, 4);
        if (!page) {
            if (stats) ++stats->inputs;
            return false;
        }
        const auto *ptr = page->bytes + (slot & 4095u);
        const auto cursor = std::as_bytes(std::span(pc->position, 1));
        const std::less<const std::byte *> before;
        if (before(ptr, cursor.data() + cursor.size()) && before(cursor.data(), ptr + 4)) {
            if (stats) ++stats->inputs;
            return false;
        }
        // The two instructions are MOV EAX,imm32 and RET. Publish the
        // complete local register result as Port::call_child does. These
        // local leaves never export an ABI or refresh x87 sticky flags.
        *pc->position = target;
        port.gp[0] = target == 0xa9520u ? 23u : 24u;
        *pc->position = target + 5u;
        port.gp[4] = slot + 4;
        port.s.gp = port.gp;
        port.s.flags = port.flags;
        if (stats) {
            ++stats->direct;
            stats->collection += site == 0x304492u || site == 0x30449au;
            stats->swept += site == 0x2e5010u || site == 0x2e512cu;
            stats->cache += site == 0x2e5292u;
            stats->type_23 += target == 0xa9520u;
            stats->type_24 += target == 0xab4b0u;
        }
        return true;
    }
    return false;
}
} // namespace halo2::native_frame_local_shape_types
