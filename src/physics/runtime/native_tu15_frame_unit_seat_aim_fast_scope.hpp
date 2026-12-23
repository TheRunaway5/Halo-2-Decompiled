#pragma once

#include "physics/runtime/native_tu15_frame_unit_seat_aim_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_unit_seat_aim_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unit seat aim fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
            calls, direct, busy, policy);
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
                "HALO2_REFERENCE_FRAME_UNIT_SEAT_AIM_FAST", "HALO2_REFERENCE_UNIT_SEAT_AIM_FAST",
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
    bool try_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    }
    bool try_u16(Word addr, std::uint16_t &out) const {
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
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x5cu || (top & 3u) || top - 0x5cu < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word pool{}, headers{}, obj_ptr{}, arg0{}, parent_handle{};
        std::uint16_t seat_idx{};
        const Word idx = req.gp[0] & 0xffffu;
        if (!owner_.bank.try_write_extent(top - 0x5cu, 0x5cu) ||
            !owner_.unwatched(owner_.receipts, top - 0x5cu, 0x5cu) ||
            !try_u32(0x4ecbd0u, pool) ||
            !try_u32(pool + 0x44u, headers) ||
            !try_u32(headers + idx * 12u + 8u, obj_ptr) ||
            !try_u32(top, arg0) ||
            !try_u32(obj_ptr + 0x13cu, parent_handle)) {
            if (stats) ++stats->policy;
            return false;
        }
        bool push_ebx = false;
        Word final_ecx = obj_ptr;
        Word final_edx = headers;
        if (parent_handle != 0xffffffffu) {
            if (!try_u16(obj_ptr + 0x1fcu, seat_idx)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (seat_idx != 0xffffu) {
                Word vehicle_handle{}, parent_obj{}, tag_datum{}, tags{}, parent_tag{}, seats_ptr{}, seat_flags{};
                if (!try_u32(obj_ptr + 0x14u, vehicle_handle) ||
                    !try_u32(headers + (vehicle_handle & 0xffffu) * 12u + 8u, parent_obj) ||
                    !try_u32(parent_obj, tag_datum) ||
                    !try_u32(0x4f0414u, tags) ||
                    !try_u32(tags + ((tag_datum & 0xffffu) << 4u) + 8u, parent_tag) ||
                    !try_u32(parent_tag + 0x1ccu, seats_ptr)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                const Word seat_off = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(seat_idx))) * 0xb0u;
                if (!try_u32(seats_ptr + seat_off, seat_flags)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (((seat_flags >> 4u) & 1u) == 0u) {
                    if (stats) ++stats->busy;
                    return false;
                }
                push_ebx = true;
                final_ecx = seats_ptr;
                final_edx = seat_flags >> 4u;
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
        s.gp[4] = s.flags.minus(s.gp[4], 0x4cu, 4);
        s.push(0xcdd08u, s.gp[5]);
        s.push(0xcdd0du, s.gp[6]);
        if (push_ebx) {
            s.push(0xcdd30u, s.gp[3]);
            s.gp[3] = s.pop();
        }
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        s.gp[0] = (idx * 3u) & 0xffffff00u;
        s.gp[1] = final_ecx;
        s.gp[2] = final_edx;
        s.gp[4] = s.flags.plus(s.gp[4], 0x4cu, 4);
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0xcdf20u;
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
} // namespace halo2::native_frame_unit_seat_aim_fast
