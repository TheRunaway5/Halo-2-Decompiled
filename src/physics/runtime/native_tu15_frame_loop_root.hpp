#pragma once
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_object_root_systems.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <optional>

namespace halo2::native_frame_loop_root {
using Word = std::uint32_t;
using Window = SourceRuntimeNativeWriteWindow;
using Range = SourceRuntimeNativeWriteRange;
using Owner = native_frame_tick::Owner;
namespace root = native_object_root;

struct Request {
    Word object, header, body;
};
struct Counts {
    unsigned long long calls{}, direct{}, visible{}, policy{}, inputs{}, writes{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native frame loop root: calls=%llu direct=%llu visible=%llu "
            "policy=%llu inputs=%llu writes=%llu\n", calls, direct, visible, policy, inputs, writes);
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
        for (const auto *key : {"HALO2_REFERENCE_FRAME_LOOP_ROOT", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                "HALO2_REFERENCE_OBJECT_ROOT", "HALO2_VERIFY_OBJECT_ROOT",
                "HALO2_REFERENCE_OBJECT_SCALAR_TRANSFER", "HALO2_REFERENCE_WORLD_DATUM_LOOKUP",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return disabled;
}

// BBD50 from the static attached-loop publisher only. It has already
// resolved a salted header, body and parent. The return-slot store can
// invoke an observer, so confirm the current pointers and root sentinel
// after it. Only AL escapes the call. The source saves a zero ESI at
// BBD56 and reloads it without any intervening write or child call.
inline std::optional<bool> query(const Owner &owner, Word sp, Request request, bool permitted) {
    if (reference()) return {};
    auto *stats = counts();
    if (stats) ++stats->calls;
    const auto decline = [&](auto reason) -> std::optional<bool> {
        if (stats) ++(stats->*reason);
        return {};
    };
    if (!permitted || std::endian::native != std::endian::little ||
        !owner.receipts || !owner.unwatched || sp < 4u || sp - 4u < owner.low ||
        std::uint64_t(sp) + 4 > owner.high || !owner.unwatched(owner.receipts, sp - 4u, 8))
        return decline(&Counts::policy);

    const auto slot = owner.bank.try_write_extent(sp - 4u, 4);
    if (!slot) return decline(&Counts::writes);
    const native_frame_inputs::Inputs inputs{owner.bank, *slot};
    using native_frame_inputs::load;
    // Include the return slot in the disjointness check, including
    // alternate mappings to the backing of the saved register.
    if (request.object == root::none || !request.header || !request.body ||
        inputs.view(sp, 4).empty()) return decline(&Counts::inputs);
    const auto table = inputs.view(root::globals::object_headers, 4);
    if (table.empty()) return decline(&Counts::inputs);
    const Word pool = load<Word>(table);
    if (!pool || std::uint64_t(pool) + root::datum_data + 4 > 0x100000000ull)
        return decline(&Counts::inputs);
    const auto address = inputs.view(pool + root::datum_data, 4);
    if (address.empty()) return decline(&Counts::inputs);
    const Word rows = load<Word>(address);
    if (std::uint64_t(rows) + root::header_size * (request.object & 0xffffu) != request.header ||
        std::uint64_t(request.body) + root::parent + 4 > 0x100000000ull)
        return decline(&Counts::inputs);
    const auto header = inputs.view(request.header, root::header_size);
    if (header.empty() || load<std::uint16_t>(header) != request.object >> 16u ||
        load<Word>(header, root::header_address) != request.body)
        return decline(&Counts::inputs);
    const auto parent = inputs.view(request.body + root::parent, 4);
    if (parent.empty() || load<Word>(parent) != root::none) return decline(&Counts::inputs);
    const bool visible = (load<std::uint8_t>(header, root::header_flags) >> root::root_flag_bit) & 1u;

    Window writes(owner.bank, Range{sp - 4u, 4}, owner.serial,
                  std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!writes) return decline(&Counts::writes);
    owner.cursor = 0xbbd56u;
    if (!writes.store_words(sp - 4u, std::array{0u})) std::terminate();
    owner.cursor = 0xbbd91u;
    if (stats) {
        ++stats->direct;
        stats->visible += visible;
    }
    return visible;
}
} // namespace halo2::native_frame_loop_root
