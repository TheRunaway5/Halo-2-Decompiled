#pragma once

#include "physics/runtime/native_tu15_frame_indexed_datum_gate.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_indexed_datum_gate {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame indexed datum gate: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_INDEXED_DATUM_GATE", "HALO2_REFERENCE_INDEXED_DATUM_GATE",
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
    bool try_u8(Word addr, Word &out) const {
        const auto v = owner_.bank.try_read_view(addr, 1u);
        if (!v) return false;
        out = std::to_integer<Word>((*v)[0]);
        return true;
    }
    bool try_u16(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 1u) return false;
        const auto v = owner_.bank.try_read_view(addr, 2u);
        if (!v) return false;
        std::uint16_t val{};
        std::memcpy(&val, v->data(), 2u);
        out = val;
        return true;
    }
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Pre-validate every read along the taken path before mutating state.
        Word flag_byte{}, idx_val{}, bsp_idx{}, bsp_ptr{}, count_val{}, arr_ptr{}, entry_u16{};
        if (!owner_.bank.try_write_extent(top - 12u, 12u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (req.gp[2] != 0xffffffffu) {
            if (!try_u8(0x4c6709u, flag_byte)) {
                if (stats) ++stats->policy;
                return false;
            }
            if ((flag_byte & 0xffu) != 0u) {
                if (!try_u32(0x4c670cu, idx_val)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (idx_val != 0xffffffffu) {
                    if (!try_u16(0x474c24u, bsp_idx)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    if (bsp_idx != 0xffffu) {
                        if (!try_u32(0x4ecc18u, bsp_ptr) ||
                            !try_u32(bsp_ptr + 0xacu, count_val)) {
                            if (stats) ++stats->policy;
                            return false;
                        }
                        if (std::bit_cast<std::int32_t>(count_val) > 0) {
                            if (!try_u32(bsp_ptr + 0xb0u, arr_ptr) ||
                                !try_u16(arr_ptr + idx_val * 2u, entry_u16)) {
                                if (stats) ++stats->policy;
                                return false;
                            }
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
        s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.flags.minus(s.gp[2], 0xffffffffu, 4);
        if (!s.flags.zf) {
            s.set(1, flag_byte, 1, 0);
            s.flags.logic(s.reg(1, 1, 0), 1);
            if (!s.flags.zf) {
                s.push(0x3eb21u, s.gp[6]);
                s.gp[6] = idx_val;
                s.flags.minus(s.gp[6], 0xffffffffu, 4);
                if (!s.flags.zf) {
                    s.flags.minus(bsp_idx, 0xffffffffu, 2);
                    if (!s.flags.zf) {
                        s.gp[1] = bsp_ptr;
                        s.push(0x3eb3du, s.gp[7]);
                        s.gp[7] = count_val;
                        s.flags.logic(s.gp[7], 4);
                        s.gp[7] = s.pop();
                        if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
                            s.gp[1] = arr_ptr;
                            s.gp[1] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(entry_u16)));
                            s.flags.minus(s.gp[1], s.gp[2], 4);
                            if (s.flags.zf) {
                                s.set(0, 1u, 1, 0);
                            }
                        }
                    }
                }
                s.gp[6] = s.pop();
            }
        }
        s.pop();
        owner_.cursor = 0x3eb5au;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        return false;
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
} // namespace halo2::native_frame_indexed_datum_gate
