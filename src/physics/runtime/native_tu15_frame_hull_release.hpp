#pragma once

#include "physics/runtime/native_tu15_component_updates.hpp"
#include "physics/runtime/native_tu15_frame_bound_reserve.hpp"

namespace halo2::native_frame_hull_release {
using native_frame_bound_sweep::State;
using native_frame_bound_sweep::Word;
using native_frame_bound_reserve::overlaps;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;
using Window = SourceRuntimeNativeWriteWindow;

struct Counts {
    unsigned long long calls{}, direct{}, declined{}, first{}, second{}, fields{}, stores{}, allocator{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native bound release: calls=%llu direct=%llu declined=%llu first=%llu second=%llu "
            "fields=%llu stores=%llu allocator=%llu\n",
            calls, direct, declined, first, second, fields, stores, allocator);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// The three descriptor words are inputs to this release only. A callback
// during the first release can rewrite every field of the second one.
struct Descriptor {
    Word ownership, storage, count;
};
static_assert(sizeof(Descriptor) == 12);

// Use the observed World owner's 317870 body with the selected sites and
// 31FB60's live registers. Only the preflighted inputs can move ahead of
// the stores. Stack restores still read the actual saved words.
struct DirectFrame {
    State &s;
    Word &cursor;
    Window &writes;
    Bytes stack;
    Word low, head, allocator, boundary, base, available;
    Descriptor entries;

    void at(Word site) { cursor = site; }
    Word read(Word site, Word address) {
        at(site);
        switch (site) {
        case 0x317877u: return head;
        case 0x31788eu: return entries.count;
        case 0x317891u: return entries.storage;
        case 0x317894u: return allocator;
        case 0x3178aeu: return boundary;
        case 0x3178c2u: return base;
        case 0x3178c5u: return available;
        case 0x3178d2u: return entries.ownership;
        default:
            if (address - low > 24u) std::terminate();
            return load<Word>(stack, address - low);
        }
    }
    void store(Word site, Word address, unsigned width, Word value) {
        at(site);
        if (width != 4 || !writes.store(address, std::as_bytes(std::span(&value, 1)))) std::terminate();
    }
    void push(Word site, Word value) { store(site, s.gp[4] -= 4, 4, value); }
    void pop(Word site, unsigned reg) {
        s.gp[reg] = read(site, s.gp[4]);
        s.gp[4] += 4;
    }
    void finish(Word site, unsigned arguments) {
        read(site, s.gp[4]);
        s.gp[4] += 4 + arguments;
    }
    // Both virtual-call conditions were excluded before the return push.
    [[noreturn]] void indirect(Word, Word, Word, std::nullptr_t) { std::terminate(); }
};

inline bool attempt(State &s, const native_frame_tick::Owner &owner, Word site, bool admitted) {
    static const bool reference = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_BOUND_RELEASE");
        return p && *p;
    }();
    if (reference || !native_component_updates::admitted(s.image)) return false;
    auto *stats = metrics();
    if (stats) ++stats->calls;
    const auto decline = [&] { if (stats) ++stats->declined; return false; };
    const bool first = site == 0x31fc66u;
    const Word top = s.gp[4], entries = s.gp[1];
    if (!admitted || (!first && site != 0x31fc77u) || (top & 3u) || top < 28u ||
        top - 28u < owner.low || std::uint64_t(top) + 0x3cu > owner.high ||
        entries != top + (first ? 8u : 0x1cu) || s.fs_base > 0xfffffffcu) return decline();

    // Prove that neither the exception record nor either allocator store
    // can modify a later branch input, including through shared backing.
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    const native_frame_inputs::Inputs bank{owner.bank, cursor};
    const Word low = top - 28u;
    const auto stack = bank.view(low, 28u + 0x3cu);
    const auto fs = bank.view(s.fs_base, 4);
    const auto global = bank.view(0x48c938u, 4);
    if (stack.empty() || fs.empty() || global.empty() ||
        overlaps(stack, fs) || overlaps(stack, global) || overlaps(fs, global)) return decline();
    const Word allocator = load<Word>(global);
    if (allocator > 0xffffffe8u) return decline();
    const auto fields = bank.view(allocator + 8, 8);
    if (fields.empty() || overlaps(fields, stack) || overlaps(fields, fs) || overlaps(fields, global))
        return decline();
    const auto list = load<Descriptor>(stack, entries + 8 - low);
    const Word bytes = (list.count * 8u + 15u) & ~15u;
    Word boundary{};
    if (bytes) {
        const auto limit = bank.view(allocator + 20, 4);
        if (limit.empty() || overlaps(limit, stack) || overlaps(limit, fs) ||
            overlaps(limit, global) || overlaps(limit, fields)) return decline();
        boundary = load<Word>(limit);
    }
    if ((bytes && (!boundary || boundary == list.storage)) || !(list.ownership & 0x80000000u)) {
        if (stats) ++stats->allocator;
        return decline(); // Dispatch 3178BD and 3178F7 through the ordinary World owner.
    }
    const std::array ranges{SourceRuntimeNativeWriteRange{low, 28}, SourceRuntimeNativeWriteRange{s.fs_base, 4},
                            SourceRuntimeNativeWriteRange{allocator + 8u, 8}};
    for (const auto &r : ranges)
        if (!owner.unwatched(owner.receipts, r.address, r.bytes)) return decline();
    const std::array<const void *, 1> inert{owner.receipts};
    Window writes(owner.bank, ranges, owner.serial, inert, Window::PinPhysicalPages{});
    if (!writes) return decline();
    DirectFrame frame{s, owner.cursor, writes, stack.first(28), low, load<Word>(fs),
                      allocator, boundary, load<Word>(fields), load<Word>(fields, 4), list};
    frame.push(site, site + 5);
    std::nullptr_t no_callback{};
    native_component_updates::release_list_body<false>(s, no_callback, frame);
    if (stats) {
        ++stats->direct;
        ++(first ? stats->first : stats->second);
        stats->fields += 3;
        stats->stores += writes.writes();
    }
    return true;
}
} // namespace halo2::native_frame_hull_release
