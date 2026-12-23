#pragma once
#include "physics/runtime/native_tu15_collection_polygon.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include <functional>

namespace halo2::native_frame_surface_polygon {
using native_collection_polygon::Plan;
using native_collection_polygon::TransferCounts;
using native_collection_polygon::Word;
using native_collection_polygon::transfers;
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Registers = std::array<Word, 8>;
using Bytes = std::span<const std::byte>;
using Range = SourceRuntimeNativeWriteRange;
using Residue = native_collection_polygon::polygon::Residue;

// Both surface cases are downstream of 1F76A0. The caller has already
// reloaded its buffer and read this particular structure or definition.
// top is ESP after the caller's EDI save, before any outgoing arguments.
struct Arguments {
    Word top, buffer, source, index, key, matrix;
    bool instance;
    Word kind{}, owner{};
    Word entry() const {return top - (instance ? 32u : 24u);}
};

class Grant {
    using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
    using Enter = bool (*)(const Owner &, const Registers &, Arguments, Residue &, TransferCounts *);
    inline static thread_local const Grant *current_{};
    const Grant *previous_ = current_;
    const Owner owner_;
    const void *world_;
    const Validate valid_;
    // Keep the bank and window implementations in the live owner. The
    // independent leaf harnesses have no runtime memory provider.
    const Enter enter_;
    static bool separate(Bytes a, Bytes b) {
        const std::less<const std::byte *> less;
        return !less(a.data(), b.data() + b.size()) || !less(b.data(), a.data() + a.size());
    }
    static Bytes view(const SourceRuntimeMemory &bank, Word at, Word size) {
        if (at > ~0u - size) return {};
        if (const auto *p = bank.direct_page(at, size)) return {p->bytes + (at & 4095u), size};
        const auto bytes = bank.try_read_view(at, size);
        return bytes && bytes->size() == size ? *bytes : Bytes{};
    }
    static bool prepare(const Owner &owner, Arguments a, Plan &plan) {
        // The live parent keeps its own register saves and return. Reject
        // aliases in the retained bank as well as in the source addresses.
        if (std::endian::native != std::endian::little || !a.buffer || (a.top & 3u) ||
            a.top < (a.instance ? 56u : 48u) || plan.entry - 24 < owner.low ||
            std::uint64_t(a.top) + 24u > owner.high) return false;
        const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
        const auto stack = view(owner.bank, plan.entry - 24, a.top - plan.entry + 48);
        const auto shape = view(owner.bank, a.buffer, Plan::max_extent);
        if (stack.empty() || shape.empty() || !separate(stack, shape) ||
            !separate(stack, cursor) || !separate(shape, cursor)) return false;
        const auto field = [&](Word at, auto &out) {
            const auto bytes = view(owner.bank, at, sizeof(out));
            if (bytes.empty() || !separate(stack, bytes) || !separate(shape, bytes) ||
                !separate(cursor, bytes)) return false;
            std::memcpy(&out, bytes.data(), sizeof(out));
            return true;
        };
        if (a.instance) {
            // 1F67C5 consumes the secondary index. 1F67CA and 1F67CD
            // are genuine collision data reads, in this order.
            plan.frame = {0x1f67d9u, 0, 0, 0, a.index, a.key};
            if (a.source > ~0u - 0x33u || !field(a.source + 0x30, plan.frame.owner) ||
                !field(a.source + 0xc, plan.frame.bsp)) return false;
        } else {
            plan.frame = {0x1f7c60u, a.source, a.kind, a.owner, a.index, a.key};
        }
        return plan.prepare_fields(field);
    }
    struct Writes {
        const Owner &owner;
        const Plan &plan;
        bool instance;
        template<class Action>
        bool run(std::array<Range, 3> ranges, Action build) const {
            // The inner callee reuses its first two argument words. Include
            // them in the prefix window instead of claiming them twice.
            ranges[2] = {plan.entry, instance ? 28u : 16u};
            for (const auto &range : ranges)
                if (!owner.unwatched(owner.receipts, range.address, range.bytes)) return false;
            SourceRuntimeNativeWriteWindow window(owner.bank, ranges, owner.serial, std::array{owner.receipts});
            if (!window) return false;
            const auto put = [&](Word offset, Word value) {
                if (!window.store(plan.entry + offset, std::as_bytes(std::span(&value, 1)))) std::terminate();
            };
            if (instance) {
                put(24, 0x1f7d3eu); // 1F7D39, canonical dispatch site 1F3449
                put(20, plan.frame.key);
                put(16, plan.frame.index);
            }
            put(12, plan.frame.owner);
            put(8, plan.frame.type);
            put(4, plan.frame.bsp);
            put(0, plan.frame.address);
            build(window);
            return true;
        }
    };
    static bool enter(const Owner &owner, const Registers &gp, Arguments a, Residue &residue, TransferCounts *stats) {
        Plan plan{a.entry(), a.buffer, a.matrix};
        if (!prepare(owner, a, plan)) {
            if (stats) ++stats->inputs;
            return false;
        }
        if (!plan.build(Writes{owner, plan, a.instance}, gp, residue)) {
            if (stats) ++stats->guarded;
            return false;
        }
        if (stats) {
            ++(a.instance ? stats->instances : stats->structures);
            stats->stores += a.instance ? 7 : 4;
        }
        return true;
    }
public:
    Grant(Owner owner, const void *world, Validate valid)
        : owner_(owner), world_(world), valid_(valid), enter_(enter) {current_ = this;}
    Grant(const Grant &) = delete;
    Grant &operator=(const Grant &) = delete;
    ~Grant() {current_ = previous_;}

    template<class Port>
    static bool submit(Port &port, Arguments a, Residue &residue) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto *grant = current_;
        if (!grant) return false;
        static const bool reference = std::getenv("HALO2_REFERENCE_FRAME_SURFACE_POLYGONS") ||
            native_collection_exchange::reference() || native_collection_exchange::reference_inputs();
        static const bool instance_reference = std::getenv("HALO2_REFERENCE_OBJECT_MOTION_TAIL") ||
            std::getenv("HALO2_VERIFY_OBJECT_MOTION_TAIL");
        if (reference || (a.instance && instance_reference)) return false;
        auto *stats = transfers();
        const auto &owner = grant->owner_;
        const auto &s = port.s;
        const auto *pc = s.live_instruction_cursor();
        std::uint16_t cw, sw;
        asm volatile("fnstcw %0; fnstsw %1" : "=m"(cw), "=m"(sw) :: "memory");
        if (!grant->world_ || !grant->valid_ || !owner.receipts || !owner.unwatched ||
            &s.memory != &owner.bank || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            !s.selected_observation_pcs || s.observe || port.trace || !port.publication.remapped.empty() ||
            s.active_mmx || s.fp.count || s.fp.top || (s.other_flags & 0x400u) || (cw & 63u) != 63u ||
            (sw & 0x8080u) || (_mm_getcsr() & 0xffff1f80u) != 0x1f80u ||
            !s.services.required_owner || !native_required_owner_policy_detail::preserves_instruction_policy(s.services) ||
            !pc || pc->position != &owner.cursor || port.publication.cursor != &owner.cursor ||
            owner.cursor != (a.instance ? 0x1f7d33u : 0x1f7c50u) ||
            port.gp[4] != a.top - (a.instance ? 4u : 8u) ||
            !s.has_literal_service_sites(*pc) || (pc->first_trace && *pc->first_trace) ||
            (pc->second_trace && *pc->second_trace) || !grant->valid_(grant->world_, owner, s.services)) {
            if (stats) ++stats->policy;
            return false;
        }
        return grant->enter_(owner, port.gp, a, residue, stats);
#else
        return false;
#endif
    }
};
} // namespace halo2::native_frame_surface_polygon
