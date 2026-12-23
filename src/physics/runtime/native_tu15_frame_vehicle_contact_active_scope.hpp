#pragma once

#include "physics/runtime/native_tu15_frame_vehicle_contact_active.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_vehicle_contact_active {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{};
    unsigned long long idle{}, active_yes{}, active_no{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame vehicle contact active: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
            "idle=%llu active_yes=%llu active_no=%llu stores=%llu\n",
            calls, direct, policy, inputs, writes, idle, active_yes, active_no, stores);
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
                "HALO2_REFERENCE_FRAME_VEHICLE_CONTACT_ACTIVE", "HALO2_REFERENCE_UNIT_UPDATES",
                "HALO2_VERIFY_UNIT_UPDATES", "HALO2_REFERENCE_FRAME_WORDS",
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
    const auto top = r.gp[4];
    if (r.handle != r.gp[0] || top < 4u || (top & 3u) || top - 4u < o.low || top > o.high ||
        std::endian::native != std::endian::little)
        return Result::inputs;

    const auto stack = o.bank.try_write_extent(top - 4u, 4u);
    if (!stack) return Result::inputs;

    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    };
    const auto separate = [&, state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        return !overlaps(bytes, state) && !overlaps(bytes, caller) && !overlaps(bytes, pc);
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
        if (field.size() != width || !separate(field) || overlaps(field, *stack)) {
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
    const Word datums = read(table + 0x44u, 4u);
    const Word row_idx3 = (r.handle & 0xffffu) * 3u;
    if (!valid || std::uint64_t(datums) + std::uint64_t(row_idx3) * 4ull + 12ull > 0x100000000ull)
        return Result::inputs;
    const Word obj = read(datums + row_idx3 * 4u + 8u, 4u);
    if (!valid || obj > 0xfffffca0u) return Result::inputs;

    const Word state0 = read(obj + 0x350u, 1u);
    if (!valid) return Result::inputs;

    Word out_eax = (row_idx3 & 0xffffff00u);
    Word out_ecx = obj;
    Word out_edx = (datums & 0xffffff00u) | (state0 & 0xffu);
    auto fl = s.flags;
    fl.logic(0u, 1);
    fl.logic(state0 & 0xffu, 1);

    Word exit_pc = 0xf68bcu;
    bool update_xmm = false;
    __m128 new_x0{}, new_x1{};
    int kind = 0; // 0 = idle, 1 = active_yes, 2 = active_no

    if (!fl.zf) {
        const Word ticks = read(obj + 0x351u, 1u);
        const Word state1 = read(obj + 0x350u, 1u);
        const Word gtime = read(0x51df54u, 4u);
        if (!valid || gtime > 0xfffffff7u) return Result::inputs;
        const Word dt_bits = read(gtime + 4u, 4u);
        if (!valid) return Result::inputs;

        out_eax = ticks;
        out_ecx = (obj & 0xffffff00u) | (state1 & 0xffu);
        out_edx = gtime;
        fl.logic(state1 & 0xffu, 1);

        new_x1 = _mm_cvtsi32_ss(s.xmm[1], std::int32_t(ticks));
        new_x1 = _mm_mul_ss(new_x1, _mm_set_ss(std::bit_cast<float>(dt_bits)));
        update_xmm = true;

        if (fl.cf || fl.zf) {
            new_x0 = _mm_setzero_ps();
        } else {
            fl.minus(state1 & 0xffu, 2u, 1);
            if (fl.cf || fl.zf) {
                const Word thresh = read(0x473e20u, 4u);
                if (!valid) return Result::inputs;
                new_x0 = _mm_set_ss(std::bit_cast<float>(thresh));
            } else {
                fl.minus(state1 & 0xffu, 3u, 1);
                if (fl.zf) {
                    const Word thresh = read(0x473e1cu, 4u);
                    if (!valid) return Result::inputs;
                    new_x0 = _mm_set_ss(std::bit_cast<float>(thresh));
                } else {
                    new_x0 = _mm_setzero_ps();
                }
            }
        }
        fl.scalar_compare(new_x0, new_x1, false);
        if (!fl.cf && !fl.zf) {
            out_eax = (out_eax & 0xffffff00u) | 1u;
            exit_pc = 0xf68b9u;
            kind = 1;
        } else {
            out_eax = out_eax & 0xffffff00u;
            fl.logic(0u, 1);
            exit_pc = 0xf68bcu;
            kind = 2;
        }
    }

    if (!o.unwatched(o.receipts, top - 4u, 4u)) return Result::writes;
    {
        using Window = SourceRuntimeNativeWriteWindow;
        const SourceRuntimeNativeWriteRange range{top - 4u, 4u};
        Window window(o.bank, {&range, 1}, o.serial, {&o.receipts, 1}, Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        o.cursor = r.site;
        if (!window.store(top - 4u, std::as_bytes(std::span(&r.resume, 1)))) std::terminate();
    }

    s.gp = r.gp;
    s.gp[0] = out_eax;
    s.gp[1] = out_ecx;
    s.gp[2] = out_edx;
    s.flags = fl;
    if (update_xmm) {
        s.xmm[0] = new_x0;
        s.xmm[1] = new_x1;
    }
    s.fp.status = s.fp.word();
    o.cursor = exit_pc;
    if (stats) {
        stats->idle += kind == 0;
        stats->active_yes += kind == 1;
        stats->active_no += kind == 2;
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
} // namespace halo2::native_frame_vehicle_contact_active
