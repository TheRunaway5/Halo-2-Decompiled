#pragma once
#include "physics/runtime/native_tu15_frame_pair_cache.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_pair_cache {
struct RecordStats : RecordCounts {
    std::uint64_t inputs{}, stores{}, policy{}, layout{}, clock{};
    ~RecordStats() {
        if (calls || faults || policy || layout || clock)
            std::fprintf(stderr, "Native frame record views: calls=%llu faults=%llu inputs=%llu stores=%llu "
                         "policy=%llu layout=%llu clock=%llu\n", (unsigned long long)calls,
                         (unsigned long long)faults, (unsigned long long)inputs, (unsigned long long)stores,
                         (unsigned long long)policy, (unsigned long long)layout, (unsigned long long)clock);
    }
};
inline RecordStats *record_counts() {
    static const bool active = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!active) return nullptr;
    thread_local RecordStats stats;
    return &stats;
}
inline bool reference_record() {
    static const bool reference = std::getenv("HALO2_REFERENCE_FRAME_RECORD_VIEWS") ||
        std::getenv("HALO2_REFERENCE_RECORD_VIEW") || std::getenv("HALO2_VERIFY_RECORD_VIEW") ||
        std::getenv("HALO2_REFERENCE_CHILD_AGENTS") || std::getenv("HALO2_VERIFY_CHILD_AGENTS") ||
        std::getenv("HALO2_REFERENCE_OBJECT_MOTION_TAIL") || std::getenv("HALO2_VERIFY_OBJECT_MOTION_TAIL") ||
        std::getenv("HALO2_CENSUS_NATIVE_BRIDGES");
    return reference;
}

// LiveSupport 2F2222 through 2F49EC. The selected record +0, +4 and +8
// and its shape +0xC must survive the caller's writes until their original
// reads. The child also registers a new FS link and may call RDTSC before
// loading its arguments. Decline before any write on aliases or a live clock.
inline bool prepare_record(const native_frame_tick::Owner &owner, const native_frame_collection::Registers &gp,
                           Word fs, const Agent &a, Record &record, RecordStats *stats) {
    using Range = SourceRuntimeNativeWriteRange;
    using Window = SourceRuntimeNativeWriteWindow;
    using native_frame_inputs::Bytes;
    using native_frame_inputs::load;
    const auto top = a.top;
    const auto decline = [&] {
        if (stats) ++stats->layout;
        return false;
    };
    if (gp[0] != 0x304c50u || gp[1] != a.other || gp[2] != a.fourth || gp[3] != a.dispatcher ||
        gp[4] != top || a.body != top + 0x30u || (top & 15u) || top < 0x3f0u ||
        top - 0x3f0u < owner.low || std::uint64_t(top) + 0x3cu > owner.high ||
        !owner.receipts || !owner.unwatched) return decline();
    const Word bottom = top - 0x3f0u, view = top - 36u, bp = top - 60u;
    // ESP is aligned down after the saved EBP. The four-byte gap between
    // that save and the exception record is checked but never written.
    const std::array ranges{Range{top - 76u, 76u}, Range{bottom, 12u}, Range{fs, 4u}};
    for (const auto &r : ranges)
        if (!owner.unwatched(owner.receipts, r.address, r.bytes)) return decline();
    Word source_word, second, third, motion, link;
    {
        const auto frame = owner.bank.try_read_view(bottom, top + 0x3cu - bottom);
        const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
        const auto overlaps = [](Bytes x, Bytes y) {
            const std::less<const std::byte *> before;
            return before(x.data(), y.data() + y.size()) && before(y.data(), x.data() + x.size());
        };
        if (!frame || overlaps(*frame, cursor)) return decline();
        const native_frame_inputs::Inputs input{owner.bank, *frame};
        const auto registration = input.view(fs, 4);
        if (registration.empty() || overlaps(registration, cursor)) return decline();
        const auto read = [&](Word address, unsigned size) -> Bytes {
            const auto data = input.view(address, size);
            if (data.empty() || overlaps(data, registration) || overlaps(data, cursor)) return {};
            return data;
        };
        const auto other = read(a.other, 12);
        const auto ticks = read(0x48c974u, 8);
        if (other.empty() || ticks.empty()) return decline();
        const auto shape = load<Word>(other);
        if (shape > 0xfffffff0u) return decline();
        const auto source = read(shape + 12u, 4);
        if (source.empty()) return decline();
        if (load<Word>(ticks) < load<Word>(ticks, 4)) {
            if (stats) ++stats->clock;
            return false;
        }
        source_word = load<Word>(source);
        second = load<Word>(other, 4);
        third = load<Word>(other, 8);
        motion = load<Word>(*frame, a.body + 8u - bottom);
        link = load<Word>(registration);
    }
    Window window(owner.bank, ranges, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window) return decline();
    const auto store = [&](Word address, Word value) {
        if (!window.store(address, std::as_bytes(std::span(&value, 1)))) std::terminate();
    };
    // 2F222A agent call, 304C50's view and 304C85 call.
    store(top - 4, a.fourth);
    store(top - 8, a.dispatcher);
    store(top - 12, a.other);
    store(top - 16, a.body);
    store(top - 20, 0x2f222c);
    store(view + 8, third);
    store(view + 12, a.other);
    store(view, source_word);
    store(top - 40, a.fourth);
    store(view + 4, second);
    store(top - 44, a.dispatcher);
    store(top - 48, view);
    store(top - 52, a.body);
    store(top - 56, 0x304c8a);
    // 2F4990 prologue through the last save at 2F49C4.
    store(bp, gp[5]);
    store(top - 68, 0xffffffffu);
    store(top - 72, 0x37e68b);
    store(top - 76, link);
    store(fs, top - 76);
    store(bottom + 8, gp[3]);
    store(bottom + 4, gp[6]);
    store(bottom, gp[7]);
    record = {a.body, motion, view, third, bp, bottom, stats};
    if (stats) {
        stats->inputs += 6;
        stats->stores += window.writes();
    }
    return true;
}
} // namespace halo2::native_frame_pair_cache
