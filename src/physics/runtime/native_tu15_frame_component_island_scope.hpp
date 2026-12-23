#pragma once

#include "physics/runtime/native_tu15_frame_component_island.hpp"
#include "physics/runtime/native_tu15_phantom_island.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_component_island {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame component island: calls=%llu direct=%llu policy=%llu\n",
            calls, direct, policy);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {
                "HALO2_REFERENCE_FRAME_COMPONENT_ISLAND", "HALO2_REFERENCE_PHANTOM_ISLAND",
                "HALO2_REFERENCE_COMPONENT_ISLAND", "HALO2_REFERENCE_UPDATE_COMMON",
                "HALO2_VERIFY_UPDATE_COMMON", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                "HALO2_REFERENCE_WARM_SCALAR_STORE", "HALO2_CENSUS_NATIVE_BRIDGES",
                "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference() ||
               native_phantom_island_detail::reference_enabled();
    }();
    return disabled;
}

template<class World> class Scope {
    const Owner owner_;
    const Services &live_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Request r) {
        return static_cast<const Scope *>(p)->invoke(s, r);
    }};
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        static constexpr std::uint32_t sites[] = {
            0x1d9ec0u, 0x1d9ec1u, 0x1d9ec4u, 0x1d9ec5u, 0x1d9ec6u, 0x1d9ec8u,
            0x1d9ecau, 0x1d9eccu, 0x1d9eceu, 0x1d9ecfu, 0x1d9ed1u, 0x1d9ed4u,
            0x1d9ed8u, 0x1d9edcu, 0x1d9eddu, 0x1d9ee2u, 0x1d9ee5u, 0x1d9ee7u,
            0x1d9eeau, 0x1d9eebu, 0x1d9eeeu, 0x1d9ef0u, 0x1d9ef2u, 0x1d9ef3u,
            0x1d9ef4u, 0x1d9ef6u, 0x1d9ef7u, 0x1d9ef8u, 0x1d9ef9u, 0x1d9efau,
            0x1d9efbu, 0x1d9efdu, 0x1d9efeu, 0x1d9effu, 0x1d9f00u, 0x1d9f01u,
            0x1d9f03u, 0x1d9f04u, 0x1d9f05u};
        static constexpr std::uint32_t body_sites[] = {
            0x315c90u, 0x315c93u, 0x315c95u, 0x315c97u, 0x315c9bu,
            0x315c9eu, 0x315ca1u, 0x315ca4u, 0x315ca8u, 0x315caau};
        native_phantom_island_detail::InstructionSites binding{}, body_binding{};
        const Word top = r.gp[4];
        const Word comp = r.gp[6];
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            !native_phantom_island_detail::admit(s, sites, binding) ||
            !native_phantom_island_detail::admit(s, body_sites, body_binding) ||
            std::endian::native != std::endian::little ||
            top < 28u || (top & 3u) || top - 28u < owner_.low || top > owner_.high ||
            comp > 0xffffffffu - 0x77u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto read4 = [&](Word addr, Word &out) -> bool {
            if (addr > 0xfffffffcu) return false;
            if (const auto *p = owner_.bank.direct_page(addr, 4u)) {
                std::memcpy(&out, p->bytes + (addr & 4095u), 4u);
                return true;
            }
            const auto view = owner_.bank.try_read_view(addr, 4u);
            if (!view || view->size() != 4u) return false;
            std::memcpy(&out, view->data(), 4u);
            return true;
        };
        Word count = 0u, entries = 0u;
        if (!owner_.bank.try_write_extent(top - 28u, 28u) ||
            !read4(comp + 0x74u, count)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto signed_count = std::bit_cast<std::int32_t>(count);
        if (signed_count > 64) {
            if (stats) ++stats->policy;
            return false;
        }
        if (signed_count > 0) {
            if (!read4(comp + 0x70u, entries)) {
                if (stats) ++stats->policy;
                return false;
            }
            for (std::int32_t i = 0; i < signed_count; ++i) {
                const Word elem_off = Word(i) * 0x60u + 0x40u;
                Word body = 0u, island = 0u;
                if (entries > 0xffffffffu - elem_off - 3u ||
                    !read4(entries + elem_off, body) ||
                    body > 0xffffffffu - 0x47u ||
                    !read4(body + 0x44u, island) ||
                    (island && (island > 0xffffffffu - 0x29u || !owner_.bank.try_read_view(island + 0x29u, 1u)))) {
                    if (stats) ++stats->policy;
                    return false;
                }
            }
        }
        s.gp = r.gp;
        s.flags.cf = r.flags.cf;
        s.flags.pf = r.flags.pf;
        s.flags.af = r.flags.af;
        s.flags.zf = r.flags.zf;
        s.flags.sf = r.flags.sf;
        s.flags.of = r.flags.of;
        owner_.cursor = r.site;
        s.push(r.site, r.resume);
        using physics_step_detail::si;
        constexpr auto rd = [](const auto &mem, Word addr, unsigned bytes = 4) {
            return physics_step_detail::r(mem, addr, bytes);
        };
        auto &registers = s.gp;
        const auto push = [&](Word site, unsigned index) {
            binding.mark(site);
            s.push(site, registers[index]);
        };
        const auto pop = [&](Word site, unsigned index) {
            binding.mark(site);
            registers[index] = s.pop();
        };
        push(0x1d9ec0u, 1);
        binding.mark(0x1d9ec1u);
        auto cur_count = registers[0] = rd(s.memory, registers[6] + 0x74u);
        push(0x1d9ec4u, 3);
        push(0x1d9ec5u, 5);
        s.set(3, s.flags.logic(0, 1), 1);
        registers[5] = s.flags.logic(0, 4);
        s.flags.logic(cur_count, 4);
        const bool has_entries = si(cur_count) > 0;
        bool active = false;
        if (has_entries) {
            push(0x1d9eceu, 7);
            registers[7] = s.flags.logic(0, 4);
            do {
                binding.mark(0x1d9ed1u);
                const auto cur_entries = registers[0] = rd(s.memory, registers[6] + 0x70u);
                binding.mark(0x1d9ed4u);
                registers[1] = rd(s.memory, cur_entries + registers[7] + 0x40u);
                registers[2] = registers[4] + 15u;
                push(0x1d9edcu, 2);
                binding.mark(0x1d9eddu);
                s.push(0x1d9eddu, 0x1d9ee2u);
                native_phantom_island_detail::query_body_frame(
                    s, 0, [&](auto site) { body_binding.mark(site); });
                binding.mark(0x1d9ee2u);
                const auto activity = rd(s.memory, registers[0], 1);
                s.flags.minus(activity, 0, 1);
                active = activity != 0;
                if (active) break;

                binding.mark(0x1d9ee7u);
                cur_count = registers[0] = rd(s.memory, registers[6] + 0x74u);
                registers[5] = s.flags.increment(registers[5], 4, false);
                registers[7] = s.flags.plus(registers[7], 0x60u, 4);
                s.flags.minus(registers[5], cur_count, 4);
            } while (si(registers[5]) < si(cur_count));
            pop(active ? 0x1d9ef9u : 0x1d9ef2u, 7);
        }
        struct RestoreSites { Word ebp, ebx, ecx, ret; };
        static constexpr RestoreSites empty{0x1d9f00u, 0x1d9f03u, 0x1d9f04u, 0x1d9f05u};
        static constexpr RestoreSites inactive{0x1d9ef3u, 0x1d9ef6u, 0x1d9ef7u, 0x1d9ef8u};
        static constexpr RestoreSites found{0x1d9efau, 0x1d9efdu, 0x1d9efeu, 0x1d9effu};
        const auto &exit = !has_entries ? empty : (active ? found : inactive);
        pop(exit.ebp, 5);
        s.set(0, active ? 1u : s.reg(3, 1), 1);
        pop(exit.ebx, 3);
        pop(exit.ecx, 1);
        binding.mark(exit.ret);
        s.pop();
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        return false;
#endif
    }
public:
    Scope(Owner owner, const Services &live, const World &world)
        : owner_(owner), live_(live), world_(world) {
        Provider::current = previous_ ? previous_ : (reference() ? nullptr : &provider_);
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_component_island
