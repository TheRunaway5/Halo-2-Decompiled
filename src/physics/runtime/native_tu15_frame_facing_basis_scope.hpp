#pragma once
#include "physics/runtime/native_tu15_frame_facing_basis.hpp"
#include "physics/runtime/native_tu15_basis_matrix.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_facing_basis {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
namespace basis = native_basis_matrix_detail;
using namespace native_object_tick_detail::boundary;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native facing basis: calls=%llu direct=%llu policy=%llu inputs=%llu stores=%llu components=%llu reads=%llu\n",
            calls, direct, policy, inputs, 19 * direct, 6 * direct, 18 * direct);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS");
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool reference() {
    static const bool disabled =
        std::getenv("HALO2_REFERENCE_FRAME_FACING_BASIS") ||
        std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") ||
        std::getenv("HALO2_REFERENCE_UNIT_FACING_CLAMP") || std::getenv("HALO2_VERIFY_UNIT_FACING_CLAMP") ||
        std::getenv("HALO2_REFERENCE_VEHICLE_MOTION_UPDATES") ||
        std::getenv("HALO2_REFERENCE_BASIS_MATRIX") || std::getenv("HALO2_VERIFY_BASIS_MATRIX") ||
        std::getenv("HALO2_REFERENCE_SOURCE_CALL_WORD_STORES") ||
        std::getenv("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS") || std::getenv("HALO2_REFERENCE_SCALAR_VECTOR_READS") ||
        std::getenv("HALO2_REFERENCE_INSTRUCTION_CALLBACKS") || std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS") ||
        std::getenv("HALO2_INSTRUCTION_CENSUS");
    return disabled;
}

// CE068 passes EAX = CDF30's first local vector (the matrix's up)
// and ECX = the second (forward). Each component supplies a copy and
// two ordered cross-product operands. Scale and position remain live.
struct Axes {
    struct Vector { Word x, y, z; };
    Vector up, forward;
};
static_assert(sizeof(Axes) == 24);

struct Prepared : basis::Basis<State> {
    using Basis::Basis;
    struct Fields : Memory<Prepared> {
        const std::byte *source;
        Axes axes{};
        Word load32(Access role, Word address) {
            using enum Access;
            const Word *component;
            switch (role) {
            case forward_x: case fx: case fx_again: component = &axes.forward.x; break;
            case forward_y: case fy: case fy_again: component = &axes.forward.y; break;
            case forward_z: case fz: case fz_again: component = &axes.forward.z; break;
            case up_x: case ux: case ux_again: component = &axes.up.x; break;
            case up_y: case uy: case uy_again: component = &axes.up.y; break;
            case up_z: case uz: case uz_again: component = &axes.up.z; break;
            default: return Memory<Prepared>::load32(role, address);
            }
            auto &frame = this->b;
            frame.at(frame.instruction(role, address));
            // The scale store and three saves precede the first component
            // load. No later store or callback can change the two inputs.
            if (role == forward_x) std::memcpy(&axes, source, sizeof(axes));
            const Word value = *component;
            frame.loaded(role, address, value);
            return value;
        }
    };
    void compose(const std::byte *axes) {
        load();
        Fields fields{{*this}, axes};
        basis::logic::basis_matrix::compose(fields, *this, gp[ecx], gp[eax], gp[esi], gp[edx]);
        gp[ebx] = pop(0x144ca0);
        ret(0x144ca1, 0);
        publish(0x144ca1);
    }
};

class Scope {
    const Owner owner_;
    const Services &live_;
    const void *world_;
    const Validate valid_;
    const Provider *previous_{Provider::current};
    const Provider provider_{this, enter};

    bool admitted(State &s) const {
        const auto *pc = s.live_instruction_cursor();
        if (!basis::backend || !world_ || !valid_ || &s.memory != &owner_.bank || &s.services != &live_ ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || s.observe || s.active_mmx ||
            s.fp.count || s.fp.top || (s.other_flags & 0x400) ||
            !pc || pc->position != &owner_.cursor || owner_.cursor != 0xce074 ||
            !State::has_literal_service_sites(*pc) || (pc->first_trace && *pc->first_trace) ||
            (pc->second_trace && *pc->second_trace) || !live_.required_owner ||
            !native_required_owner_policy_detail::preserves_instruction_policy(live_) ||
            !valid_(world_, owner_, live_) || (_mm_getcsr() & 0x1f80u) != 0x1f80u) return false;
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        std::uint16_t control;
        asm volatile("fnstcw %0" : "=m"(control));
        return (control & 0x3fu) == 0x3fu;
#else
        return false;
#endif
    }

    bool deliver(State &s) const {
        const auto &gp = s.gp;
        const Word entry = gp[esp];
        // The caller's 60h bytes cover all saved registers and locals.
        // Enter only after the CALL store, with its exact live pointers.
        if ((entry & 3) || entry < 12 || entry - 12 < owner_.low ||
            std::uint64_t(entry) + 4 + 0x60 > owner_.high ||
            gp[eax] != entry + 4 + 0x14 || gp[ecx] != entry + 4 + 0x20 ||
            gp[edx] != entry + 4 + 0x2c || !owner_.receipts || !owner_.unwatched) return false;
        const Word base = entry - 12;
        constexpr Word bytes = 12 + 4 + 0x60;
        // One ordinary backing proves the axes, matrix, register saves
        // and return word disjoint both as tokens and as host bytes.
        const auto stack = owner_.bank.try_read_view(base, bytes);
        const auto write = owner_.bank.try_write_extent(base, bytes);
        if (!stack || !write || stack->data() != write->data() ||
            !owner_.unwatched(owner_.receipts, base, bytes)) return false;
        const auto independent = [&](Word address, Word size) {
            const auto view = owner_.bank.try_read_view(address, size);
            if (!view) return false;
            std::less<const std::byte *> before;
            return !before(view->data(), stack->data() + bytes) ||
                   !before(stack->data(), view->data() + size);
        };
        if (!independent(basis::logic::globals::one, 4) || !independent(gp[esi], 12)) return false;
        using Range = SourceRuntimeNativeWriteRange;
        const std::array stores{Range{base, 12}, Range{gp[edx], 52}};
        const auto lease = SourceRuntimeNativeWriteLease::for_call_boundary(
            owner_.bank, stores, owner_.serial, std::array{owner_.receipts});
        if (!lease) return false;
        // No entry, instruction or write callback can run now. Preserve
        // both ABI status publications and every original bank store.
        s.fp.status = s.fp.word();
        Prepared{s, &owner_.cursor, nullptr}.compose(stack->data() + (gp[eax] - base));
        s.fp.status = s.fp.word();
        return true;
    }
    static bool enter(const void *context, State &s) {
        const auto &self = *static_cast<const Scope *>(context);
        auto *stats = metrics();
        if (stats) ++stats->calls;
        if (!self.admitted(s)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!self.deliver(s)) {
            if (stats) ++stats->inputs;
            return false;
        }
        if (stats) ++stats->direct;
        return true;
    }
public:
    Scope(Owner owner, const Services &live, const void *world, Validate valid)
        : owner_(owner), live_(live), world_(world), valid_(valid) {
        Provider::current = reference() ? nullptr : &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_facing_basis
