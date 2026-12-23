#pragma once

#include "physics/runtime/native_tu15_frame_object_try_get_typed.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_try_get_typed {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object try get typed: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_OBJECT_TRY_GET_TYPED",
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
        const Word handle = req.gp[0];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 12u, 12u) ||
            !owner_.unwatched(owner_.receipts, top - 12u, 12u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word tbl{}, cap{}, stride{}, arr{}, mask_arg{}, datum_ptr{}, obj_ptr{};
        std::uint16_t salt{};
        std::uint8_t type_b{};
        bool matched = false;
        if (handle != 0xffffffffu) {
            const Word idx = handle & 0xffffu;
            if (!read_u32(0x4ecbd0u, tbl) || tbl > 0xffffffffu - 0x47u ||
                !read_u32(tbl + 0x38u, cap)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (static_cast<std::int32_t>(idx) < static_cast<std::int32_t>(cap)) {
                if (!read_u32(tbl + 0x24u, stride) || !read_u32(tbl + 0x44u, arr)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                datum_ptr = arr + stride * idx;
                if (datum_ptr > 0xffffffffu - 11u || !read_u16(datum_ptr, salt)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                const std::int32_t handle_hi = static_cast<std::int32_t>(handle) >> 16;
                if (salt != 0u && static_cast<std::int32_t>(static_cast<std::int16_t>(salt)) == handle_hi) {
                    matched = true;
                    if (!read_u8(datum_ptr + 3u, type_b) || !read_u32(top, mask_arg)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    if ((mask_arg & (1u << (type_b & 31u))) != 0u) {
                        if (!read_u32(datum_ptr + 8u, obj_ptr)) {
                            if (stats) ++stats->policy;
                            return false;
                        }
                    }
                }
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
        s.push(0xbce50u, s.gp[6]);
        s.push(0xbce51u, s.gp[7]);
        s.gp[6] = handle;
        s.gp[7] = s.flags.logic(0u, 4);
        s.flags.minus(s.gp[6], 0xffffffffu, 4);
        if (!s.flags.zf) {
            s.gp[1] = s.flags.logic(s.gp[6] & 0xffffu, 4);
            if (s.flags.sf == s.flags.of) {
                s.gp[2] = tbl;
                s.flags.minus(s.gp[1], cap, 4);
                if (s.flags.sf != s.flags.of) {
                    s.gp[0] = s.flags.product(stride, s.gp[1]);
                    s.gp[0] = s.flags.plus(s.gp[0], arr, 4);
                    s.set(1, salt, 2, 0);
                    s.flags.logic(s.reg(1, 2, 0), 2);
                    if (!s.flags.zf) {
                        s.gp[1] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(salt)));
                        s.gp[6] = s.flags.right(s.gp[6], 0x10u, 4, true);
                        s.flags.minus(s.gp[1], s.gp[6], 4);
                        if (s.flags.zf) s.gp[7] = s.gp[0];
                    }
                }
            }
        }
        s.gp[0] = s.flags.logic(0u, 4);
        s.flags.logic(s.gp[7], 4);
        if (!s.flags.zf) {
            (void)matched;
            s.set(1, type_b, 1, 0);
            s.gp[2] = s.flags.shift(1u, static_cast<Word>(s.gp[1] & 0xffu), 4);
            s.flags.logic(mask_arg & s.gp[2], 4);
            if (!s.flags.zf) s.gp[0] = obj_ptr;
        }
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0xbcea8u;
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
} // namespace halo2::native_frame_object_try_get_typed
