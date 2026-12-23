#pragma once

#include "physics/runtime/native_tu15_frame_datum_iterator_next.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_datum_iterator_next {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame datum iterator next: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_DATUM_ITERATOR_NEXT",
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
        const Word iter = req.gp[6];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 32u || (top & 3u) || top - 32u < owner_.low || top > owner_.high ||
            iter > 0xffffffffu - 0xfu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word tbl{}, cur_idx{}, max_cap{}, stride{}, cap{}, arr{}, bits{};
        if (!owner_.bank.try_write_extent(top - 32u, 32u) ||
            !owner_.unwatched(owner_.receipts, top - 32u, 32u) ||
            !owner_.bank.try_write_extent(iter, 0x10u) ||
            !owner_.unwatched(owner_.receipts, iter, 0x10u) ||
            !read_u32(iter + 4u, tbl) || !read_u32(iter + 0xcu, cur_idx) ||
            tbl > 0xffffffffu - 0x4bu ||
            !read_u32(tbl + 0x20u, max_cap) || !read_u32(tbl + 0x24u, stride) ||
            !read_u32(tbl + 0x38u, cap) || !read_u32(tbl + 0x44u, arr) ||
            !read_u32(tbl + 0x48u, bits)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Dry-run validate all bitmap & datum reads before mutating anything.
        {
            std::int32_t probe = static_cast<std::int32_t>(cur_idx + 1u);
            const std::int32_t cap_s = static_cast<std::int32_t>(cap);
            if (cap_s > 0x10000) { if (stats) ++stats->policy; return false; }
            auto dry_next = [&](std::int32_t start, std::int32_t &found) -> bool {
                found = -1;
                if (start < 0 || start >= cap_s) return true;
                for (std::int32_t i = start; i < cap_s; ++i) {
                    Word bw{};
                    const Word woff = static_cast<Word>(i >> 5) * 4u;
                    if (bits > 0xffffffffu - woff - 3u || !read_u32(bits + woff, bw)) return false;
                    if (bw & (1u << (i & 31))) { found = i; return true; }
                }
                return true;
            };
            for (int step = 0; step < 65537; ++step) {
                std::int32_t hit = -1;
                if (!dry_next(probe, hit)) { if (stats) ++stats->policy; return false; }
                if (hit < 0) break;
                const Word elem = arr + static_cast<Word>(hit) * stride;
                if (elem > 0xffffffffu - 2u || !owner_.bank.try_read_view(elem, 3u).has_value()) {
                    if (stats) ++stats->policy;
                    return false;
                }
                std::uint8_t flags_b{};
                if (!read_u8(elem + 2u, flags_b)) { if (stats) ++stats->policy; return false; }
                if ((flags_b & 2u) == 0u) break;
                probe = hit + 1;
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
        s.gp[2] = cur_idx;
        s.push(0x1a8e53u, s.gp[5]);
        s.push(0x1a8e54u, s.gp[7]);
        s.gp[7] = tbl;
        s.gp[2] = s.flags.increment(s.gp[2], 4, false);
        s.gp[1] = s.gp[7];
        // Inline 0x16ea60 (first scan)
        s.push(0x1a8e5bu, 0x1a8e60u);
        {
            s.gp[0] = s.flags.logic(s.gp[0] | 0xffffffffu, 4);
            s.flags.logic(s.gp[2], 4);
            if (s.flags.sf == s.flags.of) {
                s.push(0x16ea67u, s.gp[7]);
                s.gp[7] = r(s.memory, s.gp[1] + 0x38u, 4);
                s.flags.minus(s.gp[2], s.gp[7], 4);
                if (s.flags.sf != s.flags.of) {
                    s.push(0x16ea6fu, s.gp[6]);
                    s.gp[6] = r(s.memory, s.gp[1] + 0x48u, 4);
                    s.push(0x16ea73u, s.gp[3]);
                    for (;;) {
                        s.gp[1] = s.flags.logic(s.gp[2] & 0x1fu, 4);
                        s.gp[3] = s.flags.shift(1u, static_cast<Word>(s.gp[1] & 0xffu), 4);
                        s.gp[1] = s.flags.right(s.gp[2], 5u, 4, true);
                        s.flags.logic(r(s.memory, s.gp[6] + s.gp[1] * 4u, 4) & s.gp[3], 4);
                        if (!s.flags.zf) {
                            s.gp[3] = s.pop();
                            s.gp[0] = s.gp[2];
                            s.gp[6] = s.pop();
                            break;
                        }
                        s.gp[2] = s.flags.increment(s.gp[2], 4, false);
                        s.flags.minus(s.gp[2], s.gp[7], 4);
                        if (s.flags.sf == s.flags.of) {
                            s.gp[3] = s.pop();
                            s.gp[6] = s.pop();
                            break;
                        }
                    }
                }
                s.gp[7] = s.pop();
            }
            s.pop();
        }
        s.flags.minus(s.gp[0], 0xffffffffu, 4);
        if (!s.flags.zf) {
            s.gp[1] = r(s.memory, s.gp[7] + 0x24u, 4);
            s.gp[5] = r(s.memory, s.gp[7] + 0x44u, 4);
            s.gp[1] = s.flags.product(s.gp[1], s.gp[0]);
            s.gp[1] = s.flags.plus(s.gp[1], s.gp[5], 4);
            w(s.memory, s.observe, 0x1a8e70u, iter + 0xcu, 4, s.gp[0]);
            s.gp[2] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, s.gp[1], 2))));
            s.gp[2] = s.flags.shift(s.gp[2], 0x10u, 4);
            s.gp[2] = s.flags.logic(s.gp[2] | s.gp[0], 4);
            w(s.memory, s.observe, 0x1a8e7bu, iter + 8u, 4, s.gp[2]);
        } else {
            s.gp[0] = r(s.memory, s.gp[7] + 0x20u, 4);
            w(s.memory, s.observe, 0x1a8e83u, iter + 0xcu, 4, s.gp[0]);
            w(s.memory, s.observe, 0x1a8e86u, iter + 8u, 4, 0xffffffffu);
            s.gp[1] = s.flags.logic(0u, 4);
        }
        s.flags.logic(s.gp[1], 4);
        w(s.memory, s.observe, 0x1a8e91u, iter, 4, s.gp[1]);
        if (!s.flags.zf) {
            s.push(0x1a8e95u, s.gp[3]);
            for (;;) {
                s.gp[1] = r(s.memory, iter, 4);
                s.flags.logic(r(s.memory, s.gp[1] + 2u, 1) & 2u, 1);
                if (s.flags.zf) break;
                s.gp[0] = r(s.memory, iter + 0xcu, 4);
                s.gp[0] = s.flags.increment(s.gp[0], 4, false);
                s.gp[2] = r(s.memory, iter + 4u, 4);
                bool found_bit = false;
                if (!s.flags.sf) {
                    s.gp[5] = r(s.memory, s.gp[2] + 0x38u, 4);
                    s.flags.minus(s.gp[0], s.gp[5], 4);
                    if (s.flags.sf != s.flags.of) {
                        s.gp[7] = r(s.memory, s.gp[2] + 0x48u, 4);
                        for (;;) {
                            s.gp[1] = s.flags.logic(s.gp[0] & 0x1fu, 4);
                            s.gp[3] = s.flags.shift(1u, static_cast<Word>(s.gp[1] & 0xffu), 4);
                            s.gp[1] = s.flags.right(s.gp[0], 5u, 4, true);
                            s.flags.logic(r(s.memory, s.gp[7] + s.gp[1] * 4u, 4) & s.gp[3], 4);
                            if (!s.flags.zf) { found_bit = true; break; }
                            s.gp[0] = s.flags.increment(s.gp[0], 4, false);
                            s.flags.minus(s.gp[0], s.gp[5], 4);
                            if (s.flags.sf == s.flags.of) break;
                        }
                    }
                }
                if (found_bit) {
                    s.flags.minus(s.gp[0], 0xffffffffu, 4);
                    if (!s.flags.zf) {
                        s.gp[1] = r(s.memory, s.gp[2] + 0x24u, 4);
                        s.gp[5] = r(s.memory, s.gp[2] + 0x44u, 4);
                        s.gp[1] = s.flags.product(s.gp[1], s.gp[0]);
                        s.gp[1] = s.flags.plus(s.gp[1], s.gp[5], 4);
                        w(s.memory, s.observe, 0x1a8f00u, iter + 0xcu, 4, s.gp[0]);
                        s.gp[2] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, s.gp[1], 2))));
                        s.gp[2] = s.flags.shift(s.gp[2], 0x10u, 4);
                        s.gp[2] = s.flags.logic(s.gp[2] | s.gp[0], 4);
                        w(s.memory, s.observe, 0x1a8f0bu, iter + 8u, 4, s.gp[2]);
                        s.gp[0] = s.gp[1];
                        s.flags.logic(s.gp[0], 4);
                        w(s.memory, s.observe, 0x1a8edfu, iter, 4, s.gp[1]);
                        if (!s.flags.zf) continue;
                        break;
                    }
                }
                s.gp[0] = r(s.memory, s.gp[2] + 0x20u, 4);
                w(s.memory, s.observe, 0x1a8ecfu, iter + 0xcu, 4, s.gp[0]);
                w(s.memory, s.observe, 0x1a8ed2u, iter + 8u, 4, 0xffffffffu);
                s.gp[1] = s.flags.logic(0u, 4);
                s.gp[0] = s.gp[1];
                s.flags.logic(s.gp[0], 4);
                w(s.memory, s.observe, 0x1a8edfu, iter, 4, s.gp[1]);
                break;
            }
            s.gp[3] = s.pop();
        }
        s.gp[1] = r(s.memory, iter, 4);
        s.gp[0] = s.flags.logic(0u, 4);
        s.flags.logic(s.gp[1], 4);
        s.gp[7] = s.pop();
        s.set(0, !s.flags.zf, 1, 0);
        s.gp[5] = s.pop();
        s.pop();
        owner_.cursor = 0x1a8eefu;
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
} // namespace halo2::native_frame_datum_iterator_next
