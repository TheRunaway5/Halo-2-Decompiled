#pragma once

#include "physics/runtime/native_tu15_frame_anim_graph_lookup.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_record_search.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_anim_graph_lookup {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame anim graph lookup: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_ANIM_GRAPH_LOOKUP",
                "HALO2_REFERENCE_RECORD_SEARCH", "HALO2_VERIFY_RECORD_SEARCH",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference() ||
               native_record_search_detail::reference_mode();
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
    bool dry_search(Word header_ptr, Word key, Word &out_row) const {
        if (header_ptr > 0xffffffffu - 7u) return false;
        Word count{}, base{};
        if (!read_u32(header_ptr, count) || !read_u32(header_ptr + 4u, base)) return false;
        if (count == 0u) { out_row = 0u; return true; }
        if (count > 0x100000u || base > 0xffffffffu - count * 0x14u) return false;
        if (!owner_.bank.try_read_view(base, count * 0x14u).has_value()) return false;
        Word lo = 0u, hi = count;
        while (lo < hi) {
            const Word mid = (lo + hi) >> 1;
            Word k{};
            if (!read_u32(base + mid * 0x14u, k)) return false;
            if (k == key) { out_row = base + mid * 0x14u; return true; }
            if (k < key) lo = mid + 1u; else hi = mid;
        }
        out_row = 0u;
        return true;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word obj = req.gp[0];
        const Word iter = req.gp[1];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 48u || (top & 3u) || top - 48u < owner_.low || top > owner_.high ||
            obj > 0xffffffffu - 0x77u || iter > 0xffffffffu - 0x13u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word tag_tbl{}, tag_h{}, graph{}, kc{}, k10{};
        std::uint16_t init_idx{}, init_phase{};
        if (!owner_.bank.try_write_extent(top - 48u, 48u) ||
            !owner_.unwatched(owner_.receipts, top - 48u, 48u) ||
            !owner_.bank.try_write_extent(iter, 0x14u) ||
            !owner_.unwatched(owner_.receipts, iter, 0x14u) ||
            !read_u32(0x4f0414u, tag_tbl) || !read_u32(obj + 0x68u, tag_h) ||
            !read_u32(obj + 0x70u, kc) || !read_u32(obj + 0x74u, k10) ||
            !read_u16(iter + 8u, init_idx) || !read_u16(iter + 0xau, init_phase)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word tag_off = (tag_h & 0xffffu) << 4u;
        if (tag_tbl > 0xffffffffu - tag_off - 11u || !read_u32(tag_tbl + tag_off + 8u, graph) ||
            graph > 0xffffffffu - 0x3bu) {
            if (stats) ++stats->policy;
            return false;
        }
        // Dry-run validate the exact 0x1e5250 search before any mutation.
        std::int32_t cur_idx = static_cast<std::int32_t>(static_cast<std::int16_t>(init_idx)) + 1;
        std::int16_t phase = static_cast<std::int16_t>(init_phase);
        for (int iter_guard = 0; iter_guard < 8 && phase < 4; ++iter_guard) {
            Word found = 0u;
            while (phase < 4 && found == 0u) {
                Word r1 = 0u;
                if (phase == 0) {
                    if (!dry_search(graph + 0x34u, kc, r1)) { if (stats) ++stats->policy; return false; }
                    if (r1 && !dry_search(r1 + 4u, k10, found)) { if (stats) ++stats->policy; return false; }
                } else if (phase == 1) {
                    if (!dry_search(graph + 0x34u, kc, r1)) { if (stats) ++stats->policy; return false; }
                    if (r1 && !dry_search(r1 + 4u, 0x30000d9u, found)) { if (stats) ++stats->policy; return false; }
                } else if (phase == 2) {
                    if (!dry_search(graph + 0x34u, 0x30000d9u, r1)) { if (stats) ++stats->policy; return false; }
                    if (r1 && !dry_search(r1 + 4u, k10, found)) { if (stats) ++stats->policy; return false; }
                } else if (phase == 3) {
                    if (!dry_search(graph + 0x34u, 0x30000d9u, r1)) { if (stats) ++stats->policy; return false; }
                    if (r1 && !dry_search(r1 + 4u, 0x30000d9u, found)) { if (stats) ++stats->policy; return false; }
                }
                if (found == 0u) { ++phase; cur_idx = 0; }
            }
            if (found == 0u) break;
            Word cnt{}, arr{};
            if (found > 0xffffffffu - 0x13u || !read_u32(found + 0xcu, cnt) || !read_u32(found + 0x10u, arr)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (cur_idx < static_cast<std::int32_t>(cnt)) {
                const Word elem = arr + static_cast<Word>(cur_idx) * 8u;
                if (cur_idx < 0 || elem > 0xffffffffu - 7u || !owner_.bank.try_read_view(elem, 8u).has_value()) {
                    if (stats) ++stats->policy;
                    return false;
                }
                break;
            }
            ++phase;
            if (phase >= 4) break;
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
        s.gp[2] = tag_tbl;
        s.push(0x1d3f96u, s.gp[3]);
        s.push(0x1d3f97u, s.gp[6]);
        s.gp[6] = iter;
        s.gp[1] = s.flags.logic(tag_h & 0xffffu, 4);
        s.gp[1] = s.flags.shift(s.gp[1], 4u, 4);
        s.gp[3] = graph;
        s.gp[1] = kc;
        w(s.memory, s.observe, 0x1d3fadu, iter + 0xcu, 4, s.gp[1]);
        s.gp[2] = k10;
        w(s.memory, s.observe, 0x1d3fb3u, iter + 0x10u, 4, s.gp[2]);
        // Execute 0x1e5250
        s.push(0x1d3fb6u, 0x1d3fbbu);
        s.push(0x1e5250u, s.gp[1]);
        s.gp[0] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, iter + 8u, 2))));
        s.gp[0] = s.flags.increment(s.gp[0], 4, false);
        s.push(0x1e5256u, s.gp[5]);
        w(s.memory, s.observe, 0x1e5257u, s.gp[4] + 4u, 4, s.gp[0]);
        s.push(0x1e525bu, s.gp[7]);
        auto search = [&](Word pc, Word ret) {
            s.push(pc, ret);
            if (!halo2::native_record_search_detail::bridge(s)) std::terminate();
        };
    L1e5260:
        s.gp[7] = s.flags.logic(0u, 4);
        s.flags.minus(r(s.memory, iter + 0xau, 2), 4u, 2);
        if (s.flags.sf == s.flags.of) goto L1e5347;
    L1e5270:
        s.flags.logic(s.gp[7], 4);
        if (!s.flags.zf) goto L1e531a;
        s.set(5, r(s.memory, iter + 0xau, 2), 2, 0);
        s.gp[0] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(s.reg(5, 2, 0))));
        s.flags.minus(s.gp[0], 3u, 4);
        if (!s.flags.cf && !s.flags.zf) goto L1e52fe;
        if (s.gp[0] == 0u) {
            s.gp[0] = r(s.memory, iter + 0xcu, 4);
            s.push(0x1e528eu, 0x14u); s.push(0x1e5290u, s.gp[0]); s.gp[1] = graph + 0x34u; s.push(0x1e5294u, s.gp[1]);
            s.gp[7] = s.flags.logic(0u, 4); search(0x1e5297u, 0x1e529cu);
            s.flags.logic(s.gp[0], 4); if (s.flags.zf) goto L1e52fa;
            s.gp[2] = r(s.memory, iter + 0x10u, 4); s.push(0x1e52a3u, 0x14u); s.push(0x1e52a5u, s.gp[2]);
            goto L1e52ef;
        } else if (s.gp[0] == 1u) {
            s.gp[0] = r(s.memory, iter + 0xcu, 4);
            s.push(0x1e52abu, 0x14u); s.push(0x1e52adu, s.gp[0]); s.gp[1] = graph + 0x34u; s.push(0x1e52b1u, s.gp[1]);
            goto L1e52dd;
        } else if (s.gp[0] == 2u) {
            s.push(0x1e52b4u, 0x14u); s.push(0x1e52b6u, 0x30000d9u); s.gp[2] = graph + 0x34u; s.push(0x1e52beu, s.gp[2]);
            s.gp[7] = s.flags.logic(0u, 4); search(0x1e52c1u, 0x1e52c6u);
            s.flags.logic(s.gp[0], 4); if (s.flags.zf) goto L1e52fa;
            s.gp[1] = r(s.memory, iter + 0x10u, 4); s.push(0x1e52cdu, 0x14u); s.push(0x1e52cfu, s.gp[1]);
            goto L1e52ef;
        } else {
            s.push(0x1e52d2u, 0x14u); s.push(0x1e52d4u, 0x30000d9u); s.gp[2] = graph + 0x34u; s.push(0x1e52dcu, s.gp[2]);
        }
    L1e52dd:
        s.gp[7] = s.flags.logic(0u, 4); search(0x1e52dfu, 0x1e52e4u);
        s.flags.logic(s.gp[0], 4); if (s.flags.zf) goto L1e52fa;
        s.push(0x1e52e8u, 0x14u); s.push(0x1e52eau, 0x30000d9u);
    L1e52ef:
        s.gp[0] = s.flags.plus(s.gp[0], 4u, 4); s.push(0x1e52f2u, s.gp[0]);
        search(0x1e52f3u, 0x1e52f8u); s.gp[7] = s.gp[0];
    L1e52fa:
        s.flags.logic(s.gp[7], 4); if (!s.flags.zf) goto L1e530b;
    L1e52fe:
        s.gp[5] = s.flags.increment(s.gp[5], 4, false);
        w(s.memory, s.observe, 0x1e52ffu, iter + 0xau, 2, s.reg(5, 2, 0));
        w(s.memory, s.observe, 0x1e5303u, s.gp[4] + 8u, 4, 0u);
    L1e530b:
        s.flags.minus(r(s.memory, iter + 0xau, 2), 4u, 2);
        if (s.flags.sf != s.flags.of) goto L1e5270;
        s.flags.logic(s.gp[7], 4); if (s.flags.zf) goto L1e5347;
    L1e531a:
        s.gp[1] = r(s.memory, s.gp[4] + 8u, 4);
        s.flags.minus(s.gp[1], r(s.memory, s.gp[7] + 0xcu, 4), 4);
        if (s.flags.sf != s.flags.of) goto L1e532c;
        w(s.memory, s.observe, 0x1e5323u, iter + 0xau, 2, s.flags.increment(r(s.memory, iter + 0xau, 2), 2, false));
        goto L1e5260;
    L1e532c:
        s.gp[0] = r(s.memory, s.gp[7] + 0x10u, 4);
        s.gp[2] = r(s.memory, s.gp[0] + s.gp[1] * 8u, 4);
        s.gp[0] = s.gp[0] + s.gp[1] * 8u;
        w(s.memory, s.observe, 0x1e5335u, iter, 4, s.gp[2]);
        s.gp[0] = r(s.memory, s.gp[0] + 4u, 4);
        s.gp[7] = s.pop();
        w(s.memory, s.observe, 0x1e533bu, iter + 4u, 4, s.gp[0]);
        w(s.memory, s.observe, 0x1e533eu, iter + 8u, 2, s.reg(1, 2, 0));
        s.set(0, 1u, 1, 0);
        s.gp[5] = s.pop(); s.gp[1] = s.pop();
        s.pop();
        goto L1d3fbb;
    L1e5347:
        s.gp[7] = s.pop(); s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.gp[5] = s.pop(); s.gp[1] = s.pop();
        s.pop();
    L1d3fbb:
        s.gp[6] = s.pop();
        s.gp[3] = s.pop();
        s.pop();
        owner_.cursor = 0x1d3fbdu;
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
} // namespace halo2::native_frame_anim_graph_lookup
