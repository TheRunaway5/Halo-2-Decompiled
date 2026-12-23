#pragma once

#include "physics/runtime/native_tu15_frame_root_words.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_root_words {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{};
    unsigned long long no_handle{}, rooted{}, chained{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame root words: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
            "no_handle=%llu rooted=%llu chained=%llu stores=%llu\n",
            calls, direct, policy, inputs, writes, no_handle, rooted, chained, stores);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {
                "HALO2_REFERENCE_FRAME_ROOT_WORDS", "HALO2_REFERENCE_OBJECT_ROOT",
                "HALO2_VERIFY_OBJECT_ROOT", "HALO2_REFERENCE_UPDATE_COMMON",
                "HALO2_VERIFY_UPDATE_COMMON", "HALO2_REFERENCE_OBJECT_MOTION_TAIL",
                "HALO2_VERIFY_OBJECT_MOTION_TAIL", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                "HALO2_REFERENCE_WARM_SCALAR_STORE", "HALO2_CENSUS_NATIVE_BRIDGES",
                "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}

enum class Result { completed, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    constexpr Word kNone = 0xffffffffu;
    constexpr unsigned kMaxSteps = 16u;
    const auto top = r.gp[4];
    const Word stack_bytes = (r.handle != kNone) ? 12u : 8u;
    if (r.handle != r.gp[1] || r.output != r.gp[0] || r.output > 0xfffffff8u ||
        top < stack_bytes || (top & 3u) || top - stack_bytes < o.low || top > o.high ||
        std::endian::native != std::endian::little)
        return Result::inputs;

    const auto stack_span = o.bank.try_write_extent(top - stack_bytes, stack_bytes);
    const auto out_span = o.bank.try_write_extent(r.output, 8u);
    if (!stack_span || !out_span) return Result::inputs;

    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    };
    const auto separate = [&, state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        return !overlaps(bytes, state) && !overlaps(bytes, caller) && !overlaps(bytes, pc);
    };
    if (!separate(*stack_span) || !separate(*out_span) || overlaps(*stack_span, *out_span))
        return Result::inputs;

    bool valid = true;
    const auto read = [&](Word address, unsigned width) -> Word {
        if (!valid || address > 0u - width) {
            valid = false;
            return 0u;
        }
        Bytes field{};
        if (const auto *p = o.bank.direct_page(address, width))
            field = {p->bytes + (address & 4095u), width};
        else
            field = o.bank.try_read_view(address, width).value_or(Bytes{});
        if (field.size() != width || !separate(field) ||
            overlaps(field, *stack_span) || overlaps(field, *out_span)) {
            valid = false;
            return 0u;
        }
        Word value{};
        std::memcpy(&value, field.data(), width);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        execution_accounting::RequiredCall::copied(o.bank, address, width);
#endif
        return value;
    };

    const Word table = read(0x4ecbd0u, 4u);
    if (!valid || table > 0xffffffbbu) return Result::inputs;

    Word root = kNone;
    unsigned steps = 0u;
    if (r.handle != kNone) {
        const Word datums0 = read(table + 0x44u, 4u);
        if (!valid) return Result::inputs;
        Word cur = r.handle;
        while (cur != kNone) {
            if (++steps > kMaxSteps) return Result::inputs;
            root = cur;
            const std::uint64_t row_addr = std::uint64_t(datums0) + std::uint64_t(cur & 0xffffu) * 12ull + 8ull;
            if (row_addr + 4ull > 0x100000000ull) return Result::inputs;
            const Word obj = read(Word(row_addr), 4u);
            if (!valid || obj > 0xffffffebu) return Result::inputs;
            cur = read(obj + 0x14u, 4u);
            if (!valid) return Result::inputs;
        }
    }

    const Word datums1 = read(table + 0x44u, 4u);
    if (!valid) return Result::inputs;
    const Word idx3 = (root & 0xffffu) * 3u;
    const std::uint64_t root_row = std::uint64_t(datums1) + std::uint64_t(idx3) * 4ull + 8ull;
    if (root_row + 4ull > 0x100000000ull) return Result::inputs;
    const Word root_obj = read(Word(root_row), 4u);
    if (!valid || root_obj > 0xffffffd0u) return Result::inputs;
    const Word w0 = read(root_obj + 0x28u, 4u);
    const Word w1 = read(root_obj + 0x2cu, 4u);
    if (!valid) return Result::inputs;

    if (!o.unwatched(o.receipts, top - stack_bytes, stack_bytes) ||
        !o.unwatched(o.receipts, r.output, 8u))
        return Result::writes;
    {
        using Window = SourceRuntimeNativeWriteWindow;
        const std::array<SourceRuntimeNativeWriteRange, 2> ranges{{
            {top - stack_bytes, stack_bytes},
            {r.output, 8u},
        }};
        Window window(o.bank, ranges, o.serial, {&o.receipts, 1}, Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        o.cursor = r.site;
        if (!window.store(top - 4u, std::as_bytes(std::span(&r.resume, 1)))) std::terminate();
        o.cursor = 0xbc336u;
        if (!window.store(top - 8u, std::as_bytes(std::span(&r.gp[7], 1)))) std::terminate();
        if (r.handle != kNone) {
            o.cursor = 0xbc33fu;
            if (!window.store(top - 12u, std::as_bytes(std::span(&r.gp[6], 1)))) std::terminate();
        }
        o.cursor = 0xbc36eu;
        if (!window.store(r.output, std::as_bytes(std::span(&w0, 1)))) std::terminate();
        o.cursor = 0xbc373u;
        if (!window.store(r.output + 4u, std::as_bytes(std::span(&w1, 1)))) std::terminate();
    }

    s.gp = r.gp;
    s.gp[1] = w0;
    s.gp[2] = w1;
    s.flags.logic(root & 0xffffu, 4);
    s.fp.status = s.fp.word();
    o.cursor = 0xbc377u;
    if (stats) {
        stats->no_handle += r.handle == kNone;
        stats->rooted += steps == 1u;
        stats->chained += steps > 1u;
        stats->stores += (r.handle != kNone) ? 5u : 4u;
    }
    return Result::completed;
}

template<class World> class Scope {
    const Owner owner_;
    const Services &live_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Request r) {
        return static_cast<const Scope *>(p)->invoke(s, r);
    }};
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result = deliver(owner_, s, r, stats);
        if (stats) {
            stats->direct += result == Result::completed;
            stats->inputs += result == Result::inputs;
            stats->writes += result == Result::writes;
        }
        return result == Result::completed;
#else
        return false;
#endif
    }
public:
    Scope(Owner owner, const Services &live, const World &world)
        : owner_(owner), live_(live), world_(world) {
        Provider::current = previous_ ? previous_ : (reference() ? nullptr : &provider_);
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_root_words
