#pragma once

#include "physics/runtime/native_tu15_frame_vehicle_max_speed.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_vehicle_max_speed {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame vehicle max speed: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_VEHICLE_MAX_SPEED", "HALO2_REFERENCE_VEHICLE_MAX_SPEED",
                "HALO2_REFERENCE_UPDATE_COMMON", "HALO2_VERIFY_UPDATE_COMMON",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || s.fp.count > 6 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto read4 = [&](Word addr, Word &out) -> bool {
            if (addr > 0xfffffffcu) return false;
            if (const auto *p = owner_.bank.direct_page(addr, 4u)) {
                std::memcpy(&out, p->bytes + (addr & 4095u), 4u);
                return true;
            }
            const auto view = owner_.bank.try_read_view(addr, 4u);
            if (!view || view->size() != 4u) return false;
            std::memcpy(&out, view->data(), 4u);
            return true;
        };
        Word pool = 0u, headers = 0u, tag_dir = 0u, body = 0u, def_id = 0u, mode = 0u, def = 0u, branch = 0u;
        const Word obj_off = (req.gp[0] & 0xffffu) * 12u + 8u;
        if (!owner_.bank.try_write_extent(top - 8u, 12u) ||
            !read4(0x4ecbd0u, pool) || pool > 0xffffffbbu ||
            !read4(pool + 0x44u, headers) || headers > 0xffffffffu - obj_off - 3u ||
            !read4(0x4f0414u, tag_dir) ||
            !read4(headers + obj_off, body) ||
            !read4(body, def_id) ||
            !read4(top, mode) || mode > 8u) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word tag_off = (def_id & 0xffffu) * 16u + 8u;
        if (tag_dir > 0xffffffffu - tag_off - 3u ||
            !read4(tag_dir + tag_off, def) ||
            def > 0xffffffffu - 0x233u ||
            !read4(0xf9f9cu + mode * 4u, branch)) {
            if (stats) ++stats->policy;
            return false;
        }
        switch (branch) {
        case 0xf9e75u: if (!owner_.bank.try_read_view(def + 0x1f4u, 4u)) { if (stats) ++stats->policy; return false; } break;
        case 0xf9e8bu: if (!owner_.bank.try_read_view(def + 0x1f8u, 4u)) { if (stats) ++stats->policy; return false; } break;
        case 0xf9ea1u: if (!owner_.bank.try_read_view(def + 0x1f4u, 8u)) { if (stats) ++stats->policy; return false; } break;
        case 0xf9ed5u: if (!owner_.bank.try_read_view(def + 0x22cu, 4u)) { if (stats) ++stats->policy; return false; } break;
        case 0xf9eebu: if (!owner_.bank.try_read_view(def + 0x230u, 4u)) { if (stats) ++stats->policy; return false; } break;
        case 0xf9f01u: if (!owner_.bank.try_read_view(def + 0x22cu, 8u)) { if (stats) ++stats->policy; return false; } break;
        case 0xf9f35u: if (!owner_.bank.try_read_view(def + 0x204u, 4u) || !owner_.bank.try_read_view(0x46a164u, 4u)) { if (stats) ++stats->policy; return false; } break;
        case 0xf9f3du: if (!owner_.bank.try_read_view(def + 0x208u, 4u) || !owner_.bank.try_read_view(0x46a164u, 4u)) { if (stats) ++stats->policy; return false; } break;
        case 0xf9f59u: if (!owner_.bank.try_read_view(def + 0x204u, 8u) || !owner_.bank.try_read_view(0x46a164u, 4u)) { if (stats) ++stats->policy; return false; } break;
        default: if (stats) ++stats->policy; return false;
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
        using physics_step_detail::ext;
        using physics_step_detail::f;
        using physics_step_detail::mul;
        using physics_step_detail::r;
        using physics_step_detail::spill;
        using physics_step_detail::u;
        using physics_step_detail::w;
        s.push(0xf9e40u, s.gp[1]);
        s.gp[1] = tag_dir;
        s.gp[2] = mode;
        s.gp[0] = s.flags.logic(def_id & 0xffffu, 4);
        s.gp[0] = s.flags.shift(s.gp[0], 4u, 4);
        s.gp[0] = def;
        Word exit_pc = 0u;
        switch (branch) {
        case 0xf9e75u:
            s.fp.push(ext(f(r(s.memory, def + 0x1f4u, 4))));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            w(s.memory, s.observe, 0xf9e7du, s.gp[4] + 8u, 4, u(spill(s.fp.st(0))));
            s.fp.pop();
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4] + 8u, 4)));
            exit_pc = 0xf9e88u;
            break;
        case 0xf9e8bu:
            s.fp.push(ext(f(r(s.memory, def + 0x1f8u, 4))));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            w(s.memory, s.observe, 0xf9e93u, s.gp[4] + 8u, 4, u(spill(s.fp.st(0))));
            s.fp.pop();
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4] + 8u, 4)));
            exit_pc = 0xf9e9eu;
            break;
        case 0xf9ea1u:
            s.fp.push(ext(f(r(s.memory, def + 0x1f4u, 4))));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            w(s.memory, s.observe, 0xf9ea9u, s.gp[4] + 8u, 4, u(spill(s.fp.st(0))));
            s.fp.pop();
            s.fp.push(ext(f(r(s.memory, def + 0x1f8u, 4))));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            w(s.memory, s.observe, 0xf9eb5u, s.gp[4], 4, u(spill(s.fp.st(0))));
            s.fp.push(ext(f(r(s.memory, s.gp[4] + 8u, 4))));
            s.compare_and_pop(s.fp.st(1));
            s.fp.pop();
            if (s.flags.cf || s.flags.zf) {
                s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
                exit_pc = 0xf9ed2u;
            } else {
                s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4] + 8u, 4)));
                exit_pc = 0xf9ec9u;
            }
            break;
        case 0xf9ed5u:
            s.fp.push(ext(f(r(s.memory, def + 0x22cu, 4))));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            w(s.memory, s.observe, 0xf9eddu, s.gp[4] + 8u, 4, u(spill(s.fp.st(0))));
            s.fp.pop();
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4] + 8u, 4)));
            exit_pc = 0xf9ee8u;
            break;
        case 0xf9eebu:
            s.fp.push(ext(f(r(s.memory, def + 0x230u, 4))));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            w(s.memory, s.observe, 0xf9ef3u, s.gp[4] + 8u, 4, u(spill(s.fp.st(0))));
            s.fp.pop();
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4] + 8u, 4)));
            exit_pc = 0xf9efeu;
            break;
        case 0xf9f01u:
            s.fp.push(ext(f(r(s.memory, def + 0x22cu, 4))));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            w(s.memory, s.observe, 0xf9f09u, s.gp[4] + 8u, 4, u(spill(s.fp.st(0))));
            s.fp.pop();
            s.fp.push(ext(f(r(s.memory, def + 0x230u, 4))));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            w(s.memory, s.observe, 0xf9f15u, s.gp[4], 4, u(spill(s.fp.st(0))));
            s.fp.push(ext(f(r(s.memory, s.gp[4] + 8u, 4))));
            s.compare_and_pop(s.fp.st(1));
            s.fp.pop();
            if (s.flags.cf || s.flags.zf) {
                s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
                exit_pc = 0xf9f32u;
            } else {
                s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4] + 8u, 4)));
                exit_pc = 0xf9f29u;
            }
            break;
        case 0xf9f35u:
        case 0xf9f3du:
            s.fp.push(ext(f(r(s.memory, def + (branch == 0xf9f35u ? 0x204u : 0x208u), 4))));
            s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a164u, 4))));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            w(s.memory, s.observe, 0xf9f4bu, s.gp[4] + 8u, 4, u(spill(s.fp.st(0))));
            s.fp.pop();
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4] + 8u, 4)));
            exit_pc = 0xf9f56u;
            break;
        case 0xf9f59u:
            s.fp.push(ext(f(r(s.memory, def + 0x204u, 4))));
            s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a164u, 4))));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            w(s.memory, s.observe, 0xf9f67u, s.gp[4] + 8u, 4, u(spill(s.fp.st(0))));
            s.fp.pop();
            s.fp.push(ext(f(r(s.memory, def + 0x208u, 4))));
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4] + 8u, 4)));
            s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a164u, 4))));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            w(s.memory, s.observe, 0xf9f7fu, s.gp[4], 4, u(spill(s.fp.st(0))));
            s.fp.push(ext(f(r(s.memory, s.gp[4] + 8u, 4))));
            s.compare_and_pop(s.fp.st(1));
            s.fp.pop();
            if (!s.flags.cf && !s.flags.zf) {
                exit_pc = 0xf9ec9u;
            } else {
                s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
                exit_pc = 0xf9f96u;
            }
            break;
        default:
            std::terminate();
        }
        s.gp[1] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = exit_pc;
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
} // namespace halo2::native_frame_vehicle_max_speed
