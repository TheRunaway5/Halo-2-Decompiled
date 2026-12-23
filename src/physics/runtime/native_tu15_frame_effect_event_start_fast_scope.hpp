#pragma once

#include "physics/runtime/native_tu15_frame_effect_event_start_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_effect_event_start_fast {
using Owner = native_frame_tick::Owner;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame effect event start fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_EFFECT_EVENT_START_FAST",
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
    const Provider provider_{
        this,
        [](const void *p, State &s, Request r) { return static_cast<const Scope *>(p)->invoke(s, r); },
        [](const void *p, Memory &m, Abi &a, const Observer &o, const Services &s, Word site, Word resume) {
            return static_cast<const Scope *>(p)->invoke_abi(m, a, o, s, site, resume);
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
        const Word handle = req.gp[2];
        const std::int16_t ev_idx = static_cast<std::int16_t>(req.gp[7] & 0xffffu);
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x18u || (top & 3u) || top - 0x18u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 0x18u, 0x18u) ||
            !owner_.unwatched(owner_.receipts, top - 0x18u, 0x18u)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Pre-validate all reads/writes before mutating anything!
        Word eff_pool{}, eff_cap{}, eff_stride{}, eff_rows{}, eff_row{};
        std::uint16_t eff_salt{};
        Word tag_datum{}, tags{}, tag{}, ev_count{}, ev_ptr{}, ev_row{};
        Word dur_min{}, dur_max{}, first_loc{};
        bool run_body = false;
        if (handle != 0xffffffffu) {
            if (!try_u32(0x4f720cu, eff_pool) || !try_u32(eff_pool + 0x38u, eff_cap)) {
                if (stats) ++stats->policy;
                return false;
            }
            const Word idx = handle & 0xffffu;
            if (static_cast<std::int32_t>(idx) < static_cast<std::int32_t>(eff_cap)) {
                if (!try_u32(eff_pool + 0x24u, eff_stride) || !try_u32(eff_pool + 0x44u, eff_rows)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                eff_row = eff_rows + eff_stride * idx;
                if (!try_u16(eff_row, eff_salt)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                const std::int32_t h_salt = static_cast<std::int32_t>(handle) >> 16;
                if (eff_salt != 0u && static_cast<std::int32_t>(static_cast<std::int16_t>(eff_salt)) == h_salt) {
                    if (!try_u32(eff_row + 4u, tag_datum) || !try_u32(0x4f0414u, tags) ||
                        !try_u32(tags + ((tag_datum & 0xffffu) << 4u) + 8u, tag)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    if (ev_idx >= 0) {
                        if (!try_u32(tag + 0x14u, ev_count)) {
                            if (stats) ++stats->policy;
                            return false;
                        }
                        if (static_cast<std::int32_t>(ev_idx) < static_cast<std::int32_t>(ev_count)) {
                            if (!try_u32(tag + 0x18u, ev_ptr)) {
                                if (stats) ++stats->policy;
                                return false;
                            }
                            ev_row = ev_ptr + static_cast<Word>(ev_idx) * 0x38u;
                            if (!try_u32(ev_row + 8u, dur_min) || !try_u32(ev_row + 0xcu, dur_max)) {
                                if (stats) ++stats->policy;
                                return false;
                            }
                            // Check if dur_min == dur_max (ordered equal -> PF=0 after ucomiss + sahf + test ah, 0x44!)
                            const float fmin = std::bit_cast<float>(dur_min);
                            const float fmax = std::bit_cast<float>(dur_max);
                            if (!(fmin == fmax)) {
                                // Random interval path needs 0x17aab0 + 0x259b0 -> decline cleanly!
                                if (stats) ++stats->busy;
                                return false;
                            }
                            if (!try_u32(eff_row + 0xfcu, first_loc) ||
                                !owner_.bank.try_write_extent(eff_row + 2u, 1u) ||
                                !owner_.unwatched(owner_.receipts, eff_row + 2u, 1u) ||
                                !owner_.bank.try_write_extent(eff_row + 0x5cu, 12u) ||
                                !owner_.unwatched(owner_.receipts, eff_row + 0x5cu, 12u)) {
                                if (stats) ++stats->policy;
                                return false;
                            }
                            if (first_loc != 0xffffffffu) {
                                Word one_bits{}, lpool{}, lrows{};
                                std::uint16_t stop_ev{};
                                if (!try_u32(0x46a0d0u, one_bits) || !try_u32(0x51df74u, lpool) ||
                                    !try_u32(lpool + 0x44u, lrows) || !try_u16(eff_row + 0x5eu, stop_ev)) {
                                    if (stats) ++stats->policy;
                                    return false;
                                }
                                Word h = first_loc;
                                for (unsigned guard = 0; guard < 256u; ++guard) {
                                    const Word row = lrows + (h & 0xffffu) * 0x54u;
                                    Word row_ev{}, next_h{};
                                    if (!try_u32(row + 0x14u, row_ev) || !try_u32(row + 0x38u, next_h) ||
                                        !owner_.bank.try_write_extent(row + 4u, 9u) ||
                                        !owner_.unwatched(owner_.receipts, row + 4u, 9u)) {
                                        if (stats) ++stats->policy;
                                        return false;
                                    }
                                    if (next_h == 0xffffffffu) break;
                                    if (guard == 255u) {
                                        if (stats) ++stats->policy;
                                        return false;
                                    }
                                    h = next_h;
                                }
                            }
                            run_body = true;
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
        s.flags.minus(s.gp[2], 0xffffffffu, 4);
        if (s.flags.zf) {
            s.pop();
            owner_.cursor = 0x17b1edu;
            s.fp.status = s.fp.word();
            if (stats) ++stats->direct;
            return true;
        }
        s.gp[1] = eff_pool;
        s.gp[0] = s.gp[2];
        s.push(0x17b141u, s.gp[6]);
        s.gp[6] = eff_cap;
        s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
        s.flags.minus(s.gp[0], s.gp[6], 4);
        if (s.flags.sf == s.flags.of) {
            s.gp[6] = s.pop();
            s.pop();
            owner_.cursor = 0x17b1edu;
            s.fp.status = s.fp.word();
            if (stats) ++stats->direct;
            return true;
        }
        s.gp[6] = s.flags.product(eff_stride, s.gp[0]);
        s.gp[6] = s.flags.plus(s.gp[6], eff_rows, 4);
        s.set(0, eff_salt, 2, 0);
        s.flags.logic(s.reg(0, 2, 0), 2);
        if (s.flags.zf) {
            s.gp[6] = s.pop();
            s.pop();
            owner_.cursor = 0x17b1edu;
            s.fp.status = s.fp.word();
            if (stats) ++stats->direct;
            return true;
        }
        s.gp[0] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(eff_salt)));
        s.gp[2] = s.flags.right(s.gp[2], 0x10u, 4, true);
        s.flags.minus(s.gp[0], s.gp[2], 4);
        if (!s.flags.zf) {
            s.gp[6] = s.pop();
            s.pop();
            owner_.cursor = 0x17b1edu;
            s.fp.status = s.fp.word();
            if (stats) ++stats->direct;
            return true;
        }
        s.gp[1] = tag_datum;
        s.gp[2] = tags;
        s.gp[1] = s.flags.logic(s.gp[1] & 0xffffu, 4);
        s.gp[1] = s.flags.shift(s.gp[1], 4u, 4);
        s.flags.logic(s.reg(7, 2, 0), 2);
        s.gp[1] = tag;
        if (s.flags.sf != s.flags.of) {
            s.gp[6] = s.pop();
            s.pop();
            owner_.cursor = 0x17b1edu;
            s.fp.status = s.fp.word();
            if (stats) ++stats->direct;
            return true;
        }
        s.gp[2] = ev_count;
        s.gp[0] = static_cast<Word>(static_cast<std::int32_t>(ev_idx));
        s.flags.minus(s.gp[0], s.gp[2], 4);
        if (!run_body) {
            s.gp[6] = s.pop();
            s.pop();
            owner_.cursor = 0x17b1edu;
            s.fp.status = s.fp.word();
            if (stats) ++stats->direct;
            return true;
        }
        s.gp[2] = ev_ptr;
        s.gp[0] = s.flags.product(s.gp[0], 0x38u);
        w(s.memory, s.observe, 0x17b19cu, eff_row + 2u, 1,
          s.flags.logic(r(s.memory, eff_row + 2u, 1) & 0xfeu, 1));
        s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
        s.gp[0] = s.flags.plus(s.gp[0], s.gp[2], 4);
        s.gp[1] = s.gp[0];
        w(s.memory, s.observe, 0x17b1a7u, eff_row + 0x5cu, 2, s.reg(7, 2, 0));
        w(s.memory, s.observe, 0x17b1abu, eff_row + 0x60u, 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.xmm[0] = _mm_set_ss(f(dur_min));
        s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(dur_max)), true);
        s.set(0, s.flags.bits() | 2u, 1, 8);
        s.flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
        s.gp[0] = dur_min;
        w(s.memory, s.observe, 0x17b1c2u, eff_row + 0x64u, 4, dur_min);
        s.gp[2] = eff_row;
        s.gp[6] = s.pop();
        // Tail jump into L17dc60!
        s.gp[0] = r(s.memory, eff_row + 0xfcu, 4);
        s.flags.minus(s.gp[0], 0xffffffffu, 4);
        if (!s.flags.zf) {
            s.xmm[1] = _mm_xor_ps(s.xmm[1], s.xmm[1]);
            s.xmm[2] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
            s.push(0x17dc76u, s.gp[5]);
            s.push(0x17dc77u, s.gp[6]);
            s.gp[6] = r(s.memory, 0x51df74u, 4);
            for (;;) {
                const Word lrows = r(s.memory, s.gp[6] + 0x44u, 4);
                s.gp[1] = lrows;
                s.gp[5] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, eff_row + 0x5cu, 2))));
                s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
                s.gp[0] = s.flags.product(s.gp[0], 0x54u);
                s.gp[0] = s.flags.plus(s.gp[0], lrows, 4);
                s.gp[1] = r(s.memory, s.gp[0] + 0x14u, 4);
                s.flags.minus(s.gp[1], s.gp[5], 4);
                if (s.flags.zf) {
                    s.xmm[0] = _mm_set_ss(f(r(s.memory, eff_row + 0x64u, 4)));
                    w(s.memory, s.observe, 0x17dc9du, s.gp[0] + 0xcu, 1,
                      s.flags.logic(r(s.memory, s.gp[0] + 0xcu, 1) | 1u, 1));
                    s.flags.scalar_compare(s.xmm[0], s.xmm[1], false);
                    w(s.memory, s.observe, 0x17dca4u, s.gp[0] + 4u, 4, u(_mm_cvtss_f32(s.xmm[1])));
                    if (s.flags.cf || s.flags.zf) {
                        w(s.memory, s.observe, 0x17dcb9u, s.gp[0] + 8u, 4, u(_mm_cvtss_f32(s.xmm[2])));
                    } else {
                        s.xmm[3] = _mm_div_ss(s.xmm[2], s.xmm[0]);
                        w(s.memory, s.observe, 0x17dcb2u, s.gp[0] + 8u, 4, u(_mm_cvtss_f32(s.xmm[3])));
                    }
                } else {
                    s.gp[5] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, eff_row + 0x5eu, 2))));
                    s.flags.minus(s.gp[1], s.gp[5], 4);
                    if (s.flags.zf) {
                        w(s.memory, s.observe, 0x17dcc8u, s.gp[0] + 0xcu, 1,
                          s.flags.logic(r(s.memory, s.gp[0] + 0xcu, 1) & 0xfeu, 1));
                    }
                }
                s.gp[0] = r(s.memory, s.gp[0] + 0x38u, 4);
                s.flags.minus(s.gp[0], 0xffffffffu, 4);
                if (s.flags.zf) break;
            }
            s.gp[6] = s.pop();
            s.gp[5] = s.pop();
        }
        s.pop();
        owner_.cursor = 0x17dcd6u;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        (void)s; (void)req;
        return false;
#endif
    }
    bool invoke_abi(Memory &m, Abi &a, const Observer &o, const Services &svc, Word site, Word resume) const {
        if (&m != &owner_.bank || &svc != &live_ || o || (a.gp[4] & 3u) || a.gp[4] > 0xffffffffu - 4u)
            return false;
        State s(owner_.bank, o, svc, SourcePhysicsContactImage::TitleUpdate15);
        s.load(a);
        s.gp[4] = a.gp[4] + 4u;
        const Flags fl{s.flags.cf, s.flags.pf, s.flags.af, s.flags.zf, s.flags.sf, s.flags.of};
        if (!invoke(s, Request{site, resume, s.gp, fl, &owner_.cursor})) return false;
        a = s.save();
        return true;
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
} // namespace halo2::native_frame_effect_event_start_fast
