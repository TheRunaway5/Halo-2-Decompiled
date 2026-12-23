#pragma once

#include "physics/runtime/native_tu15_frame_item_notice.hpp"
#include "gameplay/objects/native_tu15_item_notice.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_instruction_remap_tu15.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <array>
#include <bit>
#include <cstdio>

namespace halo2::native_frame_item_notice {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{};
    unsigned long long quiet{}, empty{}, noticed{}, items{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame item notice: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
            "quiet=%llu empty=%llu noticed=%llu items=%llu stores=%llu\n",
            calls, direct, policy, inputs, writes, quiet, empty, noticed, items, stores);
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
                "HALO2_REFERENCE_FRAME_ITEM_NOTICE", "HALO2_REFERENCE_FRAME_ITEM_DETACH",
                "HALO2_REFERENCE_ITEM_NOTICE", "HALO2_VERIFY_ITEM_NOTICE",
                "HALO2_REFERENCE_COMPONENT_UPDATES", "HALO2_REFERENCE_VEHICLE_COMPONENT_UPDATES",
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

using Branch = native_item_notice_detail::Branch;
namespace logic = native_item_notice;

enum class Result { completed, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    const auto top = r.gp[4];
    constexpr Word kMaxStackBytes = 40u;
    if (top < kMaxStackBytes || (top & 3u) || top - kMaxStackBytes < o.low || top > o.high ||
        r.record != r.gp[6] || std::endian::native != std::endian::little)
        return Result::inputs;
    const auto stack = o.bank.try_write_extent(top - kMaxStackBytes, kMaxStackBytes);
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

    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    };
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

    Registers gp = r.gp;
    auto fl = s.flags;
    using namespace native_object_tick_detail::boundary;

    const Word flag_word = read(r.record + logic::record::flags, 4);
    gp[eax] = flag_word >> 5u;
    fl.logic(gp[eax] & 1u, 1);

    Branch branch = Branch::quiet;
    Word stack_used = 4u;
    constexpr unsigned kMaxItems = 32u;
    struct ItemStep {
        Word body;
        Word world;
        bool absent;
    };
    std::array<ItemStep, kMaxItems> steps{};
    unsigned item_count = 0u;

    if (flag_word & logic::noticed) {
        const Word count_val = read(r.record + logic::record::count, 4);
        gp[eax] = count_val;
        fl.logic(count_val, 4);
        if (std::int32_t(count_val) <= 0) {
            branch = Branch::empty;
            stack_used = 8u;
        } else {
            if (!valid || count_val > kMaxItems) return Result::inputs;
            branch = Branch::noticed;
            stack_used = 20u;
            Word idx = 0u;
            Word offset = 0u;
            for (unsigned i = 0; i < count_val; ++i) {
                const Word items_ptr = read(r.record + logic::record::items, 4);
                const Word body = read(items_ptr + offset + logic::item_target, 4);
                // Validate 0x315CB0 (item_detach) read-only fast path:
                const Word world = read(body + 8u, 4);
                bool absent = false;
                Word item_ecx = world;
                if (world != 0u) {
                    const Word wcount = read(world + 0x10cu, 4);
                    if (std::int32_t(wcount) > 0) {
                        if (!valid || wcount > 4096u) return Result::inputs;
                        const Word wtable = read(world + 0x108u, 4);
                        for (Word k = 0; k < wcount; ++k) {
                            if (read(wtable + k * 4u, 4) == body) return Result::inputs;
                        }
                        absent = true;
                        if (stack_used < 40u) stack_used = 40u;
                    } else {
                        if (stack_used < 36u) stack_used = 36u;
                    }
                    const Word island = read(body + 0x44u, 4);
                    const Word active = read(island + 0x29u, 1) & 0xffu;
                    if (!active) {
                        const Word island_idx = read(island + 0x24u, 4);
                        if (island_idx != 0xffffffffu) return Result::inputs;
                    }
                    item_ecx = (world & 0xffffff00u) | active;
                }
                if (!valid) return Result::inputs;
                steps[item_count++] = {body, world, absent};
                gp[ecx] = item_ecx;
                const Word count_again = read(r.record + logic::record::count, 4);
                gp[eax] = count_again;
                idx = fl.increment(idx, 4, false);
                offset = fl.plus(offset, logic::item_size, 4);
                fl.minus(idx, count_again, 4);
            }
        }
    }
    if (!valid) return Result::inputs;
    if (!o.unwatched(o.receipts, top - stack_used, stack_used)) return Result::writes;

    unsigned store_count = 0u;
    {
        using Window = SourceRuntimeNativeWriteWindow;
        const SourceRuntimeNativeWriteRange range{top - stack_used, stack_used};
        Window window(o.bank, {&range, 1}, o.serial, {&o.receipts, 1});
        if (!window) return Result::writes;
        const auto put = [&](Word pc, Word offset_from_top, Word val) {
            o.cursor = pc;
            if (!window.store(top - offset_from_top, std::as_bytes(std::span(&val, 1))))
                std::terminate();
            ++store_count;
        };
        put(r.site, 4u, r.resume);
        if (branch != Branch::quiet) {
            put(0x1d9f1du, 8u, r.gp[edi]);
            if (branch == Branch::noticed) {
                put(0x1d9f24u, 12u, r.gp[ebx]);
                for (unsigned i = 0; i < item_count; ++i) {
                    put(0x1d9f37u, 16u, 0x1d9f3cu);
                    put(0x315cb0u, 20u, r.gp[esi]);
                    if (steps[i].world != 0u) {
                        put(0x315cbau, 24u, steps[i].body);
                        put(0x315cbbu, 28u, 0x315cc0u);
                        put(0x3165d0u, 32u, Word(i) * logic::item_size);
                        put(0x3165d1u, 36u, steps[i].body);
                        if (steps[i].absent) put(0x3165e4u, 40u, Word(i));
                    }
                }
            }
        }
    }
    s.gp = r.gp;
    s.gp[eax] = gp[eax];
    if (branch == Branch::noticed) s.gp[ecx] = gp[ecx];
    s.flags = fl;
    s.fp.status = s.fp.word();
    o.cursor = 0x1d9f49u;
    auto &cov = native_item_notice_detail::coverage();
    cov.fetch_or(std::uint64_t{1} << unsigned(branch), std::memory_order_relaxed);
    native_item_notice_detail::summary().hit = cov.load();
    if (stats) {
        stats->quiet += branch == Branch::quiet;
        stats->empty += branch == Branch::empty;
        stats->noticed += branch == Branch::noticed;
        stats->items += item_count;
        stats->stores += store_count;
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
            world_.body_pose_publication_active ||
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
} // namespace halo2::native_frame_item_notice
