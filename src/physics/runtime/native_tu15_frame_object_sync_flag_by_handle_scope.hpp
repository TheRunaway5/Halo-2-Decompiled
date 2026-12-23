#pragma once

#include "physics/runtime/native_tu15_frame_object_sync_flag_by_handle.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_sync_flag_by_handle {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object sync flag by handle: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_OBJECT_SYNC_FLAG_BY_HANDLE",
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 16u || (top & 3u) || top - 16u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word tbl{}, arr{}, obj{}, phys_h{}, mask{};
        const Word slot_off = (req.gp[0] & 0xffffu) * 12u + 8u;
        if (!writable(top - 16u, 16u) ||
            !read_u32(0x4ecbd0u, tbl) || tbl > 0xffffffffu - 0x47u ||
            !read_u32(tbl + 0x44u, arr) ||
            std::uint64_t(arr) + slot_off + 4ull > 0x100000000ull ||
            !read_u32(arr + slot_off, obj) || obj > 0xffffffffu - 0xd7u ||
            !read_u32(obj + 0xd4u, phys_h)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word net{}, mode{}, world_ptr{}, sarr{};
        std::uint8_t sflags{};
        if (phys_h != 0xffffffffu) {
            if (!read_u32(top, mask) || !read_u32(0x4dc04cu, net) ||
                net > 0xffffffffu - 0xbu || !read_u32(net + 8u, mode)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (mode == 4u) {
                if (!read_u32(net + 4u, world_ptr) || world_ptr > 0xffffffffu - 0x20a7u ||
                    !read_u32(world_ptr + 0x20a4u, sarr)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                const Word idx = phys_h & 0x3ffu;
                if (sarr > 0xffffffffu - 0x44u - idx * 8u ||
                    !read_u8(sarr + 0x44u + idx * 8u, sflags)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (sflags & 4u) {
                    const Word entry = (world_ptr + 0x2098u) + 0x14u + (idx * 9u) * 4u;
                    if (entry > 0xffffffffu - 0xfu || !writable(entry + 0xcu, 4u)) {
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
        s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
        s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
        s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
        s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
        s.set(0, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
        s.set(0, r(s.memory, 0xd4u + s.gp[0], 4), 4, 0);
        s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
        if (!s.flags.zf) {
            s.set(1, r(s.memory, 0x4u + s.gp[4], 4), 4, 0);
            s.push(0xb1c54u, s.reg(1, 4, 0));
            s.push(0xb1c55u, s.reg(0, 4, 0));
            s.push(0xb1c56u, 0xb1c5bu);
            // Inline 0xb7e50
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
                        s.gp[1] = phys_h;
                        s.gp[2] = sarr;
                        s.gp[0] = s.flags.plus(s.gp[0], 0x2098u, 4);
                        s.gp[1] = s.flags.logic(s.gp[1] & 0x3ffu, 4);
                        s.flags.logic(sflags & 4u, 1);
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
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0xb1c5bu;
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
} // namespace halo2::native_frame_object_sync_flag_by_handle
