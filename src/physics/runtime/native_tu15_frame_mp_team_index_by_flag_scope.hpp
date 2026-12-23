#pragma once

#include "physics/runtime/native_tu15_frame_mp_team_index_by_flag.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_mp_team_index_by_flag {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame mp team index by flag: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_MP_TEAM_INDEX_BY_FLAG",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word globals{}, needle{};
        if (!owner_.bank.try_write_extent(top - 20u, 20u) ||
            !owner_.unwatched(owner_.receipts, top - 20u, 20u) ||
            !read_u32(top, needle) ||
            !read_u32(0x4f63b8u, globals) || globals > 0xffffffffu - 0x23u ||
            !owner_.bank.try_read_view(globals + 8u, 0x1cu).has_value()) {
            if (stats) ++stats->policy;
            return false;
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
        s.push(0x15b3b0u, s.gp[3]);
        s.push(0x15b3b1u, s.gp[5]);
        s.push(0x15b3b2u, s.gp[6]);
        s.gp[6] = globals;
        s.push(0x15b3b9u, s.gp[7]);
        s.gp[0] = s.flags.logic(0u, 4);
        s.gp[2] = 2u;
        s.gp[7] = 0x12u + globals;
        for (;;) {
            // slot 0: edx in [2, 11) -> eax
            s.flags.minus(s.gp[2], 2u, 4);
            if (s.flags.sf == s.flags.of) {
                s.flags.minus(s.gp[2], 0xbu, 4);
                if (s.flags.sf != s.flags.of) {
                    s.gp[3] = r(s.memory, 8u + globals, 2);
                    s.gp[1] = s.gp[0];
                    s.gp[5] = s.flags.shift(1u, s.reg(1, 1, 0), 4);
                    s.flags.logic(s.gp[5] & s.gp[3], 4);
                    s.set(1, !s.flags.zf, 1, 0);
                    s.flags.logic(s.reg(1, 1, 0), 1);
                    if (!s.flags.zf) {
                        s.gp[1] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, s.gp[7] - 2u, 2))));
                        s.flags.minus(s.gp[1], needle, 4);
                        if (s.flags.zf) break;
                    }
                }
            }
            // slot 1: ecx = edx - 1 in [0, 9)
            s.gp[1] = s.gp[2] - 1u;
            s.flags.logic(s.gp[1], 4);
            if (s.flags.sf == s.flags.of) {
                s.flags.minus(s.gp[1], 9u, 4);
                if (s.flags.sf != s.flags.of) {
                    s.gp[3] = r(s.memory, 8u + globals, 2);
                    s.gp[5] = s.flags.shift(1u, s.reg(1, 1, 0), 4);
                    s.flags.logic(s.gp[5] & s.gp[3], 4);
                    s.set(1, !s.flags.zf, 1, 0);
                    s.flags.logic(s.reg(1, 1, 0), 1);
                    if (!s.flags.zf) {
                        s.gp[1] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, s.gp[7], 2))));
                        s.flags.minus(s.gp[1], needle, 4);
                        if (s.flags.zf) {
                            s.gp[0] = s.flags.increment(s.gp[0], 4, false);
                            break;
                        }
                    }
                }
            }
            // slot 2: edx in [0, 9)
            s.flags.logic(s.gp[2], 4);
            if (s.flags.sf == s.flags.of) {
                s.flags.minus(s.gp[2], 9u, 4);
                if (s.flags.sf != s.flags.of) {
                    s.gp[3] = r(s.memory, 8u + globals, 2);
                    s.gp[1] = s.gp[2];
                    s.gp[5] = s.flags.shift(1u, s.reg(1, 1, 0), 4);
                    s.flags.logic(s.gp[5] & s.gp[3], 4);
                    s.set(1, !s.flags.zf, 1, 0);
                    s.flags.logic(s.reg(1, 1, 0), 1);
                    if (!s.flags.zf) {
                        s.gp[1] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, 2u + s.gp[7], 2))));
                        s.flags.minus(s.gp[1], needle, 4);
                        if (s.flags.zf) {
                            s.gp[0] = s.flags.plus(s.gp[0], 2u, 4);
                            break;
                        }
                    }
                }
            }
            s.gp[2] = s.flags.plus(s.gp[2], 3u, 4);
            s.gp[0] = s.flags.plus(s.gp[0], 3u, 4);
            s.gp[7] = s.flags.plus(s.gp[7], 6u, 4);
            s.flags.minus(s.gp[2], 0xbu, 4);
            if (s.flags.sf == s.flags.of) break;
        }
        s.flags.minus(s.gp[0], 9u, 4);
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        s.gp[3] = s.pop();
        if (s.flags.zf) s.gp[0] = s.flags.logic(s.gp[0] | 0xffffffffu, 4);
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0x15b466u;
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
} // namespace halo2::native_frame_mp_team_index_by_flag
