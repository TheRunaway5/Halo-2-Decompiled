#pragma once

#include "physics/runtime/native_tu15_frame_crc32_update_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_crc32_update_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, busy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame crc32 update fast: calls=%llu direct=%llu policy=%llu busy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_CRC32_UPDATE_FAST",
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
        const Word buf = req.gp[0];
        const std::int32_t len = static_cast<std::int32_t>(req.gp[7]);
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        std::uint8_t init_flag{};
        Word crc_ptr{};
        if (!owner_.bank.try_write_extent(top - 12u, 12u) ||
            !owner_.unwatched(owner_.receipts, top - 12u, 12u) ||
            !read_u32(top, crc_ptr) || crc_ptr > 0xffffffffu - 3u ||
            !owner_.bank.try_write_extent(crc_ptr, 4u) ||
            !owner_.unwatched(owner_.receipts, crc_ptr, 4u) ||
            !read_u8(0x56e225u, init_flag)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (init_flag == 0u) {
            if (stats) ++stats->busy;
            return false;
        }
        if (len > 0) {
            const Word ulen = static_cast<Word>(len);
            if (ulen > 0x10000u || buf > 0xffffffffu - (ulen - 1u) ||
                !owner_.bank.try_read_view(buf, ulen).has_value() ||
                !owner_.bank.try_read_view(0x56e258u, 1024u).has_value()) {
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
        s.push(0x166a80u, s.gp[5]);
        s.gp[5] = crc_ptr;
        s.push(0x166a85u, s.gp[6]);
        s.gp[6] = buf;
        s.set(0, init_flag, 1, 0);
        s.flags.logic(s.reg(0, 1, 0), 1);
        s.flags.logic(s.gp[7], 4);
        s.gp[0] = r(s.memory, crc_ptr, 4);
        if (!(s.flags.zf || (s.flags.sf != s.flags.of))) {
            s.gp[2] = s.gp[7];
            do {
                s.gp[1] = s.flags.logic(0u, 4);
                s.set(1, r(s.memory, s.gp[6], 1), 1, 0);
                s.gp[1] = s.flags.logic(s.gp[1] ^ s.gp[0], 4);
                s.gp[1] = s.flags.logic(s.gp[1] & 0xffu, 4);
                s.gp[1] = r(s.memory, 0x56e258u + s.gp[1] * 4u, 4);
                s.gp[0] = s.flags.right(s.gp[0], 8u, 4, false);
                s.gp[6] = s.flags.increment(s.gp[6], 4, false);
                s.gp[0] = s.flags.logic(s.gp[0] ^ s.gp[1], 4);
                s.gp[2] = s.flags.increment(s.gp[2], 4, true);
            } while (!s.flags.zf);
        }
        s.gp[6] = s.pop();
        w(s.memory, s.observe, 0x166acdu, s.gp[5], 4, s.gp[0]);
        s.gp[5] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0x166ad1u;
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
} // namespace halo2::native_frame_crc32_update_fast
