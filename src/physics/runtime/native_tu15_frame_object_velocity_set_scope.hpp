#pragma once

#include "physics/runtime/native_tu15_frame_object_velocity_set.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_velocity_set {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object velocity set: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_OBJECT_VELOCITY_SET",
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
        // Site 0x1101d0 has an observer check in physics_live_world_tu15.cpp.
        if (req.site == 0x1101d0u ||
            !native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 24u || (top & 3u) || top - 24u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!writable(top - 24u, 24u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word tbl{}, arr{}, obj{};
        std::uint8_t suppress{};
        const Word idx_off = ((req.gp[0] & 0xffffu) * 3u) << 2u;
        if (!read_u32(0x4ecbd0u, tbl) || tbl > 0xffffffffu - 0x47u ||
            !read_u32(tbl + 0x44u, arr) ||
            std::uint64_t(arr) + idx_off + 12ull > 0x100000000ull ||
            !read_u32(arr + idx_off + 8u, obj) || !read_u8(top, suppress)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word lin_ptr = req.gp[1];
        const Word ang_ptr = req.gp[7];
        Word tmp{};
        if (lin_ptr != 0u) {
            if (lin_ptr > 0xffffffffu - 11u || !read_u32(lin_ptr, tmp) ||
                !read_u32(lin_ptr + 4u, tmp) || !read_u32(lin_ptr + 8u, tmp) ||
                obj > 0xffffffffu - 0x93u || !writable(obj + 0x88u, 12u)) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        if (ang_ptr != 0u) {
            if (ang_ptr > 0xffffffffu - 11u || !read_u32(ang_ptr, tmp) ||
                !read_u32(ang_ptr + 4u, tmp) || !read_u32(ang_ptr + 8u, tmp) ||
                obj > 0xffffffffu - 0x9fu || !writable(obj + 0x94u, 12u)) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        const bool do_sync = (suppress == 0u) && (lin_ptr != 0u || ang_ptr != 0u);
        Word sync_net{}, sync_mode{}, sync_world{}, sync_arr{}, sync_entry{};
        std::uint8_t sync_flags{};
        bool sync_call = false;
        if (do_sync) {
            Word phys_h{};
            if (obj > 0xffffffffu - 0xd7u || !read_u32(obj + 0xd4u, phys_h)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (phys_h != 0xffffffffu) {
                sync_call = true;
                if (!read_u32(0x4dc04cu, sync_net) || sync_net > 0xffffffffu - 0xbu ||
                    !read_u32(sync_net + 8u, sync_mode)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (sync_mode == 4u) {
                    if (!read_u32(sync_net + 4u, sync_world) || sync_world > 0xffffffffu - 0x20a7u ||
                        !read_u32(sync_world + 0x20a4u, sync_arr)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    const Word sidx = phys_h & 0x3ffu;
                    if (sync_arr > 0xffffffffu - 0x44u - sidx * 8u ||
                        !read_u8(sync_arr + 0x44u + sidx * 8u, sync_flags)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    if (sync_flags & 4u) {
                        sync_entry = (sync_world + 0x2098u) + 0x14u + (sidx * 9u) * 4u;
                        if (sync_entry > 0xffffffffu - 0xfu || !writable(sync_entry + 0xcu, 4u)) {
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
        s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
        s.push(0xb9775u, s.reg(3, 4, 0));
        s.set(3, r(s.memory, 0x4ecbd0u, 4), 4, 0);
        s.set(2, r(s.memory, 0x44u + s.gp[3], 4), 4, 0);
        s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
        s.set(0, s.flags.shift(s.reg(0, 4, 0), 2u, 4), 4, 0);
        s.push(0xb9785u, s.reg(6, 4, 0));
        s.set(6, r(s.memory, 0x8u + s.gp[2] + s.gp[0], 4), 4, 0);
        s.set(2, s.flags.logic(0u, 4), 4, 0);
        s.flags.logic(s.reg(1, 4, 0), 4);
        if (!s.flags.zf) {
            s.push(0xb9790u, s.reg(5, 4, 0));
            s.set(5, r(s.memory, s.gp[1], 4), 4, 0);
            s.set(2, 0x88u + s.gp[6], 4, 0);
            w(s.memory, s.observe, 0xb9799u, s.gp[2], 4, s.reg(5, 4, 0));
            s.set(5, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
            w(s.memory, s.observe, 0xb979eu, 0x4u + s.gp[2], 4, s.reg(5, 4, 0));
            s.set(1, r(s.memory, 0x8u + s.gp[1], 4), 4, 0);
            w(s.memory, s.observe, 0xb97a4u, 0x8u + s.gp[2], 4, s.reg(1, 4, 0));
            s.set(2, 0x10u, 4, 0);
            s.set(5, s.pop(), 4, 0);
        }
        s.flags.logic(s.reg(7, 4, 0), 4);
        if (!s.flags.zf) {
            s.set(1, r(s.memory, s.gp[7], 4), 4, 0);
            s.set(6, s.flags.plus(s.reg(6, 4, 0), 0x94u, 4), 4, 0);
            w(s.memory, s.observe, 0xb97b9u, s.gp[6], 4, s.reg(1, 4, 0));
            s.set(1, r(s.memory, 0x4u + s.gp[7], 4), 4, 0);
            w(s.memory, s.observe, 0xb97beu, 0x4u + s.gp[6], 4, s.reg(1, 4, 0));
            s.set(1, r(s.memory, 0x8u + s.gp[7], 4), 4, 0);
            w(s.memory, s.observe, 0xb97c4u, 0x8u + s.gp[6], 4, s.reg(1, 4, 0));
            s.set(2, s.flags.logic(s.reg(2, 4, 0) | 0x20u, 4), 4, 0);
        }
        s.set(1, r(s.memory, 0xcu + s.gp[4], 1), 1, 0);
        s.flags.logic(s.reg(1, 1, 0), 1);
        if (s.flags.zf) {
            s.flags.logic(s.reg(2, 4, 0), 4);
            if (!s.flags.zf) {
                s.set(1, r(s.memory, 0x44u + s.gp[3], 4), 4, 0);
                s.set(0, r(s.memory, 0x8u + s.gp[1] + s.gp[0], 4), 4, 0);
                s.set(0, r(s.memory, 0xd4u + s.gp[0], 4), 4, 0);
                s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
                if (!s.flags.zf && sync_call) {
                    const Word mask = s.reg(2, 4, 0);
                    const Word handle = s.reg(0, 4, 0);
                    s.push(0xb97e8u, mask);
                    s.push(0xb97e9u, handle);
                    s.push(0xb97eau, 0xb97efu);
                    // Inline 0xb7e50 (object_sync_flag).
                    s.gp[1] = sync_net;
                    s.gp[0] = sync_mode;
                    s.flags.minus(s.gp[0], 4u, 4);
                    bool cont = s.flags.zf;
                    if (!cont) {
                        s.flags.minus(s.gp[0], 5u, 4);
                        cont = s.flags.zf;
                    }
                    if (cont) {
                        s.flags.minus(s.gp[0], 3u, 4);
                        if (!s.flags.zf) {
                            s.flags.minus(s.gp[0], 5u, 4);
                            if (!s.flags.zf) {
                                s.gp[0] = sync_world;
                                s.gp[1] = handle;
                                s.gp[2] = sync_arr;
                                s.gp[0] = s.flags.plus(s.gp[0], 0x2098u, 4);
                                s.gp[1] = s.flags.logic(s.gp[1] & 0x3ffu, 4);
                                s.flags.logic(sync_flags & 4u, 1);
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
        }
        s.set(6, s.pop(), 4, 0);
        s.set(3, s.pop(), 4, 0);
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0xb97f1u;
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
} // namespace halo2::native_frame_object_velocity_set
