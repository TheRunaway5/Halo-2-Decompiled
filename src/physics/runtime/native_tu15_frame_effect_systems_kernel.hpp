#pragma once

#include "physics/runtime/native_tu15_frame_effect_systems.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <thread>

namespace halo2::native_frame_effect_systems {
using Owner = native_frame_tick::Owner;
using Lease = SourceRuntimeNativeWriteLease;

struct Counts : Reads {
    std::uint64_t calls{}, direct{}, declined{}, systems{}, first{}, following{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native effect systems: calls=%llu direct=%llu declined=%llu systems=%llu "
            "first=%llu following=%llu stores=%llu handles=%llu cursors=%llu modes=%llu effects=%llu\n",
            (unsigned long long)calls, (unsigned long long)direct, (unsigned long long)declined,
            (unsigned long long)systems, (unsigned long long)first, (unsigned long long)following,
            (unsigned long long)stores, (unsigned long long)handles, (unsigned long long)cursors,
            (unsigned long long)modes, (unsigned long long)effects);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool reference() {
    static const bool enabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_EFFECT_SYSTEMS",
                                "HALO2_REFERENCE_WEAPON_EFFECT_FRAME",
                                "HALO2_REFERENCE_WEAPON_EFFECT_SYSTEMS"})
            if (const auto *value = std::getenv(key); value && *value) return true;
        return false;
    }();
    return enabled;
}
inline bool reference_iterator() {
    static const bool enabled = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_WEAPON_EFFECT_LOCATION_ITERATOR");
        return value && *value;
    }();
    return enabled;
}

class Scope {
public:
    using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
    Scope(Owner owner, const Services &services, const void *world, Validate validate, Word stack)
        : owner_(owner), services_(services), world_(world), validate_(validate), stack_(stack) {
        Provider::current = previous_ || reference() ? nullptr : &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
private:
    Owner owner_;
    const Services &services_;
    const void *world_;
    Validate validate_;
    Word stack_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this,
        [](const void *context, Memory &memory, Abi &abi, const Observer &observe,
           const Services &services, Word site, Inputs &input) {
            return static_cast<const Scope *>(context)->begin(memory, abi, observe, services, site, input);
        }};

    bool permitted(Memory &memory, const Abi &abi, const Observer &observe, const Services &services) const {
        const auto &c = services.instruction_cursor;
        return !observe && &services == &services_ && &memory == &owner_.bank &&
            !abi.active_mmx && !abi.x87_depth && !(abi.eflags & 0x400u) &&
            world_ && validate_ && c.executor == std::this_thread::get_id() &&
            services.instruction && services.required_owner && validate_(world_, owner_, services) &&
            services.immutable_instruction_cursor.identifies(services) &&
            native_required_owner_policy_detail::preserves_instruction_policy(services) &&
            c.position == &owner_.cursor && c.callback_type && services.instruction.target_type() == *c.callback_type &&
            c.literal_service_sites && c.service_sites.size() == 3 && c.service_sites[0] == 0x38846eu &&
            c.service_sites[1] == 0x21f590u && c.service_sites[2] == 0x33b595u &&
            !(c.first_trace && *c.first_trace) && !(c.second_trace && *c.second_trace);
    }

    // 179DF0 saves four registers. 179ED0 adds two incoming words,
    // 0x54 locals and four saves. 17DCE0 saves three registers below
    // its four incoming words, then updates the caller's cursor at +14.
    // One extent proves distinct guest words even on remounted backing.
    bool frame(Word top, bool systems) const {
        const Word depth = systems ? 16u : 16u + 8u + 0x54u + 16u;
        const Word below = systems ? 8u + 0x54u + 16u : 16u + 12u;
        const Word bytes = below + (systems ? 0u : 0x18u);
        if (stack_ < depth || top != stack_ - depth || (top & 3u) || top < below ||
            top - below < owner_.low || stack_ > owner_.high || !owner_.receipts || !owner_.unwatched ||
            !owner_.unwatched(owner_.receipts, top - below, bytes)) return false;
        const auto extent = owner_.bank.try_write_extent(top - below, bytes);
        if (!extent) return false;
        const auto pc = std::as_bytes(std::span(&owner_.cursor, 1));
        const std::less<const std::byte *> before;
        return !before(pc.data(), extent->data() + bytes) || !before(extent->data(), pc.data() + pc.size());
    }

    bool begin(Memory &memory, Abi &abi, const Observer &observe, const Services &services,
               Word site, Inputs &input) const {
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
        auto &gp = abi.gp;
        const Word top = gp[4];
        const bool systems = site == 0x179e51u;
        if ((!systems && ((site != 0x179f88u && site != 0x179ffcu) || reference_iterator())) ||
            !permitted(memory, abi, observe, services) || !frame(top, systems)) return decline();
        if (systems) {
            if (!Lease::try_push_call_pair(owner_.bank, top, owner_.cursor, {0x179e50u, gp[6]},
                                           {site, site + 5u}, owner_.serial)) return decline();
            input = {gp[6], 0, 0, stats};
            gp[4] = top - 8u;
        } else {
            const Word cursor = top + 0x14u;
            const std::array<Lease::CallWord, 4> pushes{{
                {site - 7u, gp[0]}, {site - 2u, cursor}, {site - 1u, gp[5]}, {site, site + 5u}}};
            if (!Lease::try_push_call_four(owner_.bank, top, owner_.cursor, pushes, owner_.serial)) return decline();
            input = {gp[5], cursor, gp[0], stats};
            gp[1] = cursor;
            gp[4] = top - 16u;
        }
        if (stats) {
            ++stats->direct;
            stats->systems += systems;
            stats->first += site == 0x179f88u;
            stats->following += site == 0x179ffcu;
            stats->stores += systems ? 2u : 4u;
        }
        return true;
    }
};
} // namespace halo2::native_frame_effect_systems
