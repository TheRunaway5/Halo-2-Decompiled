#pragma once

#include "audio/native_tu15_object_sound_transfer.hpp"
#include "audio/native_tu15_object_sound_leaves.hpp"
#include "audio/native_tu15_object_sound_request_kernel.hpp"
#include "audio/native_tu15_portal_gain_transfer_kernel.hpp"
#include "gameplay/objects/native_tu15_frame_gather.hpp"
#include "gameplay/objects/native_tu15_object_scalar_transfer_kernel.hpp"
#include "gameplay/weapons/native_tu15_frame_marker_kernel.hpp"
#include "physics/runtime/native_tu15_player_relation_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <span>
#include <type_traits>
#include <xmmintrin.h>

namespace halo2::native_object_sound_transfer {
using Owner = native_frame_tick::Owner;
using Range = SourceRuntimeNativeWriteRange;
using Lease = SourceRuntimeNativeWriteLease;
using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;

inline bool reference() {
    static const bool enabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_OBJECT_SOUND", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                "HALO2_REFERENCE_MODEL_PRT_HELPERS", "HALO2_REFERENCE_PLAYER_RELATION",
                "HALO2_VERIFY_PLAYER_RELATION", "HALO2_REFERENCE_INSTRUCTION_CALLBACKS",
                "HALO2_REFERENCE_LITERAL_INSTRUCTIONS", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_INSTRUCTION_CENSUS"})
            if (const auto *value = std::getenv(key); value && *value) return true;
        return false;
    }();
    return enabled;
}

struct Counts {
    unsigned long long calls{}, channel{}, relation{}, stores{}, inputs{}, declined{}, faults{};
    ~Counts() {
        std::fprintf(stderr, "Native frame object sound: calls=%llu channel=%llu relation=%llu "
                     "stores=%llu inputs=%llu declined=%llu faults=%llu\n",
                     calls, channel, relation, stores, inputs, declined, faults);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

inline bool reference_marker() {
    static const bool disabled = std::getenv("HALO2_REFERENCE_FRAME_OBJECT_MARKER") ||
        std::getenv("HALO2_REFERENCE_WEAPON_MARKER_MATRIX") || std::getenv("HALO2_REFERENCE_FRAME_MARKERS") ||
        std::getenv("HALO2_REFERENCE_MARKER_OWNER") || std::getenv("HALO2_REFERENCE_OBJECT_PARENT_MODE");
    return disabled;
}

struct MarkerCounts {
    unsigned long long calls{}, stores{}, inputs{}, declined{}, faults{};
    ~MarkerCounts() {
        std::fprintf(stderr, "Native frame object marker: calls=%llu stores=%llu inputs=%llu "
                     "declined=%llu faults=%llu\n", calls, stores, inputs, declined, faults);
    }
};
inline MarkerCounts *marker_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local MarkerCounts counts;
    return &counts;
}

struct AudioMarkerCounts {
    unsigned long long calls{}, occupied{}, policy{}, faults{};
    ~AudioMarkerCounts() {
        std::fprintf(stderr, "Native frame audio markers: calls=%llu occupied=%llu policy=%llu faults=%llu\n",
                     calls, occupied, policy, faults);
    }
};
inline AudioMarkerCounts *audio_marker_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local AudioMarkerCounts counts;
    return &counts;
}

// 18D6FA supplies its return address. The public 18F9B0 call already
// owns one. Only the four saves precede the first emitter pool read.
inline bool save_emitter(const Owner &owner, const Abi &abi, Word entry, bool internal) {
    using Window = SourceRuntimeNativeWriteWindow;
    const std::array writes{Range{entry - 0x90u, 16u}, Range{entry, 4u}};
    Window saves(owner.bank, std::span(writes).first(internal ? 2u : 1u), owner.serial,
                 std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!saves) return false;
    const auto save = [&](Word offset, Word value) {
        if (!saves.store(entry - offset, std::as_bytes(std::span(&value, 1)))) std::terminate();
    };
    if (internal) save(0u, 0x18d6ffu);
    save(0x84u, abi.gp[3]);
    save(0x88u, abi.gp[5]);
    save(0x8cu, abi.gp[6]);
    save(0x90u, abi.gp[7]);
    return true;
}

class Scope {
public:
    enum class Root { publication, audio_frame };
    template<class World>
    Scope(Owner owner, const Services &services, World &world, Word root, SourcePhysicsFactoryFloatingPoint fp,
          Root source = Root::publication)
        : owner_(owner), services_(services), world_(&world), root_(root), fp_(fp), source_(source),
          validate_(World::valid_frame_transfer),
          active_([](const void *context, Root source) noexcept {
              const auto &w = *static_cast<const World *>(context);
              return w.execution_depth == (source == Root::publication ? 1u : 0u) && !w.nested_caller_frame;
          }) {
        Provider::current = reference() ? nullptr : &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;

    bool emitter(Abi &a) const {
        if (source_ != Root::publication || Provider::current != &provider_ || audio_reference()) return false;
        auto *counts = audio_metrics();
        const auto decline = [counts] {
            if (counts) ++counts->declined;
            return false;
        };
        const auto &g = a.gp;
        if (!admits(owner_.bank, services_, a, 0u) || root_ - 0x90u < owner_.low ||
            std::uint64_t(root_) + 0x100u + 68u > owner_.high || g[1] != root_ + 0x100u ||
            !private_words(owner_, root_ - 0x90u, 16u) || !save_emitter(owner_, a, root_, false)) return decline();
        const EmitterInput input{g[0], g[1], root_};
        if (counts) { ++counts->emitters; counts->inputs += 2u; }
        try {
            build_emitter(owner_.bank, a, fp_, services_, input);
        } catch (...) {
            if (counts) ++counts->faults;
            throw;
        }
        if (counts) ++counts->returns;
        return true;
    }

private:
    Owner owner_;
    const Services &services_;
    const void *world_;
    Word root_;
    SourcePhysicsFactoryFloatingPoint fp_;
    Root source_;
    Validate validate_;
    bool (*active_)(const void *, Root) noexcept;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *context, Memory &bank, const Services &services,
                                     Abi &abi, Call call) {
        return static_cast<const Scope *>(context)->run(bank, services, abi, call);
    }, [](const void *context, Memory &bank, const Services &services, Abi &abi, Direction input) {
        return static_cast<const Scope *>(context)->leaf(bank, services, abi, input);
    }, [](const void *context, Memory &bank, const Services &services, Abi &abi, Location input) {
        return static_cast<const Scope *>(context)->leaf(bank, services, abi, input).has_value();
    }};

    bool admits(const Memory &memory, const Services &services, const Abi &abi, Word depth = 0x90u) const {
        return &services == &services_ && root_ >= 0x90u && !(root_ & 3u) && root_ <= owner_.high &&
               abi.gp[4] == root_ - depth && active_(world_, source_) && validate_(world_, owner_, services) &&
               audio_caller(memory, services, abi, owner_);
    }

    // The caller and output may have different addresses for the same
    // physical bytes. Never supply a constant across such a store.
    bool separate(Range stack, Range output) const {
        const auto scratch = owner_.bank.try_write_extent(stack.address, stack.bytes);
        const auto result = owner_.bank.try_write_extent(output.address, output.bytes);
        const auto cursor = std::as_bytes(std::span(&owner_.cursor, 1));
        using native_player_relation_transfer::overlaps;
        return scratch && result && !overlaps(*scratch, *result) &&
               !overlaps(*scratch, cursor) && !overlaps(*result, cursor);
    }

    struct Restore {
        const Provider *prior = std::exchange(Provider::current, nullptr);
        ~Restore() { Provider::current = prior; }
    };
    template<class Input>
    std::optional<Word> leaf(Memory &bank, const Services &services, Abi &abi, Input input) const {
        constexpr bool direction = std::is_same_v<Input, Direction>;
        if (direction ? leaves::reference_direction() : leaves::reference_location()) return {};
        auto *counts = leaves::metrics();
        const auto decline = [counts]() -> std::optional<Word> {
            if (counts) ++counts->declined;
            return {};
        };
        if (!admits(bank, services, abi) || (fp_.x87_control_word & 63u) != 63u ||
            (fp_.mxcsr & 0xffff1f80u) != 0x1f80u) return decline();
        auto &g = abi.gp;
        const Word sp = g[4];
        constexpr Word depth = direction ? 20u : 12u;
        if (sp < depth || sp - depth < owner_.low ||
            !owner_.unwatched(owner_.receipts, sp - depth, depth)) return decline();
        std::array<Range, direction ? 1u : 2u> writes{{{sp - depth, depth}}};
        if constexpr (direction) {
            if (input.source != sp + 0x5cu ||
                !owner_.unwatched(owner_.receipts, input.source, 12u)) return decline();
        } else {
            if (g[7] > 0xffffffd0u || input.destination != g[7] + 0x28u ||
                !owner_.unwatched(owner_.receipts, input.destination, 8u)) return decline();
            writes[1] = {input.destination, 8u};
        }
        const auto permission = Lease::for_call_boundary(owner_.bank, writes, owner_.serial,
                                                         std::array{owner_.receipts});
        if (!permission) return decline();
        if constexpr (direction) {
            // All six stores still execute. Keep the private spill values
            // only when neither the source nor the cursor aliases them.
            const auto slots = owner_.bank.try_write_extent(sp - depth, depth);
            const auto source = owner_.bank.try_read_view(input.source, 12u);
            const auto cursor = std::as_bytes(std::span(&owner_.cursor, 1));
            using native_player_relation_transfer::overlaps;
            if (!slots || !source || overlaps(*slots, *source) ||
                overlaps(*slots, cursor) || overlaps(*source, cursor)) return decline();
        } else {
            if (!separate(writes[0], writes[1])) return decline();
            g[1] = input.object;
            g[0] = input.destination;
        }
        const Restore restore;
        constexpr Word resume = direction ? 0x18fd1au : 0x18fd4du;
        g[4] -= 4u;
        bank.write(g[4], std::as_bytes(std::span(&resume, 1)));
        if (counts) {
            ++counts->calls;
            ++counts->stores;
            counts->inputs += direction ? 1u : 2u;
            if (direction) ++counts->direction;
            else ++counts->location;
        }
        try {
            if constexpr (direction) {
                return leaves::pack(bank, abi, owner_.cursor, input, counts);
            } else {
                leaves::locate(bank, abi, owner_.cursor, input);
                return input.destination;
            }
        } catch (...) {
            if (counts) ++counts->faults;
            throw;
        }
    }

    struct MarkerPrefix {
        Lease permission;
        MarkerPrefix(const Owner &owner, Range stack)
            : permission(Lease::for_call_boundary(owner.bank, std::array{stack}, owner.serial,
                                                 std::array{owner.receipts})) {}
    };

    // A BAD60 mode callback can enter another World or revoke this one.
    // The marker owner checks this grant again at each child boundary.
    static bool marker_valid(const void *context, const Owner &owner, const Services &services) noexcept {
        const auto &scope = *static_cast<const Scope *>(context);
        return &scope.services_ == &services && scope.active_(scope.world_, scope.source_) &&
               scope.validate_(scope.world_, owner, services);
    }

    bool marker(Memory &bank, const Services &services, Abi &abi) const {
        if (reference_marker()) return false;
        auto *counts = marker_metrics();
        const auto decline = [counts] {
            if (counts) ++counts->declined;
            return false;
        };
        auto &g = abi.gp;
        const Word sp = g[4];
        if (!admits(bank, services, abi) || sp < 32u || sp - 32u < owner_.low ||
            !owner_.unwatched(owner_.receipts, sp - 32u, 32u)) return decline();
        // One physical span covers the four caller words, BAD60's two
        // locals and the BP/SI saves. Neither save can alias the input.
        std::optional<MarkerPrefix> prefix(std::in_place, owner_, Range{sp - 32u, 32u});
        if (!prefix->permission) return decline();
        {
            const auto stack = owner_.bank.try_write_extent(sp - 32u, 32u);
            if (!stack || native_player_relation_transfer::overlaps(
                    *stack, std::as_bytes(std::span(&owner_.cursor, 1)))) return decline();
        }
        const MarkerInput input{g[1], &prefix, [](void *context) noexcept {
            static_cast<std::optional<MarkerPrefix> *>(context)->reset();
        }, counts ? &counts->inputs : nullptr};
        const auto push = [&](Word value) {
            g[4] -= 4u;
            bank.write(g[4], std::as_bytes(std::span(&value, 1)));
        };
        const Restore restore;
        push(1u);                                            // 18FCE2
        push(g[0]);                                          // 18FCE4
        push(input.object);                                  // 18FCE5
        g[1] &= 0xffffff00u;
        g[3] = g[4] + 0x2cu;
        push(0x18fcf1u);                                     // 18FCEC
        if (counts) { ++counts->calls; counts->stores += 4; }
        // Neither audio root goes through the ordinary render/object pass.
        // Lend its sealed World only for this unobserved BAD60 call. Retain
        // any existing grant, including its own decision to decline.
        static const bool reference_children = std::getenv("HALO2_REFERENCE_FRAME_AUDIO_MARKERS") != nullptr;
        std::optional<native_frame_marker::Batch> children;
        auto *batches = audio_marker_metrics();
        if (!reference_children) {
            if (native_frame_marker::Provider::current || native_frame_gather::Provider::current) {
                if (batches) ++batches->occupied;
            } else if (!services.immutable_instruction_cursor.identifies(services)) {
                if (batches) ++batches->policy;
            } else {
                children.emplace(owner_, services, native_frame_marker::Caller::audio_root,
                                 native_frame_marker::WorldGuard{this, marker_valid});
                if (batches) ++batches->calls;
            }
        }
        try {
            // BAD65 releases the proof ahead of the DI save and parent.
            marker_locations(bank, abi, services, input);
            return true;
        } catch (...) {
            if (children && batches) ++batches->faults;
            if (counts) ++counts->faults;
            throw;
        }
    }

    bool run(Memory &bank, const Services &services, Abi &abi, Call call) const {
        if (call == Call::marker) return marker(bank, services, abi);
        auto *counts = metrics();
        const auto decline = [counts] {
            if (counts) ++counts->declined;
            return false;
        };
        if (!admits(bank, services, abi)) return decline();
        const bool channel = call == Call::channel;
        auto &g = abi.gp;
        const Word sp = g[4];
        // BC200 saves BX, SI, DI and optionally BP and a channel return.
        // Its two possible reads of [entry+4] are after the primary output.
        const Word bytes = channel ? 28u : 16u;
        if (sp < bytes || sp - bytes < owner_.low || (channel && g[7] > 0xffffffd8u)) return decline();
        const Range stack{sp - bytes, bytes};
        const Range output{channel ? g[7] + 0x1cu : sp + 0x13u, channel ? 12u : 1u};
        if (!owner_.unwatched(owner_.receipts, stack.address, stack.bytes) ||
            !owner_.unwatched(owner_.receipts, output.address, output.bytes)) return decline();

        const auto enter = [&] {
            if (!counts) return;
            ++counts->calls;
            if (channel) ++counts->channel;
            else ++counts->relation;
            counts->stores += channel ? 2 : 5;
        };
        const auto store = [&](Word address, Word value, unsigned width = 4) {
            bank.write(address, std::as_bytes(std::span(&value, 1)).first(width));
        };
        const auto push = [&](Word value) { g[4] -= 4u; store(g[4], value); };
        const Restore restore;
        try {
            {
                const auto permission = Lease::for_call_boundary(owner_.bank, std::array{stack, output},
                    owner_.serial, std::array{owner_.receipts});
                if (!permission || !separate(stack, output)) return decline();
                // The sound caller itself leaves the last-instruction cursor
                // unchanged. Both owners still perform their real RET reads.
                if (channel) {
                    push(ChannelInputs::secondary);                 // 18FD2E
                    g[1] = output.address;
                    push(0x18fd38u);                               // 18FD33
                    enter();
                    model_channel(bank, abi, fp_, services, {}, {counts ? &counts->inputs : nullptr});
                    return true;
                }
                push(RelationInputs::index_out);                   // 18FD5A
                g[1] = output.address;
                push(g[1]);                                       // 18FD60
                push(g[0]);                                       // 18FD61
                store(output.address, g[3], 1);                   // 18FD62
                push(0x18fd6bu);                                  // 18FD66
            }
            // The relation consumes both words before its first service.
            // Never hold permission over 158290 or either ancestry search.
            enter();
            native_player_relation_transfer::Scope ancestry(owner_, services, world_, validate_);
            map_relation(bank, abi, fp_, services, {}, {output.address, counts ? &counts->inputs : nullptr});
            return true;
        } catch (...) {
            if (counts) ++counts->faults;
            throw;
        }
    }
};

struct FrameCounts {
    unsigned long long calls{}, locations{}, stores{}, inputs{}, returns{}, declined{}, faults{};
    ~FrameCounts() {
        std::fprintf(stderr, "Native frame audio emitters: calls=%llu locations=%llu stores=%llu inputs=%llu "
                     "returns=%llu declined=%llu faults=%llu\n", calls, locations, stores, inputs,
                     returns, declined, faults);
    }
};
inline FrameCounts *frame_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local FrameCounts counts;
    return &counts;
}
inline bool frame_reference() {
    static const bool disabled = std::getenv("HALO2_REFERENCE_FRAME_AUDIO_EMITTERS") != nullptr;
    return disabled || reference() || audio_reference();
}

// Keep the two BCB70 samples independent. A preceding owner can change
// both function inputs and the observer policy between 18D616 and 18FC9D.
template<class World>
class FrameScope {
    RequestScope<World> request_;
    native_portal_gain_transfer::Scope<World> gain_;
    std::optional<native_object_scalar_transfer::Scope> scalar_;
public:
    FrameScope(Owner owner, const Services &services, World &world, SourcePhysicsFactoryFloatingPoint fp,
               Word frame_sp, native_object_scalar_transfer::AudioAuthored authored = nullptr)
                              : request_(owner, services, world, fp, frame_sp),
                                gain_(owner, services, world, frame_sp) {
        if (!frame_reference())
            scalar_.emplace(owner, services, &world,
                [](const void *context, const Owner &permit, const Services &active) noexcept {
                    const auto &w = *static_cast<const World *>(context);
                    return !w.execution_depth && !w.nested_caller_frame && w.loop_sound_request_observer &&
                           World::valid_frame_transfer(context, permit, active);
                }, native_object_scalar_transfer::Unit::audio_frame, frame_sp, nullptr, authored);
    }
};

// The live audio update calls 18F9B0 from inside its own group. It never
// enters the publication root that normally grants the five child calls.
template<class World>
bool RequestScope<World>::frame(Memory &m, const Services &services, Abi &a, FrameCall call) const {
    const bool location = call == FrameCall::location;
    if (!frame_sp_ || frame_reference() || (location && leaves::reference_location())) return false;
    auto *counts = frame_metrics();
    const auto decline = [counts] {
        if (counts) ++counts->declined;
        return false;
    };
    auto &g = a.gp;
    const Word sp = g[4];
    if (&services != &services_ || world_.execution_depth || world_.nested_caller_frame ||
        !world_.loop_sound_request_observer || !World::valid_frame_transfer(&world_, owner_, services) ||
        !audio_caller(m, services, a, owner_) || (sp & 3u) || frame_sp_ > owner_.high ||
        std::uint64_t(sp) + (location ? 0x28u : 0xecu) != frame_sp_) return decline();

    const auto enter = [&] {
        if (!counts) return;
        if (location) ++counts->locations;
        else ++counts->calls;
        ++counts->stores;
        counts->inputs += 2u;
    };
    const Restore restore;
    try {
        if (location) {
            // 18EFF2 writes an eight-byte location inside 18EE50. A
            // single physical extent separates the return/saves from
            // this output. BC330 has no children or floating-point ops.
            if (g[0] != sp + 0x10u || g[1] != g[5] || sp < 12u || sp - 12u < owner_.low ||
                !private_words(owner_, sp - 12u, 0x24u)) return decline();
            const Location input{g[1], g[0]};
            const std::array writes{Range{sp - 12u, 12u}, Range{input.destination, 8u}};
            const auto permission = Lease::for_call_boundary(owner_.bank, writes, owner_.serial,
                                                              std::array{owner_.receipts});
            if (!permission) return decline();
            constexpr Word resume = 0x18eff7u;
            g[4] -= 4u;
            m.write(g[4], std::as_bytes(std::span(&resume, 1)));
            enter();
            leaves::locate(m, a, owner_.cursor, input);
        } else {
            // Accept only 18F01D's attached-object path through 18D5A0.
            // Confirm the live datum and return after the BCB70 service.
            if (g[0] != g[7] || g[1] != sp + 0x34u || sp < 0x94u || sp - 0x94u < owner_.low)
                return decline();
            const std::array<Word, 2> caller{0x18f022u, g[7]};
            const auto saved = owner_.bank.try_read_view(sp + 0xbcu, sizeof(caller));
            if (!saved || std::memcmp(saved->data(), caller.data(), sizeof(caller)) ||
                !private_words(owner_, sp - 0x94u, 0x94u)) return decline();
            const EmitterInput input{g[0], g[1], sp - 4u};
            Scope children(owner_, services_, world_, input.entry_sp, fp_, Scope::Root::audio_frame);
            if (!save_emitter(owner_, a, input.entry_sp, true)) return decline();
            g[4] = input.entry_sp;
            enter();
            build_emitter(m, a, fp_, services, input);
        }
    } catch (...) {
        if (counts) ++counts->faults;
        throw;
    }
    if (counts) ++counts->returns;
    return true;
}
} // namespace halo2::native_object_sound_transfer
