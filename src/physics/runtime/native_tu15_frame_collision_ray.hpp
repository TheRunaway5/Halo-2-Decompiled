#pragma once
#include "physics/runtime/native_tu15_collision_ray_arguments.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_collision_ray {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using native_collision_ray_detail::Arguments;
using native_collision_ray_detail::PreparedArguments;
using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
using Enter = bool (*)(State &, const Arguments &);
inline constexpr Word contact = 0x2c308b, swarm = 0x2c37fb;
inline constexpr Word probe = 0x14db16, secondary_probe = 0x14dba8;
inline bool is_probe(Word site) { return site == probe || site == secondary_probe; }

// 16C620 belongs to LiveSupport. Use its actual entry so that a refused
// geometry query, a changed shape or an interrupted child still follows
// the same continuation. No borrowed storage crosses that call.
template<class Live, class Target>
bool deliver(State &parent, const Arguments &args, Target target) {
    Live child{parent.memory, parent.observe, parent.services, parent.image};
    native_frame_tick::copy_live_state(child, parent);
    try {
        if (!PreparedArguments::try_deliver(child, args, target)) return false;
    } catch (...) {
        native_frame_tick::copy_live_state(parent, child);
        throw;
    }
    native_frame_tick::copy_live_state(parent, child);
    return true;
}
bool enter_live(State &, const Arguments &);

enum class Group { particle, lightmap, gameplay };
struct Caller {
    Group group;
    unsigned index;
};
inline Caller caller(Word site) {
    switch (site) {
    case contact: return {Group::particle, 0};
    case swarm: return {Group::particle, 1};
    case probe: return {Group::lightmap, 0};
    case secondary_probe: return {Group::lightmap, 1};
    case 0xc6a14u: return {Group::gameplay, 0};
    case 0xc6a7cu: return {Group::gameplay, 1};
    case 0x1af479u: return {Group::gameplay, 2};
    case 0x1adac2u: return {Group::gameplay, 3};
    case 0x16d672u: return {Group::gameplay, 4};
    case 0xd96feu: return {Group::gameplay, 5};
    case 0xd9791u: return {Group::gameplay, 6};
    case 0xd980cu: return {Group::gameplay, 7};
    default: return {Group::gameplay, 8};
    }
}

struct Counts {
    const Group group;
    std::array<unsigned long long, 8> completed{};
    unsigned long long faults{}, policy{}, inputs{};
    ~Counts() {
        auto delivered = faults;
        for (auto n : completed) delivered += n;
        if (!(delivered || policy || inputs)) return;
        const auto &c = completed;
        if (group == Group::gameplay) {
            std::fprintf(stderr, "Native gameplay rays: raised=%llu center=%llu segment=%llu target=%llu "
                "muzzle=%llu offset=%llu shifted=%llu occlusion=%llu faults=%llu policy=%llu inputs=%llu arguments=%llu\n",
                c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], faults, policy, inputs, 6 * delivered);
        } else {
            const bool probes = group == Group::lightmap;
            std::fprintf(stderr, "Native %s rays: %s=%llu %s=%llu faults=%llu policy=%llu inputs=%llu arguments=%llu\n",
                probes ? "lightmap" : "particle", probes ? "primary" : "contact", c[0],
                probes ? "secondary" : "swarm", c[1], faults, policy, inputs, 6 * delivered);
        }
    }
};
inline Counts *counts(Group group) {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS");
    if (!enabled) return nullptr;
    thread_local Counts lightmaps{Group::lightmap}, particles{Group::particle}, gameplay{Group::gameplay};
    if (group == Group::gameplay) return &gameplay;
    return group == Group::lightmap ? &lightmaps : &particles;
}
inline bool reference(Word site) {
    static const auto flag = [](const char *key) {
        const auto *p = std::getenv(key);
        return p && *p && *p != '0';
    };
    static const bool disabled = flag("HALO2_REFERENCE_COLLISION_RAY") || flag("HALO2_VERIFY_COLLISION_RAY") ||
        flag("HALO2_REFERENCE_INSTRUCTION_CALLBACKS") || flag("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS") ||
        flag("HALO2_REFERENCE_SCALAR_VECTOR_READS");
    static const bool particles = flag("HALO2_REFERENCE_FRAME_PARTICLE_RAY");
    static const bool lightmaps = flag("HALO2_REFERENCE_FRAME_LIGHTMAP_RAY");
    static const bool gameplay = flag("HALO2_REFERENCE_FRAME_GAMEPLAY_RAY");
    const auto kind = caller(site).group;
    return disabled || (kind == Group::gameplay ? gameplay : kind == Group::lightmap ? lightmaps : particles);
}

// A projected model query may forward this one child to its original
// World. The wrapper must authenticate both tables and both memory owners.
struct ProbeRoute {
    const Services *parent{};
    bool (*matches)(const SourcePhysicsContactMemory &, const Services &,
                    const SourcePhysicsContactMemory &, const Services &) noexcept {};
};

class Scope {
    inline static thread_local const Scope *active_{};
    const Scope *previous_{active_};
    const Owner owner_;
    const void *world_;
    const Validate valid_;
    const Enter enter_;
    const ProbeRoute route_;
    bool enter(State &s, const Arguments &args, const Services &services) const {
        if (&s.services == &services) return enter_(s, args);
        // Same destination as the adapter's required-owner callback. Keep
        // the projection local to its parent, including on a stopped child.
        State direct{owner_.bank, s.observe, services, s.image};
        native_frame_tick::copy_live_state(direct, s);
        try {
            if (!enter_(direct, args)) return false;
        } catch (...) {
            native_frame_tick::copy_live_state(s, direct);
            throw;
        }
        native_frame_tick::copy_live_state(s, direct);
        return true;
    }
public:
    Scope(Owner owner, const void *world, Validate valid, Enter enter, ProbeRoute route = {}) :
        owner_(owner), world_(world), valid_(valid), enter_(enter), route_(route) { active_ = this; }
    ~Scope() { active_ = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;

    // The callers keep the six original pushes and the CALL word. The
    // final permission check is after these stores because a write guard
    // can change the packet or install a different service or observer.
    static bool invoke(State &s, Word site, const Arguments &a, bool traced) {
        const auto *scope = active_;
        if (reference(site)) return false;
        const auto from = caller(site);
        if (from.index >= 8) return false;
        auto *stats = counts(from.group);
        if (!scope) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto &owner = scope->owner_;
        const auto *pc = s.live_instruction_cursor();
        const auto &route = scope->route_;
        const bool projected = &s.memory != &owner.bank && is_probe(site) && route.parent &&
            route.matches && route.matches(s.memory, s.services, owner.bank, *route.parent);
        const auto &services = projected ? *route.parent : s.services;
        if (traced || s.image != SourcePhysicsContactImage::TitleUpdate15 || s.observe ||
            s.active_mmx || s.fp.count || s.fp.top || (s.other_flags & 0x400) ||
            !scope->world_ || !scope->valid_ || !scope->enter_ ||
            (!projected && &s.memory != &owner.bank) || !services.required_owner ||
            !native_required_owner_policy_detail::preserves_instruction_policy(services) ||
            !pc || pc->position != &owner.cursor || !State::has_literal_service_sites(*pc) ||
            (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
            !scope->valid_(scope->world_, owner, services)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (a.entry_esp < owner.low || std::uint64_t(a.entry_esp) + 28 > owner.high) {
            if (stats) ++stats->inputs;
            return false;
        }
        try {
            if (!scope->enter(s, a, services)) {
                if (stats) ++stats->inputs;
                return false;
            }
        } catch (...) {
            if (stats) ++stats->faults;
            throw;
        }
        if (stats) ++stats->completed[from.index];
        return true;
    }
};
} // namespace halo2::native_frame_collision_ray
