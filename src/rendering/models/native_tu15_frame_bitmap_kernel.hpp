#pragma once

#include "rendering/models/native_tu15_frame_bitmap.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_move_queries.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_bitmap {
using Word = std::uint32_t;
using Byte = std::uint8_t;
using Owner = native_frame_tick::Owner;
using Window = SourceRuntimeNativeWriteWindow;
using Range = SourceRuntimeNativeWriteRange;
inline constexpr Word none = 0xffffffffu;

struct Stats {
    std::uint64_t calls{}, resident{}, misses{}, direct{}, software{}, cache{}, stamped{}, published{};
    std::uint64_t refused{}, callbacks{}, inputs{}, outputs{}, stores{};
    ~Stats() {
        if (calls || refused)
            std::fprintf(stderr, "Native frame bitmap: calls=%llu resident=%llu misses=%llu direct=%llu "
                "software=%llu cache=%llu stamped=%llu published=%llu refused=%llu callbacks=%llu "
                "inputs=%llu outputs=%llu stores=%llu\n",
                (unsigned long long)calls, (unsigned long long)resident, (unsigned long long)misses,
                (unsigned long long)direct, (unsigned long long)software, (unsigned long long)cache,
                (unsigned long long)stamped, (unsigned long long)published, (unsigned long long)refused,
                (unsigned long long)callbacks, (unsigned long long)inputs, (unsigned long long)outputs,
                (unsigned long long)stores);
    }
};
inline Stats *counters() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Stats value;
    return &value;
}

// TU1.5 bitmap_data, cache page and per-page timestamp. The resource handle
// uses only the low 16 bits for both tables, even for a stale generation.
struct Bitmap {
    std::byte padding00[15];
    Byte flags;
    std::byte padding10[6];
    Byte bias, format;
    std::byte padding18[16];
    Word handles[3];
    std::byte padding34[28];
    Word resource, reserved54, cutoff, software;
    Word reserved60, count;
    std::byte padding68[8];
    Word deadline;
};
struct Page {
    Byte header[3], ready;
    Word owner, priority, request, reserved;
    std::byte data[20];
};
struct Stamp {
    std::byte prefix[20];
    Word epoch;
};
static_assert(sizeof(Bitmap) == 0x74 && offsetof(Bitmap, flags) == 15 && offsetof(Bitmap, bias) == 0x16 &&
              offsetof(Bitmap, format) == 0x17 && offsetof(Bitmap, handles) == 0x28 &&
              offsetof(Bitmap, resource) == 0x50 && offsetof(Bitmap, cutoff) == 0x58 &&
              offsetof(Bitmap, software) == 0x5c && offsetof(Bitmap, count) == 0x64 &&
              offsetof(Bitmap, deadline) == 0x70);
static_assert(sizeof(Page) == 40 && offsetof(Page, ready) == 3 && offsetof(Page, data) == 20);
static_assert(sizeof(Stamp) == 24 && offsetof(Stamp, epoch) == 20);

struct Backing {
    std::uintptr_t begin, end;
    explicit Backing(std::span<const std::byte> bytes)
        : begin(reinterpret_cast<std::uintptr_t>(bytes.data())), end(begin + bytes.size()) {}
    Backing() = default;
    bool overlaps(const Backing &other) const { return begin < other.end && other.begin < end; }
};

// Reject aliases through different source addresses too. A successful
// plan has no callbacks, guards or mutable data dependencies left.
struct Inputs {
    const SourceRuntimeMemory &bank;
    std::array<Backing, 20> reads;
    unsigned count{};
    explicit Inputs(const SourceRuntimeMemory &memory) : bank(memory) {}
    template<class T> bool read(std::uint64_t address, T &value) {
        static_assert(std::is_trivially_copyable_v<T>);
        if (count == reads.size() || address + sizeof(T) > (1ull << 32)) return false;
        const auto bytes = bank.try_read_view(Word(address), sizeof(T));
        if (!bytes || bytes->size() != sizeof(T)) return false;
        reads[count++] = Backing(*bytes);
        std::memcpy(&value, bytes->data(), sizeof(T));
        return true;
    }
    bool disjoint(const Backing &target, bool publishing) const {
        // Only the final publication may edit the descriptor (read zero).
        for (unsigned i = publishing ? 1 : 0; i < count; ++i)
            if (target.overlaps(reads[i])) return false;
        return true;
    }
};

enum class Source { direct, cache, software };
enum class Result { ready, unavailable, callback };

struct Plan {
    Word row, selected;
    Bitmap bitmap;
    Word clock{}, resource{}, stamp_address{}, stamp_value{};
    bool format_call{}, software_enabled{}, stamp{}, publish{};
    Source source{Source::direct};
    __m128 level = _mm_setzero_ps(), cutoff = _mm_setzero_ps();
    Plan(Word address, Word selector) : row(address), selected(selector) {}

    static __m128 scalar(Word value) { return _mm_castsi128_ps(_mm_cvtsi32_si128(int(value))); }

    // 171980 always passes mode two with a zero level. Keep the original
    // CVTSI2SS, MULSS and both ADDSS operations, including signed zero,
    // the destination NaN payload and MXCSR exception flags.
    bool adjust(Inputs &in) {
        Byte enabled;
        if (!in.read(0x474da1, enabled)) return false;
        if (!enabled) return true;
        Word scale, bias;
        if (!in.read(0x46a18c, scale) || !in.read(0x4f2d4c, bias)) return false;
        level = _mm_cvtsi32_ss(level, bitmap.bias);
        level = native_move_queries::mul_ss(level, scalar(scale));
        level = native_move_queries::add_ss(level, _mm_setzero_ps());
        level = native_move_queries::add_ss(level, scalar(bias));
        return true;
    }

    // Follow 12F7C0's actual selector bytes and branch targets. Unknown
    // table destinations must reach the original dispatch failure.
    bool format(Inputs &in) {
        Byte enabled;
        if (!in.read(0x4f2d4b, enabled)) return false;
        if (!enabled) return true;
        format_call = true;
        selected = Word(bitmap.format) - 1u;
        if (selected > 17) return true;
        Byte slot;
        Word target;
        if (!in.read(0x12f7e4u + selected, slot) || !in.read(0x12f7dcu + slot * 4u, target))
            return false;
        selected = slot;
        if (target == 0x12f7d6) source = Source::software;
        else if (target != 0x12f7d8) return false;
        return true;
    }

    // 12F470 can demand a real 12F330 resource build. Leave the entire
    // call with the original provider in that case, before retiring writes.
    Result software(Inputs &in) {
        Byte enabled;
        if (!in.read(0x4f2d38, enabled)) return Result::unavailable;
        selected = enabled;
        if (!enabled) return Result::ready;
        software_enabled = true;
        selected = bitmap.software;
        if (std::int32_t(selected) < 0 || (!selected && std::int32_t(bitmap.count) > 0))
            return Result::callback;
        if (selected) resource = row + Word(offsetof(Bitmap, software));
        return Result::ready;
    }

    Result cache(Inputs &in) {
        source = Source::cache;
        cutoff = scalar(bitmap.cutoff);
        decltype(State::flags) flags{};
        flags.scalar_compare(cutoff, level, false);
        if (flags.cf || flags.zf) return Result::ready;
        Word threshold;
        if (!in.read(0x46a11c, threshold)) return Result::unavailable;
        flags.scalar_compare(level, scalar(threshold), false);
        selected = 2;
        if (flags.cf) {
            if (!in.read(0x46a0d0, threshold)) return Result::unavailable;
            flags.scalar_compare(level, scalar(threshold), false);
            selected = flags.cf ? 0 : 1;
        }
        const Word handle = bitmap.handles[selected];
        if (handle == none) return Result::ready;
        const auto index = std::uint64_t(handle & 0xffffu);
        Word pool, pages, manager, table, records;
        if (!in.read(0x4f2d24, pool) || !in.read(std::uint64_t(pool) + 0x44, pages) ||
            !in.read(0x4f2d34, manager) || !in.read(std::uint64_t(manager) + 0x64, table) ||
            !in.read(std::uint64_t(table) + 0x44, records) ||
            !in.read(std::uint64_t(manager) + 0x38, stamp_value)) return Result::unavailable;
        const auto page = pages + index * sizeof(Page);
        const auto access = records + index * sizeof(Stamp) + offsetof(Stamp, epoch);
        Byte ready;
        if (access + sizeof(Word) > (1ull << 32) || page + sizeof(Page) > (1ull << 32) ||
            !in.read(page + offsetof(Page, ready), ready)) return Result::unavailable;
        stamp = true;
        stamp_address = Word(access);
        if (ready) {
            resource = Word(page + offsetof(Page, data));
            if (!selected) {
                publish = true;
                selected = clock + 2u;
                bitmap.deadline = selected;
                bitmap.resource = resource;
            }
        }
        return Result::ready;
    }

    Result resolve(Inputs &in) {
        if (!in.read(row, bitmap) || !in.read(0x4f2d58, clock) || !adjust(in)) return Result::unavailable;
        if (!(bitmap.flags & 2u)) {
            resource = bitmap.resource;
            return Result::ready;
        }
        if (!format(in)) return Result::unavailable;
        return source == Source::software ? software(in) : cache(in);
    }
    Word scratch_size() const {
        if (source == Source::software) return software_enabled ? 20u : 16u;
        if (stamp) return 16;
        return format_call ? 12u : 8u;
    }
};

inline bool commit(const Owner &owner, const Inputs &in, const Plan &plan, State &s, Stats *stats) {
    const auto top = s.gp[4];
    const auto size = plan.scratch_size();
    if (top < size || top - size < owner.low || top > owner.high) return false;
    const std::array ranges{
        Range{top - size, size}, Range{plan.stamp_address, 4},
        Range{plan.row + Word(offsetof(Bitmap, resource)), sizeof(Bitmap) - offsetof(Bitmap, resource)}};
    const auto outputs = std::span(ranges).first(plan.publish ? 3u : plan.stamp ? 2u : 1u);
    std::array<Backing, 3> backing;
    for (unsigned i = 0; i < outputs.size(); ++i) {
        const auto [address, bytes] = outputs[i];
        if (!owner.unwatched(owner.receipts, address, bytes)) return false;
        const auto data = owner.bank.try_write_extent(address, bytes);
        if (!data || data->size() != bytes) return false;
        backing[i] = Backing(*data);
        if (!in.disjoint(backing[i], i == 2)) return false;
        for (unsigned j = 0; j < i; ++j)
            if (backing[i].overlaps(backing[j])) return false;
    }
    Window window(owner.bank, outputs, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window) return false;
    const auto store = [&](Word address, Word value) {
        if (!window.store(address, std::as_bytes(std::span(&value, 1)))) std::terminate();
    };
    // The native call never changes ESP. Preserve all surviving bytes and
    // count every logical store, even writes to the same scratch word.
    store(top - 4, 0x171a0f);
    store(top - 8, s.gp[3]);
    if (plan.format_call) store(top - 12, 0x12f856);
    if (plan.source == Source::software) {
        store(top - 12, 0x12f86c);
        store(top - 16, plan.row);
        if (plan.software_enabled) store(top - 20, s.gp[7]);
    } else if (plan.stamp) {
        store(top - 12, s.gp[5]);
        store(top - 16, s.gp[7]);
        store(plan.stamp_address, plan.stamp_value);
        if (plan.publish) {
            store(plan.row + offsetof(Bitmap, deadline), plan.bitmap.deadline);
            store(plan.row + offsetof(Bitmap, resource), plan.resource);
        }
    }

    // An unexpired descriptor wins over the page candidate. This inclusive
    // comparison differs from the caller's strict deadline test.
    s.xmm[0] = plan.level;
    s.xmm[1] = plan.cutoff;
    s.gp[1] = plan.selected;
    s.gp[2] = plan.clock;
    s.flags.minus(plan.bitmap.deadline, plan.clock, 4);
    s.gp[0] = plan.resource;
    if (s.flags.sf == s.flags.of && s.flags.logic(plan.bitmap.resource, 4))
        s.gp[0] = plan.bitmap.resource;
    owner.cursor = 0x12f903;
    if (stats) {
        ++stats->calls;
        ++(s.gp[0] ? stats->resident : stats->misses);
        ++(plan.source == Source::direct ? stats->direct :
           plan.source == Source::software ? stats->software : stats->cache);
        stats->stamped += plan.stamp;
        stats->published += plan.publish;
        stats->stores += window.writes();
    }
    return true;
}

inline bool peek(const Owner &owner, State &s) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    auto *stats = counters();
    const auto refuse = [&] { if (stats) ++stats->refused; return false; };
    const auto *pc = s.live_instruction_cursor();
    if (std::endian::native != std::endian::little || !pc || pc->position != &owner.cursor ||
        !s.literal_service_sites || !State::has_literal_service_sites(*pc) ||
        (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
        s.image != SourcePhysicsContactImage::TitleUpdate15 || s.observe || s.active_mmx ||
        &s.memory != &owner.bank || !owner.receipts || !owner.unwatched || (s.gp[4] & 3u) ||
        s.gp[2] != 2) return refuse();
    const auto zero = _mm_setzero_si128();
    if (_mm_movemask_epi8(_mm_cmpeq_epi8(_mm_castps_si128(s.xmm[1]), zero)) != 0xffff ||
        _mm_movemask_epi8(_mm_cmpeq_epi8(_mm_castps_si128(s.xmm[2]), zero)) != 0xffff) return refuse();
    const auto saved = _mm_getcsr();
    if ((saved & 0x1f80u) != 0x1f80u) return refuse();
    Inputs in{owner.bank};
    Plan plan{s.gp[6], s.gp[1]};
    const auto result = plan.resolve(in);
    if (result == Result::ready && commit(owner, in, plan, s, stats)) return true;
    // Speculative comparisons and bias arithmetic can set sticky bits.
    // A denied write window must leave the real call's incoming MXCSR.
    _mm_setcsr(saved);
    if (stats) {
        if (result == Result::callback) ++stats->callbacks;
        else if (result == Result::unavailable) ++stats->inputs;
        else ++stats->outputs;
    }
    return refuse();
#else
    (void)owner;
    (void)s;
    return false;
#endif
}

class Scope final {
    Owner owner_;
    const Provider *previous_ = Provider::current;
    Provider provider_{this, [](const void *p, State &state) {
        return peek(static_cast<const Scope *>(p)->owner_, state);
    }};
public:
    explicit Scope(Owner owner) : owner_(owner) {
        static const bool reference = native_small_queries_detail::flag("HALO2_REFERENCE_FRAME_BITMAP") ||
                                      native_small_queries_detail::flag("HALO2_REFERENCE_BITMAP_RESIDENCY");
        if (!reference) Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_bitmap
