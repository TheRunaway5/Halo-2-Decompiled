#pragma once

#include "physics/runtime/native_tu15_frame_page_stride.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_page_stride {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame page stride: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_PAGE_STRIDE", "HALO2_REFERENCE_PAGE_STRIDE",
                "HALO2_REFERENCE_PAGE_SCAN", "HALO2_VERIFY_PAGE_SCAN",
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
    bool try_u16(Word addr, std::int16_t &out) const {
        if (addr > 0xffffffffu - 1u) return false;
        const auto v = owner_.bank.try_read_view(addr, 2u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 2u);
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
        const Word out_stride = req.gp[1];
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 4u || (top & 3u) || top - 4u < owner_.low || top > owner_.high ||
            out_stride > 0xffffffffu - 3u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        std::int16_t page_i16{};
        Word target_pc{};
        if (!owner_.bank.try_write_extent(top - 4u, 4u) ||
            !owner_.unwatched(owner_.receipts, top - 4u, 4u) ||
            !owner_.bank.try_write_extent(out_stride, 4u) ||
            !owner_.unwatched(owner_.receipts, out_stride, 4u) ||
            !try_u16(req.gp[2], page_i16)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word page_ext = static_cast<Word>(static_cast<std::int32_t>(page_i16));
        if (!try_u32(0x1f34b4u + page_ext * 4u, target_pc)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word add_off{}, stride_val{}, store_pc{}, ret_pc{};
        switch (target_pc) {
        case 0x1f346au: add_off = 0xb0u;  stride_val = 0x78u; store_pc = 0x1f346fu; ret_pc = 0x1f3475u; break;
        case 0x1f3476u: add_off = 0xe8u;  stride_val = 0x84u; store_pc = 0x1f347bu; ret_pc = 0x1f3481u; break;
        case 0x1f3482u: add_off = 0xb8u;  stride_val = 0x94u; store_pc = 0x1f3487u; ret_pc = 0x1f348du; break;
        case 0x1f348eu: add_off = 0xf8u;  stride_val = 0x7cu; store_pc = 0x1f3493u; ret_pc = 0x1f3499u; break;
        case 0x1f349au: add_off = 0xf0u;  stride_val = 0x78u; store_pc = 0x1f349fu; ret_pc = 0x1f34a5u; break;
        case 0x1f34a6u: add_off = 0x100u; stride_val = 0x84u; store_pc = 0x1f34abu; ret_pc = 0x1f34b1u; break;
        default:
            if (stats) ++stats->policy;
            return false;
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
        s.gp[2] = page_ext;
        s.gp[0] = s.flags.plus(s.gp[0], add_off, 4);
        physics_step_detail::w(s.memory, s.observe, store_pc, out_stride, 4, stride_val);
        s.pop();
        owner_.cursor = ret_pc;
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
} // namespace halo2::native_frame_page_stride
