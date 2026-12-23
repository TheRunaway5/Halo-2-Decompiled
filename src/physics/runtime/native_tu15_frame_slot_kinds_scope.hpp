#pragma once

#include "physics/runtime/native_tu15_frame_slot_kinds.hpp"
#include "physics/runtime/native_tu15_slot_kinds.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <bit>
#include <cstdio>

namespace halo2::native_frame_slot_kinds {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{};
    unsigned long long no_slots{}, walked{}, active{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame slot kinds: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
            "no_slots=%llu walked=%llu active=%llu stores=%llu\n",
            calls, direct, policy, inputs, writes, no_slots, walked, active, stores);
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
                "HALO2_REFERENCE_FRAME_SLOT_KINDS", "HALO2_REFERENCE_WEAPON_RANGES",
                "HALO2_VERIFY_WEAPON_RANGES", "HALO2_REFERENCE_SLOT_KINDS",
                "HALO2_VERIFY_SLOT_KINDS", "HALO2_REFERENCE_FRAME_WORDS",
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

using Branch = native_slot_kinds_detail::Branch;
namespace logic = native_slot_kinds;

enum class Result { completed, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    const auto top = r.gp[4];
    if (top < 12u || (top & 3u) || top - 12u < o.low || top > o.high ||
        r.handle != r.gp[0] || std::endian::native != std::endian::little)
        return Result::inputs;
    const auto stack = o.bank.try_write_extent(top - 12u, 12u);
    if (!stack) return Result::inputs;
    const auto separate = [state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        const std::less<const std::byte *> before;
        const auto disjoint = [&](Bytes v) {
            return !before(bytes.data(), v.data() + v.size()) || !before(v.data(), bytes.data() + bytes.size());
        };
        return disjoint(state) && disjoint(caller) && disjoint(pc);
    };
    if (!separate(*stack)) return Result::inputs;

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
        const std::less<const std::byte *> before;
        if (field.size() != width || !separate(field) ||
            (before(field.data(), stack->data() + 12) && before(stack->data(), field.data() + width))) {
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

    Registers gp = r.gp;
    auto fl = s.flags;
    using namespace native_object_tick_detail::boundary;
    std::uint64_t hit = 0u;

    const Word table = read(native_object_update::globals::object_headers, 4);
    gp[ecx] = table;
    const Word datums = read(table + 0x44u, 4);
    gp[edx] = datums;
    gp[eax] = fl.logic(r.handle & 0xffffu, 4) * 3u;
    const Word object = read(datums + gp[eax] * 4u + 8u, 4);
    gp[ecx] = object;
    const Word tag_handle = read(object, 4);
    gp[eax] = tag_handle;
    const Word instances = read(logic::globals::tag_instances, 4);
    gp[edx] = instances;
    gp[eax] = fl.shift(fl.logic(tag_handle & 0xffffu, 4), logic::instance_shift, 4);
    const Word tag_data = read(gp[eax] + instances + logic::tag_address, 4);
    gp[edi] = tag_data;
    const Word count = read(tag_data + logic::slot_count, 4);
    gp[edx] = count;

    set_low_byte(gp[eax], fl.logic(0u, 1));
    fl.logic(gp[edx], 4);
    const bool positive = !fl.zf && fl.sf == fl.of;
    bool walked = false;
    if (!positive) {
        hit |= std::uint64_t{1} << unsigned(Branch::no_slots);
    } else {
        if (!valid || count > 64u) return Result::inputs;
        walked = true;
        gp[esi] = gp[ecx] + logic::slots;
        for (;;) {
            const Word kind_val = read(gp[esi], 1) & 0xffu;
            set_low_byte(gp[ecx], kind_val);
            bool matched_active = false;
            for (Word ak : logic::active_kinds) {
                fl.minus(kind_val, ak, 1);
                if (fl.zf) {
                    hit |= std::uint64_t{1} << unsigned(Branch::active_kind);
                    matched_active = true;
                    break;
                }
            }
            if (matched_active) {
                set_low_byte(gp[eax], 1u);
            } else {
                fl.minus(kind_val, logic::conditional_kind, 1);
                hit |= std::uint64_t{1} << unsigned(fl.zf ? Branch::conditional_kind : Branch::other_kind);
                if (fl.zf) {
                    const Word cflag = read(tag_data + logic::conditional_flag, 2);
                    fl.minus(cflag & 0xffffu, 0u, 2);
                    if (!fl.zf) set_low_byte(gp[eax], 1u);
                }
            }
            gp[esi] = fl.plus(gp[esi], logic::slot_size, 4);
            gp[edx] = fl.increment(gp[edx], 4, true);
            if (fl.zf) break;
        }
    }
    if (!valid) return Result::inputs;

    const unsigned n = walked ? 3u : 2u;
    const std::array<std::pair<Word, Word>, 3> saves{{
        {r.site, r.resume},
        {0x106255u, r.gp[edi]},
        {0x106266u, r.gp[esi]},
    }};
    if (!o.unwatched(o.receipts, top - 4u * n, 4u * n)) return Result::writes;
    {
        using Window = SourceRuntimeNativeWriteWindow;
        const SourceRuntimeNativeWriteRange range{top - 4u * n, 4u * n};
        Window window(o.bank, {&range, 1}, o.serial, {&o.receipts, 1});
        if (!window) return Result::writes;
        for (unsigned i = 0; i < n; ++i) {
            o.cursor = saves[i].first;
            if (!window.store(top - 4u * (i + 1u), std::as_bytes(std::span(&saves[i].second, 1))))
                std::terminate();
        }
    }
    s.gp = r.gp;
    s.gp[eax] = gp[eax];
    s.gp[ecx] = gp[ecx];
    s.gp[edx] = gp[edx];
    s.flags = fl;
    s.fp.status = s.fp.word();
    o.cursor = 0x10629fu;
    native_slot_kinds_detail::coverage().fetch_or(hit, std::memory_order_relaxed);
    if (stats) {
        stats->no_slots += !walked;
        stats->walked += walked;
        stats->active += (gp[eax] & 0xffu) != 0u;
        stats->stores += n;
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
} // namespace halo2::native_frame_slot_kinds
