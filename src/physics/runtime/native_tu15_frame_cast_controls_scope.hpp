#pragma once
#include "physics/runtime/native_tu15_frame_cast_controls.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>

namespace halo2::native_frame_cast_controls {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Window = SourceRuntimeNativeWriteWindow;
using Range = SourceRuntimeNativeWriteRange;

inline bool reference() {
    static const bool enabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_CAST_CONTROLS", "HALO2_REFERENCE_WORLD_FLOAT_CONTROLS",
                "HALO2_REFERENCE_HAVOK_SWEPT_SPHERE_CAST", "HALO2_VERIFY_HAVOK_SWEPT_SPHERE_CAST"})
            if (const auto *v = std::getenv(key); v && *v) return true;
        return native_motion_transfer::reference();
    }();
    return enabled;
}

struct Counts {
    unsigned long long calls{}, mask{}, restore{}, invalid{}, stores{}, policy{}, inputs{}, writes{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native cast controls: calls=%llu mask=%llu restore=%llu invalid=%llu "
            "stores=%llu policy=%llu inputs=%llu writes=%llu\n", calls, mask, restore, invalid,
            stores, policy, inputs, writes);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// 32B26C/32B2FE for the two masks at 1857A6 and 185800. In both cases
// every exception is masked. The first call preserves precision, rounding
// and infinity control. Decoding precision 01 leaves both CRT bits clear,
// which re-encodes as 11. The second call replaces the entire policy.
struct Control {
    Word policy, raw;
    static Control select(Phase phase, Word previous) {
        if (phase == Phase::restore) return {0x9001fu, 0x23fu};
        const Word precision = previous & 0x300u;
        const Word decoded = !precision ? 0x20000u : precision == 0x200u ? 0x10000u : 0;
        const Word encoded = precision == 0x100u ? 0x300u : precision;
        return {0x8001fu | decoded | ((previous & 0xc00u) >> 2) | ((previous & 0x1000u) << 6),
                0x3fu | encoded | (previous & 0x1c00u)};
    }
};

// Preserve the observable CRT stack stores. No instruction consumes the
// values saved on the stack as host arguments, locals or return addresses.
template<class Store>
bool run(State &s, Registers &gp, Flags &flags, Phase phase, Store store) {
    const Word top = gp[4];
    const bool restore = phase == Phase::restore;
    Word saved_ecx = gp[1];
    bool invalid = false;
    if (restore) {
        store(0x1857fbu, top-4, 0x185800u);
        store(0x32b3c5u, top-8, saved_ecx);
        const auto status = s.fp.word();
        store(0x32b3c6u, top-8, status);
        asm volatile("fnclex" ::: "memory");
        s.fp.status &= 0x7f00u;
        // Two POP ECX instructions return the original upper half and
        // the status bits written by FNSTSW. The next PUSH ECX sees both.
        saved_ecx = (saved_ecx & 0xffff0000u) | status;
        store(0x32b3cbu, top-12, saved_ecx);
        store(0x32b3ceu, top-16, 0x32b3d3u);
        invalid = (status & 1u) != 0;
        if (invalid) store(0x32b397u, top-20, 0x10u);
        store(0x185800u, top-4, 0xfffffu);
        store(0x185805u, top-8, 0x9001fu);
        store(0x18580au, top-12, 0x18580fu);
    } else {
        Word z;
        std::memcpy(&z, &s.xmm[4], sizeof z);
        store(0x1857a6u, top-4, 0x8001fu);
        store(0x1857abu, top-8, 0x9001fu);
        store(0x1857b0u, top+56, z);
        store(0x1857b6u, top-12, 0x1857bbu);
    }
    store(0x32b3d6u, top-16, gp[5]);
    store(0x32b3d9u, top-20, saved_ecx);
    store(0x32b3dau, top-24, gp[3]);
    std::uint16_t previous;
    asm volatile("fwait\n\tfnstcw %0" : "=m"(previous) :: "memory");
    store(0x32b3dcu, top-20, previous);
    store(0x32b3e2u, top-28, 0x32b3e7u);
    // Admission proves all exception masks, including invalid operation.
    store(0x32b273u, top-32, 0x10u);
    store(0x32b2a0u, top-32, top-16);
    store(0x32b2a4u, top-36, gp[6]);
    store(0x32b2aeu, top-40, gp[7]);
    store(0x32b3f8u, top-28, 0x32b3fdu);
    store(0x32b33au, top-32, gp[6]);
    const auto selected = Control::select(phase, previous);
    store(0x32b3fdu, top-4, selected.raw);
    const auto requested = std::uint16_t(selected.raw);
    asm volatile("fldcw %0" :: "m"(requested) : "memory");
    gp[0] = selected.policy;
    gp[1] = selected.policy & 0x30000u;
    gp[2] = 0x300u;
    gp[4] = top-8;
    // 32B37D TEST is final unless 32B386 OR publishes the new flags.
    flags.logic((selected.policy & 0x40000u) ? selected.raw : 0u, 4);
    s.gp = gp;
    s.flags = flags;
    s.fp.status = s.fp.word();
    return invalid;
}
#endif

template<class World> class Scope {
    const Owner owner;
    const Services &services;
    World &world;
    const Provider *previous = Provider::current;
    const Provider provider{this, [](const void *self, State &s, Word *pc, Registers &gp, Flags &flags, Phase phase) {
        return static_cast<const Scope *>(self)->invoke(s, pc, gp, flags, phase);
    }};

    bool invoke(State &s, Word *pc, Registers &gp, Flags &flags, Phase phase) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto decline = [&](auto reason) {
            if (stats) ++(stats->*reason);
            return false;
        };
        if (!native_motion_transfer::admit(world, owner, services, s, pc) ||
            std::endian::native != std::endian::little) return decline(&Counts::policy);

        const bool enter = phase == Phase::mask;
        const Word top = gp[4];
        if ((top & 15u) || top < 40u || top-40 < owner.low ||
            std::uint64_t(top) + (enter ? 60u : 0u) > owner.high) return decline(&Counts::inputs);
        const std::array bounds{Range{top-40,40}, Range{top+56,4}};
        const auto ranges = std::span(bounds).first(enter ? 2u : 1u);
        // The private stack is writable at both intervals. Separate entries
        // in the source bank can still alias the same physical bytes.
        using Bytes = std::span<const std::byte>;
        const auto aliases = [](Bytes a, Bytes b) {
            const std::less<const std::byte *> before;
            return before(a.data(), b.data()+b.size()) && before(b.data(), a.data()+a.size());
        };
        Bytes frame;
        for (const auto &range : ranges) {
            const auto span = owner.bank.try_write_extent(range.address, range.bytes);
            if (!span || !owner.unwatched(owner.receipts, range.address, range.bytes) ||
                aliases(*span, std::as_bytes(std::span(pc, 1))) || (!frame.empty() && aliases(*span, frame)))
                return decline(&Counts::inputs);
            frame = *span;
        }
        Window pin(owner.bank, ranges, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
        if (!pin) return decline(&Counts::writes);
        const bool invalid = run(s, gp, flags, phase, [&](Word site, Word address, auto value) {
            *pc = site;
            if (!pin.store(address, std::as_bytes(std::span(&value, 1))))
                throw std::logic_error("185670 control store outside the admitted frame");
        });
        *pc = 0x32b407u;
        if (stats) {
            ++(enter ? stats->mask : stats->restore);
            stats->invalid += invalid;
            stats->stores += pin.writes();
        }
        return true;
#else
        (void)s; (void)pc; (void)gp; (void)flags; (void)phase;
        return false;
#endif
    }
public:
    Scope(Owner frame, const Services &active, World &parent) : owner(frame), services(active), world(parent) {
        Provider::current = previous || reference() ? nullptr : &provider;
    }
    ~Scope() { Provider::current = previous; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_frame_cast_controls
