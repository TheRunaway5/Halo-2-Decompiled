#pragma once

#include "physics/runtime/native_tu15_frame_contact_point_store.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_contact_point_store {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame contact point store: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_CONTACT_POINT_STORE", "HALO2_REFERENCE_CONTACT_POINT_STORE",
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
    static bool overlaps(Word a, Word asz, Word b, Word bsz) {
        return a < b + bsz && b < a + asz;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word vec_ptr = req.gp[1];
        const Word body_idx = req.gp[2];
        const Word out_ptr = req.gp[6];
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high ||
            vec_ptr > 0xffffffffu - 11u || out_ptr > 0xffffffffu - 0x6fu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word pool{}, data{}, v0{}, v1{}, v2{}, body_arr{};
        std::uint16_t mat16{};
        if (!owner_.bank.try_write_extent(top - 12u, 12u) ||
            !owner_.unwatched(owner_.receipts, top - 12u, 12u) ||
            !owner_.bank.try_write_extent(out_ptr + 0x60u, 16u) ||
            !owner_.unwatched(owner_.receipts, out_ptr + 0x60u, 16u) ||
            overlaps(vec_ptr, 12u, top - 12u, 12u) ||
            overlaps(vec_ptr, 12u, out_ptr + 0x60u, 16u) ||
            !try_u32(0x52be5cu, pool) ||
            !try_u32(pool + 0x44u, data) ||
            !try_u32(vec_ptr + 0u, v0) ||
            !try_u32(vec_ptr + 4u, v1) ||
            !try_u32(vec_ptr + 8u, v2)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word comp_ptr = (((req.gp[0] & 0xffffu) * 5u) << 5u) + data;
        if (body_idx == 0xffffffffu) {
            if (overlaps(0x55d728u, 2u, out_ptr + 0x60u, 16u) ||
                overlaps(0x55d728u, 2u, top - 12u, 12u) ||
                !try_u16(0x55d728u, mat16)) {
                if (stats) ++stats->policy;
                return false;
            }
        } else {
            if (!try_u32(comp_ptr + 0x88u, body_arr) ||
                overlaps(body_arr + body_idx * 72u + 0x12u, 2u, out_ptr + 0x60u, 16u) ||
                overlaps(body_arr + body_idx * 72u + 0x12u, 2u, top - 12u, 12u) ||
                !try_u16(body_arr + body_idx * 72u + 0x12u, mat16)) {
                if (stats) ++stats->policy;
                return false;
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
        s.push(0x1fa0b0u, s.gp[3]);
        s.push(0x1fa0b1u, s.gp[7]);
        s.flags.minus(body_idx, 0xffffffffu, 4);
        physics_step_detail::w(s.memory, s.observe, 0x1fa0d0u, out_ptr + 0x64u, 4u, v0);
        physics_step_detail::w(s.memory, s.observe, 0x1fa0d5u, out_ptr + 0x68u, 4u, v1);
        physics_step_detail::w(s.memory, s.observe, 0x1fa0dbu, out_ptr + 0x6cu, 4u, v2);
        s.gp[7] = s.pop();
        s.gp[3] = s.pop();
        if (body_idx == 0xffffffffu) {
            s.gp[0] = comp_ptr;
            s.gp[1] = (v2 & 0xffff0000u) | mat16;
            physics_step_detail::w(s.memory, s.observe, 0x1fa0fcu, out_ptr + 0x60u, 2u, mat16);
            s.pop();
            owner_.cursor = 0x1fa100u;
        } else {
            s.gp[0] = (body_arr & 0xffff0000u) | mat16;
            s.gp[1] = v2;
            s.gp[2] = body_idx * 9u;
            physics_step_detail::w(s.memory, s.observe, 0x1fa0f0u, out_ptr + 0x60u, 2u, mat16);
            s.pop();
            owner_.cursor = 0x1fa0f4u;
        }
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
} // namespace halo2::native_frame_contact_point_store
