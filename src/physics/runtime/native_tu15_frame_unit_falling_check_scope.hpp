#pragma once

#include "physics/runtime/native_tu15_frame_unit_falling_check.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_unit_falling_check {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unit falling check: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_UNIT_FALLING_CHECK", "HALO2_REFERENCE_UNIT_FALLING_CHECK",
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
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = r.gp[4];
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            std::endian::native != std::endian::little ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || s.fp.count >= 8 || (s.other_flags & 0xcd5u)) {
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
        Word pool = 0u, headers = 0u, body = 0u, time_globals = 0u;
        const Word off = (r.gp[0] & 0xffffu) * 12u + 8u;
        if (!owner_.bank.try_write_extent(top - 12u, 12u) ||
            !read4(0x4ecbd0u, pool) || pool > 0xffffffbbu ||
            !read4(pool + 0x44u, headers) || headers > 0xffffffffu - off - 3u ||
            !read4(headers + off, body) || body > 0xffffffffu - 0x3dcu ||
            !owner_.bank.try_read_view(body + 0xc1u, 1u) ||
            !owner_.bank.try_read_view(body + 0x348u, 1u) ||
            !owner_.bank.try_read_view(body + 0x399u, 1u) ||
            !owner_.bank.try_read_view(body + 0x3dcu, 1u) ||
            !owner_.bank.try_read_view(body + 0x14u, 4u) ||
            !read4(0x51df54u, time_globals) || time_globals > 0xfffffffcu ||
            !owner_.bank.try_read_view(time_globals + 2u, 2u) ||
            !owner_.bank.try_read_view(0x46a458u, 4u)) {
            if (stats) ++stats->policy;
            return false;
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
        using physics_step_detail::ext;
        using physics_step_detail::f;
        using physics_step_detail::u;
        using physics_step_detail::w;
        constexpr auto rd = [](const auto &mem, Word addr, unsigned bytes = 4) {
            return physics_step_detail::r(mem, addr, bytes);
        };
        s.gp[1] = pool;
        s.gp[2] = headers;
        s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
        s.gp[0] = s.gp[0] * 3u;
        s.gp[0] = body;
        s.set(1, rd(s.memory, body + 0xc1u, 1), 1, 0);
        s.gp[2] = 1u;
        s.gp[4] = s.flags.minus(s.gp[4], 8u, 4);
        s.flags.logic((s.gp[2] & 0xffu) & (s.gp[1] & 0xffu), 1);
        bool passed = false;
        if (s.flags.zf) {
            s.flags.logic(rd(s.memory, body + 0x348u, 1) & (s.gp[2] & 0xffu), 1);
            if (!s.flags.zf) {
                s.gp[1] = time_globals;
                const auto rate = std::bit_cast<std::int16_t>(std::uint16_t(rd(s.memory, time_globals + 2u, 2)));
                s.gp[1] = Word(std::int32_t(rate));
                s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], std::bit_cast<std::int32_t>(s.gp[1]));
                s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(rd(s.memory, 0x46a458u, 4))));
                w(s.memory, s.observe, 0xe65e5u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
                s.fp.push(ext(f(rd(s.memory, s.gp[4], 4))));
                w(s.memory, s.observe, 0xe65edu, s.gp[4] + 4u, 4,
                  physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
                s.fp.pop();
                const auto falling = std::bit_cast<std::int8_t>(std::uint8_t(rd(s.memory, body + 0x399u, 1)));
                s.gp[1] = Word(std::int32_t(falling));
                s.flags.minus(s.gp[1], rd(s.memory, s.gp[4] + 4u, 4), 4);
                if (s.flags.sf == s.flags.of) {
                    s.set(1, rd(s.memory, body + 0x3dcu, 1), 1, 0);
                    s.flags.minus(s.gp[1] & 0xffu, s.gp[2] & 0xffu, 1);
                    bool state_ok = s.flags.zf;
                    if (!state_ok) {
                        s.flags.minus(s.gp[1] & 0xffu, 3u, 1);
                        state_ok = s.flags.zf;
                    }
                    if (state_ok) {
                        s.flags.minus(rd(s.memory, body + 0x14u, 4), 0xffffffffu, 4);
                        passed = s.flags.zf;
                    }
                }
            }
        }
        if (passed) {
            s.gp[0] = s.gp[2];
            s.gp[4] = s.flags.plus(s.gp[4], 8u, 4);
            s.pop();
            owner_.cursor = 0xe6618u;
        } else {
            s.gp[0] = s.flags.logic(0u, 4);
            s.gp[4] = s.flags.plus(s.gp[4], 8u, 4);
            s.pop();
            owner_.cursor = 0xe661eu;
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
} // namespace halo2::native_frame_unit_falling_check
