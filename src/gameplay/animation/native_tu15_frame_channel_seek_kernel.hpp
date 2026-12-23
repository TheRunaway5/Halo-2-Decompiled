#pragma once
#include "gameplay/animation/native_tu15_frame_channel_seek.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_channel_seek {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Window = SourceRuntimeNativeWriteWindow;
using Range = SourceRuntimeNativeWriteRange;

inline bool reference() {
    static const bool enabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_CHANNEL_SEEK",
                "HALO2_REFERENCE_CHANNEL_SEEK", "HALO2_VERIFY_CHANNEL_SEEK",
                "HALO2_REFERENCE_CHANNEL_ADVANCE", "HALO2_VERIFY_CHANNEL_ADVANCE"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return native_motion_transfer::reference();
    }();
    return enabled;
}
struct Counts {
    unsigned long long calls{}, direct{}, resources{}, policy{}, inputs{}, writes{}, faults{};
    ~Counts() {
        std::fprintf(stderr, "Native channel seeks: calls=%llu direct=%llu resources=%llu policy=%llu inputs=%llu "
                     "writes=%llu faults=%llu\n", calls, direct, resources, policy, inputs, writes, faults);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// 1CEC41 pushes context before 1CEC42 reads the clamped frame. Keep this
// order even with a prevalidated frame and preserve each original write.
template<class Load, class Store> Input publish(Word top, const Registers &gp, Load read, Store write) {
    write(0x1cec41u, top - 4u, gp[2]);
    const Input a{gp[6], read(0x1cec42u, top + 4u), gp[1], gp[0], gp[2]};
    write(0x1cec46u, top - 8u, a.owner);
    write(0x1cec47u, top - 12u, a.variant);
    write(0x1cec48u, top - 16u, a.frame);
    write(0x1cec49u, top - 20u, a.channel);
    write(0x1cec4au, top - 24u, 0x1cec4fu);
    return a;
}

template<class World> class Scope final {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Entry entry_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *self, State &s, Word *pc, const Registers &gp, const Flags &flags) {
        return static_cast<const Scope *>(self)->invoke(s, pc, gp, flags);
    }};

    bool invoke(State &s, Word *cursor, const Registers &gp, const Flags &flags) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto refuse = [&](auto reason) {
            if (stats) ++(stats->*reason);
            return false;
        };
        if (!entry_ || !native_motion_transfer::admit(world_, owner_, services_, s, cursor) ||
            std::endian::native != std::endian::little) return refuse(&Counts::policy);
        const Word top = gp[4];
        // Through the first event, 1CEE60 reads the definition and 1E3150
        // looks up the animation. The optional 1E5C80 update can reenter
        // the game. In that mode the standard adapter must reload the frame.
        constexpr Word depth = 96u;
        if ((top & 3u) || top < depth || top - depth < owner_.low || std::uint64_t(top) + 8u > owner_.high ||
            std::uint64_t(gp[6]) + 32u > 0x100000000ull) return refuse(&Counts::inputs);
        Input a;
        {
            auto &bank = owner_.bank;
            const auto gates = bank.try_read_view(0x51df20u, 2u);
            const auto frame = bank.try_read_view(top + 4u, 4u);
            if (!gates || !frame)
                return refuse(&Counts::inputs);
            const auto stack = bank.try_write_extent(top - depth, depth + 8u);
            const auto channel = bank.try_write_extent(gp[6], 32u);
            const auto pc = std::as_bytes(std::span(cursor, 1));
            const auto overlap = [](auto left, auto right) {
                const std::less<const std::byte *> before;
                return before(left.data(), right.data() + right.size()) &&
                       before(right.data(), left.data() + left.size());
            };
            if (!stack || !channel || frame->data() != stack->data() + depth + 4u ||
                overlap(*stack, *channel) || overlap(*stack, *gates) || overlap(*channel, *gates) ||
                overlap(pc, *stack) || overlap(pc, *channel) || overlap(pc, *gates) ||
                !owner_.unwatched(owner_.receipts, top - depth, depth) ||
                !owner_.unwatched(owner_.receipts, gp[6], 32u)) return refuse(&Counts::writes);
            Window window(bank, std::array{Range{top - 24u, 24u}}, owner_.serial,
                          std::array{owner_.receipts}, Window::PinPhysicalPages{});
            if (!window) return refuse(&Counts::writes);
            a = publish(top, gp, [&](Word at, Word) {
                *cursor = at;
                Word value;
                std::memcpy(&value, frame->data(), sizeof value);
                return value;
            }, [&](Word at, Word address, Word value) {
                *cursor = at;
                if (!window.store(address, std::as_bytes(std::span(&value, 1))))
                    throw std::logic_error("Channel argument escaped its write window");
            });
            a.resources = (*gates)[0] != std::byte{} && (*gates)[1] != std::byte{};
        }
        if (stats) {
            ++stats->direct;
            stats->resources += a.resources;
        }
        s.gp = gp;
        s.gp[2] = a.frame;
        s.gp[4] = top - 24u;
        s.flags = flags;
        try {
            entry_(s, cursor, a);
        } catch (...) {
            if (stats) ++stats->faults;
            throw;
        }
        return true;
#else
        return false;
#endif
    }

public:
    Scope(Owner owner, const Services &services, const World &world, Entry entry)
        : owner_(owner), services_(services), world_(world), entry_(entry) {
        Provider::current = previous_ || reference() ? nullptr : &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_frame_channel_seek
