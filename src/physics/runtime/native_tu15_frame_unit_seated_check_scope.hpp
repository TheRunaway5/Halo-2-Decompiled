#pragma once

#include "physics/runtime/native_tu15_frame_unit_seated_check.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_unit_seated_check {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unit seated check: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_UNIT_SEATED_CHECK", "HALO2_REFERENCE_UNIT_SEATED_CHECK",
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
        if (!native_motion_transfer::admit(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 4u || (top & 3u) || top - 4u < owner_.low || top > owner_.high ||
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
        Word pool = 0u, headers = 0u, body = 0u, block_off_u16 = 0u, needle = 0u;
        const Word obj_off = (req.gp[1] & 0xffffu) * 12u + 8u;
        if (!owner_.bank.try_write_extent(top - 4u, 4u) ||
            !read_u(0x4ecbd0u, 4u, pool) || pool > 0xffffffbbu ||
            !read_u(pool + 0x44u, 4u, headers) || headers > 0xffffffffu - obj_off - 3u ||
            !read_u(headers + obj_off, 4u, body) || body > 0xffffffffu - 0x12bu ||
            !read_u(body + 0x12au, 2u, block_off_u16) ||
            !owner_.bank.try_read_view(0x473990u, 20u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word block_off = Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(block_off_u16))));
        const Word field_addr = body + block_off + 0x7cu;
        if (!read_u(field_addr, 4u, needle)) {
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
        s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.gp[1] = needle;
        s.gp[2] = 0x473990u;
        for (;;) {
            s.flags.minus(s.gp[2], 0x4739a4u, 4);
            if (s.flags.sf == s.flags.of) break;
            const Word entry = physics_step_detail::r(s.memory, s.gp[2], 4);
            s.flags.minus(entry, s.gp[1], 4);
            if (s.flags.zf) s.set(0, 1u, 1, 0);
            s.gp[2] = s.flags.plus(s.gp[2], 4u, 4);
            s.flags.logic(s.reg(0, 1, 0), 1);
            if (!s.flags.zf) break;
        }
        s.pop();
        owner_.cursor = 0xc958du;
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
} // namespace halo2::native_frame_unit_seated_check
