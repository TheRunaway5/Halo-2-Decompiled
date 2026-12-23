#pragma once

#include "physics/runtime/native_tu15_frame_resource_resident.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "rendering/models/source_model_inline_cpu_bitmap_tu15.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_resource_resident {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, non_resident{}, inputs{}, writes{};
    unsigned long long depth1{}, depth2{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame resource resident: calls=%llu direct=%llu policy=%llu non_resident=%llu "
            "inputs=%llu writes=%llu depth1=%llu depth2=%llu stores=%llu\n",
            calls, direct, policy, non_resident, inputs, writes, depth1, depth2, stores);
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
                "HALO2_REFERENCE_FRAME_RESOURCE_RESIDENT", "HALO2_REFERENCE_GEOMETRY_RESOURCE",
                "HALO2_REFERENCE_POINT_SURFACE", "HALO2_VERIFY_POINT_SURFACE",
                "HALO2_REFERENCE_OBJECT_POINT_SURFACE", "HALO2_VERIFY_OBJECT_POINT_SURFACE",
                "HALO2_REFERENCE_MODEL_BITMAP", "HALO2_REFERENCE_FRAME_WORDS",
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

enum class Result { completed, non_resident, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Word high_limit, Counts *stats) {
    const auto top = r.gp[4];
    if (top < 20u || (top & 3u) || top - 20u < o.low || top > high_limit ||
        r.header != r.gp[1] || std::endian::native != std::endian::little)
        return Result::inputs;

    const auto ret_slot = o.bank.try_write_extent(top - 4u, 4u);
    const auto edi_slot = o.bank.try_write_extent(top - 20u, 4u);
    if (!ret_slot || !edi_slot) return Result::inputs;

    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    };
    const auto separate = [&, state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        return !overlaps(bytes, state) && !overlaps(bytes, caller) && !overlaps(bytes, pc);
    };
    if (!separate(*ret_slot) || !separate(*edi_slot) || overlaps(*ret_slot, *edi_slot))
        return Result::inputs;

    std::array<Bytes, 8> read_views{};
    unsigned read_count = 0u;
    bool valid = true;
    const auto read = [&](Word address, unsigned width) -> Word {
        if (!valid || address > 0u - width || read_count >= read_views.size()) {
            valid = false;
            return 0u;
        }
        Bytes field{};
        if (const auto *p = o.bank.direct_page(address, width))
            field = {p->bytes + (address & 4095u), width};
        else
            field = o.bank.try_read_view(address, width).value_or(Bytes{});
        if (field.size() != width || !separate(field) ||
            overlaps(field, *ret_slot) || overlaps(field, *edi_slot)) {
            valid = false;
            return 0u;
        }
        read_views[read_count++] = field;
        Word value{};
        std::memcpy(&value, field.data(), width);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        execution_accounting::RequiredCall::copied(o.bank, address, width);
#endif
        return value;
    };

    if (r.header > 0xffffffdcu) return Result::inputs;
    const Word ready = read(r.header + 0x1eu, 1u);
    if (!valid) return Result::inputs;
    if ((ready & 0xffu) == 0u) return Result::non_resident;

    const Word index = read(r.header + 0x20u, 2u) & 0xffffu;
    const Word cache = read(0x4f2d6cu, 4u);
    if (!valid || cache > 0xffffff98u) return Result::inputs;
    const Word records = read(cache + 0x64u, 4u);
    const Word age = read(cache + 0x38u, 4u);
    if (!valid || records > 0xffffffb8u) return Result::inputs;
    const Word rows = read(records + 0x44u, 4u);
    if (!valid) return Result::inputs;

    const std::uint64_t age_offset = std::uint64_t(index) * 24ull + 20ull;
    if (std::uint64_t(rows) + age_offset + 4ull > 0x100000000ull) return Result::inputs;
    const Word target = rows + Word(age_offset);
    const auto age_slot = o.bank.try_write_extent(target, 4u);
    if (!age_slot || !separate(*age_slot) || overlaps(*age_slot, *ret_slot) || overlaps(*age_slot, *edi_slot))
        return Result::inputs;
    for (unsigned i = 0; i < read_count; ++i)
        if (overlaps(*age_slot, read_views[i])) return Result::inputs;

    if (!o.unwatched(o.receipts, top - 4u, 4u) ||
        !o.unwatched(o.receipts, top - 20u, 4u) ||
        !o.unwatched(o.receipts, target, 4u))
        return Result::writes;

    {
        using Window = SourceRuntimeNativeWriteWindow;
        const std::array<SourceRuntimeNativeWriteRange, 3> ranges{{
            {top - 4u, 4u},
            {top - 20u, 4u},
            {target, 4u},
        }};
        Window window(o.bank, ranges, o.serial, {&o.receipts, 1}, Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        o.cursor = r.site;
        if (!window.store(top - 4u, std::as_bytes(std::span(&r.resume, 1)))) std::terminate();
        o.cursor = 0x130983u;
        if (!window.store(top - 20u, std::as_bytes(std::span(&r.gp[7], 1)))) std::terminate();
        o.cursor = 0x1309a8u;
        if (!window.store(target, std::as_bytes(std::span(&age, 1)))) std::terminate();
    }

    s.gp = r.gp;
    s.gp[0] = (age & 0xffffff00u) | 1u;
    s.gp[1] = index * 3u;
    s.gp[2] = rows;
    (void)s.flags.plus(top - 16u, 12u, 4);
    s.fp.status = s.fp.word();
    o.cursor = 0x1309b2u;
    if (stats) stats->stores += 3u;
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
    bool admit_nested(const State &s, Word *cursor, bool &nested, Word &high_limit) const {
        const auto *pc = s.live_instruction_cursor();
        const bool same_bank_and_services = (&s.memory == &owner_.bank && &s.services == &live_ &&
                                             s.immutable_cursor.cursor == &live_.instruction_cursor);
        const bool routed_model = !same_bank_and_services &&
            private_cpu_bitmap::BitmapInstructions::routes_probe(s.memory, s.services, owner_.bank, live_);
        if (!same_bank_and_services && !routed_model) return false;
        if (s.observe || s.active_mmx || s.fp.count != 0 ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            cursor != &owner_.cursor || !pc || pc->position != cursor ||
            !s.has_literal_service_sites(*pc) ||
            (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
            !live_.instruction || !live_.instruction_cursor.callback_type ||
            live_.instruction_cursor.executor != std::this_thread::get_id() ||
            live_.instruction.target_type() != *live_.instruction_cursor.callback_type ||
            !live_.required_owner || !owner_.receipts || !owner_.unwatched ||
            !world_.vehicle_input_resets.empty() ||
            !World::valid_frame_transfer(&world_, owner_, live_) ||
            !native_required_owner_policy_detail::preserves_instruction_policy(live_))
            return false;
        if (world_.execution_depth == 1 && !world_.nested_caller_frame) {
            nested = false;
            high_limit = owner_.high;
        } else if (world_.execution_depth == 2 && world_.nested_caller_frame) {
            nested = true;
            high_limit = std::min(owner_.high, world_.nested_caller_frame->first);
        } else {
            return false;
        }
        const auto entry = native_motion_transfer::controls();
        std::uint16_t status{};
        asm volatile("fnstsw %0" : "=m"(status) :: "memory");
        return (entry.x87_control_word & 63u) == 63u && (entry.mxcsr & 0x1f80u) == 0x1f80u && !(status & 0x80u);
    }
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        bool nested = false;
        Word high_limit = owner_.high;
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor)) {
            if (!admit_nested(s, r.cursor, nested, high_limit)) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        if (s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result = deliver(owner_, s, r, high_limit, stats);
        if (stats) {
            stats->direct += result == Result::completed;
            stats->non_resident += result == Result::non_resident;
            stats->inputs += result == Result::inputs;
            stats->writes += result == Result::writes;
            if (result == Result::completed) {
                stats->depth1 += !nested;
                stats->depth2 += nested;
            }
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
} // namespace halo2::native_frame_resource_resident
