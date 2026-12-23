#pragma once

#include "physics/runtime/native_tu15_frame_object_world_matrix.hpp"
#include "physics/runtime/native_tu15_basis_matrix.hpp"
#include "rendering/renderer/native_tu15_transform_product.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_world_matrix {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object world matrix: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_OBJECT_WORLD_MATRIX",
                "HALO2_REFERENCE_BASIS_MATRIX", "HALO2_VERIFY_BASIS_MATRIX",
                "HALO2_REFERENCE_TRANSFORM_PRODUCT", "HALO2_VERIFY_TRANSFORM_PRODUCT",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference() ||
               native_basis_matrix_detail::reference_mode() ||
               native_basis_matrix_detail::verify_mode() ||
               native_transform_product_detail::reference_mode() ||
               native_transform_product_detail::verify_mode();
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            !native_basis_matrix_detail::backend ||
            std::endian::native != std::endian::little ||
            top < 40u || (top & 3u) || top - 40u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if constexpr (requires { s.active_mmx; }) {
            if (s.active_mmx) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        Word out_mat{}, hdr_tbl{}, arr{}, obj{}, parent{};
        if (!read_u32(top, out_mat) || out_mat > 0xffffffffu - 0x33u ||
            !owner_.bank.try_write_extent(top - 36u, 36u) ||
            !owner_.unwatched(owner_.receipts, top - 36u, 36u) ||
            !owner_.bank.try_write_extent(out_mat, 0x34u) ||
            !owner_.unwatched(owner_.receipts, out_mat, 0x34u) ||
            !owner_.bank.try_read_view(0x46a0d0u, 4u).has_value() ||
            !read_u32(0x4ecbd0u, hdr_tbl) || hdr_tbl > 0xffffffffu - 0x47u ||
            !read_u32(hdr_tbl + 0x44u, arr)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word slot = (req.gp[0] & 0xffffu) * 12u;
        if (arr > 0xffffffffu - slot - 11u || !read_u32(arr + slot + 8u, obj) ||
            obj > 0xffffffffu - 0x87u ||
            !read_u32(obj + 0x14u, parent) ||
            !owner_.bank.try_read_view(obj + 0x64u, 0x24u).has_value()) {
            if (stats) ++stats->policy;
            return false;
        }
        if (parent != 0xffffffffu) {
            const Word pslot = (parent & 0xffffu) * 12u;
            Word pobj{};
            std::uint8_t node_b{};
            std::uint16_t off_w{};
            if (arr > 0xffffffffu - pslot - 11u || !read_u32(arr + pslot + 8u, pobj) ||
                pobj > 0xffffffffu - 0x117u ||
                !read_u8(obj + 0x18u, node_b) || !read_u16(pobj + 0x116u, off_w)) {
                if (stats) ++stats->policy;
                return false;
            }
            const Word node = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int8_t>(node_b)));
            const Word off = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(off_w)));
            const Word pmat = pobj + off + node * 0x34u;
            if (pmat > 0xffffffffu - 0x33u || !owner_.bank.try_read_view(pmat, 0x34u).has_value()) {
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
        s.push(0xbc190u, s.gp[3]);
        s.gp[3] = out_mat;
        s.push(0xbc195u, s.gp[5]);
        s.gp[5] = hdr_tbl;
        s.gp[1] = arr;
        s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
        s.push(0xbc1a4u, s.gp[6]);
        s.gp[0] = s.gp[0] + s.gp[0] * 2u;
        s.push(0xbc1a8u, s.gp[7]);
        s.gp[7] = obj;
        s.gp[0] = obj + 0x7cu;
        s.gp[1] = obj + 0x70u;
        s.gp[6] = obj + 0x64u;
        s.gp[2] = out_mat;
        s.push(0xbc1b8u, 0xbc1bdu);
        auto unreachable = [](State &) { std::terminate(); };
        if (!native_basis_matrix_detail::bridge(s, unreachable)) std::terminate();
        s.gp[0] = r(s.memory, obj + 0x14u, 4);
        s.flags.minus(s.gp[0], 0xffffffffu, 4);
        if (!s.flags.zf) {
            s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
            s.gp[2] = s.gp[0] + s.gp[0] * 2u;
            s.gp[0] = r(s.memory, s.gp[5] + 0x44u, 4);
            s.gp[0] = r(s.memory, s.gp[0] + s.gp[2] * 4u + 8u, 4);
            s.gp[2] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int8_t>(r(s.memory, obj + 0x18u, 1))));
            s.gp[1] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, s.gp[0] + 0x116u, 2))));
            s.gp[2] = s.flags.product(s.gp[2], 0x34u);
            s.gp[2] = s.flags.plus(s.gp[2], s.gp[0], 4);
            s.gp[1] = s.flags.plus(s.gp[1], s.gp[2], 4);
            s.push(0xbc1e6u, s.gp[3]);
            s.gp[2] = s.gp[3];
            s.push(0xbc1e9u, 0xbc1eeu);
            if (!native_transform_product_detail::bridge(s, unreachable)) std::terminate();
        }
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        s.gp[0] = s.gp[3];
        s.gp[3] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0xbc1f4u;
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
} // namespace halo2::native_frame_object_world_matrix
