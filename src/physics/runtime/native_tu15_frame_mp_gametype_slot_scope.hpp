#pragma once

#include "physics/runtime/native_tu15_frame_mp_gametype_slot.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_mp_gametype_slot {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame MP gametype slot: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_MP_GAMETYPE_SLOT",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word arr = req.gp[7];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x10u || (top & 3u) || top - 0x10u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word globals{}, mode_idx{}, table_val{}, count{};
        if (!owner_.bank.try_write_extent(top - 0x10u, 0x10u) ||
            !owner_.unwatched(owner_.receipts, top - 0x10u, 0x10u) ||
            !try_u32(0x4f63b8u, globals) ||
            !try_u32(globals + 0xc14u, mode_idx) ||
            !try_u32(0x56dfa0u + mode_idx * 4u, table_val) ||
            !try_u32(top, count)) {
            if (stats) ++stats->policy;
            return false;
        }
        const std::int32_t n = static_cast<std::int32_t>(count);
        if (n > 0) {
            if (n > 256 || arr > 0xffffffffu - static_cast<Word>(n) * 2u ||
                !owner_.bank.try_read_view(arr, static_cast<std::size_t>(n) * 2u).has_value()) {
                if (stats) ++stats->policy;
                return false;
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
        s.gp[1] = mode_idx;
        s.push(0x15cabcu, s.gp[5]);
        s.gp[5] = count;
        s.push(0x15cac1u, s.gp[6]);
        s.gp[6] = table_val;
        s.gp[0] = s.flags.logic(s.gp[0] | 0xffffffffu, 4);
        s.flags.logic(table_val, 4);
        Word exit_pc = 0x15cb35u;
        if (s.flags.zf) {
            s.gp[1] = s.flags.logic(0u, 4);
            s.flags.logic(s.gp[5], 4);
            if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
                for (;;) {
                    s.flags.minus(r(s.memory, arr + s.gp[1] * 2u, 2), 0u, 2);
                    if (s.flags.zf) {
                        s.gp[6] = s.pop();
                        s.gp[0] = s.gp[1];
                        s.gp[5] = s.pop();
                        exit_pc = 0x15cb5bu;
                        goto done;
                    }
                    s.gp[1] = s.flags.increment(s.gp[1], 4, false);
                    s.flags.minus(s.gp[1], s.gp[5], 4);
                    if (s.flags.sf == s.flags.of) break;
                }
                s.gp[6] = s.pop();
                s.gp[5] = s.pop();
                exit_pc = 0x15cb54u;
                goto done;
            }
            s.gp[6] = s.pop();
            s.gp[5] = s.pop();
            exit_pc = 0x15cb35u;
            goto done;
        }
        s.gp[6] = s.flags.logic(0u, 4);
        s.flags.logic(s.gp[5], 4);
        if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
            s.push(0x15cad6u, s.gp[3]);
            for (;;) {
                const Word elem = r(s.memory, arr + s.gp[6] * 2u, 2);
                s.set(1, elem, 2, 0);
                s.gp[3] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(elem)));
                s.flags.minus(s.gp[3], s.gp[2], 4);
                s.set(3, s.flags.zf, 1, 0);
                s.flags.minus(s.gp[2], 9u, 4);
                bool d_is_1_or_9 = s.flags.zf;
                if (!d_is_1_or_9) {
                    s.flags.minus(s.gp[2], 1u, 4);
                    d_is_1_or_9 = s.flags.zf;
                }
                if (d_is_1_or_9) {
                    s.flags.minus(s.reg(1, 2, 0), 9u, 2);
                    bool c_is_1_or_9 = s.flags.zf;
                    if (!c_is_1_or_9) {
                        s.flags.minus(s.reg(1, 2, 0), 1u, 2);
                        c_is_1_or_9 = s.flags.zf;
                    }
                    if (c_is_1_or_9) s.set(3, 1u, 1, 0);
                }
                s.flags.minus(s.reg(1, 2, 0), 0xcu, 2);
                if (s.flags.zf) {
                    s.set(3, s.flags.logic(s.reg(3, 1, 0) | 1u, 1), 1, 0);
                } else {
                    s.flags.minus(s.reg(1, 2, 0), 0xdu, 2);
                    bool is_de = s.flags.zf;
                    if (!is_de) {
                        s.flags.minus(s.reg(1, 2, 0), 0xeu, 2);
                        is_de = s.flags.zf;
                    }
                    if (is_de) {
                        s.flags.minus(s.gp[2], 1u, 4);
                        bool match = s.flags.zf;
                        if (!match) {
                            s.flags.minus(s.gp[2], 9u, 4);
                            match = s.flags.zf;
                        }
                        if (match) s.gp[1] = s.flags.logic(0u, 4);
                        else s.gp[1] = 1u;
                        s.set(3, s.flags.logic(s.reg(3, 1, 0) | s.reg(1, 1, 0), 1), 1, 0);
                    }
                }
                s.flags.logic(s.reg(3, 1, 0), 1);
                if (!s.flags.zf) {
                    s.gp[3] = s.pop();
                    s.gp[0] = s.gp[6];
                    s.gp[6] = s.pop();
                    s.gp[5] = s.pop();
                    exit_pc = 0x15cb3du;
                    goto done;
                }
                s.gp[6] = s.flags.increment(s.gp[6], 4, false);
                s.flags.minus(s.gp[6], s.gp[5], 4);
                if (s.flags.sf == s.flags.of) break;
            }
            s.gp[3] = s.pop();
        }
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        exit_pc = 0x15cb35u;
    done:
        s.pop();
        s.gp[4] += 4u;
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
} // namespace halo2::native_frame_mp_gametype_slot
