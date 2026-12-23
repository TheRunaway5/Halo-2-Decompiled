#pragma once

#include "physics/runtime/native_tu15_frame_mp_object_sync.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_mp_object_sync {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame mp object sync: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_MP_OBJECT_SYNC",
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 16u || (top & 3u) || top - 16u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word globals{}, gidx{}, engine{}, handle{}, mask{}, net{}, mode{}, world_ptr{}, arr{}, entry_addr{};
        std::uint8_t flags_b{};
        if (!owner_.bank.try_write_extent(top - 16u, 16u) ||
            !owner_.unwatched(owner_.receipts, top - 16u, 16u) ||
            !read_u32(0x4f63b8u, globals) || globals > 0xffffffffu - 0xc17u ||
            !read_u32(globals + 0xc14u, gidx) ||
            gidx > 0x3fffffffu || (0x56dfa0u + gidx * 4u) < 0x56dfa0u ||
            !read_u32(0x56dfa0u + gidx * 4u, engine)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (engine != 0u) {
            if (!read_u32(globals + 0x24u, handle)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (handle != 0xffffffffu) {
                if (!read_u32(top, mask) || !read_u32(0x4dc04cu, net) ||
                    net > 0xffffffffu - 0xbu || !read_u32(net + 8u, mode)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (mode == 4u) {
                    if (!read_u32(net + 4u, world_ptr) || world_ptr > 0xffffffffu - 0x20a7u ||
                        !read_u32(world_ptr + 0x20a4u, arr)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    const Word idx = handle & 0x3ffu;
                    if (arr > 0xffffffffu - 0x44u - idx * 8u ||
                        !read_u8(arr + 0x44u + idx * 8u, flags_b)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    if (flags_b & 4u) {
                        const Word base = world_ptr + 0x2098u;
                        entry_addr = base + 0x14u + (idx * 9u) * 4u;
                        if (entry_addr > 0xffffffffu - 0xfu ||
                            !owner_.bank.try_write_extent(entry_addr + 0xcu, 4u) ||
                            !owner_.unwatched(owner_.receipts, entry_addr + 0xcu, 4u)) {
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
        s.gp[0] = globals;
        s.gp[1] = gidx;
        s.gp[2] = engine;
        s.flags.logic(s.gp[2], 4);
        if (!s.flags.zf) {
            s.gp[0] = handle;
            s.flags.minus(s.gp[0], 0xffffffffu, 4);
            if (!s.flags.zf) {
                s.gp[2] = mask;
                s.push(0xb1a32u, s.gp[2]);
                s.push(0xb1a33u, s.gp[0]);
                s.push(0xb1a34u, 0xb1a39u);
                // Inline 0x0b7e50
                s.gp[1] = net;
                s.gp[0] = mode;
                s.flags.minus(s.gp[0], 4u, 4);
                bool cont = s.flags.zf;
                if (!cont) { s.flags.minus(s.gp[0], 5u, 4); cont = s.flags.zf; }
                if (cont) {
                    s.flags.minus(s.gp[0], 3u, 4);
                    if (!s.flags.zf) {
                        s.flags.minus(s.gp[0], 5u, 4);
                        if (!s.flags.zf) {
                            s.gp[0] = world_ptr;
                            s.gp[1] = handle;
                            s.gp[2] = arr;
                            s.gp[0] = s.flags.plus(s.gp[0], 0x2098u, 4);
                            s.gp[1] = s.flags.logic(s.gp[1] & 0x3ffu, 4);
                            s.flags.logic(flags_b & 4u, 1);
                            if (!s.flags.zf) {
                                s.gp[2] = mask;
                                s.gp[1] = s.gp[1] + s.gp[1] * 8u;
                                s.gp[0] = 0x14u + s.gp[0] + s.gp[1] * 4u;
                                w(s.memory, s.observe, 0xb7e97u, s.gp[0] + 0xcu, 4,
                                  s.flags.logic(r(s.memory, s.gp[0] + 0xcu, 4) | s.gp[2], 4));
                            }
                        }
                    }
                }
                s.pop();
                s.gp[4] += 8u;
            }
        }
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0xb1a39u;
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
} // namespace halo2::native_frame_mp_object_sync
