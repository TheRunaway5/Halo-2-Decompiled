#pragma once

#include "physics/runtime/native_tu15_frame_havok_property_remove.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_havok_property_remove {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame havok property remove: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_HAVOK_PROPERTY_REMOVE",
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
    bool writable(Word addr, Word size) const {
        return addr <= 0xffffffffu - (size - 1u) &&
               owner_.bank.try_write_extent(addr, size) &&
               owner_.unwatched(owner_.receipts, addr, size);
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word self = req.gp[1];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 28u || (top & 3u) || top - 28u < owner_.low || top > owner_.high - 8u ||
            self > 0xffffffffu - 0x37u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word out_ptr{}, key{}, cnt_w{};
        if (!writable(top - 28u, 28u) ||
            !read_u32(top, out_ptr) || !read_u32(top + 4u, key) ||
            !writable(out_ptr, 4u) || !read_u32(self + 0x34u, cnt_w)) {
            if (stats) ++stats->policy;
            return false;
        }
        const std::int32_t cnt = std::int32_t(cnt_w);
        if (cnt > 0) {
            Word arr{};
            if (cnt > 4096 || !read_u32(self + 0x30u, arr) ||
                std::uint64_t(arr) + std::uint64_t(cnt) * 8ull > 0x100000000ull ||
                !owner_.bank.try_read_view(arr, std::size_t(cnt) * 8u)) {
                if (stats) ++stats->policy;
                return false;
            }
            for (std::int32_t i = 0; i < cnt; ++i) {
                Word k{};
                if (!read_u32(arr + Word(i) * 8u, k)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (k == key) {
                    if (!writable(self + 0x34u, 4u)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    if (i < cnt - 1 && !writable(arr + Word(i) * 8u, Word(cnt - 1 - i) * 8u)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    break;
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
        s.set(4, s.flags.minus(s.reg(4, 4, 0), 8u, 4), 4, 0);
        s.push(0x31c453u, s.reg(3, 4, 0));
        s.push(0x31c454u, s.reg(5, 4, 0));
        s.push(0x31c455u, s.reg(6, 4, 0));
        s.set(6, r(s.memory, 0x34u + s.gp[1], 4), 4, 0);
        s.set(0, s.flags.logic(0u, 4), 4, 0);
        s.flags.logic(s.reg(6, 4, 0), 4);
        s.push(0x31c45du, s.reg(7, 4, 0));
        bool found = false;
        if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
            s.set(7, r(s.memory, 0x30u + s.gp[1], 4), 4, 0);
            s.set(3, r(s.memory, 0x20u + s.gp[4], 4), 4, 0);
            s.set(2, s.reg(7, 4, 0), 4, 0);
            do {
                s.flags.minus(r(s.memory, s.gp[2], 4), s.reg(3, 4, 0), 4);
                if (s.flags.zf) { found = true; break; }
                s.set(0, s.flags.increment(s.reg(0, 4, 0), 4, false), 4, 0);
                s.set(2, s.flags.plus(s.reg(2, 4, 0), 8u, 4), 4, 0);
                s.flags.minus(s.reg(0, 4, 0), s.reg(6, 4, 0), 4);
            } while (s.flags.sf != s.flags.of);
        }
        Word exit_pc;
        if (!found) {
            s.set(0, r(s.memory, 0x1cu + s.gp[4], 4), 4, 0);
            s.set(7, s.pop(), 4, 0);
            s.set(6, s.pop(), 4, 0);
            s.set(5, s.pop(), 4, 0);
            w(s.memory, s.observe, 0x31c483u, s.gp[0], 4, 0u);
            s.set(3, s.pop(), 4, 0);
            s.set(4, s.flags.plus(s.reg(4, 4, 0), 8u, 4), 4, 0);
            exit_pc = 0x31c48du;
        } else {
            s.set(5, r(s.memory, 0x34u + s.gp[1], 4), 4, 0);
            s.set(2, r(s.memory, s.gp[7] + s.gp[0] * 8u, 4), 4, 0);
            s.set(7, r(s.memory, 0x4u + s.gp[7] + s.gp[0] * 8u, 4), 4, 0);
            s.set(5, s.flags.increment(s.reg(5, 4, 0), 4, true), 4, 0);
            s.set(6, s.reg(5, 4, 0), 4, 0);
            s.flags.minus(s.reg(0, 4, 0), s.reg(6, 4, 0), 4);
            w(s.memory, s.observe, 0x31c49fu, 0x10u + s.gp[4], 4, s.reg(2, 4, 0));
            w(s.memory, s.observe, 0x31c4a3u, 0x34u + s.gp[1], 4, s.reg(5, 4, 0));
            s.set(2, s.reg(0, 4, 0), 4, 0);
            if (s.flags.sf != s.flags.of) {
                do {
                    s.set(0, r(s.memory, 0x30u + s.gp[1], 4), 4, 0);
                    s.set(6, r(s.memory, 0x8u + s.gp[0] + s.gp[2] * 8u, 4), 4, 0);
                    s.set(0, s.gp[0] + s.gp[2] * 8u, 4, 0);
                    w(s.memory, s.observe, 0x31c4bau, s.gp[0], 4, s.reg(6, 4, 0));
                    s.set(6, r(s.memory, 0xcu + s.gp[0], 4), 4, 0);
                    w(s.memory, s.observe, 0x31c4bfu, 0x4u + s.gp[0], 4, s.reg(6, 4, 0));
                    s.set(0, r(s.memory, 0x34u + s.gp[1], 4), 4, 0);
                    s.set(2, s.flags.increment(s.reg(2, 4, 0), 4, false), 4, 0);
                    s.flags.minus(s.reg(2, 4, 0), s.reg(0, 4, 0), 4);
                } while (s.flags.sf != s.flags.of);
            }
            s.set(0, r(s.memory, 0x1cu + s.gp[4], 4), 4, 0);
            w(s.memory, s.observe, 0x31c4ceu, s.gp[0], 4, s.reg(7, 4, 0));
            s.set(7, s.pop(), 4, 0);
            s.set(6, s.pop(), 4, 0);
            s.set(5, s.pop(), 4, 0);
            s.set(3, s.pop(), 4, 0);
            s.set(4, s.flags.plus(s.reg(4, 4, 0), 8u, 4), 4, 0);
            exit_pc = 0x31c4d7u;
        }
        s.pop();
        s.gp[4] += 8u;
        owner_.cursor = exit_pc;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        (void)s; (void)req; return false;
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
} // namespace halo2::native_frame_havok_property_remove
