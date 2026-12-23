#pragma once

#include "physics/runtime/native_tu15_motion_position.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_world_position_transform_2e4690.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <utility>

namespace halo2::native_motion_position {
using Owner = native_frame_tick::Owner;
using Lease = SourceRuntimeNativeWriteLease;
using Services = SourcePhysicsWorldRuntimeServices;
using Flags = physics_contact_runtime_detail::Flags;

inline bool reference() {
    static const bool value = [] {
        for (const auto *key : {"HALO2_REFERENCE_MOTION_POSITION", "HALO2_REFERENCE_WORLD_POSITION_TRANSFORM_2E4690",
                "HALO2_REFERENCE_ROTATION_QUATERNION", "HALO2_VERIFY_ROTATION_QUATERNION"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return native_motion_transfer::reference();
    }();
    return value;
}

struct Counts {
    unsigned long long calls{}, direct{}, presented{}, declined{}, faults{};
    ~Counts() {
        std::fprintf(stderr, "Native motion position: calls=%llu direct=%llu presented=%llu declined=%llu faults=%llu\n",
                     calls, direct, presented, declined, faults);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// The parent stays at CALL until the child's success or fault packet is
// published. This leaf owns only XMM0..3. Use the original two 8-byte stores
// and real POPs, including when an output aliases EBP or the return address.
struct Child {
    SourcePhysicsContactMemory &memory;
    const SourcePhysicsContactRecordObserver &observe;
    std::array<Word, 8> gp;
    Flags flags;
    __m128 xmm[4];
    explicit Child(State &s) : memory(s.memory), observe(s.observe), gp(s.gp), flags(s.flags) {
        std::memcpy(xmm, s.xmm, sizeof(xmm));
        gp[4] -= 4u;
        gp[5] = gp[4];
    }
    Word pop() {
        const auto value = physics_step_detail::r(memory, gp[4]);
        gp[4] += 4u;
        return value;
    }
};

class Transport : public native_world_position_transform_2e4690_detail::WorldTransport<Child> {
    using Base = native_world_position_transform_2e4690_detail::WorldTransport<Child>;
    Position arguments_;
    struct Rows { __m128 point, basis[4]; };
    std::optional<Rows> rows_;
protected:
    Word word(Word address) {
        if (address == s_.gp[5] + 12u) return arguments_.point;
        if (address == s_.gp[5] + 8u) return arguments_.basis;
        return Base::word(address);
    }
    __m128 vector(Word pc, Word address) {
        if (rows_) {
            at(pc);
            if (address == arguments_.point) return rows_->point;
            const auto offset = address - arguments_.basis;
            if (!(offset & 15u) && offset < 64u) return rows_->basis[offset / 16u];
        }
        return Base::vector(pc, address);
    }
public:
    Transport(Child &child, Word &cursor, Position args) : Base(child, cursor), arguments_(args) {
        // Borrow only after all four stack stores, even for aliased input.
        // An incomplete or noncontiguous bank keeps the leaf's ordered
        // reads and fault publication at every original MOVAPS.
        if (args.basis - args.point != 0x60u) return;
        const auto input = child.memory.try_read_view(args.point, 0xa0u);
        if (!input) return;
        auto &rows = rows_.emplace();
        std::memcpy(&rows.point, input->data(), 16);
        std::memcpy(rows.basis, input->data() + 0x60u, 64);
    }
};

inline void execute(State &s, Word &cursor, Position args, std::optional<physics_step_detail::FpScope> &environment) {
    Child child(s);
    // Match State::required's packet import on both outcomes. An output
    // observer can change the live controls or raise an exception midway.
    const auto publish = [&] {
        const auto fp = native_motion_transfer::controls();
        const auto status = s.fp.word();
        environment.reset();
        s.gp = child.gp;
        s.flags = child.flags;
        s.fp.status = status;
        if ((fp.x87_control_word & 63u) != 63u || (fp.mxcsr & 0x1f80u) != 0x1f80u)
            throw std::runtime_error("Required original contact unmasked exception owner unavailable");
        asm volatile("fldcw %0" :: "m"(fp.x87_control_word) : "memory");
        _mm_setcsr(fp.mxcsr);
        if (physics_contact_runtime_detail::source_x87_exception_flags() != (status & 63u))
            physics_contact_runtime_detail::source_load_x87_exception_flags(status);
        std::memcpy(s.xmm, child.xmm, sizeof(child.xmm));
    };
    try {
        // The four committed words include Frame::begin's PUSH EBP.
        using namespace native_geometry_leaf_detail;
        Frame<Transport> frame{Kind::position, false, child, cursor, args};
        transformed_position(frame);
        frame.finish();
    } catch (...) {
        publish();
        throw;
    }
    publish();
}
#endif

template<class World>
class Scope final {
    Owner owner_;
    const Services &services_;
    World &world_;
    const Lease *lease_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *self, State &s, Word *cursor, Position args) {
        return static_cast<const Scope *>(self)->run(s, cursor, args);
    }};

    bool run(State &s, Word *cursor, Position args) const {
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto refuse = [&] {
            if (stats) ++stats->declined;
            return false;
        };
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto entry = native_motion_transfer::admit(world_, owner_, services_, s, cursor);
        if (!entry || (*cursor != 0x2e43adu && *cursor != 0x2e4467u)) return refuse();
        const auto top = s.gp[4];
        if (top < 16u || (top & 3u) || top - 16u < owner_.low || std::uint64_t(top) + 12u > owner_.high ||
            !owner_.unwatched(owner_.receipts, top - 16u, 28u) || args.point != s.gp[6] + 0x20u ||
            args.basis != s.gp[7] || args.destination != s.gp[6] + 0x70u)
            return refuse();
        std::optional<physics_step_detail::FpScope> environment;
        try { environment.emplace(*entry); } catch (...) { return refuse(); }
        // One proof covers the two argument writes, CALL, and the leaf's
        // frame-pointer save. No bank callback or guard can split the burst.
        if (!Lease::try_push_call_four(owner_.bank, top, *cursor,
                {{{0x323b64u, args.point}, {0x323b65u, args.basis},
                  {0x323b69u, 0x323b6eu}, {0x2e4690u, s.gp[5]}}}, owner_.serial, lease_))
            return refuse();
        if (stats) { ++stats->direct; stats->presented += lease_ != nullptr; }
        struct Restore {
            const Provider *prior = std::exchange(Provider::current, nullptr);
            ~Restore() { Provider::current = prior; }
        } restore;
        s.gp[0] = args.point;
        s.gp[1] = args.destination;
        s.gp[4] = top - 12u;
        try {
            execute(s, *cursor, args, environment);
        } catch (...) {
            if (stats) ++stats->faults;
            throw;
        }
        return true;
#else
        return refuse();
#endif
    }

public:
    Scope(Owner owner, const Services &services, World &world, const Lease *lease = nullptr)
        : owner_(owner), services_(services), world_(world), lease_(lease) {
        Provider::current = previous_ || reference() ? nullptr : &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_motion_position
