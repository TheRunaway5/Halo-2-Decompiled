#pragma once

#include "physics/runtime/native_tu15_frame_weapon_damage_source.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_weapon_damage_source {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame weapon damage source: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_WEAPON_DAMAGE_SOURCE",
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 40u || (top & 3u) || top - 40u < owner_.low || top > owner_.high - 8u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word hdr_tbl{}, arr{}, time_ptr{}, obj{}, now{}, dmg_time{}, src_handle{};
        std::uint16_t tps_w{};
        if (!owner_.bank.try_write_extent(top - 40u, 40u) ||
            !owner_.unwatched(owner_.receipts, top - 40u, 40u) ||
            !read_u32(0x4ecbd0u, hdr_tbl) || hdr_tbl > 0xffffffffu - 0x47u ||
            !read_u32(hdr_tbl + 0x44u, arr) ||
            !read_u32(0x51df54u, time_ptr) || time_ptr > 0xffffffffu - 0xbu ||
            !read_u32(time_ptr + 8u, now) || !read_u16(time_ptr + 2u, tps_w)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word slot = (req.gp[0] & 0xffffu) * 12u;
        if (arr > 0xffffffffu - slot - 11u || !read_u32(arr + slot + 8u, obj) ||
            obj > 0xffffffffu - 0x24fu || !read_u32(obj + 0x24cu, dmg_time)) {
            if (stats) ++stats->policy;
            return false;
        }
        const std::int32_t tps_i = static_cast<std::int32_t>(static_cast<std::int16_t>(tps_w));
        const float tps_f = static_cast<float>(tps_i);
        std::uint16_t dummy_status = s.fp.status;
        const std::int32_t limit = static_cast<std::int32_t>(
            physics_contact_runtime_detail::integer_spill(static_cast<long double>(tps_f), dummy_status));
        const std::int32_t elapsed = static_cast<std::int32_t>(now - dmg_time);
        Word cap{}, stride{}, datum_ptr{}, out_handle_ptr{}, out_byte_ptr{};
        std::uint16_t salt{};
        std::uint8_t type_b{}, flag_177{};
        if (elapsed < limit) {
            if (!read_u32(obj + 0x194u, src_handle)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (src_handle != 0xffffffffu) {
                const Word sidx = src_handle & 0xffffu;
                if (!read_u32(hdr_tbl + 0x38u, cap)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (static_cast<std::int32_t>(sidx) < static_cast<std::int32_t>(cap)) {
                    if (!read_u32(hdr_tbl + 0x24u, stride)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    datum_ptr = arr + stride * sidx;
                    if (datum_ptr > 0xffffffffu - 11u || !read_u16(datum_ptr, salt)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    const std::int32_t hi = static_cast<std::int32_t>(src_handle) >> 16;
                    if (salt != 0u && static_cast<std::int32_t>(static_cast<std::int16_t>(salt)) == hi) {
                        Word src_obj{};
                        if (!read_u8(datum_ptr + 3u, type_b) || !read_u32(datum_ptr + 8u, src_obj)) {
                            if (stats) ++stats->policy;
                            return false;
                        }
                        if (src_obj != 0u) {
                            if (!read_u32(top, out_handle_ptr) || !read_u32(top + 4u, out_byte_ptr) ||
                                !read_u8(obj + 0x177u, flag_177) ||
                                out_handle_ptr > 0xffffffffu - 3u ||
                                !owner_.bank.try_write_extent(out_handle_ptr, 4u) ||
                                !owner_.unwatched(owner_.receipts, out_handle_ptr, 4u) ||
                                !owner_.bank.try_write_extent(out_byte_ptr, 1u) ||
                                !owner_.unwatched(owner_.receipts, out_byte_ptr, 1u)) {
                                if (stats) ++stats->policy;
                                return false;
                            }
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
        s.gp[4] = s.flags.minus(s.gp[4], 8u, 4);
        s.gp[1] = hdr_tbl;
        s.gp[2] = arr;
        s.gp[1] = time_ptr;
        s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
        s.push(0x10b347u, s.gp[3]);
        s.gp[0] = s.gp[0] + s.gp[0] * 2u;
        s.push(0x10b34bu, s.gp[6]);
        s.gp[6] = obj;
        s.gp[0] = now;
        s.gp[1] = static_cast<Word>(tps_i);
        s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], si(s.gp[1]));
        s.set(3, s.flags.logic(0u, 1), 1, 0);
        w(s.memory, s.observe, 0x10b35du, s.gp[4] + 8u, 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.fp.push(ext(f(r(s.memory, s.gp[4] + 8u, 4))));
        w(s.memory, s.observe, 0x10b367u, s.gp[4] + 0xcu, 4,
          physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        s.gp[2] = dmg_time;
        s.gp[1] = r(s.memory, s.gp[4] + 0xcu, 4);
        s.gp[0] = s.flags.minus(s.gp[0], s.gp[2], 4);
        s.flags.minus(s.gp[0], s.gp[1], 4);
        Word exit_pc{};
        if (s.flags.sf == s.flags.of) {
            s.gp[6] = s.pop();
            s.set(0, s.reg(3, 1, 0), 1, 0);
            s.gp[3] = s.pop();
            s.gp[4] = s.flags.plus(s.gp[4], 8u, 4);
            exit_pc = 0x10b3c3u;
        } else {
            s.push(0x10b37bu, s.gp[7]);
            s.gp[7] = src_handle;
            s.flags.minus(s.gp[7], 0xffffffffu, 4);
            bool matched = false;
            if (!s.flags.zf) {
                s.push(0x10b387u, 0xffffffffu);
                s.gp[0] = s.gp[7];
                // Inline 0x0bce50
                s.push(0x10b38bu, 0x10b390u);
                {
                    s.push(0xbce50u, s.gp[6]);
                    s.push(0xbce51u, s.gp[7]);
                    s.gp[6] = s.gp[0];
                    s.gp[7] = s.flags.logic(0u, 4);
                    s.flags.minus(s.gp[6], 0xffffffffu, 4);
                    if (!s.flags.zf) {
                        s.gp[1] = s.flags.logic(s.gp[6] & 0xffffu, 4);
                        if (s.flags.sf == s.flags.of) {
                            s.gp[2] = hdr_tbl;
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
                        s.set(1, type_b, 1, 0);
                        s.gp[2] = s.flags.shift(1u, static_cast<Word>(s.gp[1] & 0xffu), 4);
                        s.flags.logic(0xffffffffu & s.gp[2], 4);
                        if (!s.flags.zf) s.gp[0] = r(s.memory, s.gp[7] + 8u, 4);
                    }
                    s.gp[7] = s.pop();
                    s.gp[6] = s.pop();
                    s.pop();
                    s.gp[4] += 4u;
                }
                s.flags.logic(s.gp[0], 4);
                matched = !s.flags.zf;
            }
            if (matched) {
                s.gp[2] = out_handle_ptr;
                s.gp[1] = out_byte_ptr;
                w(s.memory, s.observe, 0x10b39cu, s.gp[2], 4, s.gp[7]);
                s.set(0, flag_177, 1, 0);
                s.gp[7] = s.pop();
                s.gp[6] = s.pop();
                w(s.memory, s.observe, 0x10b3a6u, s.gp[1], 1, s.reg(0, 1, 0));
                s.set(0, 1u, 1, 0);
                s.gp[3] = s.pop();
                s.gp[4] = s.flags.plus(s.gp[4], 8u, 4);
                exit_pc = 0x10b3aeu;
            } else {
                s.gp[7] = s.pop();
                s.gp[6] = s.pop();
                s.set(0, s.reg(3, 1, 0), 1, 0);
                s.gp[3] = s.pop();
                s.gp[4] = s.flags.plus(s.gp[4], 8u, 4);
                exit_pc = 0x10b3b9u;
            }
        }
        s.pop();
        s.gp[4] += 8u;
        owner_.cursor = exit_pc;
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
} // namespace halo2::native_frame_weapon_damage_source
