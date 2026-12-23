#pragma once

#include "physics/runtime/native_tu15_frame_point_location.hpp"
#include "physics/runtime/native_tu15_frame_bsp_point_leaf_scope.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_point_location {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame point location: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_POINT_LOCATION", "HALO2_REFERENCE_POINT_LOCATION",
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
    bool try_u16(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 1u) return false;
        const auto v = owner_.bank.try_read_view(addr, 2u);
        if (!v) return false;
        std::uint16_t val{};
        std::memcpy(&val, v->data(), 2u);
        out = val;
        return true;
    }
    bool try_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word out_loc = req.gp[6];
        // MCC intercept at 0x171eb2u must never be bypassed.
        if (req.site == 0x171eb2u ||
            !native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high ||
            out_loc > 0xffffffffu - 7u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word bsp_idx{}, bsp_col{}, leaf{}, bsp_ptr{}, leaves_ptr{}, cluster_u16{};
        if (!owner_.bank.try_write_extent(top - 20u, 20u) ||
            !owner_.bank.try_write_extent(out_loc, 8u) ||
            !try_u16(0x474c24u, bsp_idx)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (bsp_idx != 0xffffu) {
            if (!try_u32(0x4ecc0cu, bsp_col) ||
                !native_frame_bsp_point_leaf::preflight(owner_.bank, 0u, bsp_col, req.gp[2], leaf)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (leaf != 0xffffffffu) {
                if (!try_u32(0x4ecc18u, bsp_ptr) ||
                    !try_u32(bsp_ptr + 0x30u, leaves_ptr) ||
                    !try_u16(leaves_ptr + leaf * 8u, cluster_u16)) {
                    if (stats) ++stats->policy;
                    return false;
                }
            }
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
        s.push(0x11e600u, s.gp[7]);
        s.set(7, bsp_idx, 2, 0);
        s.flags.minus(s.reg(7, 2, 0), 0xffffffffu, 2);
        if (s.flags.zf) {
            physics_step_detail::w(s.memory, s.observe, 0x11e60eu, out_loc + 4u, 2, s.reg(7, 2, 0));
            physics_step_detail::w(s.memory, s.observe, 0x11e612u, out_loc + 6u, 2, s.reg(7, 2, 0));
            physics_step_detail::w(s.memory, s.observe, 0x11e616u, out_loc, 4, 0xffffffffu);
            s.gp[7] = s.pop();
            s.pop();
            owner_.cursor = 0x11e61du;
        } else {
            s.gp[1] = bsp_col;
            s.gp[0] = s.flags.logic(0u, 4);
            s.push(0x11e626u, 0x11e62bu);
            (void)native_frame_bsp_point_leaf::execute(s);
            s.flags.minus(s.gp[0], 0xffffffffu, 4);
            physics_step_detail::w(s.memory, s.observe, 0x11e62eu, out_loc, 4, s.gp[0]);
            if (s.flags.zf) {
                s.gp[0] = s.flags.logic(s.gp[0] | 0xffffffffu, 4);
                physics_step_detail::w(s.memory, s.observe, 0x11e64cu, out_loc + 6u, 2, s.reg(7, 2, 0));
                physics_step_detail::w(s.memory, s.observe, 0x11e650u, out_loc + 4u, 2, s.reg(0, 2, 0));
                s.gp[7] = s.pop();
                s.pop();
                owner_.cursor = 0x11e655u;
            } else {
                s.gp[1] = bsp_ptr;
                s.gp[2] = leaves_ptr;
                s.gp[0] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(cluster_u16)));
                physics_step_detail::w(s.memory, s.observe, 0x11e63fu, out_loc + 6u, 2, s.reg(7, 2, 0));
                physics_step_detail::w(s.memory, s.observe, 0x11e643u, out_loc + 4u, 2, s.reg(0, 2, 0));
                s.gp[7] = s.pop();
                s.pop();
                owner_.cursor = 0x11e648u;
            }
        }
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
} // namespace halo2::native_frame_point_location
