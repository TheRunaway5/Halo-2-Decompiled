#pragma once

#include "physics/runtime/native_tu15_frame_unit_override.hpp"
#include "physics/runtime/native_tu15_unit_override.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <bit>
#include <cstdio>

namespace halo2::native_frame_unit_override {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{};
    unsigned long long other_state{}, inactive{}, clear{}, on{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unit override: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
            "other_state=%llu inactive=%llu clear=%llu on=%llu stores=%llu\n",
            calls, direct, policy, inputs, writes, other_state, inactive, clear, on, stores);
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
                "HALO2_REFERENCE_FRAME_UNIT_OVERRIDE", "HALO2_REFERENCE_UNIT_CAMERA_POSITION",
                "HALO2_VERIFY_UNIT_CAMERA_POSITION", "HALO2_REFERENCE_SMALL_QUERIES",
                "HALO2_VERIFY_SMALL_QUERIES", "HALO2_REFERENCE_FRAME_WORDS",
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

using Access = native_small_queries::unit_override::Access;
using Branch = native_unit_override_detail::Branch;

enum class Result { completed, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    const auto top = r.gp[4];
    if (top < 4u || (top & 3u) || top - 4u < o.low || top > o.high ||
        r.handle != r.gp[0] || std::endian::native != std::endian::little)
        return Result::inputs;
    const auto stack = o.bank.try_write_extent(top - 4u, 4u);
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
            (before(field.data(), stack->data() + 4) && before(stack->data(), field.data() + width))) {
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
    const Word table = read(native_small_queries::globals::object_headers, 4);
    gp[ecx] = table;
    const Word datums = read(table + 0x44u, 4);
    gp[edx] = datums;
    gp[eax] = fl.logic(r.handle & 0xffffu, 4) * 3u;
    const Word unit = read(datums + 12u * (r.handle & 0xffffu) + 8u, 4);
    gp[ecx] = unit;
    const Word state_byte = read(unit + 0x3dcu, 1);
    set_low_byte(gp[edx], state_byte);
    set_low_byte(gp[eax], fl.logic(0u, 1));
    fl.minus(state_byte & 0xffu, native_small_queries::unit_override::override_state, 1);

    Branch branch = Branch::other_state;
    if ((state_byte & 0xffu) == native_small_queries::unit_override::override_state) {
        const Word active_byte = read(unit + 0x3f8u, 1);
        set_low_byte(gp[edx], active_byte);
        fl.logic(active_byte & 0xffu, 1);
        if (!(active_byte & 0xffu)) {
            branch = Branch::inactive;
        } else {
            const Word bits = read(unit + 0x348u, 2);
            gp[ecx] = fl.right(bits & 0xffffu, native_small_queries::unit_override::override_bit, 4, false);
            fl.logic(gp[ecx] & 1u, 1);
            if (gp[ecx] & 1u) {
                set_low_byte(gp[eax], 1u);
                branch = Branch::on;
            } else {
                branch = Branch::clear;
            }
        }
    }
    if (!valid) return Result::inputs;
    if (!o.unwatched(o.receipts, top - 4u, 4u)) return Result::writes;
    {
        using Window = SourceRuntimeNativeWriteWindow;
        const SourceRuntimeNativeWriteRange range{top - 4u, 4u};
        Window window(o.bank, {&range, 1}, o.serial, {&o.receipts, 1});
        if (!window) return Result::writes;
        o.cursor = r.site;
        if (!window.store(top - 4u, std::as_bytes(std::span(&r.resume, 1)))) std::terminate();
    }
    s.gp = gp;
    s.flags = fl;
    s.fp.status = s.fp.word();
    o.cursor = 0xe334du;
    native_unit_override_detail::coverage().fetch_or(std::uint64_t{1} << unsigned(branch), std::memory_order_relaxed);
    if (stats) {
        stats->other_state += branch == Branch::other_state;
        stats->inactive += branch == Branch::inactive;
        stats->clear += branch == Branch::clear;
        stats->on += branch == Branch::on;
        ++stats->stores;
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
} // namespace halo2::native_frame_unit_override
