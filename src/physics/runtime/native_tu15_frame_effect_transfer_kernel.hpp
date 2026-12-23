#pragma once

#include "physics/runtime/native_tu15_frame_effect_transfer.hpp"
#include "physics/runtime/native_tu15_frame_effect_basis_kernel.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <span>
#include <thread>

namespace halo2::native_frame_effect_transfer {
using Owner = native_frame_tick::Owner;
using Lease = SourceRuntimeNativeWriteLease;
using FloatingPoint = SourcePhysicsFactoryFloatingPoint;
using Particle = void (*)(Memory &, Word, Abi &, FloatingPoint, const Services &, const Observer &);

struct Counts {
    unsigned long long calls{}, direct{}, declined{}, tails{}, updates{}, locations{}, steps{}, stores{};
    unsigned long long frame_returns{}, matrix_returns{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native effect transfer: calls=%llu direct=%llu declined=%llu tails=%llu updates=%llu "
            "locations=%llu steps=%llu stores=%llu frame_returns=%llu matrix_returns=%llu\n",
            calls, direct, declined, tails, updates, locations, steps, stores, frame_returns, matrix_returns);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

inline bool reference(const char *key) {
    const auto *value = std::getenv(key);
    return value && *value;
}
inline bool reference_particles() {
    static const bool enabled = reference("HALO2_REFERENCE_FRAME_PARTICLE_TRANSFER") ||
        reference("HALO2_REFERENCE_WEAPON_EFFECT_FRAME") || reference("HALO2_REFERENCE_WEAPON_PARTICLE_FRAME");
    return enabled;
}
inline bool reference_location() {
    static const bool enabled = reference("HALO2_REFERENCE_FRAME_LOCATION_TRANSFER") ||
        reference("HALO2_REFERENCE_WEAPON_EFFECT_LOCATION_COPY");
    return enabled;
}

class Stack {
public:
    using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
protected:
    Stack(Owner owner, const Services &services, const void *world, Validate validate, Word stack)
        : owner_(owner), services_(services), world_(world), validate_(validate), stack_(stack) {}
    Owner owner_;
    const Services &services_;
    const void *world_;
    Validate validate_;
    Word stack_;

    bool permitted(Memory &memory, const Abi &abi, const Observer &observer, const Services &services) const {
        return !abi.active_mmx && !abi.x87_depth && permitted(memory, abi.eflags, observer, services);
    }
    bool permitted(Memory &memory, Word flags, const Observer &observer, const Services &services) const {
        const auto &c = services.instruction_cursor;
        return !observer && &services == &services_ && &memory == &owner_.bank &&
            !(flags & 0x400u) &&
            world_ && validate_ && c.executor == std::this_thread::get_id() &&
            services.instruction && services.required_owner && validate_(world_, owner_, services) &&
            services.immutable_instruction_cursor.identifies(services) &&
            native_required_owner_policy_detail::preserves_instruction_policy(services) &&
            c.position == &owner_.cursor && c.callback_type && services.instruction.target_type() == *c.callback_type &&
            c.literal_service_sites && c.service_sites.size() == 3 && c.service_sites[0] == 0x38846eu &&
            c.service_sites[1] == 0x21f590u && c.service_sites[2] == 0x33b595u &&
            !(c.first_trace && *c.first_trace) && !(c.second_trace && *c.second_trace);
    }

    // A single ordinary extent proves the guest words disjoint, including
    // after child callbacks replace the backing. Never retain it over a call.
    template<class... State>
    const std::byte *frame(Word at, Word bytes, const State &...state) const {
        if ((at & 3u) || at < owner_.low || std::uint64_t(at) + bytes > owner_.high ||
            !owner_.receipts || !owner_.unwatched || !owner_.unwatched(owner_.receipts, at, bytes)) return nullptr;
        const auto extent = owner_.bank.try_write_extent(at, bytes);
        if (!extent) return nullptr;
        const auto aliases = [&](auto &object) {
            const auto host = std::as_bytes(std::span(&object, 1));
            const std::less<const std::byte *> before;
            return before(host.data(), extent->data() + bytes) &&
                   before(extent->data(), host.data() + host.size());
        };
        if (aliases(owner_.cursor) || (aliases(state) || ...)) return nullptr;
        return extent->data();
    }
    static Word word(const std::byte *p) {
        Word value;
        std::memcpy(&value, p, sizeof(value));
        return value;
    }
};

class Scope : private Stack {
public:
    using Validate = Stack::Validate;
    // Without the particle frame root only 17BA78's nested register
    // call and its following 17BA85 matrix product can use this permit.
    Scope(Owner owner, const Services &services, const void *world, Validate validate,
          Word stack = 0, const FloatingPoint *fp = nullptr, Particle particle = nullptr)
        : Stack(owner, services, world, validate, stack), fp_(fp), particle_(particle) {
        static const bool disabled = reference("HALO2_REFERENCE_FRAME_EFFECT_TRANSFER");
        Provider::current = previous_ || disabled ? nullptr : &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;

private:
    const FloatingPoint *fp_;
    Particle particle_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this,
        [](const void *context, Memory &memory, Abi &abi, const Observer &observer,
           const Services &services, Word site, Word caller) {
            return static_cast<const Scope *>(context)->transfer(memory, abi, observer, services, site, caller);
        },
        [](const void *context, Memory &memory, const Observer &observer, const Services &services,
           Word flags, BasisInput input) {
            const auto &scope = *static_cast<const Scope *>(context);
            return basis_product(scope.owner_, input, scope.permitted(memory, flags, observer, services));
        }};

    bool tail(Abi &abi) const {
        const auto &gp = abi.gp;
        if (gp[4] != stack_ || stack_ < 32u) return false;
        const auto *saved = frame(stack_ - 32u, 40u, abi);
        if (!saved || word(saved + 32) != 0x60300000u) return false;
        // 179EC8 jumps. The root return and delta remain at the original
        // ESP. 177830 subtracts 10h before the four descending saves.
        const std::array<Lease::CallWord, 4> pushes{{
            {0x177833u, gp[3]}, {0x177834u, gp[5]}, {0x177835u, gp[6]}, {0x177836u, gp[7]}}};
        return Lease::try_push_call_four(owner_.bank, stack_ - 16u, owner_.cursor, pushes, owner_.serial);
    }
    bool update(Abi &abi) const {
        auto &gp = abi.gp;
        if (stack_ < 40u || gp[4] != stack_ - 32u) return false;
        const auto *saved = frame(stack_ - 40u, 48u, abi);
        if (!saved || word(saved + 40) != 0x60300000u) return false;
        // 17789A reloads the step for every unattached component. A child
        // can change its bits or rebind the entire stack before the next one.
        const Word step = word(saved + 44);
        if (!Lease::try_push_call_pair(owner_.bank, gp[4], owner_.cursor, {0x17789eu, step},
                                       {0x1778a1u, 0x1778a6u}, owner_.serial)) return false;
        gp[2] = step;
        gp[1] = gp[3];
        gp[4] -= 8u;
        return true;
    }
    bool location(Abi &abi) const {
        auto &gp = abi.gp;
        const Word top = gp[4];
        if (top < 12u || gp[1] != top + 0x1cu || gp[7] != gp[1] || gp[0] != gp[6]) return false;
        const auto *saved = frame(top - 12u, 0x28u + 52u, abi);
        if (!saved || word(saved + 20) != 0x17ba7du || word(saved + 24) != gp[6]) return false;
        // 17DE06 passes EAX, ECX and EDX. Only the return address and
        // saved ESI are pushed here. The callee keeps its comparison
        // flags and the potentially observable EDI store at 17DD55.
        if (!Lease::try_push_call_pair(owner_.bank, top, owner_.cursor, {0x17de06u, 0x17de0bu},
                                       {0x17dd54u, gp[6]}, owner_.serial)) return false;
        gp[4] -= 8u;
        return true;
    }
    bool finish(Abi &abi, Word site, Word caller, Counts *stats) const {
        auto &gp = abi.gp;
        const bool particles = site == 0x177877u;
        if (particles ? stack_ < 32u || gp[4] != stack_ - 32u :
            caller < 12u || gp[4] != caller - 12u || (site != 0x17ddb8u && site != 0x17dd7au)) return false;
        const auto *saved = frame(gp[4], particles ? 36u : 12u, abi);
        if (!saved || (particles ? word(saved + 32) != 0x60300000u : word(saved + 8) != 0x17de0bu))
            return false;
        // Reload the actual saves. Either child can have overwritten them.
        gp[7] = word(saved);
        gp[6] = word(saved + 4);
        if (particles) {
            gp[5] = word(saved + 8);
            gp[3] = word(saved + 12);
            gp[4] += 16u; // 177874 still owns the ADD flags and RET 4.
            if (stats) ++stats->frame_returns;
        } else {
            gp[4] += 12u;
            if (stats) ++stats->matrix_returns;
        }
        owner_.cursor = site;
        return true;
    }
    bool transfer(Memory &memory, Abi &abi, const Observer &observer, const Services &services,
                  Word site, Word caller) const {
        const bool particles = site == 0x179ec8u || site == 0x1778a1u || site == 0x177877u;
        if (particles ? !particle_ || !fp_ || reference_particles() : reference_location()) return false;
        auto *stats = metrics();
        const bool allowed = permitted(memory, abi, observer, services);
        if (site == 0x177877u || site == 0x17ddb8u || site == 0x17dd7au)
            return allowed && finish(abi, site, caller, stats);
        if (stats) ++stats->calls;
        if (!allowed || !(site == 0x179ec8u ? tail(abi) : site == 0x1778a1u ? update(abi) :
                          site == 0x17de06u && location(abi))) {
            if (stats) ++stats->declined;
            return false;
        }
        if (stats) {
            ++stats->direct;
            stats->tails += site == 0x179ec8u;
            stats->updates += site == 0x1778a1u;
            stats->steps += site == 0x1778a1u;
            stats->locations += site == 0x17de06u;
            stats->stores += site == 0x179ec8u ? 4u : 2u;
        }
        if (site == 0x1778a1u) particle_(memory, 0x1778d0u, abi, *fp_, services, observer);
        return true;
    }
};
} // namespace halo2::native_frame_effect_transfer
