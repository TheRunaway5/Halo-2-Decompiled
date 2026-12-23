#pragma once

#include "physics/runtime/native_tu15_frame_object_garbage_state.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_garbage_state {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object garbage state: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_OBJECT_GARBAGE_STATE",
                "HALO2_REFERENCE_OBJECT_GARBAGE_STATE",
                "HALO2_REFERENCE_UPDATE_COMMON", "HALO2_VERIFY_UPDATE_COMMON",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word handle = req.gp[0];
        if (!native_motion_transfer::admit(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high - 8u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto read_u = [&](Word addr, unsigned width, Word &out) -> bool {
            if (addr > 0xffffffffu - (width - 1u)) return false;
            if (const auto *p = owner_.bank.direct_page(addr, width)) {
                out = 0u;
                std::memcpy(&out, p->bytes + (addr & 4095u), width);
                return true;
            }
            const auto view = owner_.bank.try_read_view(addr, width);
            if (!view || view->size() != width) return false;
            out = 0u;
            std::memcpy(&out, view->data(), width);
            return true;
        };
        Word pool = 0u, headers = 0u, body = 0u, mark_byte = 0u, body_flags = 0u;
        const Word header_off = (handle & 0xffffu) * 12u;
        if (!owner_.bank.try_write_extent(top - 20u, 20u) ||
            !owner_.bank.try_read_view(top, 8u) ||
            !read_u(0x4ecbd0u, 4u, pool) || pool > 0xffffffbbu ||
            !read_u(pool + 0x44u, 4u, headers) || headers > 0xffffffffu - header_off - 11u ||
            !read_u(top, 1u, mark_byte) ||
            !read_u(headers + header_off + 8u, 4u, body) || body > 0xffffffffu - 0x23u ||
            !read_u(body + 4u, 4u, body_flags)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word hdr = headers + header_off;
        if (mark_byte != 0u) {
            Word time_globals = 0u;
            if (!read_u(0x51df54u, 4u, time_globals) || time_globals > 0xffffffffu - 0xbu ||
                !owner_.bank.try_read_view(time_globals + 8u, 4u) ||
                !owner_.bank.try_write_extent(body + 0x20u, 4u)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (!((body_flags >> 14) & 1u) && !((body_flags >> 15) & 1u)) {
                Word gc = 0u;
                if (!read_u(0x4eabc4u, 4u, gc) || gc > 0xffffffffu - 0xbu ||
                    !owner_.bank.try_write_extent(gc + 4u, 8u) ||
                    !owner_.bank.try_write_extent(body + 4u, 4u) ||
                    !owner_.bank.try_write_extent(body + 0x1cu, 4u) ||
                    !owner_.bank.try_read_view(hdr + 2u, 1u)) {
                    if (stats) ++stats->policy;
                    return false;
                }
            }
        } else if ((body_flags >> 14) & 1u) {
            Word gc = 0u;
            if (!read_u(0x4eabc4u, 4u, gc) || gc > 0xffffffffu - 0xbu ||
                !owner_.bank.try_write_extent(gc + 4u, 8u) ||
                !owner_.bank.try_write_extent(body + 4u, 4u) ||
                !owner_.bank.try_write_extent(body + 0x1cu, 4u) ||
                !owner_.bank.try_read_view(hdr + 2u, 1u)) {
                if (stats) ++stats->policy;
                return false;
            }
            // Dry-run unlink walk (bounded <= 64 nodes) so we never fault on a broken chain.
            Word link_addr = gc + 8u;
            bool found = false;
            for (unsigned step = 0; step < 64u; ++step) {
                Word cur = 0u;
                if (!read_u(link_addr, 4u, cur)) break;
                if (cur == handle) {
                    if (owner_.bank.try_write_extent(link_addr, 4u)) found = true;
                    break;
                }
                if (cur == 0xffffffffu) break;
                const Word cur_off = (cur & 0xffffu) * 12u + 8u;
                Word cur_body = 0u;
                if (headers > 0xffffffffu - cur_off - 3u || !read_u(headers + cur_off, 4u, cur_body) ||
                    cur_body > 0xffffffffu - 0x1fu) break;
                link_addr = cur_body + 0x1cu;
            }
            if (!found) {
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
        using physics_step_detail::r;
        using physics_step_detail::w;
        s.push(0xbd980u, s.gp[6]);
        s.gp[6] = s.gp[0];
        s.gp[0] = pool;
        s.gp[2] = headers;
        s.gp[0] = s.flags.logic(s.gp[6] & 0xffffu, 4);
        s.gp[1] = s.gp[0] * 3u;
        s.set(0, r(s.memory, s.gp[4] + 8u, 1), 1, 0);
        s.push(0xbd999u, s.gp[7]);
        s.gp[7] = hdr;
        s.gp[1] = body;
        s.flags.logic(s.reg(0, 1, 0), 1);
        s.gp[0] = r(s.memory, body + 4u, 4);
        if (!s.flags.zf) {
            s.gp[2] = s.flags.right(s.gp[0], 0xeu, 4, false);
            s.flags.logic(s.reg(2, 1, 0) & 1u, 1);
            if (s.flags.zf) {
                s.gp[0] = s.flags.right(s.gp[0], 0xfu, 4, false);
                s.flags.logic(s.reg(0, 1, 0) & 1u, 1);
                if (s.flags.zf) {
                    s.gp[0] = r(s.memory, 0x4eabc4u, 4);
                    s.gp[2] = r(s.memory, s.gp[0] + 8u, 4);
                    w(s.memory, s.observe, 0xbd9c0u, body + 0x1cu, 4, s.gp[2]);
                    w(s.memory, s.observe, 0xbd9c3u, s.gp[0] + 8u, 4, s.gp[6]);
                    w(s.memory, s.observe, 0xbd9c6u, body + 4u, 4,
                      s.flags.logic(r(s.memory, body + 4u, 4) | 0x4000u, 4));
                    s.flags.logic(r(s.memory, hdr + 2u, 1) & 1u, 1);
                    if (!s.flags.zf)
                        w(s.memory, s.observe, 0xbd9d3u, s.gp[0] + 4u, 2,
                          s.flags.increment(r(s.memory, s.gp[0] + 4u, 2), 2, false));
                }
            }
            s.gp[0] = r(s.memory, 0x51df54u, 4);
            s.gp[2] = r(s.memory, s.gp[0] + 8u, 4);
            s.gp[0] = r(s.memory, s.gp[4] + 0x10u, 4);
            s.gp[0] = s.flags.plus(s.gp[0], s.gp[2], 4);
            s.gp[2] = r(s.memory, body + 0x20u, 4);
            s.flags.minus(s.gp[2], s.gp[0], 4);
            s.gp[7] = s.pop();
            if (!s.flags.zf && (s.flags.sf == s.flags.of)) s.gp[0] = s.gp[2];
            w(s.memory, s.observe, 0xbd9eeu, body + 0x20u, 4, s.gp[0]);
            s.gp[6] = s.pop();
            s.pop();
            s.gp[4] += 8u;
            owner_.cursor = 0xbd9f2u;
        } else {
            s.gp[0] = s.flags.right(s.gp[0], 0xeu, 4, false);
            s.flags.logic(s.reg(0, 1, 0) & 1u, 1);
            if (!s.flags.zf) {
                s.push(0xbd9fcu, s.gp[3]);
                s.gp[3] = r(s.memory, 0x4eabc4u, 4);
                s.gp[0] = s.gp[3] + 8u;
                s.push(0xbda06u, s.gp[5]);
                s.flags.minus(r(s.memory, s.gp[0], 4), s.gp[6], 4);
                while (!s.flags.zf) {
                    s.gp[0] = r(s.memory, s.gp[0], 4);
                    s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
                    s.gp[0] = s.gp[0] * 3u;
                    s.gp[0] = r(s.memory, headers + s.gp[0] * 4u + 8u, 4);
                    s.gp[5] = r(s.memory, s.gp[0] + 0x1cu, 4);
                    s.gp[0] = s.flags.plus(s.gp[0], 0x1cu, 4);
                    s.flags.minus(s.gp[5], s.gp[6], 4);
                }
                s.gp[2] = r(s.memory, body + 0x1cu, 4);
                w(s.memory, s.observe, 0xbda2bu, s.gp[0], 4, s.gp[2]);
                w(s.memory, s.observe, 0xbda2du, body + 0x1cu, 4, 0xffffffffu);
                w(s.memory, s.observe, 0xbda34u, body + 4u, 4,
                  s.flags.logic(r(s.memory, body + 4u, 4) & 0xffffbfffu, 4));
                s.flags.logic(r(s.memory, hdr + 2u, 1) & 1u, 1);
                if (!s.flags.zf)
                    w(s.memory, s.observe, 0xbda41u, s.gp[3] + 4u, 2,
                      s.flags.increment(r(s.memory, s.gp[3] + 4u, 2), 2, true));
                s.gp[5] = s.pop();
                s.gp[3] = s.pop();
            }
            s.gp[7] = s.pop();
            s.gp[6] = s.pop();
            s.pop();
            s.gp[4] += 8u;
            owner_.cursor = 0xbda49u;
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
} // namespace halo2::native_frame_object_garbage_state
