#pragma once

#include "physics/runtime/native_tu15_frame_object_attachment_root.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_attachment_root {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object attachment root: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_OBJECT_ATTACHMENT_ROOT", "HALO2_REFERENCE_OBJECT_ATTACHMENT_ROOT",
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
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word need_stack = req.gp[0] == 0xffffffffu ? 4u : 8u;
        if (!owner_.bank.try_write_extent(top - need_stack, need_stack)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word tbl{}, data{};
        if (req.gp[0] != 0xffffffffu) {
            if (!try_u32(0x4ecbd0u, tbl) || !try_u32(tbl + 0x44u, data)) {
                if (stats) ++stats->policy;
                return false;
            }
            Word cur = req.gp[0];
            bool ok = false;
            for (unsigned iter = 0; iter < 64u; ++iter) {
                const Word idx = cur & 0xffffu;
                Word obj{}, flags_word{}, parent{};
                if (!try_u32(data + (idx + idx * 2u) * 4u + 8u, obj) ||
                    !try_u32(obj + 4u, flags_word))
                    break;
                if (((flags_word >> 0x1au) & 1u) == 0u) {
                    ok = true;
                    break;
                }
                if (!try_u32(obj + 0x14u, parent))
                    break;
                cur = parent;
                if (cur == 0xffffffffu) {
                    ok = true;
                    break;
                }
            }
            if (!ok) {
                if (stats) ++stats->policy;
                return false;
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
        s.flags.minus(s.gp[0], 0xffffffffu, 4);
        if (!s.flags.zf) {
            s.gp[1] = tbl;
            s.push(0xbcf7bu, s.gp[6]);
            s.gp[6] = data;
            for (;;) {
                s.gp[1] = s.flags.logic(s.gp[0] & 0xffffu, 4);
                s.gp[2] = s.gp[1] + s.gp[1] * 2u;
                s.gp[1] = physics_step_detail::r(s.memory, s.gp[6] + s.gp[2] * 4u + 8u, 4);
                s.gp[2] = physics_step_detail::r(s.memory, s.gp[1] + 4u, 4);
                s.gp[2] = s.flags.right(s.gp[2], 0x1au, 4, false);
                s.flags.logic(s.gp[2] & 1u, 1);
                if (s.flags.zf) break;
                s.gp[0] = physics_step_detail::r(s.memory, s.gp[1] + 0x14u, 4);
                s.flags.minus(s.gp[0], 0xffffffffu, 4);
                if (s.flags.zf) break;
            }
            s.gp[6] = s.pop();
        }
        s.pop();
        owner_.cursor = 0xbcfa3u;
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
} // namespace halo2::native_frame_object_attachment_root
