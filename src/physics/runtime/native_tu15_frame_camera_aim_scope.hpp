#pragma once
#include "physics/runtime/native_tu15_frame_camera_aim.hpp"
#include "physics/runtime/native_tu15_frame_camera_basis.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"

namespace halo2::native_frame_camera_aim {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;

inline bool reference() {
    static const bool enabled =
        std::getenv("HALO2_REFERENCE_FRAME_CAMERA_AIM") ||
        std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") ||
        std::getenv("HALO2_REFERENCE_SOURCE_CALL_WORD_STORES") ||
        std::getenv("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS") ||
        std::getenv("HALO2_REFERENCE_INSTRUCTION_CALLBACKS") ||
        std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS") ||
        std::getenv("HALO2_INSTRUCTION_CENSUS");
    return enabled;
}
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

class Scope {
    Owner owner_;
    const Services &live_;
    const void *world_;
    Validate validate_;
    Word entry_;
    const Provider *previous_{Provider::current};
    Provider provider_{this, prepare, metrics()};

    static bool accepts(const void *context, State &s, Word *cursor, Word top, const Arguments &args) {
        const auto &self = *static_cast<const Scope *>(context);
        const auto &owner = self.owner_;
        if (!self.validate_ || !self.validate_(self.world_, owner, self.live_) ||
            &s.memory != &owner.bank || &s.services != &self.live_ || s.observe || s.active_mmx ||
            s.fp.count || s.fp.top || (s.other_flags & 0x400u) ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            cursor != &owner.cursor || !s.live_instruction_cursor() || !s.services.required_owner ||
            !native_required_owner_policy_detail::preserves_instruction_policy(s.services))
            return false;
        namespace local = native_unit_camera_position::local;
        if (top < 72 || top - 72 < owner.low || (top & 3u) || top > self.entry_ || self.entry_ > owner.high ||
            top != self.entry_ - local::size - 16 || args.output != top + local::moved ||
            args.aim != top + local::ray || args.up != top + local::end ||
            !owner.receipts || !owner.unwatched) return false;
        return true;
    }
    static bool perpendicular(const void *context, State &s, Word *cursor,
                              std::array<Word, 8> &gp, Port<State>::Flags &flags) {
        namespace basis = native_frame_camera_basis;
        using namespace native_object_tick_detail::boundary;
        const auto &self = *static_cast<const Scope *>(context);
        const Word top = gp[esp];
        const Arguments args{top + native_unit_camera_position::local::moved, gp[ecx], gp[edx]};
        auto *counts = basis::metrics();
        if (counts) ++counts->calls;
        Word *pc{};
        if (!accepts(context, s, cursor, top, args) ||
            !native_object_tick_detail::admitted(s, 0x11fa50u, 0x11fb31u, pc, false) || pc != cursor ||
            !basis::apply(s, self.owner_, top, gp, flags, counts)) {
            if (counts) ++counts->declined;
            return false;
        }
        return true;
    }
    static bool prepare(const void *context, State &s, Word *cursor, Word top, const Arguments &args) {
        if (!accepts(context, s, cursor, top, args)) return false;
        const auto &owner = static_cast<const Scope *>(context)->owner_;
        namespace local = native_unit_camera_position::local;
        // The four parent words and all five stores preceding the first
        // E190E child must be ordinary and disjoint even in host storage.
        // The TU1.5 World owns topology and policy on this executor. No
        // callback or service PC intervenes between admission and E1903.
        if (!owner.bank.try_read_view(top - 72, 72 + local::end + 12)) return false;
        using Range = SourceRuntimeNativeWriteRange;
        using Lease = SourceRuntimeNativeWriteLease;
        using Window = SourceRuntimeNativeWriteWindow;
        const std::array ranges{Range{top - 72, 16}, Range{top - 52, 4}, Range{top - 16, 16}};
        for (const auto &range : ranges)
            if (!owner.unwatched(owner.receipts, range.address, range.bytes)) return false;
        const std::array inert{owner.receipts};
        const auto lease = Lease::for_call_boundary(owner.bank, ranges, owner.serial, inert);
        if (!lease) return false;
        Window frame(owner.bank, ranges.back(), owner.serial, inert, Window::WithinCall{lease});
        if (!frame) return false;
        const auto push = [&](Word pc, Word value) {
            owner.cursor = pc;
            top -= 4;
            if (!frame.store(top, std::as_bytes(std::span(&value, 1)))) std::terminate();
        };
        push(0xcd5b0u, args.up);
        push(0xcd5b1u, args.aim);
        push(0xcd5b6u, args.output);
        push(0xcd5b9u, 0xcd5beu);
        return true;
    }
public:
    Scope(Owner owner, const Services &live, const void *world, Validate validate, Word entry,
          Provider::Forward forward = nullptr)
        : owner_(owner), live_(live), world_(world), validate_(validate), entry_(entry) {
        provider_.forward = forward;
        Provider::current = reference() ? nullptr : &provider_;
    }
    void bind_sandbox_basis() {
        if (provider_.forward && !native_frame_camera_basis::reference()) provider_.perpendicular = perpendicular;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_camera_aim
