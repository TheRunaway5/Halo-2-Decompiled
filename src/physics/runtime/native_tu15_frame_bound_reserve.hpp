#pragma once

#include "physics/runtime/native_tu15_frame_bound_sweep.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_bound_reserve {
using native_frame_bound_sweep::State;
using native_frame_bound_sweep::Word;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;

struct Counts {
    unsigned long long calls{}, direct{}, declined{}, first{}, second{}, arguments{}, fields{}, stores{}, allocator{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native bound reserve: calls=%llu direct=%llu declined=%llu first=%llu second=%llu "
            "arguments=%llu fields=%llu stores=%llu allocator=%llu\n",
            calls, direct, declined, first, second, arguments, fields, stores, allocator);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool overlaps(Bytes a, Bytes b) {
    const std::less<const std::byte *> before;
    return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
}

// The two 3177E0 calls read the capacity separately. An allocator call,
// FS write, descriptor initializer or exception record may alias a later
// input on the ordinary path. Only a callback-free signed fit is eligible.
inline bool attempt(State &s, const native_frame_tick::Owner &owner, Word site, bool admitted) {
    static const bool reference = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_BOUND_RESERVE");
        return p && *p;
    }();
    if (reference) return false;
    auto *stats = metrics();
    if (stats) ++stats->calls;
    const auto decline = [&] { if (stats) ++stats->declined; return false; };
    const bool first = site == 0x31fb91u;
    auto &g = s.gp;
    const Word top = g[4];
    if (!admitted || (!first && site != 0x31fbacu) || (top & 3u) || top < 40u ||
        top - 40u < owner.low || std::uint64_t(top) + 0x3cu > owner.high || s.fs_base > 0xfffffffcu)
        return decline();
    const Word count = first ? g[0] : g[2];
    const Word bytes = (count * 8u + 15u) & 0xfffffff0u;
    const Word output = top + (first ? 0x1cu : 8u);
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    const native_frame_inputs::Inputs bank{owner.bank, cursor};
    const auto frame = bank.view(top - 40u, 40u + 0x3cu);
    const auto fs = bank.view(s.fs_base, 4);
    const auto global = bank.view(0x48c938u, 4);
    if (frame.empty() || fs.empty() || global.empty() ||
        overlaps(frame, fs) || overlaps(frame, global) || overlaps(fs, global)) return decline();
    const Word allocator = load<Word>(global);
    if (allocator > 0xfffffff0u) return decline();
    const auto fields = bank.view(allocator + 8, 8);
    if (fields.empty() || overlaps(fields, frame) || overlaps(fields, fs) || overlaps(fields, global))
        return decline();
    const Word available = load<Word>(fields, 4);
    if (std::bit_cast<std::int32_t>(bytes) > std::bit_cast<std::int32_t>(available)) {
        if (stats) ++stats->allocator;
        return decline(); // 31782E must resolve the actual virtual allocator
    }
    const Word head = load<Word>(fs), base = load<Word>(fields);
    const std::array ranges{
        SourceRuntimeNativeWriteRange{top - 40u, 40u + 0x3cu},
        SourceRuntimeNativeWriteRange{s.fs_base, 4},
        SourceRuntimeNativeWriteRange{allocator + 8u, 8}};
    for (const auto &r : ranges)
        if (!owner.unwatched(owner.receipts, r.address, r.bytes)) return decline();
    const std::array<const void *, 1> inert{owner.receipts};
    using Window = SourceRuntimeNativeWriteWindow;
    Window writes(owner.bank, ranges, owner.serial, inert, Window::PinPhysicalPages{});
    if (!writes) return decline();
    const auto put = [&](Word pc, Word at, Word value) {
        owner.cursor = pc;
        if (!writes.store(at, std::as_bytes(std::span(&value, 1)))) std::terminate();
    };
    put(first ? 0x31fb8cu : 0x31fb9fu, top - 4, count);
    if (!first) put(0x31fba4u, top + 0x38u, 0);
    put(site, top - 8, site + 5);
    put(0x3177e0u, top - 12, ~0u);
    put(0x3177e2u, top - 16, 0x37f3e8u);
    put(0x3177edu, top - 20, head);
    put(0x3177eeu, s.fs_base, top - 20);
    put(0x3177f5u, top - 24, output);
    put(0x3177f6u, top - 28, g[3]);
    put(0x3177f7u, top - 32, g[6]);
    put(0x3177fcu, top - 24, output);
    put(0x317800u, output, 0);
    put(0x317802u, output + 4, 0);
    put(0x317805u, output + 8, 0x80000000u);
    put(0x317819u, top - 12, 0);
    put(0x317833u, top - 36, g[5]);
    put(0x317834u, top - 40, g[7]);
    put(0x317840u, allocator + 8, base + bytes);
    put(0x317843u, allocator + 12, available - bytes);
    put(0x317849u, output, base);
    put(0x317851u, output + 12, base);
    put(0x317854u, output + 8, count | 0x80000000u);
    put(0x31785bu, output + 16, count);
    put(0x317862u, s.fs_base, head);
    // The two saved pairs restore EBX/ESI/EBP/EDI. RET 4 leaves the
    // flags of ADD ESP,10h and returns ESP to the original caller top.
    g[0] = output;
    g[1] = head;
    g[2] = available - bytes;
    s.flags.plus(top - 24u, 16u, 4);
    owner.cursor = 0x31786cu;
    if (stats) {
        ++stats->direct;
        ++(first ? stats->first : stats->second);
        ++stats->arguments;
        stats->fields += 4;
        stats->stores += writes.writes();
    }
    return true;
}
} // namespace halo2::native_frame_bound_reserve
