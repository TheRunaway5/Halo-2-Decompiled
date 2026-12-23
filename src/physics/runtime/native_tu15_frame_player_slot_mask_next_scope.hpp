#pragma once

#include "physics/runtime/native_tu15_frame_player_slot_mask_next.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_player_slot_mask_next {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame player slot mask next: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_PLAYER_SLOT_MASK_NEXT",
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
    bool writable(Word addr, Word size) const {
        return addr <= 0xffffffffu - (size - 1u) &&
               owner_.bank.try_write_extent(addr, size) &&
               owner_.unwatched(owner_.receipts, addr, size);
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word iter = req.gp[6];
        const Word tbl = req.gp[7];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high - 4u ||
            iter > 0xffffffffu - 7u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word idx_w{};
        if (!writable(top - 8u, 8u) || !read_u32(iter + 4u, idx_w)) {
            if (stats) ++stats->policy;
            return false;
        }
        std::int32_t idx = std::int32_t(idx_w);
        if (idx >= 0) {
            Word mask{};
            if (idx < 15 && (!writable(iter + 4u, 4u) || !read_u32(iter, mask))) {
                if (stats) ++stats->policy;
                return false;
            }
            while (idx >= 0 && idx < 15) {
                const std::uint64_t slot_addr = std::uint64_t(tbl) + 0x44ull + std::uint64_t(idx) * 4ull;
                Word entry{};
                if (slot_addr + 4ull > 0x100000000ull || !read_u32(Word(slot_addr), entry)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                ++idx;
                if (entry != 0u) {
                    std::uint8_t bit{};
                    if (entry > 0xffffffffu - 2u || !read_u8(entry + 2u, bit)) {
                        if (stats) ++stats->policy;
                        return false;
                    }
                    if (mask & (1u << (bit & 31u))) {
                        Word out_ptr{};
                        if (!read_u32(top, out_ptr) || !writable(out_ptr, 4u)) {
                            if (stats) ++stats->policy;
                            return false;
                        }
                        break;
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
        s.set(1, r(s.memory, 0x4u + s.gp[6], 4), 4, 0);
        s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.flags.logic(s.reg(1, 4, 0), 4);
        Word exit_pc = 0x6a8d6u;
        if (s.flags.sf == s.flags.of) {
            s.push(0x6a899u, s.reg(3, 4, 0));
            for (;;) {
                s.set(1, r(s.memory, 0x4u + s.gp[6], 4), 4, 0);
                s.flags.minus(s.reg(1, 4, 0), 0xfu, 4);
                if (s.flags.sf == s.flags.of) {
                    s.set(3, s.pop(), 4, 0);
                    break;
                }
                s.set(2, r(s.memory, 0x44u + s.gp[7] + s.gp[1] * 4u, 4), 4, 0);
                s.set(1, s.flags.increment(s.reg(1, 4, 0), 4, false), 4, 0);
                s.flags.logic(s.reg(2, 4, 0), 4);
                w(s.memory, s.observe, 0x6a8afu, 0x4u + s.gp[6], 4, s.reg(1, 4, 0));
                if (!s.flags.zf) {
                    s.set(1, r(s.memory, 0x2u + s.gp[2], 1), 1, 0);
                    s.set(3, 1u, 4, 0);
                    s.set(3, s.flags.shift(s.reg(3, 4, 0), s.reg(1, 1, 0), 4), 4, 0);
                    s.flags.logic(r(s.memory, s.gp[6], 4) & s.reg(3, 4, 0), 4);
                    if (!s.flags.zf) {
                        s.set(0, r(s.memory, 0x8u + s.gp[4], 4), 4, 0);
                        w(s.memory, s.observe, 0x6a8d1u, s.gp[0], 4, s.reg(2, 4, 0));
                        s.set(0, 1u, 1, 0);
                        s.set(3, s.pop(), 4, 0);
                        break;
                    }
                }
                s.set(1, r(s.memory, 0x4u + s.gp[6], 4), 4, 0);
                s.flags.logic(s.reg(1, 4, 0), 4);
                if (s.flags.sf != s.flags.of) {
                    s.set(3, s.pop(), 4, 0);
                    exit_pc = 0x6a8cau;
                    break;
                }
            }
        }
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = exit_pc;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        (void)s; (void)req; return false;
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
} // namespace halo2::native_frame_player_slot_mask_next
