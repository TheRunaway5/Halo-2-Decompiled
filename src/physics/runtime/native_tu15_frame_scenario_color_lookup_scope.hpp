#pragma once

#include "physics/runtime/native_tu15_frame_scenario_color_lookup.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_scenario_color_lookup {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame scenario color lookup: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_SCENARIO_COLOR_LOOKUP",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word out = req.gp[0];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high - 4u ||
            out > 0xffffffffu - 0xbu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word globals{}, tag_h{}, def_ptr{};
        std::uint16_t idx_w{};
        if (!owner_.bank.try_write_extent(top - 20u, 20u) ||
            !owner_.unwatched(owner_.receipts, top - 20u, 20u) ||
            !owner_.bank.try_write_extent(out, 0xcu) ||
            !owner_.unwatched(owner_.receipts, out, 0xcu) ||
            !read_u32(0x4ecc1cu, globals) || globals > 0xffffffffu - 0x16fu ||
            !read_u32(globals + 0x16cu, tag_h) ||
            !read_u16(top, idx_w) ||
            !read_u32(0x474c94u, def_ptr) || def_ptr > 0xffffffffu - 0xbu ||
            !owner_.bank.try_read_view(def_ptr, 0xcu).has_value()) {
            if (stats) ++stats->policy;
            return false;
        }
        if (tag_h != 0xffffffffu) {
            Word tags{}, tag_def{}, blk{}, count{}, base{};
            if (!read_u32(0x4f0414u, tags) ||
                !read_u32(tags + ((tag_h & 0xffffu) << 4u) + 8u, tag_def) ||
                tag_def > 0xffffffffu - 7u || !read_u32(tag_def + 4u, blk)) {
                if (stats) ++stats->policy;
                return false;
            }
            const std::int32_t idx = static_cast<std::int32_t>(static_cast<std::int16_t>(idx_w));
            if (idx >= 0) {
                if (blk > 0xffffffffu - 0x17u || !read_u32(blk + 0x10u, count)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (idx < static_cast<std::int32_t>(count)) {
                    if (!read_u32(blk + 0x14u, base)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    const Word elem = base + static_cast<Word>(idx) * 12u;
                    if (elem > 0xffffffffu - 0xbu ||
                        !owner_.bank.try_read_view(elem, 0xcu).has_value()) {
                        if (stats) ++stats->policy;
                        return false;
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
        s.gp[1] = tag_h;
        s.flags.minus(s.gp[1], 0xffffffffu, 4);
        s.push(0x8305fu, s.gp[5]);
        s.set(5, idx_w, 2, 0);
        s.push(0x83065u, s.gp[6]);
        s.push(0x83066u, s.gp[7]);
        s.gp[7] = def_ptr;
        s.gp[2] = r(s.memory, def_ptr, 4);
        s.gp[6] = r(s.memory, def_ptr + 4u, 4);
        s.gp[7] = r(s.memory, def_ptr + 8u, 4);
        if (!s.flags.zf) {
            s.gp[1] = s.flags.logic(s.gp[1] & 0xffffu, 4);
            s.push(0x8307du, s.gp[3]);
            s.gp[3] = r(s.memory, 0x4f0414u, 4);
            s.gp[1] = s.flags.shift(s.gp[1], 4u, 4);
            s.flags.logic(s.reg(5, 2, 0), 2);
            s.gp[1] = r(s.memory, 8u + s.gp[1] + s.gp[3], 4);
            s.gp[3] = r(s.memory, 4u + s.gp[1], 4);
            if (s.flags.sf == s.flags.of) {
                s.gp[1] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(s.reg(5, 2, 0))));
                s.flags.minus(s.gp[1], r(s.memory, 0x10u + s.gp[3], 4), 4);
                if (s.flags.sf != s.flags.of) {
                    s.gp[2] = s.gp[1] + s.gp[1] * 2u;
                    s.gp[1] = r(s.memory, 0x14u + s.gp[3], 4);
                    s.gp[2] = s.gp[1] + s.gp[2] * 4u;
                    s.gp[1] = s.gp[2];
                    s.gp[2] = r(s.memory, s.gp[1], 4);
                    s.gp[6] = r(s.memory, 4u + s.gp[1], 4);
                    s.gp[7] = r(s.memory, 8u + s.gp[1], 4);
                }
            }
            s.gp[3] = s.pop();
        }
        s.gp[1] = s.gp[0];
        w(s.memory, s.observe, 0x830b1u, s.gp[1], 4, s.gp[2]);
        w(s.memory, s.observe, 0x830b3u, 4u + s.gp[1], 4, s.gp[6]);
        w(s.memory, s.observe, 0x830b6u, 8u + s.gp[1], 4, s.gp[7]);
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0x830bcu;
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
} // namespace halo2::native_frame_scenario_color_lookup
