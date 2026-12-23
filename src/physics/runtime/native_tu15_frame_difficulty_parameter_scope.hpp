#pragma once

#include "physics/runtime/native_tu15_frame_difficulty_parameter.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_difficulty_parameter {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame difficulty parameter: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_DIFFICULTY_PARAMETER",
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

inline bool precheck_1f1950(const Owner &owner, Word top, std::int16_t diff, Word &globals, Word &cnt, Word &tbl, std::uint16_t &param_w) {
    auto read_u32 = [&](Word addr, Word &out) -> bool {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    };
    auto read_u16 = [&](Word addr, std::uint16_t &out) -> bool {
        if (addr > 0xffffffffu - 1u) return false;
        const auto v = owner.bank.try_read_view(addr, 2u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 2u);
        return true;
    };
    if (!owner.bank.try_read_view(0x46a0d0u, 4u).has_value() ||
        !read_u32(0x4ecc1cu, globals)) return false;
    if (globals == 0u) return true;
    if (globals > 0xffffffffu - 0xffu || !read_u32(globals + 0xf8u, cnt)) return false;
    if (cnt == 0u) return true;
    if (!read_u32(globals + 0xfcu, tbl)) return false;
    if (tbl == 0u) return true;
    if (!read_u16(top, param_w)) return false;
    const std::int32_t clamped = (diff < 0) ? 0 : (diff > 3 ? 3 : int(diff));
    const std::int32_t p = static_cast<std::int32_t>(static_cast<std::int16_t>(param_w));
    const Word addr = tbl + static_cast<Word>(clamped + p * 4) * 4u;
    return addr <= 0xffffffffu - 3u && owner.bank.try_read_view(addr, 4u).has_value();
}

inline Word execute_1f1950(State &s, Word globals, Word cnt, Word tbl, std::uint16_t param_w) {
    using namespace physics_step_detail;
    s.gp[0] = globals;
    s.flags.logic(s.gp[0], 4);
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
    if (s.flags.zf) {
        s.pop(); s.gp[4] += 4u; return 0x1f19aau;
    }
    s.gp[2] = cnt;
    s.flags.logic(s.gp[2], 4);
    if (s.flags.zf) {
        s.pop(); s.gp[4] += 4u; return 0x1f19aau;
    }
    s.gp[0] = tbl;
    s.flags.logic(s.gp[0], 4);
    if (s.flags.zf) {
        s.pop(); s.gp[4] += 4u; return 0x1f19aau;
    }
    s.flags.logic(s.reg(1, 2, 0), 2);
    if (s.flags.sf != s.flags.of) {
        s.gp[2] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(param_w)));
        s.gp[1] = s.flags.logic(0u, 4);
        s.gp[1] = 0u;
        s.gp[2] = s.gp[1] + s.gp[2] * 4u;
        s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0] + s.gp[2] * 4u, 4)));
        s.pop(); s.gp[4] += 4u; return 0x1f198cu;
    }
    s.flags.minus(s.reg(1, 2, 0), 3u, 2);
    if (!s.flags.zf && (s.flags.sf == s.flags.of)) s.gp[1] = 3u;
    s.gp[2] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(param_w)));
    s.gp[1] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(s.reg(1, 2, 0))));
    s.gp[2] = s.gp[1] + s.gp[2] * 4u;
    s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0] + s.gp[2] * 4u, 4)));
    s.pop(); s.gp[4] += 4u; return 0x1f19aau;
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 4u || (top & 3u) || top - 4u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word globals{}, cnt{}, tbl{};
        std::uint16_t param_w{};
        if (!owner_.bank.try_write_extent(top - 4u, 4u) ||
            !owner_.unwatched(owner_.receipts, top - 4u, 4u) ||
            !precheck_1f1950(owner_, top, static_cast<std::int16_t>(req.gp[1] & 0xffffu), globals, cnt, tbl, param_w)) {
            if (stats) ++stats->policy;
            return false;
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
        owner_.cursor = execute_1f1950(s, globals, cnt, tbl, param_w);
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
} // namespace halo2::native_frame_difficulty_parameter
