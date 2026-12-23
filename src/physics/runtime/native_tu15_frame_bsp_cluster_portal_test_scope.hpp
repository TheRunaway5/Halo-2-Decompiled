#pragma once

#include "physics/runtime/native_tu15_frame_bsp_cluster_portal_test.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_bsp_cluster_portal_test {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame bsp cluster portal test: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_BSP_CLUSTER_PORTAL_TEST",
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
    bool read_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    }
    bool read_u16(Word addr, std::uint16_t &out) const {
        if (addr > 0xffffffffu - 1u) return false;
        const auto v = owner_.bank.try_read_view(addr, 2u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 2u);
        return true;
    }
    bool read_u8(Word addr, std::uint8_t &out) const {
        const auto v = owner_.bank.try_read_view(addr, 1u);
        if (!v) return false;
        out = std::to_integer<std::uint8_t>((*v)[0]);
        return true;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word loc = req.gp[1];
        const Word pt = req.gp[7];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high - 4u ||
            loc > 0xffffffffu - 5u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        std::uint16_t cl_w{};
        Word out_ptr{};
        if (!owner_.bank.try_write_extent(top - 12u, 12u) ||
            !owner_.unwatched(owner_.receipts, top - 12u, 12u) ||
            !read_u16(loc + 4u, cl_w) || !read_u32(top, out_ptr)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (cl_w != 0xffffu) {
            Word bsp{}, cl_arr{}, p_arr{};
            std::uint8_t b{};
            const Word cl_idx = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(cl_w)));
            if (!read_u32(0x4ecc18u, bsp) || bsp > 0xffffffffu - 0xa3u ||
                !read_u32(bsp + 0xa0u, cl_arr) ||
                !read_u8(cl_arr + cl_idx * 0xb0u + 0x70u, b)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (b != 0xffu) {
                std::uint16_t val{};
                const Word ent_off = (Word(b & 0x7fu) * 3u) * 8u;
                if (!read_u32(bsp + 0x68u, p_arr)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                const Word ent = p_arr + ent_off;
                if (ent > 0xffffffffu - 0x13u || !read_u16(ent + 2u, val)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (val != 0xffffu) {
                    if (b & 0x80u) {
                        if (pt > 0xffffffffu - 0xbu ||
                            !owner_.bank.try_read_view(ent + 4u, 0x10u).has_value() ||
                            !owner_.bank.try_read_view(pt, 0xcu).has_value()) {
                            if (stats) ++stats->policy;
                            return false;
                        }
                    }
                    if (out_ptr != 0u) {
                        if (out_ptr > 0xffffffffu - 1u ||
                            !owner_.bank.try_write_extent(out_ptr, 2u) ||
                            !owner_.unwatched(owner_.receipts, out_ptr, 2u)) {
                            if (stats) ++stats->policy;
                            return false;
                        }
                    }
                }
            }
        }
        using namespace physics_step_detail;
        s.gp = req.gp;
        s.flags.cf = req.flags.cf;
        s.flags.pf = req.flags.pf;
        s.flags.af = req.flags.af;
        s.flags.zf = req.flags.zf;
        s.flags.sf = req.flags.sf;
        s.flags.of = req.flags.of;
        owner_.cursor = req.site;
        s.push(req.site, req.resume);
        s.set(1, cl_w, 2, 0);
        s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.flags.minus(s.reg(1, 2, 0), 0xffffffffu, 2);
        s.push(0x11e85au, s.gp[5]);
        s.gp[5] = out_ptr;
        if (!s.flags.zf) {
            s.gp[1] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(s.reg(1, 2, 0))));
            s.gp[1] = s.flags.product(s.gp[1], 0xb0u);
            s.push(0x11e86au, s.gp[6]);
            s.gp[6] = r(s.memory, 0x4ecc18u, 4);
            s.gp[1] = s.flags.plus(s.gp[1], r(s.memory, 0xa0u + s.gp[6], 4), 4);
            s.set(1, r(s.memory, 0x70u + s.gp[1], 1), 1, 0);
            s.flags.minus(s.reg(1, 1, 0), 0xffu, 1);
            if (!s.flags.zf) {
                s.gp[6] = r(s.memory, 0x68u + s.gp[6], 4);
                s.gp[2] = s.flags.logic(0u, 4);
                s.set(2, s.reg(1, 1, 0), 1, 0);
                s.gp[2] = s.flags.logic(s.gp[2] & 0x7fu, 4);
                s.gp[2] = s.gp[2] + s.gp[2] * 2u;
                s.gp[2] = s.gp[6] + s.gp[2] * 8u;
                s.set(6, r(s.memory, 2u + s.gp[2], 2), 2, 0);
                s.flags.minus(s.reg(6, 2, 0), 0xffffffffu, 2);
                if (!s.flags.zf) {
                    s.flags.logic(s.reg(1, 1, 0), 1);
                    bool pass = true;
                    if (s.flags.sf) {
                        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0xcu + s.gp[2], 4)));
                        s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 8u + pt, 4))));
                        s.xmm[1] = _mm_set_ss(f(r(s.memory, 8u + s.gp[2], 4)));
                        s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 4u + pt, 4))));
                        s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[1]);
                        s.xmm[1] = _mm_set_ss(f(r(s.memory, 4u + s.gp[2], 4)));
                        s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, pt, 4))));
                        s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[1]);
                        s.xmm[0] = _mm_sub_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x10u + s.gp[2], 4))));
                        s.xmm[1] = _mm_xor_ps(s.xmm[1], s.xmm[1]);
                        s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                        if (s.flags.cf || s.flags.zf) pass = false;
                    }
                    if (pass) {
                        s.flags.logic(s.gp[5], 4);
                        s.set(0, 1u, 1, 0);
                        if (!s.flags.zf) w(s.memory, s.observe, 0x11e8d5u, s.gp[5], 2, s.reg(6, 2, 0));
                    }
                }
            }
            s.gp[6] = s.pop();
        }
        s.gp[5] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0x11e8dbu;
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
} // namespace halo2::native_frame_bsp_cluster_portal_test
