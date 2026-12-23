#pragma once

#include "physics/runtime/native_tu15_frame_effect_color_blend.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <immintrin.h>

namespace halo2::native_frame_effect_color_blend {
using Owner = native_frame_tick::Owner;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame effect color blend: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_EFFECT_COLOR_BLEND",
                "HALO2_REFERENCE_EFFECT_COLOR_BLEND",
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
    const Provider provider_{
        this,
        [](const void *p, State &s, Request r) {
            return static_cast<const Scope *>(p)->invoke(s, r);
        },
        [](const void *p, Memory &m, Abi &a, const Observer &o, const Services &svc, Word site, Word resume) {
            return static_cast<const Scope *>(p)->invoke_abi(m, a, o, svc, site, resume);
        }};
    bool try_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    }
    bool try_u8(Word addr, std::uint8_t &out) const {
        const auto v = owner_.bank.try_read_view(addr, 1u);
        if (!v) return false;
        out = std::to_integer<std::uint8_t>((*v)[0]);
        return true;
    }
    static std::uint32_t single_spill(long double x, std::uint16_t &status) {
        std::uint32_t result{};
        std::uint16_t actual{};
        asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                     : "=m"(result), "=m"(actual) : "m"(x) : "st");
        status = static_cast<std::uint16_t>((status & ~0x200u) | (actual & 0x200u));
        return result;
    }
    static void unpack_rgb(State &s, Word dst, Word rgb) {
        using namespace physics_step_detail;
        s.push(0x1346c0u, rgb);
        const Word c46a0c4 = r(s.memory, 0x46a0c4u, 4);
        const Word c46a0c8 = r(s.memory, 0x46a0c8u, 4);
        const auto conv = [&](Word byte_val, Word out_off) {
            w(s.memory, s.observe, 0x1346ceu, s.gp[4], 4, byte_val);
            s.fp.push(static_cast<long double>(si(byte_val))); s.fp.status &= ~0x200u;
            if (byte_val & 0x80000000u) s.fp.st(0) = add(s.fp.st(0), ext(f(c46a0c8)));
            s.fp.st(0) = mul(s.fp.st(0), ext(f(c46a0c4)));
            w(s.memory, s.observe, 0x1346efu, dst + out_off, 4, single_spill(s.fp.st(0), s.fp.status));
            s.fp.pop();
        };
        conv((rgb >> 16u) & 0xffu, 0u);
        conv((rgb >> 8u) & 0xffu, 4u);
        conv(rgb & 0xffu, 8u);
        s.gp[1] = s.pop();
        s.gp[2] = (rgb >> 8u) & 0xffu;
    }
    static Word pack_rgb(State &s, Word src) {
        using namespace physics_step_detail;
        s.gp[4] -= 8u;
        const Word c46a148 = r(s.memory, 0x46a148u, 4);
        s.xmm[0] = _mm_set_ss(f(c46a148));
        w(s.memory, s.observe, 0x1349ebu, s.gp[4] + 4u, 4, u(_mm_cvtss_f32(s.xmm[0])));
        w(s.memory, s.observe, 0x1349f1u, s.gp[4], 4, 0u);
        s.fp.push(ext(f(r(s.memory, src + 0u, 4)))); s.fp.status &= ~0x200u;
        s.fp.push(ext(f(r(s.memory, src + 4u, 4)))); s.fp.status &= ~0x200u;
        s.fp.push(ext(f(r(s.memory, src + 8u, 4)))); s.fp.status &= ~0x200u;
        s.fp.push(ext(f(c46a148)));                  s.fp.status &= ~0x200u;
        s.fp.st(3) = mul(s.fp.st(3), s.fp.st(0));
        s.fp.st(2) = mul(s.fp.st(2), s.fp.st(0));
        s.fp.st(1) = mul(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
        Word b = physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status) & 0xffu; s.fp.pop();
        Word g = (physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status) & 0xffu) << 8u; s.fp.pop();
        Word r_v = (physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status) & 0xffu) << 16u; s.fp.pop();
        const Word packed = b | g | r_v;
        w(s.memory, s.observe, 0x134a3du, s.gp[4], 4, packed);
        s.gp[2] = packed;
        s.gp[4] += 8u;
        return packed;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word esi = req.gp[6];
        const bool blend_on = (req.gp[0] & 0xffu) != 0u;
        if (!native_motion_transfer::admit_depths_upto<World, 3>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x38u || (top & 3u) || top - 0x38u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        std::uint8_t has_base{};
        if (!owner_.bank.try_write_extent(top - 0x38u, 0x38u) ||
            !owner_.unwatched(owner_.receipts, top - 0x38u, 0x38u) ||
            !try_u8(top, has_base)) {
            if (stats) ++stats->policy;
            return false;
        }
        const bool writes_dest = blend_on || (has_base != 0u);
        if (writes_dest) {
            if (esi > 0xffffffffu - 0x53u ||
                !owner_.bank.try_write_extent(esi + 0x50u, 4u) ||
                !owner_.unwatched(owner_.receipts, esi + 0x50u, 4u)) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        Word dummy{};
        if (blend_on) {
            if (!try_u32(0x46a0c4u, dummy) || !try_u32(0x46a0c8u, dummy) ||
                !try_u32(0x46a148u, dummy) || (!has_base && !try_u32(0x46a0ccu, dummy))) {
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
        s.gp[2] = (s.gp[2] & 0xffffff00u) | has_base;
        s.gp[4] = s.flags.minus(s.gp[4], 0x18u, 4);
        Word exit_pc = 0x178980u;
        if (has_base == 0u) {
            if (!blend_on) {
                s.gp[4] = s.flags.plus(s.gp[4], 0x18u, 4);
                s.pop();
                s.gp[4] += 4u;
                exit_pc = 0x178980u;
            } else {
                const Word buf = s.gp[4];
                s.push(0x178934u, 0x178939u);
                unpack_rgb(s, buf, s.gp[7]);
                s.pop();
                const float scale = physics_step_detail::f(physics_step_detail::r(s.memory, 0x46a0ccu, 4));
                s.xmm[0] = _mm_set_ss(scale);
                for (Word k = 0; k < 3u; ++k) {
                    s.xmm[1] = _mm_mul_ss(_mm_set_ss(physics_step_detail::f(physics_step_detail::r(s.memory, buf + k * 4u, 4))), s.xmm[0]);
                    physics_step_detail::w(s.memory, s.observe, 0x17894au, buf + k * 4u, 4, physics_step_detail::u(_mm_cvtss_f32(s.xmm[1])));
                }
                s.gp[1] = buf;
                s.push(0x17896bu, buf);
                s.push(0x178972u, 0x178977u);
                const Word packed = pack_rgb(s, buf);
                s.pop();
                s.gp[4] = s.flags.plus(s.gp[4], 4u, 4);
                s.gp[0] = packed;
                physics_step_detail::w(s.memory, s.observe, 0x17897au, esi + 0x50u, 4, packed);
                s.gp[4] = s.flags.plus(s.gp[4], 0x18u, 4);
                s.pop();
                s.gp[4] += 4u;
                exit_pc = 0x178980u;
            }
        } else {
            if (!blend_on) {
                physics_step_detail::w(s.memory, s.observe, 0x1789e3u, esi + 0x50u, 4, s.gp[1]);
                s.gp[4] = s.flags.plus(s.gp[4], 0x18u, 4);
                s.pop();
                s.gp[4] += 4u;
                exit_pc = 0x1789e9u;
            } else {
                const Word buf = s.gp[4];
                s.push(0x17898au, 0x17898fu);
                unpack_rgb(s, buf, s.gp[1]);
                s.pop();
                s.push(0x178995u, 0x17899au);
                unpack_rgb(s, buf + 0xcu, s.gp[7]);
                s.pop();
                for (Word k = 0; k < 3u; ++k) {
                    const float a_v = physics_step_detail::f(physics_step_detail::r(s.memory, buf + k * 4u, 4));
                    const float b_v = physics_step_detail::f(physics_step_detail::r(s.memory, buf + 0xcu + k * 4u, 4));
                    s.xmm[0] = _mm_mul_ss(_mm_set_ss(a_v), _mm_set_ss(b_v));
                    physics_step_detail::w(s.memory, s.observe, 0x1789a5u, buf + k * 4u, 4, physics_step_detail::u(_mm_cvtss_f32(s.xmm[0])));
                }
                s.push(0x1789cbu, buf);
                s.push(0x1789d2u, 0x1789d7u);
                const Word packed = pack_rgb(s, buf);
                s.pop();
                s.gp[4] = s.flags.plus(s.gp[4], 4u, 4);
                s.gp[0] = packed;
                physics_step_detail::w(s.memory, s.observe, 0x1789dau, esi + 0x50u, 4, packed);
                s.gp[4] = s.flags.plus(s.gp[4], 0x18u, 4);
                s.pop();
                s.gp[4] += 4u;
                exit_pc = 0x1789e0u;
            }
        }
        owner_.cursor = exit_pc;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        (void)s; (void)req;
        return false;
#endif
    }
    bool invoke_abi(Memory &m, Abi &a, const Observer &o, const Services &svc, Word site, Word resume) const {
        if (&m != &owner_.bank || &svc != &live_ || o || (a.gp[4] & 3u) || a.gp[4] > 0xffffffffu - 4u)
            return false;
        State s(owner_.bank, o, svc, SourcePhysicsContactImage::TitleUpdate15);
        s.load(a);
        s.gp[4] = a.gp[4] + 4u;
        const Flags fl{s.flags.cf, s.flags.pf, s.flags.af, s.flags.zf, s.flags.sf, s.flags.of};
        if (!invoke(s, Request{s.gp, fl, &owner_.cursor, site, resume})) return false;
        a = s.save();
        return true;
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
} // namespace halo2::native_frame_effect_color_blend
