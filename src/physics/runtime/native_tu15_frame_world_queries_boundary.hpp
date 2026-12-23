#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include "physics/runtime/native_tu15_aim_clusters_systems.hpp"
#include "physics/runtime/native_tu15_census_admission.hpp"
#include "rendering/effects/native_tu15_particle_birth_observer.hpp"
#include <bit>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <type_traits>

namespace halo2::native_frame_world_queries {
using Word = std::uint32_t;
using Half = std::uint16_t;
using Byte = std::uint8_t;
namespace sse = native_aim_clusters::sse;
namespace fp = physics_world_runtime_detail;
inline constexpr Word none = 0xffffffffu;

inline bool reference() {
    static const bool value = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_WORLD_QUERIES");
        return p && *p;
    }();
    return value;
}

// Views hold ordinary TU1.5 fields only. Copy immediately to avoid carrying
// pointers across observers, virtual accesses, source writes or child calls.
template<class T>
std::optional<T> ordinary(const SourcePhysicsContactMemory &memory, Word address) {
    static_assert(std::is_trivially_copyable_v<T>);
    if constexpr (std::endian::native != std::endian::little) return {};
    if (std::uint64_t(address) + sizeof(T) > (std::uint64_t{1} << 32)) return {};
    T result;
    if (const auto *page = memory.direct_page(address, sizeof(T))) {
        std::memcpy(&result, page->bytes + (address & 4095u), sizeof(T));
    } else {
        const auto bytes = memory.try_read_view(address, sizeof(T));
        if (!bytes || bytes->size() != sizeof(T)) return {};
        std::memcpy(&result, bytes->data(), sizeof(T));
    }
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
    execution_accounting::RequiredCall::copied(memory,address,sizeof(T));
#endif
    return result;
}

struct Resume { Word pc; };

// The selected TU1.5 image determines data, return addresses and virtual
// targets. World independently chooses which addresses its observers see.
// The direct and virtual child routes still take canonical call sites.
template<class State>
struct Queries {
    using Child = void (*)(State &, Word, Word);
    State &s;
    Child child;
    Word first, last, delta;
    Word *cursor{};
    decltype(fp::WorldState::gp) &gp = s.gp;
    decltype(fp::WorldState::flags) &flags = s.flags;
    std::span<const Word> remap_sites{};
    bool remapped{};

    bool admit() {
        cursor = nullptr;
        remapped = false;
        if (!sse::available || s.image != SourcePhysicsContactImage::TitleUpdate15 || s.active_mmx)
            return false;
        if (!s.services.instruction) return !s.observe;
        // Phantom's synchronous adapter forwards canonical instructions to
        // a selected-image cursor. Stores must still use canonical PCs.
        // A child may change any of the adapter, table or upstream policy.
        if constexpr (requires { s.selected_observation_pcs; }) {
            if (!s.selected_observation_pcs) {
                const auto *map = s.services.instruction.template target<PhysicsInstructionRemapTu15>();
                auto sites = remap_sites;
                // Only prepared World owners with authenticated PC pairs
                // supply this lookup. Recheck the live adapter on every
                // return, without retaining a pointer to its bindings.
                if constexpr (requires { State::world_observation_sites(first, last, delta); })
                    if (map && sites.empty()) sites = State::world_observation_sites(first, last, delta);
                if (map && !sites.empty()) {
                    const auto *policy = map->live_cursor();
                    if (!policy || (policy->first_trace && *policy->first_trace) ||
                        (policy->second_trace && *policy->second_trace) ||
                        (s.observe && !policy->observation_only_stores)) return false;
                    for (const auto pc : policy->service_sites)
                        if (pc >= first && pc <= last) return false;
                    if (!map->covers(sites, delta)) return false;
                    cursor = policy->position;
                    remapped = true;
                    return true;
                }
            }
        }
        if (!s.instruction_cursor)
            return !s.observe && native_census_detail::uncursored(s, first - delta, last);
        const auto *policy = s.live_instruction_cursor();
        if (!policy || !s.literal_service_sites || !State::has_literal_service_sites(*policy) ||
            (policy->first_trace && *policy->first_trace) ||
            (policy->second_trace && *policy->second_trace)) return false;
        if (s.observe && !policy->observation_only_stores) {
            // Only these two event owners run with the weapon-birth collector.
            // call() repeats admission after every service, before the next read.
            if (delta || (first != 0x18c090 && first != 0x18c130) ||
                !native_particle_birth_observer_detail::active(s)) return false;
        }
        for (const auto pc : policy->service_sites)
            if (pc >= first - delta && pc <= last) return false;
        cursor = policy->position;
        return true;
    }
    Word at(Word site) const {
        Word pc = site;
        if constexpr (requires { s.selected_observation_pcs; })
            if (!s.selected_observation_pcs) pc -= delta;
        if (cursor) *cursor = remapped ? site : pc;
        return pc;
    }
    template<class T = Word> Word read(Word site, Word address) const {
        at(site);
        if (const auto value = ordinary<T>(s.memory, address)) return *value;
        return physics_step_detail::r(s.memory, address, sizeof(T));
    }
    void store(Word site, Word address, Word value, unsigned width = 4) const {
        physics_step_detail::w(s.memory, s.observe, at(site), address, width, value);
    }
    void push(Word site, Word value) const { s.push(at(site), value); }
    Word pop(Word site) const {
        const Word value = read(site, gp[4]);
        gp[4] += 4;
        return value;
    }
    void finish(Word site, Word arguments = 0) const {
        pop(site);
        gp[4] += arguments;
    }
    void call(Word site, Word next, Word target = 0) {
        push(site, next);
        child(s, site - delta, target);
        if (!admit()) throw Resume{next - delta};
    }
    bool equal(Word a, Word b, unsigned width = 4) const {
        flags.minus(a, b, width);
        return flags.zf;
    }
    bool test(Word value, unsigned width = 4) const {
        flags.logic(value, width);
        return !flags.zf;
    }

    void material();
    void owner_handle();
    void shape_query();
    void impact();
    void subtract_size();
    void invalidate();
    void attach();
    void property();
    void point();
    void storage();
    void new_contact();
    void detach();
    void dispose();
    void deallocate();
    void queue();
    void notify();
    void drain();
    void base_vtable();
};

template<Word canonical, Word first, Word last, class State, class Method>
Word run(State &s, typename Queries<State>::Child child, Method method) {
    Queries<State> frame{s, child, first, last, first - canonical};
    if (reference() || !frame.admit()) return none;
    try {
        method(frame);
        return 0;
    } catch (Resume resume) {
        return resume.pc;
    }
}
} // namespace halo2::native_frame_world_queries
