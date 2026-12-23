#pragma once

#include "physics/runtime/native_tu15_frame_anim_graph_search.hpp"
#include "physics/runtime/native_tu15_record_search.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_anim_graph_search {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame anim graph search: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_ANIM_GRAPH_SEARCH",
                "HALO2_REFERENCE_RECORD_SEARCH",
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
    bool dry_search(Word table, Word key, Word stride, Word &out_found) const {
        Word count{}, records{};
        if (!try_u32(table, count) || !try_u32(table + 4u, records)) return false;
        const auto si32 = [](Word v) { return static_cast<std::int32_t>(v); };
        Word low = 0u, high = count - 1u;
        bool endpoint = false;
        out_found = 0u;
        for (unsigned steps = 0; !endpoint && si32(low) <= si32(high); ++steps) {
            if (steps >= 32u) return false;
            endpoint = (low == high);
            const Word sum = high + low;
            const Word mid = (sum >> 1u) | (sum & 0x80000000u);
            const Word cand = records + mid * stride;
            Word val{};
            if (!try_u32(cand, val)) return false;
            if (val == key) { out_found = cand; return true; }
            if (si32(val) > si32(key)) high = mid - 1u;
            else low = mid + 1u;
        }
        return true;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word graph = req.gp[3];
        const Word iter = req.gp[6];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x40u || (top & 3u) || top - 0x40u < owner_.low || top > owner_.high ||
            iter > 0xffffffffu - 0x13u || graph > 0xffffffffu - 0x3bu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Verify stack & iter non-aliasing and writability.
        if ((iter < top && top - 0x40u < iter + 0x14u) ||
            !owner_.bank.try_write_extent(top - 0x40u, 0x40u) ||
            !owner_.unwatched(owner_.receipts, top - 0x40u, 0x40u) ||
            !owner_.bank.try_write_extent(iter, 0x14u) ||
            !owner_.unwatched(owner_.receipts, iter, 0x14u)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Dry-run the entire search to verify every single read is mapped and bounded!
        std::uint16_t init_idx16{}, init_phase16{};
        Word key_c{}, key_10{};
        if (!try_u16(iter + 8u, init_idx16) || !try_u16(iter + 0xau, init_phase16) ||
            !try_u32(iter + 0xcu, key_c) || !try_u32(iter + 0x10u, key_10)) {
            if (stats) ++stats->policy;
            return false;
        }
        std::int32_t cur_idx = static_cast<std::int32_t>(static_cast<std::int16_t>(init_idx16)) + 1;
        std::int16_t phase = static_cast<std::int16_t>(init_phase16);
        for (unsigned outer = 0; outer < 8u; ++outer) {
            Word found_node = 0u;
            if (phase >= 4) break;
            for (unsigned inner = 0; inner < 8u; ++inner) {
                if (found_node != 0u) break;
                const std::int32_t p32 = phase;
                if (static_cast<Word>(p32) <= 3u) {
                    const Word k1 = (p32 == 0 || p32 == 1) ? key_c : 0x030000d9u;
                    const Word k2 = (p32 == 0 || p32 == 2) ? key_10 : 0x030000d9u;
                    Word mid_node = 0u;
                    if (!dry_search(graph + 0x34u, k1, 0x14u, mid_node)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    if (mid_node != 0u) {
                        if (!dry_search(mid_node + 4u, k2, 0x14u, found_node)) {
                            if (stats) ++stats->policy;
                            return false;
                        }
                    }
                }
                if (found_node == 0u) {
                    phase = static_cast<std::int16_t>(phase + 1);
                    cur_idx = 0;
                }
                if (phase >= 4) break;
                if (inner == 7u) { if (stats) ++stats->policy; return false; }
            }
            if (found_node == 0u) break;
            Word entry_count{}, entry_ptr{};
            if (!try_u32(found_node + 0xcu, entry_count)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (cur_idx >= static_cast<std::int32_t>(entry_count)) {
                phase = static_cast<std::int16_t>(phase + 1);
                if (outer == 7u) { if (stats) ++stats->policy; return false; }
                continue;
            }
            if (!try_u32(found_node + 0x10u, entry_ptr) ||
                !owner_.bank.try_read_view(entry_ptr + static_cast<Word>(cur_idx) * 8u, 8u).has_value()) {
                if (stats) ++stats->policy;
                return false;
            }
            break;
        }
        // Now execute bit-exact on live WorldState!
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
        s.push(0x1e5250u, s.gp[1]);
        s.gp[0] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, iter + 8u, 2))));
        s.gp[0] = s.flags.increment(s.gp[0], 4, false);
        s.push(0x1e5256u, s.gp[5]);
        w(s.memory, s.observe, 0x1e5257u, s.gp[4] + 4u, 4, s.gp[0]);
        s.push(0x1e525bu, s.gp[7]);
        const auto run_search = [&](Word call_pc, Word ret_pc) {
            s.push(call_pc, ret_pc);
            if (!native_record_search_detail::bridge(s)) std::terminate();
        };
        Word exit_pc = 0x1e534cu;
        for (;;) {
            s.gp[7] = s.flags.logic(0u, 4);
            s.flags.minus(r(s.memory, iter + 0xau, 2), 4u, 2);
            if (s.flags.sf == s.flags.of) goto ret_false;
            for (;;) {
                s.flags.logic(s.gp[7], 4);
                if (!s.flags.zf) break;
                s.set(5, r(s.memory, iter + 0xau, 2), 2, 0);
                s.gp[0] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(s.reg(5, 2, 0))));
                s.flags.minus(s.gp[0], 3u, 4);
                if (s.flags.cf || s.flags.zf) {
                    const Word pcase = s.gp[0];
                    if (pcase == 0u) {
                        s.gp[0] = r(s.memory, iter + 0xcu, 4);
                        s.push(0x1e528eu, 0x14u);
                        s.push(0x1e5290u, s.gp[0]);
                        s.gp[1] = graph + 0x34u;
                        s.push(0x1e5294u, s.gp[1]);
                        s.gp[7] = s.flags.logic(0u, 4);
                        run_search(0x1e5297u, 0x1e529cu);
                        s.flags.logic(s.gp[0], 4);
                        if (!s.flags.zf) {
                            s.gp[2] = r(s.memory, iter + 0x10u, 4);
                            s.push(0x1e52a3u, 0x14u);
                            s.push(0x1e52a5u, s.gp[2]);
                            s.gp[0] = s.flags.plus(s.gp[0], 4u, 4);
                            s.push(0x1e52f2u, s.gp[0]);
                            run_search(0x1e52f3u, 0x1e52f8u);
                            s.gp[7] = s.gp[0];
                        }
                    } else if (pcase == 1u) {
                        s.gp[0] = r(s.memory, iter + 0xcu, 4);
                        s.push(0x1e52abu, 0x14u);
                        s.push(0x1e52adu, s.gp[0]);
                        s.gp[1] = graph + 0x34u;
                        s.push(0x1e52b1u, s.gp[1]);
                        s.gp[7] = s.flags.logic(0u, 4);
                        run_search(0x1e52dfu, 0x1e52e4u);
                        s.flags.logic(s.gp[0], 4);
                        if (!s.flags.zf) {
                            s.push(0x1e52e8u, 0x14u);
                            s.push(0x1e52eau, 0x030000d9u);
                            s.gp[0] = s.flags.plus(s.gp[0], 4u, 4);
                            s.push(0x1e52f2u, s.gp[0]);
                            run_search(0x1e52f3u, 0x1e52f8u);
                            s.gp[7] = s.gp[0];
                        }
                    } else if (pcase == 2u) {
                        s.push(0x1e52b4u, 0x14u);
                        s.push(0x1e52b6u, 0x030000d9u);
                        s.gp[2] = graph + 0x34u;
                        s.push(0x1e52beu, s.gp[2]);
                        s.gp[7] = s.flags.logic(0u, 4);
                        run_search(0x1e52c1u, 0x1e52c6u);
                        s.flags.logic(s.gp[0], 4);
                        if (!s.flags.zf) {
                            s.gp[1] = r(s.memory, iter + 0x10u, 4);
                            s.push(0x1e52cdu, 0x14u);
                            s.push(0x1e52cfu, s.gp[1]);
                            s.gp[0] = s.flags.plus(s.gp[0], 4u, 4);
                            s.push(0x1e52f2u, s.gp[0]);
                            run_search(0x1e52f3u, 0x1e52f8u);
                            s.gp[7] = s.gp[0];
                        }
                    } else {
                        s.push(0x1e52d2u, 0x14u);
                        s.push(0x1e52d4u, 0x030000d9u);
                        s.gp[2] = graph + 0x34u;
                        s.push(0x1e52dcu, s.gp[2]);
                        s.gp[7] = s.flags.logic(0u, 4);
                        run_search(0x1e52dfu, 0x1e52e4u);
                        s.flags.logic(s.gp[0], 4);
                        if (!s.flags.zf) {
                            s.push(0x1e52e8u, 0x14u);
                            s.push(0x1e52eau, 0x030000d9u);
                            s.gp[0] = s.flags.plus(s.gp[0], 4u, 4);
                            s.push(0x1e52f2u, s.gp[0]);
                            run_search(0x1e52f3u, 0x1e52f8u);
                            s.gp[7] = s.gp[0];
                        }
                    }
                    s.flags.logic(s.gp[7], 4);
                    if (s.flags.zf) {
                        s.gp[5] = s.flags.increment(s.gp[5], 4, false);
                        w(s.memory, s.observe, 0x1e52ffu, iter + 0xau, 2, s.reg(5, 2, 0));
                        w(s.memory, s.observe, 0x1e5303u, s.gp[4] + 8u, 4, 0u);
                    }
                } else {
                    s.gp[5] = s.flags.increment(s.gp[5], 4, false);
                    w(s.memory, s.observe, 0x1e52ffu, iter + 0xau, 2, s.reg(5, 2, 0));
                    w(s.memory, s.observe, 0x1e5303u, s.gp[4] + 8u, 4, 0u);
                }
                s.flags.minus(r(s.memory, iter + 0xau, 2), 4u, 2);
                if (s.flags.sf == s.flags.of) break;
            }
            s.flags.logic(s.gp[7], 4);
            if (s.flags.zf) goto ret_false;
            s.gp[1] = r(s.memory, s.gp[4] + 8u, 4);
            s.flags.minus(s.gp[1], r(s.memory, s.gp[7] + 0xcu, 4), 4);
            if (s.flags.sf == s.flags.of) {
                w(s.memory, s.observe, 0x1e5323u, iter + 0xau, 2,
                  s.flags.increment(r(s.memory, iter + 0xau, 2), 2, false));
                continue;
            }
            s.gp[0] = r(s.memory, s.gp[7] + 0x10u, 4);
            s.gp[2] = r(s.memory, s.gp[0] + s.gp[1] * 8u, 4);
            s.gp[0] = s.gp[0] + s.gp[1] * 8u;
            w(s.memory, s.observe, 0x1e5335u, iter, 4, s.gp[2]);
            s.gp[0] = r(s.memory, s.gp[0] + 4u, 4);
            s.gp[7] = s.pop();
            w(s.memory, s.observe, 0x1e533bu, iter + 4u, 4, s.gp[0]);
            w(s.memory, s.observe, 0x1e533eu, iter + 8u, 2, s.reg(1, 2, 0));
            s.set(0, 1u, 1, 0);
            s.gp[5] = s.pop();
            s.gp[1] = s.pop();
            exit_pc = 0x1e5346u;
            goto done;
        }
    ret_false:
        s.gp[7] = s.pop();
        s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.gp[5] = s.pop();
        s.gp[1] = s.pop();
        exit_pc = 0x1e534cu;
    done:
        s.pop();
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
} // namespace halo2::native_frame_anim_graph_search
