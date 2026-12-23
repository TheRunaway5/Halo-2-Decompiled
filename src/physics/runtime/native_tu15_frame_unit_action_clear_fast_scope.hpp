#pragma once

#include "physics/runtime/native_tu15_frame_unit_action_clear_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_unit_action_clear_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, busy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unit action clear fast: calls=%llu direct=%llu policy=%llu busy=%llu\n",
            calls, direct, policy, busy);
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
                "HALO2_REFERENCE_FRAME_UNIT_ACTION_CLEAR_FAST",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word unit_h = req.gp[1];
        const Word action_id = req.gp[7];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word pool{}, rows{}, obj{}, desc{}, cb{};
        std::uint16_t blk_off_w{};
        const Word slot = unit_h & 0xffffu;
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !read_u32(0x4ecbd0u, pool) || pool > 0xffffffffu - 0x47u ||
            !read_u32(pool + 0x44u, rows) ||
            !read_u32(rows + slot * 12u + 8u, obj) || obj > 0xffffffffu - 0x347u ||
            !read_u16(obj + 0x346u, blk_off_w) ||
            !read_u32(0x473d28u + action_id * 4u, desc) || desc > 0xffffffffu - 0xfu ||
            !read_u32(desc + 0xcu, cb)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (cb != 0u) {
            if (stats) ++stats->busy;
            return false;
        }
        const Word blk = obj + static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(blk_off_w)));
        const Word word_idx = static_cast<Word>(static_cast<std::int32_t>(action_id) >> 5);
        const Word word_addr = blk + 4u + word_idx * 4u;
        if (word_addr > 0xffffffffu - 3u ||
            !owner_.bank.try_write_extent(word_addr, 4u) ||
            !owner_.unwatched(owner_.receipts, word_addr, 4u)) {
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
        s.gp[2] = rows;
        s.gp[0] = s.flags.logic(s.gp[1] & 0xffffu, 4);
        s.gp[0] = s.gp[0] + s.gp[0] * 2u;
        s.gp[0] = obj;
        s.push(0xe8f27u, s.gp[6]);
        s.gp[6] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(blk_off_w)));
        s.gp[6] = s.flags.plus(s.gp[6], s.gp[0], 4);
        s.gp[0] = desc;
        s.gp[0] = 0u;
        s.flags.logic(0u, 4);
        s.gp[1] = s.flags.logic(action_id & 0x1fu, 4);
        s.gp[2] = s.flags.shift(1u, s.reg(1, 1, 0), 4);
        s.gp[0] = s.flags.right(action_id, 5u, 4, true);
        s.gp[1] = r(s.memory, 4u + s.gp[6] + s.gp[0] * 4u, 4);
        s.gp[0] = 4u + s.gp[6] + s.gp[0] * 4u;
        s.gp[2] = ~s.gp[2];
        s.gp[1] = s.flags.logic(s.gp[1] & s.gp[2], 4);
        w(s.memory, s.observe, 0xe8f60u, s.gp[0], 4, s.gp[1]);
        s.gp[6] = s.pop();
        s.pop();
        owner_.cursor = 0xe8f63u;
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
} // namespace halo2::native_frame_unit_action_clear_fast
