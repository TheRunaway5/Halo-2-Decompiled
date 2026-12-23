#pragma once

#include "physics/runtime/native_tu15_frame_light_shape_source.hpp"
#include "pstencil/native_tu15_light_shape_source.hpp"
#include "pstencil/native_tu15_shape_copy.hpp"
#include "pstencil/native_tu15_entry_shape_copy.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_light_shape_source {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{};
    unsigned long long from_def{}, from_entry{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame light shape source: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
            "from_def=%llu from_entry=%llu stores=%llu\n",
            calls, direct, policy, inputs, writes, from_def, from_entry, stores);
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
                "HALO2_REFERENCE_FRAME_LIGHT_SHAPE_SOURCE", "HALO2_REFERENCE_LIGHT_SHAPE_SOURCE",
                "HALO2_VERIFY_LIGHT_SHAPE_SOURCE", "HALO2_REFERENCE_SHAPE_COPY",
                "HALO2_VERIFY_SHAPE_COPY", "HALO2_REFERENCE_ENTRY_SHAPE_COPY",
                "HALO2_VERIFY_ENTRY_SHAPE_COPY", "HALO2_REFERENCE_LIGHT_RECORD",
                "HALO2_VERIFY_LIGHT_RECORD", "HALO2_REFERENCE_FRAME_WORDS",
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

namespace logic = native_light_shape_source;
namespace def_logic = native_shape_copy;
namespace entry_logic = native_entry_shape_copy;
enum class Result { completed, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    constexpr Word kRecordBytes = 31u * 4u;
    const auto top = r.gp[4];
    if (top < 24u || (top & 3u) || top - 24u < o.low || top > o.high ||
        r.handle != r.gp[0] || r.record != r.gp[7] || r.record > 0u - kRecordBytes ||
        std::endian::native != std::endian::little)
        return Result::inputs;

    const auto stack_max = o.bank.try_write_extent(top - 24u, 24u);
    const auto rec_view = o.bank.try_write_extent(r.record, kRecordBytes);
    if (!stack_max || !rec_view) return Result::inputs;

    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    };
    const auto separate = [&, state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        return !overlaps(bytes, state) && !overlaps(bytes, caller) && !overlaps(bytes, pc);
    };
    if (!separate(*stack_max) || !separate(*rec_view) || overlaps(*stack_max, *rec_view))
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
            overlaps(field, *stack_max) || overlaps(field, *rec_view)) {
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

    const Word lights_arr = read(logic::globals::lights, 4u);
    if (!valid || lights_arr > 0xffffffbbu) return Result::inputs;
    const Word light_data = read(lights_arr + logic::datum_data, 4u);
    const Word light_off = logic::light_size * (r.handle & 0xffffu);
    if (!valid || std::uint64_t(light_data) + light_off + 0x20ull > 0x100000000ull) return Result::inputs;
    const Word light_addr = light_data + light_off;
    const Word light_tag = read(light_addr + logic::light::tag, 4u);
    const Word instances = read(logic::globals::tag_instances, 4u);
    const Word tag_off = logic::tag_size * (light_tag & 0xffffu) + logic::tag_data;
    if (!valid || std::uint64_t(instances) + tag_off + 4ull > 0x100000000ull) return Result::inputs;
    const Word def_addr = read(instances + tag_off, 4u);
    const Word marker_val = read(light_addr + logic::light::marker, 4u);
    if (!valid) return Result::inputs;

    bool own = false;
    Word entry_addr = 0u;
    Word cur_esi = r.gp[6];
    if (marker_val != logic::none) {
        const Word structure = read(logic::globals::structure, 4u);
        if (!valid || structure > 0xffffff10u) return Result::inputs;
        const Word entries = read(structure + logic::structure::lights, 4u);
        cur_esi = entries;
        const std::uint64_t eoff = std::uint64_t(logic::entry_size) * marker_val;
        if (!valid || std::uint64_t(entries) + eoff + 0x70ull > 0x100000000ull) return Result::inputs;
        entry_addr = entries + Word(eoff);
        const Word eflags = read(entry_addr + logic::entry::flags, 1u);
        if (!valid) return Result::inputs;
        own = (eflags & logic::entry::own_shape) != 0u;
    }

    std::array<Word, 31> rec{};
    Word final_ecx = 0u, final_edx = r.record;
    auto fl = s.flags;
    bool touched_x0 = false, touched_x1 = false;
    __m128 new_x0{}, new_x1{};
    unsigned child_branch = 0u;

    if (!own) {
        // Inline 0x0c3960 (shape_copy::copy)
        if (def_addr > 0xffffffccu) return Result::inputs;
        const Word kind_raw = read(def_addr + def_logic::source::kind, 2u);
        if (!valid) return Result::inputs;
        const Word kind_val = def_logic::widen16(kind_raw);
        rec[0] = kind_val;
        if (!(kind_val & 0xffffu)) {
            const Word f1 = read(def_addr + def_logic::source::first, 4u);
            const Word f2 = read(def_addr + def_logic::source::second, 4u);
            if (!valid) return Result::inputs;
            rec[1] = f1;
            rec[2] = f2;
            final_ecx = f1;
            final_edx = r.record;
            child_branch = unsigned(native_shape_copy_detail::Branch::simple);
        } else {
            for (unsigned w = 0u; w < def_logic::shape_words; ++w) {
                const Word v = read(def_addr + def_logic::source::shape + 4u * w, 4u);
                if (!valid) return Result::inputs;
                rec[1u + w] = v;
                if ((w & 1u) == 0u) final_ecx = v;
            }
            final_edx = r.record + 4u;
            child_branch = unsigned(native_shape_copy_detail::Branch::shaped);
        }
    } else {
        // Inline 0x0c39b0 (entry_shape_copy::copy)
        if (entry_addr > 0xffffff90u || def_addr > 0xffffffe0u) return Result::inputs;
        const Word kind_raw = read(entry_addr + offsetof(entry_logic::LightEntryLayout, shape_kind), 2u);
        if (!valid) return Result::inputs;
        const Word kind_val = entry_logic::widen16(kind_raw);
        rec[0] = kind_val;
        final_edx = r.record;
        if (!(kind_val & 0xffffu)) {
            const Word primary = read(entry_addr + offsetof(entry_logic::LightEntryLayout, shape_param) + 16u, 4u);
            const Word secondary = read(entry_addr + offsetof(entry_logic::LightEntryLayout, shape_param) + 16u, 4u);
            const Word cur_scale = read(def_addr + offsetof(entry_logic::LightScaleStateLayout, current_scale), 4u);
            const Word neutral = read(entry_logic::neutral_scale_global, 4u);
            if (!valid) return Result::inputs;
            rec[1] = primary;
            rec[2] = secondary;
            final_ecx = primary;
            new_x0 = native_entry_shape_copy_detail::lane0(secondary);
            new_x1 = native_entry_shape_copy_detail::lane0(cur_scale);
            touched_x0 = true;
            touched_x1 = true;
            auto cmp_fl = fl;
            cmp_fl.scalar_compare(new_x1, native_entry_shape_copy_detail::lane0(neutral), true);
            const Word ah = (cmp_fl.bits() | 2u) & 0xffu;
            cmp_fl.logic(ah & 0x44u, 1);
            if (cmp_fl.pf != 0) {
                const Word base_scale = read(def_addr + offsetof(entry_logic::LightScaleStateLayout, base_scale), 4u);
                if (!valid) return Result::inputs;
                new_x1 = _mm_div_ss(new_x1, native_entry_shape_copy_detail::lane0(base_scale));
                new_x1 = native_tu15_leaves::ordered_mul_ss(new_x1, new_x0);
                rec[2] = native_entry_shape_copy_detail::low_bits(new_x1);
                child_branch = unsigned(native_entry_shape_copy_detail::Branch::simple_scaled);
            } else {
                child_branch = unsigned(native_entry_shape_copy_detail::Branch::simple_unscaled);
            }
        } else {
            for (unsigned w = 0u; w < entry_logic::shape_words; ++w) {
                const Word v = read(entry_addr + offsetof(entry_logic::LightEntryLayout, shape_param) + 4u * w, 4u);
                if (!valid) return Result::inputs;
                rec[1u + w] = v;
                if (w & 1u) final_ecx = v;
            }
            child_branch = unsigned(native_entry_shape_copy_detail::Branch::shaped);
        }
    }

    // Post-child kind check in 0x0c3a20 (re-reads rec[0] which is record->kind)
    const Word rec_kind = rec[0];
    // Note: DEC EAX preserves CF! Compute exact CF from the last flag-setting instruction before DEC EAX.
    // Let's track fl accurately:
    // Actually in 0x0c3960/0x0c39b0, let's compute exact flags right before DEC EAX:
    // - 0x0c3960 simple: TEST AX, AX (CF=0)
    // - 0x0c3960 shaped: ADD EDX, 4 at words==0 (from r.record + 4u), then no flag-modifying instructions!
    // - 0x0c39b0 simple_unscaled/scaled: TEST AH, 0x44 (CF=0)
    // - 0x0c39b0 shaped: TEST AX, AX (CF=0)
    fl.cf = false;
    if (!own && child_branch == unsigned(native_shape_copy_detail::Branch::shaped)) {
        (void)fl.plus(r.record, 4u, 4);
    }
    Word final_eax = fl.increment(rec_kind, 4, true);
    if (final_eax != 0u) final_eax = fl.minus(final_eax, 2u, 4);

    unsigned outcome_slot = 2u;
    if (rec_kind == logic::kind::far_cleared) {
        rec[3] = 0u;
        new_x0 = _mm_setzero_ps();
        touched_x0 = true;
        outcome_slot = 0u;
    } else if (rec_kind == logic::kind::near_cleared) {
        rec[1] = 0u;
        new_x0 = _mm_setzero_ps();
        touched_x0 = true;
        outcome_slot = 1u;
    }

    const Word stack_bytes = own ? 20u : 24u;
    if (!o.unwatched(o.receipts, top - stack_bytes, stack_bytes) ||
        !o.unwatched(o.receipts, r.record, kRecordBytes))
        return Result::writes;

    {
        using Window = SourceRuntimeNativeWriteWindow;
        const std::array<SourceRuntimeNativeWriteRange, 2> ranges{{
            {top - stack_bytes, stack_bytes},
            {r.record, kRecordBytes},
        }};
        Window window(o.bank, ranges, o.serial, {&o.receipts, 1}, Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        const auto put = [&](Word pc_val, Word addr, Word val) {
            o.cursor = pc_val;
            if (!window.store(addr, std::as_bytes(std::span(&val, 1)))) std::terminate();
        };
        put(r.site, top - 4u, r.resume);
        put(0xc3a31u, top - 8u, r.gp[3]);
        put(0xc3a54u, top - 12u, r.gp[6]);
        if (!own) {
            put(0xc3a74u, top - 16u, 0xc3a79u);
            put(0xc3960u, top - 20u, cur_esi);
            put(0xc3961u, top - 24u, r.record);
        } else {
            put(0xc3a7fu, top - 16u, 0xc3a84u);
            put(0xc39b0u, top - 20u, r.record);
        }
        o.cursor = own ? 0xc39bau : 0xc396du;
        if (!window.store(r.record, std::as_bytes(std::span(rec)))) std::terminate();
    }

    s.gp = r.gp;
    s.gp[0] = final_eax;
    s.gp[1] = final_ecx;
    s.gp[2] = final_edx;
    if (touched_x0) s.xmm[0] = new_x0;
    if (touched_x1) s.xmm[1] = new_x1;
    s.flags = fl;
    s.fp.status = s.fp.word();
    o.cursor = outcome_slot == 1u ? 0xc3a98u : 0xc3aa1u;

    const unsigned outer_branch = (own ? 3u : 0u) + outcome_slot;
    native_light_shape_source_detail::coverage().fetch_or(std::uint64_t{1} << outer_branch, std::memory_order_relaxed);
    if (!own)
        native_shape_copy_detail::coverage().fetch_or(std::uint64_t{1} << child_branch, std::memory_order_relaxed);
    else
        native_entry_shape_copy_detail::coverage().fetch_or(std::uint64_t{1} << child_branch, std::memory_order_relaxed);

    if (stats) {
        stats->from_def += !own;
        stats->from_entry += own;
        stats->stores += (own ? 6u : 7u);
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
            s.fp.top > 7 || (s.other_flags & 0xcd5u) || (s.other_flags & 0x400u)) {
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
} // namespace halo2::native_frame_light_shape_source
