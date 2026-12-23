#pragma once

#include "physics/runtime/native_tu15_frame_root_point.hpp"
#include "gameplay/objects/native_tu15_root_point.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_instruction_remap_tu15.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_root_point {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{};
    unsigned long long copied{}, no_cluster{}, no_entry{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame root point: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
            "copied=%llu no_cluster=%llu no_entry=%llu stores=%llu\n",
            calls, direct, policy, inputs, writes, copied, no_cluster, no_entry, stores);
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
                "HALO2_REFERENCE_FRAME_ROOT_POINT", "HALO2_REFERENCE_ROOT_POINT",
                "HALO2_VERIFY_ROOT_POINT", "HALO2_REFERENCE_VEHICLE_CONTROLLER",
                "HALO2_REFERENCE_UNIT_CAMERA_POSITION", "HALO2_VERIFY_UNIT_CAMERA_POSITION",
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

namespace logic = native_root_point;
using Branch = native_root_point_detail::Branch;
enum class Result { completed, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    constexpr unsigned kMaxParents = 8u;
    const auto top = r.gp[4];
    if (top < 20u || (top & 3u) || top - 20u < o.low || top > o.high ||
        r.handle != r.gp[0] || r.dst != r.gp[1] || r.dst > 0xfffffff4u ||
        std::endian::native != std::endian::little)
        return Result::inputs;

    const auto stack_max = o.bank.try_write_extent(top - 20u, 20u);
    const auto out_view = o.bank.try_write_extent(r.dst, 12u);
    if (!stack_max || !out_view) return Result::inputs;

    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    };
    const auto separate = [&, state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        return !overlaps(bytes, state) && !overlaps(bytes, caller) && !overlaps(bytes, pc);
    };
    if (!separate(*stack_max) || !separate(*out_view) || overlaps(*stack_max, *out_view))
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
            overlaps(field, *stack_max) || overlaps(field, *out_view)) {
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

    const Word table = read(logic::globals::object_headers, 4u);
    if (!valid || table > 0xffffffbbu) return Result::inputs;

    Word root = logic::none;
    unsigned steps = 0u;
    if (r.handle != logic::none) {
        const Word datums = read(table + logic::datum_data, 4u);
        if (!valid) return Result::inputs;
        Word current = r.handle;
        while (current != logic::none) {
            if (++steps > kMaxParents) return Result::inputs;
            root = current;
            const Word slot_off = logic::header_size * (current & 0xffffu) + logic::header_address;
            if (std::uint64_t(datums) + slot_off + 4ull > 0x100000000ull) return Result::inputs;
            const Word obj = read(datums + slot_off, 4u);
            if (!valid || obj > 0xffffffe8u) return Result::inputs;
            current = read(obj + offsetof(logic::ObjectData, parent), 4u);
            if (!valid) return Result::inputs;
        }
    }

    const Word root_datums = read(table + logic::datum_data, 4u);
    const Word root_slot = logic::header_size * (root & 0xffffu) + logic::header_address;
    if (!valid || std::uint64_t(root_datums) + root_slot + 4ull > 0x100000000ull) return Result::inputs;
    const Word root_obj = read(root_datums + root_slot, 4u);
    if (!valid || root_obj > 0xffffff40u) return Result::inputs;
    const Word cluster_name = read(root_obj + offsetof(logic::ObjectData, cluster), 4u);
    if (!valid) return Result::inputs;

    Branch outcome = Branch::copied;
    Word out_x = 0u, out_y = 0u, out_z = 0u;
    Word final_ecx = 0u, final_edx = 0u;
    auto fl = s.flags;
    bool set_xmm = false;

    if (cluster_name == logic::none) {
        outcome = Branch::no_cluster;
    } else {
        const Word clusters = read(logic::globals::clusters, 4u);
        if (!valid || clusters > 0xffffffbbu) return Result::inputs;
        const Word cdata = read(clusters + logic::datum_data, 4u);
        const Word rec_off = Word(sizeof(logic::ClusterRecord)) * (cluster_name & 0xffffu);
        if (!valid || std::uint64_t(cdata) + rec_off + 0x80ull > 0x100000000ull) return Result::inputs;
        const Word record = cdata + rec_off;
        const Word entry_byte = read(record + logic::cluster::entry_index, 1u);
        const std::int32_t idx = logic::signed_value(logic::widen8(entry_byte));
        const std::int32_t cnt = logic::signed_value(read(record + logic::cluster::count, 4u));
        if (!valid) return Result::inputs;
        if (idx < 0 || idx >= cnt) {
            outcome = Branch::no_entry;
        } else {
            const Word entries = read(record + logic::cluster::entries, 4u);
            const Word entry_off = logic::cluster::entry_size * Word(idx) + logic::entry_link;
            if (!valid || std::uint64_t(entries) + entry_off + 4ull > 0x100000000ull) return Result::inputs;
            const Word link = read(entries + entry_off, 4u);
            if (!valid || link > 0xffffffc0u) return Result::inputs;
            const Word source = read(link + logic::record_link, 4u);
            if (!valid || source > 0xffffff84u) return Result::inputs;
            out_z = read(source + logic::point + 8u, 4u);
            out_y = read(source + logic::point + 4u, 4u);
            out_x = read(source + logic::point, 4u);
            if (!valid) return Result::inputs;
            final_ecx = entries;
            final_edx = link;
            (void)fl.plus(source, logic::point, 4);
            set_xmm = true;
        }
    }

    if (outcome != Branch::copied) {
        // Inline unattached 0x0bbe00 fallback: uses original entry r.handle in EAX!
        if (r.handle == logic::none) return Result::inputs;
        const Word fb_table = read(logic::globals::object_headers, 4u);
        if (!valid || fb_table > 0xffffffbbu) return Result::inputs;
        const Word fb_datums = read(fb_table + logic::datum_data, 4u);
        const Word fb_slot = logic::header_size * (r.handle & 0xffffu) + logic::header_address;
        if (!valid || std::uint64_t(fb_datums) + fb_slot + 4ull > 0x100000000ull) return Result::inputs;
        const Word fb_obj = read(fb_datums + fb_slot, 4u);
        if (!valid || fb_obj > 0xffffff90u) return Result::inputs;
        const Word fb_parent = read(fb_obj + 0x14u, 4u);
        if (!valid || fb_parent != logic::none) return Result::inputs;
        const Word pos_base = fb_obj + 0x64u;
        out_x = read(pos_base, 4u);
        out_y = read(pos_base + 4u, 4u);
        out_z = read(pos_base + 8u, 4u);
        if (!valid) return Result::inputs;
        final_ecx = r.dst;
        final_edx = out_y;
        (void)fl.plus(fb_obj, 0x64u, 4);
    }

    const Word stack_bytes = outcome == Branch::copied ? 16u : 20u;
    if (!o.unwatched(o.receipts, top - stack_bytes, stack_bytes) ||
        !o.unwatched(o.receipts, r.dst, 12u))
        return Result::writes;

    {
        using Window = SourceRuntimeNativeWriteWindow;
        const std::array<SourceRuntimeNativeWriteRange, 2> ranges{{
            {top - stack_bytes, stack_bytes},
            {r.dst, 12u},
        }};
        Window window(o.bank, ranges, o.serial, {&o.receipts, 1}, Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        const auto put = [&](Word pc_val, Word addr, Word val) {
            o.cursor = pc_val;
            if (!window.store(addr, std::as_bytes(std::span(&val, 1)))) std::terminate();
        };
        put(r.site, top - 4u, r.resume);
        put(0xbbf20u, top - 8u, r.gp[3]);
        put(0xbbf27u, top - 12u, r.gp[6]);
        put(0xbbf30u, top - 16u, r.gp[7]);
        if (outcome == Branch::copied) {
            put(0xbbfcbu, r.dst, out_x);
            put(0xbbfceu, r.dst + 4u, out_y);
            put(0xbbfd3u, r.dst + 8u, out_z);
        } else {
            put(0xbbfddu, top - 20u, 0xbbfe2u);
            put(0xbbe24u, r.dst, out_x);
            put(0xbbe29u, r.dst + 4u, out_y);
            put(0xbbe2fu, r.dst + 8u, out_z);
        }
    }

    s.gp = r.gp;
    s.gp[0] = r.dst;
    s.gp[1] = final_ecx;
    s.gp[2] = final_edx;
    if (set_xmm) {
        s.xmm[0] = native_aim_clusters::sse::scalar(out_z);
        s.xmm[1] = native_aim_clusters::sse::scalar(out_y);
    }
    s.flags = fl;
    s.fp.status = s.fp.word();
    o.cursor = outcome == Branch::copied ? 0xbbfdcu : 0xbbfe7u;

    std::uint64_t cov = std::uint64_t{1} << unsigned(outcome);
    if (steps > 1u) cov |= std::uint64_t{1} << unsigned(Branch::walked_parents);
    native_root_point_detail::coverage().fetch_or(cov, std::memory_order_relaxed);
    if (stats) {
        stats->copied += outcome == Branch::copied;
        stats->no_cluster += outcome == Branch::no_cluster;
        stats->no_entry += outcome == Branch::no_entry;
        stats->stores += (outcome == Branch::copied ? 7u : 8u);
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
    bool admit_remapped(const State &s, const Request &r) const {
        static const bool ref_remap = [] {
            const auto *p = std::getenv("HALO2_REFERENCE_PHANTOM_REMAP");
            return p && *p;
        }();
        if (ref_remap || r.site < r.observed_site) return false;
        const auto *map = s.services.instruction.target<PhysicsInstructionRemapTu15>();
        const auto *pc = map && map->source == &live_ ? map->live_cursor() : nullptr;
        const std::array<Word, 1> sites{r.observed_site};
        if (!pc || pc->position != &owner_.cursor || !map->covers(sites, r.site - r.observed_site) ||
            (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
            &s.memory != &owner_.bank || s.observe || s.active_mmx || s.fp.count != 0 ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            !s.services.required_owner || !live_.required_owner || !owner_.receipts || !owner_.unwatched ||
            world_.execution_depth != 1 || world_.nested_caller_frame || !world_.vehicle_input_resets.empty() ||
            !World::valid_frame_transfer(&world_, owner_, live_) ||
            !native_required_owner_policy_detail::preserves_instruction_policy(live_))
            return false;
        const auto entry = native_motion_transfer::controls();
        std::uint16_t status{};
        asm volatile("fnstsw %0" : "=m"(status) :: "memory");
        return (entry.x87_control_word & 63u) == 63u && (entry.mxcsr & 0x1f80u) == 0x1f80u && !(status & 0x80u);
    }
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const bool direct_ok = r.cursor && r.site == r.observed_site &&
            native_motion_transfer::admit(world_, owner_, live_, s, r.cursor);
        if ((!direct_ok && !admit_remapped(s, r)) ||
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
} // namespace halo2::native_frame_root_point
