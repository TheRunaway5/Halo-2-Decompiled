#pragma once

#include "physics/runtime/native_tu15_frame_ik_chain_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_ik_chain_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame IK chain fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
            calls, direct, busy, policy);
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
                "HALO2_REFERENCE_FRAME_IK_CHAIN_FAST", "HALO2_REFERENCE_IK_CHAIN_FAST",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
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
    bool try_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    }
    bool try_u16(Word addr, std::uint16_t &out) const {
        if (addr > 0xffffffffu - 1u) return false;
        const auto v = owner_.bank.try_read_view(addr, 2u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 2u);
        return true;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0xacu || (top & 3u) || top - 0xacu < owner_.low || top > owner_.high - 16u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word tags{}, tag_def{}, nodes_ptr{};
        std::uint16_t parent_u16{}, gp_u16{};
        const Word tidx = req.gp[0] & 0xffffu;
        const Word node_off = (req.gp[6] * 3u) << 5u;
        if (!owner_.bank.try_write_extent(top - 0xacu, 0xacu) ||
            !owner_.unwatched(owner_.receipts, top - 0xacu, 0xacu) ||
            !try_u32(0x4f0414u, tags) ||
            !try_u32(tags + (tidx << 4u) + 8u, tag_def) ||
            !try_u32(tag_def + 0x4cu, nodes_ptr) ||
            !try_u16(nodes_ptr + node_off + 4u, parent_u16)) {
            if (stats) ++stats->policy;
            return false;
        }
        bool second_branch = false;
        Word parent_i32 = 0u, parent_off = 0u, gp_i32 = 0u;
        if (parent_u16 != 0xffffu) {
            parent_i32 = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(parent_u16)));
            parent_off = (parent_i32 * 3u) << 5u;
            if (!try_u16(nodes_ptr + parent_off + 4u, gp_u16)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (gp_u16 != 0xffffu) {
                if (stats) ++stats->busy;
                return false;
            }
            gp_i32 = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(gp_u16)));
            second_branch = true;
        }
        s.gp = req.gp;
        s.flags.cf = req.flags.cf;
        s.flags.pf = req.flags.pf;
        s.flags.af = req.flags.af;
        s.flags.zf = req.flags.zf;
        s.flags.sf = req.flags.sf;
        s.flags.of = req.flags.of;
        owner_.cursor = req.site;
        s.push(req.site, req.resume);
        s.gp[4] = s.flags.minus(s.gp[4], 0xa4u, 4);
        s.push(0x1e13a4u, s.gp[5]);
        if (second_branch) {
            physics_step_detail::w(s.memory, s.observe, 0x1e13c4u, s.gp[4] + 4u, 4u, parent_i32);
            physics_step_detail::w(s.memory, s.observe, 0x1e13d7u, s.gp[4] + 8u, 4u, gp_i32);
            s.gp[0] = gp_i32;
            s.gp[1] = parent_off;
            s.gp[2] = node_off;
        } else {
            s.gp[0] = nodes_ptr;
            s.gp[1] = (tags & 0xffff0000u) | parent_u16;
            s.gp[2] = node_off;
        }
        s.gp[5] = s.pop();
        s.gp[4] = s.flags.plus(s.gp[4], 0xa4u, 4);
        s.pop();
        s.gp[4] += 16u;
        owner_.cursor = 0x1e14ebu;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        (void)s; (void)req;
        return false;
#endif
    }
public:
    Scope(Owner owner, const Services &live, const World &world)
        : owner_(owner), live_(live), world_(world) {
        if (!reference()) Provider::current = &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_frame_ik_chain_fast
