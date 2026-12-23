#pragma once
#include "physics/runtime/native_tu15_collection_exchange.hpp"

namespace halo2::native_collection_closest {
using Word = std::uint32_t;
using Scope = native_collection_exchange::Scope;

// A 2E4FE0 call at 2E52E8. Only the two bodies are consumed before any
// timer or feature service can rebind memory. Input, output and result are
// still live slots at those boundaries, so the receiver reads each in place.
struct Arguments {
    Word agent, result, body_a, body_b, input, output;
};

struct Counts {
    std::uint64_t inactive{}, layout{}, guarded{}, calls{}, loads{}, returns{}, late{};
    ~Counts() {
        if (inactive || layout || guarded || calls)
            std::fprintf(stderr, "native collection 2E4FE0 -> 2F8630 calls=%llu grouped_stores=%llu "
                "body_slots=%llu direct_returns=%llu late_returns=%llu inactive=%llu layout=%llu guarded=%llu\n",
                (unsigned long long)calls, (unsigned long long)(10*calls), (unsigned long long)loads,
                (unsigned long long)returns, (unsigned long long)late, (unsigned long long)inactive,
                (unsigned long long)layout, (unsigned long long)guarded);
    }
};

inline Counts *counts() {
    static const bool enabled = [] {
        const auto *flag = std::getenv("HALO2_NATIVE_COLLECTION_STATS");
        return flag && *flag;
    }();
    if (!enabled) return nullptr;
    static thread_local Counts value;
    return &value;
}

template<class Port>
const Scope *active(Port &port) {
    if (port.trace || !port.publication.remapped.empty() || (_mm_getcsr() & 0x1f80u) != 0x1f80u)
        return nullptr;
    const auto *scope = Scope::for_child(port.s);
    if (!scope || port.publication.cursor != port.s.instruction_cursor->position) return nullptr;
    return scope;
}

// A source view is consumed before any write. Check both address spaces,
// including a second mapping of the same backing bytes.
inline std::span<const std::byte> ordinary(const SourcePhysicsContactMemory &bank, Word start, Word length) {
    if (start > ~0u - (length - 1)) return {};
    if (const auto *page = bank.direct_page(start, length))
        return {page->bytes + (start & 4095u), length};
    const auto view = bank.try_read_view(start, length);
    return view && view->size() == length ? *view : std::span<const std::byte>{};
}

struct Transfer {
    Arguments args;
    Word shape_a{};
    Counts *stats{counts()};

    // At this call T is the caller's aligned ESP. The first CdBody::shape
    // read separates the EBX and ESI saves. It must be ordinary and
    // independent of all ten stores before we combine either save group.
    bool prepare(const SourcePhysicsContactMemory &bank, Word t) {
        using namespace native_world_leaves::closest_point;
        if (std::endian::native != std::endian::little || (t & 15u) || t < 0x200 || t > ~0u - 0x1b ||
            args.result != t + 0x1b) return false;
        const auto frame = ordinary(bank, t - 0x200, 0x200);
        if (frame.empty()) return false;
        const auto field = [&](Word start, Word length) {
            const auto bytes = ordinary(bank, start, length);
            return !bytes.empty() && !native_collection_exchange::overlap(
                bytes.data(), length, frame.data(), 0x200) ? bytes : std::span<const std::byte>{};
        };
        const auto a = field(args.body_a, sizeof(CdBody));
        if (a.empty() || field(args.body_b, sizeof(CdBody)).empty() ||
            field(args.agent, native_world_leaves::convex_pair::plane_distance_offset + 4).empty() ||
            field(args.input, sizeof(CollisionInput)).empty() ||
            field(args.output, sizeof(ClosestPointOutput)).empty() || field(args.result, 1).empty()) return false;
        std::memcpy(&shape_a, a.data() + offsetof(CdBody, shape), sizeof(shape_a));
        return true;
    }

    template<class Port> bool publish(Port &port, Word t) {
        const auto *scope = active(port);
        if (!scope) {
            if (stats) ++stats->inactive;
            return false;
        }
        if (!prepare(port.s.memory, t)) {
            if (stats) ++stats->layout;
            return false;
        }
        // Preserve return address, argument residues and all callee saves.
        // No permission, view or write lease crosses the child invocation.
        const auto &gp = port.gp;
        const std::array<Word, 7> call{gp[5], 0x2e52edu, args.result, args.body_a,
                                       args.body_b, args.input, args.output};
        const std::array<Word, 3> saves{gp[7], gp[6], gp[3]};
        const std::array<SourceRuntimeNativeWriteRange, 2> ranges{{
            {t - 28u, sizeof(call)}, {t - 0x200u, sizeof(saves)}}};
        if (!scope->run(ranges, [&](auto &window) {
                if (!window.store_words(ranges[0].address, call) || !window.store_words(ranges[1].address, saves))
                    throw std::logic_error("2F8630 save area escaped the admitted stack");
            })) {
            if (stats) ++stats->guarded;
            return false;
        }
        if (stats) ++stats->calls;
        return true;
    }

    template<class Port> bool retire(Port &port, Word entry) const {
        // RET 14 ignores the return word. Recheck the live page because the
        // intervening services are allowed to remove or replace the stack.
        if (!active(port) || !port.s.memory.direct_page(entry, 4)) {
            if (stats) ++stats->late;
            return false;
        }
        if (stats) ++stats->returns;
        return true;
    }
};
} // namespace halo2::native_collection_closest
