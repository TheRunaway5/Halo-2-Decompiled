#pragma once

#include "physics/runtime/native_tu15_frame_wcsncpy_crt.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_wcsncpy_crt {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame wcsncpy crt: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_WCSNCPY_CRT",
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

inline void execute_wcsncpy(State &s) {
    using namespace physics_step_detail;
    s.gp[1] = r(s.memory, 0xcu + s.gp[4], 4);
    s.flags.logic(s.gp[1], 4);
    s.push(0x32a8f3u, s.gp[6]);
    s.push(0x32a8f4u, s.gp[7]);
    s.gp[7] = r(s.memory, 0xcu + s.gp[4], 4);
    s.gp[6] = s.gp[7];
    if (!s.flags.zf) {
        s.gp[2] = r(s.memory, 0x10u + s.gp[4], 4);
        for (;;) {
            s.set(0, r(s.memory, s.gp[2], 2), 2, 0);
            w(s.memory, s.observe, 0x32a904u, s.gp[7], 2, s.reg(0, 2, 0));
            s.gp[7] = s.flags.increment(s.gp[7], 4, false);
            s.gp[7] = s.flags.increment(s.gp[7], 4, false);
            s.gp[2] = s.flags.increment(s.gp[2], 4, false);
            s.gp[2] = s.flags.increment(s.gp[2], 4, false);
            s.flags.logic(s.reg(0, 2, 0), 2);
            if (s.flags.zf) break;
            s.gp[1] = s.flags.increment(s.gp[1], 4, true);
            if (s.flags.zf) break;
        }
        s.flags.logic(s.gp[1], 4);
        if (!s.flags.zf) {
            s.gp[1] = s.flags.increment(s.gp[1], 4, true);
            if (!s.flags.zf) {
                s.gp[0] = s.flags.logic(0u, 4);
                s.gp[1] = s.flags.right(s.gp[1], 1u, 4, false);
                while (s.gp[1]) {
                    w(s.memory, s.observe, 0x32a91eu, s.gp[7], 4, s.gp[0]);
                    s.gp[7] += 4u;
                    --s.gp[1];
                }
                const Word a = s.gp[1], b = s.gp[1];
                const std::uint64_t full = std::uint64_t(a) + std::uint64_t(b) + unsigned(s.flags.cf);
                const Word x = static_cast<Word>(full);
                s.flags.cf = full > 0xffffffffull;
                s.flags.of = ((~(a ^ b) & (a ^ x)) & 0x80000000u) != 0u;
                s.flags.af = ((a ^ b ^ x) & 16u) != 0u;
                s.flags.result(x, 4);
                s.gp[1] = x;
                while (s.gp[1]) {
                    w(s.memory, s.observe, 0x32a922u, s.gp[7], 2, s.gp[0]);
                    s.gp[7] += 2u;
                    --s.gp[1];
                }
            }
        }
    }
    s.gp[7] = s.pop();
    s.gp[0] = s.gp[6];
    s.gp[6] = s.pop();
    s.pop();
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high - 12u ||
            s.fp.top > 7 || (s.other_flags & (0xcd5u | 1024u))) {
            if (stats) ++stats->policy;
            return false;
        }
        Word dst{}, src{}, count{};
        if (!owner_.bank.try_write_extent(top - 12u, 12u) ||
            !owner_.unwatched(owner_.receipts, top - 12u, 12u) ||
            !read_u32(top, dst) || !read_u32(top + 4u, src) || !read_u32(top + 8u, count) ||
            count > 0x4000u) {
            if (stats) ++stats->policy;
            return false;
        }
        if (count > 0u) {
            const Word bytes = count * 2u;
            if (dst > 0xffffffffu - (bytes - 1u) ||
                !owner_.bank.try_write_extent(dst, bytes) ||
                !owner_.unwatched(owner_.receipts, dst, bytes)) {
                if (stats) ++stats->policy;
                return false;
            }
            for (Word i = 0; i < count; ++i) {
                std::uint16_t ch{};
                if (!read_u16(src + i * 2u, ch)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (ch == 0u) break;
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
        execute_wcsncpy(s);
        owner_.cursor = 0x32a929u;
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
} // namespace halo2::native_frame_wcsncpy_crt
