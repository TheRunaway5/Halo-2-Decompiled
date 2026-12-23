#pragma once
#include "gameplay/objects/native_tu15_frame_first_person_models.hpp"
#include "gameplay/animation/native_tu15_first_person_unit_systems.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>

namespace halo2::native_frame_first_person_models {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Window = SourceRuntimeNativeWriteWindow;
using Range = SourceRuntimeNativeWriteRange;

inline bool reference() {
    static const bool enabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_FIRST_PERSON_MODELS",
                "HALO2_REFERENCE_FIRST_PERSON_UNIT", "HALO2_VERIFY_FIRST_PERSON_UNIT",
                "HALO2_REFERENCE_FIRST_PERSON_MODEL_PREPARATION", "HALO2_VERIFY_FIRST_PERSON_MODEL_PREPARATION",
                "HALO2_REFERENCE_FRAME_GATHER"})
            if (const auto *value = std::getenv(key); value && *value) return true;
        return native_motion_transfer::reference();
    }();
    return enabled;
}

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{}, faults{};
    ~Counts() {
        std::fprintf(stderr, "Native first person models: calls=%llu direct=%llu policy=%llu inputs=%llu "
                     "writes=%llu faults=%llu\n", calls, direct, policy, inputs, writes, faults);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

template<class Store> void publish(Word top, const Input &a, Store store) {
    store(0x3d34cu, top - 4u, a.records);
    store(0x3d351u, top - 8u, a.capacity);
    store(0x3d353u, top - 12u, a.unit);
    store(0x3d354u, top - 16u, a.view);
    store(0x3d355u, native_first_person_unit::globals::unit, a.unit);
    store(0x3d35au, top - 20u, 0x3d35fu);
}

// The display's own 168DED call is independent of the nested 3D35A
// producer. The original stack remains visible to all model callbacks.
// The native arguments expire at the first child in Frame::child.
inline constexpr Word display_entry = 0x168dedu;
inline constexpr Word display_stack = 0x600f0000u;
inline constexpr Word display_records = 0x60050000u;

struct DisplayCounts {
    unsigned long long calls{}, published{}, direct{}, faults{};
    ~DisplayCounts() {
        if (calls) std::fprintf(stderr,
            "Native view model roots: calls=%llu published=%llu direct=%llu faults=%llu stores=%llu\n",
            calls, published, direct, faults, 5 * published);
    }
};
inline DisplayCounts *display_counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local DisplayCounts counts;
    return &counts;
}
inline bool display_reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_VIEW_MODELS", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                 "HALO2_REFERENCE_LIVE_RENDER_DISPATCH", "HALO2_REFERENCE_WRITE_DISPATCH",
                 "HALO2_LIVE_DISPATCH_STATS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (const auto *value = std::getenv(key); value && *value) return true;
        return reference();
    }();
    return disabled;
}

inline bool prepare_display(const Owner &owner, DisplayCall &call, Word top) {
    if (display_reference()) return false;
    auto *counts = display_counts();
    if (counts) ++counts->calls;
    const auto &a = call.input;
    const auto words = call.words();
    if (top != display_stack || a.view >= 4u || a.capacity != 4u || a.records != display_records ||
        !owner.receipts || !owner.unwatched || top < owner.low || top + sizeof(words) > owner.high ||
        !owner.unwatched(owner.receipts, top, sizeof(words)) ||
        !source_runtime_try_write_words(owner.bank, top, words, owner.serial, {&owner.receipts, 1}))
        return false;
    call.serial = owner.serial.load();
    if (counts) ++counts->published;
    return true;
}

template<class World>
bool deliver_display(const World &world, const Owner &owner, const Services &services,
                     SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint control,
                     const DisplayCall &call, Entry target) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (display_reference() || !target || abi.gp[4] != display_stack || !abi.floating_point ||
        abi.x87_depth || abi.active_mmx || owner.serial.load() != call.serial || Provider::current)
        return false;
    physics_step_detail::FpScope scope(control);
    const SourcePhysicsContactRecordObserver observer;
    State state{owner.bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    if (!native_motion_transfer::admit(world, owner, services, state, &owner.cursor)) return false;
    // Confirm the live, unobserved stack prefix is still writable and
    // distinct from the instruction cursor. No lease spans a child call.
    constexpr Word depth = 4u + 0x84u + 12u;
    constexpr Word base = display_stack - depth;
    constexpr Word size = depth + 20u;
    {
        if (base < owner.low || base + size > owner.high ||
            !owner.unwatched(owner.receipts, base, size)) return false;
        const auto frame = owner.bank.try_write_extent(base, size);
        if (!frame) return false;
        // A previously granted write view can change the saved bytes
        // without acquiring another serial number. Compare the live
        // physical prefix before trusting the typed arguments.
        const auto expected = call.words();
        if (std::memcmp(frame->data() + depth, expected.data(), sizeof(expected))) return false;
        const std::less<const std::byte *> before;
        const auto pc = std::as_bytes(std::span(&owner.cursor, 1));
        if (before(frame->data(), pc.data() + pc.size()) &&
            before(pc.data(), frame->data() + size)) return false;
        const std::array ranges{Range{base, size}};
        Window window(owner.bank, ranges, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
        if (!window) return false;
    }
    auto *counts = display_counts();
    if (counts) ++counts->direct;
    try {
        target(state, &owner.cursor, call.input);
    } catch (...) {
        abi = state.save();
        if (counts) ++counts->faults;
        throw;
    }
    abi = state.save();
    return true;
#else
    return false;
#endif
}

template<class World> class Scope final {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Entry entry_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *self, State &s, Word *cursor, const Registers &gp,
                                     const Flags &flags, Input a) {
        return static_cast<const Scope *>(self)->invoke(s, cursor, gp, flags, a);
    }};

    bool invoke(State &s, Word *cursor, const Registers &gp, const Flags &flags, const Input &a) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        namespace model = native_first_person_unit;
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto refuse = [&](auto reason) {
            if (stats) ++(stats->*reason);
            return false;
        };
        if (!entry_ || !native_motion_transfer::admit(world_, owner_, services_, s, cursor) ||
            std::endian::native != std::endian::little)
            return refuse(&Counts::policy);
        const auto top = gp[4];
        // The complete prefix through 168E6C writes into the contiguous
        // caller and child frames. Reject any physical overlap with the
        // separate unit publication or the PC before emitting a single byte.
        constexpr Word depth = 20u + 4u + 0x84u + 12u;
        constexpr Word unit = model::globals::unit;
        if (a.view != gp[6] || a.unit != gp[0] || a.capacity != model::model_capacity ||
            a.records != model::globals::models || top < depth || top > owner_.high ||
            top - depth < owner_.low || (top & 3u))
            return refuse(&Counts::inputs);
        {
            auto &bank = owner_.bank;
            const auto stack = bank.try_write_extent(top - depth, depth);
            const auto output = bank.try_write_extent(unit, 4u);
            const auto pc = std::as_bytes(std::span(cursor, 1));
            const auto overlap = [](auto left, auto right) {
                const std::less<const std::byte *> before;
                return before(left.data(), right.data() + right.size()) &&
                       before(right.data(), left.data() + left.size());
            };
            if (!stack || !output || overlap(*stack, *output) || overlap(*stack, pc) || overlap(*output, pc) ||
                !owner_.unwatched(owner_.receipts, top - depth, depth) ||
                !owner_.unwatched(owner_.receipts, unit, 4u)) return refuse(&Counts::writes);
            const std::array ranges{Range{top - 20u, 20u}, Range{unit, 4u}};
            Window window(bank, ranges, owner_.serial, std::array{owner_.receipts}, Window::PinPhysicalPages{});
            if (!window) return refuse(&Counts::writes);
            publish(top, a, [&](Word at, Word address, Word value) {
                *cursor = at;
                if (!window.store(address, std::as_bytes(std::span(&value, 1))))
                    throw std::logic_error("First-person argument escaped its write window");
            });
        }
        // No storage lease may cross a model callback. The direct call also
        // returns the child's interrupted machine state if it throws.
        if (stats) ++stats->direct;
        s.gp = gp;
        s.gp[4] = top - 20u;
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
} // namespace halo2::native_frame_first_person_models
