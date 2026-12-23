#pragma once

#include "physics/runtime/native_tu15_frame_hostility_relation.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_hostility_relation {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, target{}, inputs{}, writes{};
    unsigned long long default_rel{}, juggernaut{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame hostility relation: calls=%llu direct=%llu policy=%llu target=%llu "
            "inputs=%llu writes=%llu default=%llu juggernaut=%llu stores=%llu\n",
            calls, direct, policy, target, inputs, writes, default_rel, juggernaut, stores);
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
                "HALO2_REFERENCE_FRAME_HOSTILITY_RELATION", "HALO2_REFERENCE_HOSTILITY",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}

enum class Result { completed, target, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    if (r.method != 0x25bc70u && r.method != 0x198680u) return Result::target;
    const auto top = r.gp[4];
    if (top < 8u || (top & 3u) || top - 8u < o.low || std::uint64_t(top) + 12ull > o.high ||
        std::endian::native != std::endian::little)
        return Result::inputs;

    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    };
    const auto separate = [&, state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        return !overlaps(bytes, state) && !overlaps(bytes, caller) && !overlaps(bytes, pc);
    };

    const auto read = [&](Word address, unsigned width, Bytes guard, bool &valid) -> Word {
        if (!valid || address > 0u - width) {
            valid = false;
            return 0u;
        }
        Bytes field{};
        if (const auto *p = o.bank.direct_page(address, width))
            field = {p->bytes + (address & 4095u), width};
        else
            field = o.bank.try_read_view(address, width).value_or(Bytes{});
        if (field.size() != width || !separate(field) || (!guard.empty() && overlaps(field, guard))) {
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

    using namespace native_object_tick_detail::boundary;
    bool valid = true;
    Registers gp = r.gp;
    auto fl = s.flags;

    if (r.method == 0x25bc70u) {
        // Pure read-only tail call: default_relationship(first, second) -> AL = (u16(first) != u16(second)), RET 8.
        const Word first = read(top + 4u, 2u, Bytes{}, valid);
        const Word second = read(top + 8u, 2u, Bytes{}, valid);
        (void)read(top, 4u, Bytes{}, valid);
        if (!valid) return Result::inputs;

        gp[ecx] = (gp[ecx] & 0xffff0000u) | (first & 0xffffu);
        gp[eax] = fl.logic(0u, 4);
        fl.minus(first & 0xffffu, second & 0xffffu, 2);
        set_low_byte(gp[eax], !fl.zf);
        gp[esp] = top + 12u;

        s.gp = gp;
        s.flags = fl;
        s.fp.status = s.fp.word();
        o.cursor = 0x25bc7fu;
        if (stats) ++stats->default_rel;
        return Result::completed;
    }

    // 0x198680: juggernaut_relationship
    const auto stack = o.bank.try_write_extent(top - 8u, 8u);
    if (!stack || !separate(*stack)) return Result::inputs;

    const Word arg1 = read(top + 4u, 4u, *stack, valid);
    const Word arg2 = read(top + 8u, 4u, *stack, valid);
    (void)read(top, 4u, *stack, valid);
    if (!valid) return Result::inputs;

    gp[ecx] = arg1;
    Word tmp_ebx = arg2;
    fl.minus(gp[ecx] & 0xffffu, tmp_ebx & 0xffffu, 2);

    unsigned pushes = 1u;
    Word exit_pc = 0x198691u;
    if (fl.zf) {
        set_low_byte(gp[eax], fl.logic(0u, 1));
    } else {
        const Word jug_ptr = read(0x51df9cu, 4u, *stack, valid);
        if (!valid || jug_ptr > 0xfffffffcu) return Result::inputs;
        const Word teams = read(jug_ptr + 2u, 2u, *stack, valid);
        if (!valid) return Result::inputs;
        gp[eax] = (jug_ptr & 0xffff0000u) | (teams & 0xffffu);
        fl.logic(gp[eax] & 0xffffu, 2);
        if (fl.zf) {
            set_low_byte(gp[eax], 1u);
            exit_pc = 0x1986a5u;
        } else {
            pushes = 2u;
            gp[edx] = gp[eax] & 0xffffu;
            gp[eax] = fl.shift(1u, gp[ecx] & 0xffu, 4);
            set_low_byte(gp[ecx], tmp_ebx);
            fl.logic(gp[edx] & gp[eax], 4);
            set_low_byte(gp[eax], !fl.zf);
            Word tmp_esi = fl.shift(1u, gp[ecx] & 0xffu, 4);
            fl.logic(gp[edx] & tmp_esi, 4);
            set_low_byte(gp[ecx], !fl.zf);
            set_low_byte(gp[eax], fl.logic((gp[eax] | gp[ecx]) & 0xffu, 1));
            exit_pc = 0x1986cau;
        }
    }

    const Word stack_bytes = 4u * pushes;
    if (!o.unwatched(o.receipts, top - stack_bytes, stack_bytes)) return Result::writes;
    {
        using Window = SourceRuntimeNativeWriteWindow;
        const SourceRuntimeNativeWriteRange range{top - stack_bytes, stack_bytes};
        Window window(o.bank, {&range, 1}, o.serial, {&o.receipts, 1});
        if (!window) return Result::writes;
        o.cursor = 0x198684u;
        if (!window.store(top - 4u, std::as_bytes(std::span(&r.gp[ebx], 1)))) std::terminate();
        if (pushes == 2u) {
            o.cursor = 0x1986b2u;
            if (!window.store(top - 8u, std::as_bytes(std::span(&r.gp[esi], 1)))) std::terminate();
        }
    }

    gp[ebx] = r.gp[ebx];
    gp[esi] = r.gp[esi];
    gp[esp] = top + 12u;
    s.gp = gp;
    s.flags = fl;
    s.fp.status = s.fp.word();
    o.cursor = exit_pc;
    if (stats) {
        ++stats->juggernaut;
        stats->stores += pushes;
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
            stats->target += result == Result::target;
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
} // namespace halo2::native_frame_hostility_relation
