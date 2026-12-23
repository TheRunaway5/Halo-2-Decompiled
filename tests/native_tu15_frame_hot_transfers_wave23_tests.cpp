// Differential + refusal + sanitizer test suite for Wave 23 native frame direct transfers:
//   1.  native_frame_object_damage_owner_lookup      (0x0d8c20, RET 8)
//   2.  native_frame_unit_controlling_player_lookup  (0x1509b0, RET 0)
//   3.  native_frame_object_velocity_set             (0x0b9770, RET 4, site != 0x1101d0)
//   4.  native_frame_vehicle_effect_ratio            (0x0d3750, RET 0)
//   5.  native_frame_object_bounding_height_get      (0x0e1b40, RET 8, unattached fast path)
//   6.  native_frame_damage_material_lookup          (0x18b480, RET 4)
//   7.  native_frame_havok_flag_byte_set             (0x2f30f0, RET 0)
//   8.  native_frame_sound_gain_to_db                (0x220200, RET 0, fldlg2/fyl2x)
//   9.  native_frame_havok_transform_point           (0x2e4690, RET 8)
//   10. native_frame_havok_property_find_2001        (0x1d7530, RET 0)
//   11. native_frame_havok_world_island_iter_next    (0x2834b0, RET 0)
//   12. native_frame_havok_property_remove           (0x31c450, RET 8)
//   13. native_frame_player_slot_mask_next           (0x06a890, RET 4)
//   14. native_frame_session_peer_id_find            (0x19dc50, RET 4)
//   15. native_frame_anim_state_reset                (0x1ce5d0, RET 0)
//   16. native_frame_bsp_render_entry_lookup         (0x11e060, RET 0)
//   17. native_frame_unit_seat_weapon_ready          (0x108b60, RET 4)
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_object_damage_owner_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_controlling_player_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity_set_scope.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_effect_ratio_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_bounding_height_get_scope.hpp"
#include "physics/runtime/native_tu15_frame_damage_material_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_flag_byte_set_scope.hpp"
#include "physics/runtime/native_tu15_frame_sound_gain_to_db_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_transform_point_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_property_find_2001_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_world_island_iter_next_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_property_remove_scope.hpp"
#include "physics/runtime/native_tu15_frame_player_slot_mask_next_scope.hpp"
#include "physics/runtime/native_tu15_frame_session_peer_id_find_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_state_reset_scope.hpp"
#include "physics/runtime/native_tu15_frame_bsp_render_entry_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_seat_weapon_ready_scope.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <optional>
#include <random>
#include <utility>
#include <vector>

namespace {
using namespace motion_transfer_test;
using namespace halo2::physics_step_detail;
using Owner = halo2::native_frame_tick::Owner;
using Image = halo2::SourcePhysicsContactImage;
using WState = halo2::physics_world_runtime_detail::WorldState;

struct Harness {
    SourceRuntimeMemory bank;
    Services services;
    Observer empty_obs;
    Serial serial{bank, Serial::Visibility::CallBoundary};
    Word pc{};
    bool trace{}, second_trace{}, body_pose_publication_active{};
    std::optional<std::pair<Word, Word>> nested_caller_frame{};
    bool watching{};
    unsigned execution_depth{1};
    std::vector<Word> vehicle_input_resets;

    struct DummyRequired {
        Harness *self;
        void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &, Abi &,
                        const Observer &) const {}
        static bool matches(const Services::RequiredOwner &fn, const void *ctx) noexcept {
            const auto *p = fn.target<DummyRequired>();
            return p && p->self == ctx;
        }
    };
    static bool valid_frame_transfer(const void *ctx, const Owner &owner, const Services &active) noexcept {
        const auto &self = *static_cast<const Harness *>(ctx);
        return &active == &self.services && owner.receipts == &self && &owner.bank == &self.bank &&
               &owner.cursor == &self.pc && &owner.serial == &self.serial &&
               active.immutable_instruction_cursor.identifies(active) &&
               DummyRequired::matches(active.required_owner, &self);
    }
    static bool unwatched(const void *ctx, Word, std::size_t) noexcept {
        return !static_cast<const Harness *>(ctx)->watching;
    }
    Owner owner() { return Owner{bank, serial, this, pc, stack, stack + 0x2000u, unwatched}; }
    void init_services() {
        services.instruction = [this](Word p) { pc = p; };
        services.instruction_cursor = {&pc, &trace, &second_trace, literal_sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = DummyRequired{this};
        services.required_owner_policy = {&services.required_owner.target_type(),
                                          std::this_thread::get_id(), this, DummyRequired::matches};
        PhysicsLiveWorldTu15::seal(services);
    }
    void mount(Word base, std::size_t size, std::uint8_t fill = 0u) {
        std::vector<std::byte> buf(size, std::byte(fill));
        bank.mount(base, buf, Access::ReadWrite, "test");
    }
    void write32(Word addr, Word v) {
        std::array<std::byte, 4> b{};
        std::memcpy(b.data(), &v, 4u);
        bank.write(addr, b);
    }
    void write16(Word addr, std::uint16_t v) {
        std::array<std::byte, 2> b{};
        std::memcpy(b.data(), &v, 2u);
        bank.write(addr, b);
    }
    void write8(Word addr, std::uint8_t v) {
        std::array<std::byte, 1> b{std::byte(v)};
        bank.write(addr, b);
    }
    void writef(Word addr, float v) { write32(addr, std::bit_cast<Word>(v)); }
    std::vector<std::byte> read_bytes(Word addr, std::size_t n) const {
        std::vector<std::byte> out(n);
        bank.read(addr, out);
        return out;
    }
    WState make_state(const Abi &abi) {
        WState s{bank, empty_obs, services, Image::TitleUpdate15};
        s.load(abi);
        return s;
    }
};

struct Port {
    WState &s;
    std::array<Word, 8> gp;
    decltype(WState::flags) flags;
    Word *cursor;
    bool trace{false};
};

Port make_port(WState &s, Harness &h) {
    return Port{s, s.gp, s.flags, &h.pc, h.trace};
}

constexpr Word kFlagsMask = 0x8d5u;

bool abis_equal(const Abi &a, const Abi &b, const char *label, int iter) {
    if (a.gp != b.gp) {
        std::fprintf(stderr, "FAIL %s iter=%d GP mismatch:\n", label, iter);
        for (int i = 0; i < 8; ++i)
            if (a.gp[i] != b.gp[i])
                std::fprintf(stderr, "  gp[%d]: ref=0x%08x dir=0x%08x\n", i, a.gp[i], b.gp[i]);
        return false;
    }
    if ((a.eflags & kFlagsMask) != (b.eflags & kFlagsMask)) {
        std::fprintf(stderr, "FAIL %s iter=%d EFLAGS mismatch: ref=0x%x dir=0x%x\n",
                     label, iter, a.eflags & kFlagsMask, b.eflags & kFlagsMask);
        return false;
    }
    if (std::memcmp(a.xmm.data(), b.xmm.data(), sizeof(a.xmm)) != 0) {
        std::fprintf(stderr, "FAIL %s iter=%d XMM mismatch\n", label, iter);
        return false;
    }
    if (a.x87_depth != b.x87_depth || a.x87_status != b.x87_status) {
        std::fprintf(stderr, "FAIL %s iter=%d x87 meta mismatch: ref=(d=%u,st=0x%x) dir=(d=%u,st=0x%x)\n",
                     label, iter, a.x87_depth, a.x87_status, b.x87_depth, b.x87_status);
        return false;
    }
    for (unsigned i = 0; i < a.x87_depth; ++i) {
        if (std::memcmp(&a.x87[i], &b.x87[i], 10u) != 0) {
            std::fprintf(stderr, "FAIL %s iter=%d x87[%u] mismatch: ref=%Lg dir=%Lg\n",
                         label, iter, i, a.x87[i], b.x87[i]);
            return false;
        }
    }
    return true;
}

bool bytes_equal(const std::vector<std::byte> &a, const std::vector<std::byte> &b,
                 const char *label, const char *region, int iter) {
    if (a != b) {
        std::fprintf(stderr, "FAIL %s iter=%d memory mismatch in %s\n", label, iter, region);
        return false;
    }
    return true;
}

Abi make_random_abi(std::mt19937 &rng, Word sp) {
    Abi a{};
    for (int i = 0; i < 8; ++i) a.gp[i] = rng();
    a.gp[4] = sp;
    a.eflags = (rng() & kFlagsMask) | 0x202u;
    a.floating_point = halo2::SourcePhysicsFactoryFloatingPoint{0x27fu, 0x1f80u};
    for (int i = 0; i < 8; ++i) {
        for (int j = 0; j < 4; ++j) a.xmm[i][j] = rng();
    }
    return a;
}

constexpr Word kSite = 0x123450u;
constexpr Word kResume = 0x123455u;

// ---------------------------------------------------------------------------
// Reference implementations matching generated TU1.5 bodies bit-for-bit
// ---------------------------------------------------------------------------

void ref_0d8c20(WState &s) {
    s.push(kSite, kResume);
    for (;;) {
        if (s.services.instruction) s.services.instruction(0xd8c20u);
        s.push(0xd8c20u, s.reg(6, 4, 0));
        s.set(6, r(s.memory, 0x8u + s.gp[4], 4), 4, 0);
        s.flags.minus(s.reg(6, 4, 0), 0xffffffffu, 4);
        if (s.flags.zf) {
            s.set(1, r(s.memory, 0x473980u, 4), 4, 0);
            s.set(0, r(s.memory, s.gp[1], 4), 4, 0);
            s.set(2, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
            w(s.memory, s.observe, 0xd8cccu, s.gp[2], 4, s.reg(0, 4, 0));
            s.set(0, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
            w(s.memory, s.observe, 0xd8cd1u, 0x4u + s.gp[2], 4, s.reg(0, 4, 0));
            s.set(1, r(s.memory, 0x8u + s.gp[1], 4), 4, 0);
            w(s.memory, s.observe, 0xd8cd7u, 0x8u + s.gp[2], 4, s.reg(1, 4, 0));
            s.set(6, s.pop(), 4, 0);
            if (s.services.instruction) s.services.instruction(0xd8cdbu);
            s.pop(); s.gp[4] += 8u; return;
        }
        s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
        s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
        s.set(0, s.reg(6, 4, 0), 4, 0);
        s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
        s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
        s.set(0, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
        s.set(1, r(s.memory, 0xaau + s.gp[0], 1), 1, 0);
        s.set(2, 1u, 4, 0);
        s.set(2, s.flags.shift(s.reg(2, 4, 0), s.reg(1, 1, 0), 4), 4, 0);
        s.flags.logic(s.reg(2, 1, 0) & 3u, 1);
        if (!s.flags.zf) {
            s.set(1, r(s.memory, 0x248u + s.gp[0], 4), 4, 0);
            s.flags.minus(s.reg(1, 4, 0), 0xffffffffu, 4);
            if (!s.flags.zf) {
                s.set(6, s.pop(), 4, 0);
                w(s.memory, s.observe, 0xd8c63u, 0x4u + s.gp[4], 4, s.reg(1, 4, 0));
                continue;
            }
            s.flags.minus(r(s.memory, 0x12cu + s.gp[0], 4), 0xffffffffu, 4);
            if (!s.flags.zf || (s.flags.minus(r(s.memory, 0x13cu + s.gp[0], 4), 0xffffffffu, 4), !s.flags.zf)) {
                s.set(1, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
                w(s.memory, s.observe, 0xd8c82u, 0x4u + s.gp[1], 4, s.reg(6, 4, 0));
                s.set(2, r(s.memory, 0x13cu + s.gp[0], 4), 4, 0);
                w(s.memory, s.observe, 0xd8c8bu, s.gp[1], 4, s.reg(2, 4, 0));
                s.set(0, r(s.memory, 0x138u + s.gp[0], 2), 2, 0);
                w(s.memory, s.observe, 0xd8c94u, 0x8u + s.gp[1], 2, s.reg(0, 2, 0));
                s.set(6, s.pop(), 4, 0);
                if (s.services.instruction) s.services.instruction(0xd8c99u);
                s.pop(); s.gp[4] += 8u; return;
            }
        }
        s.set(2, r(s.memory, 0xc8u + s.gp[0], 4), 4, 0);
        s.set(1, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
        w(s.memory, s.observe, 0xd8ca6u, 0x4u + s.gp[1], 4, s.reg(2, 4, 0));
        s.set(2, r(s.memory, 0xc4u + s.gp[0], 4), 4, 0);
        w(s.memory, s.observe, 0xd8cafu, s.gp[1], 4, s.reg(2, 4, 0));
        s.set(0, r(s.memory, 0xc2u + s.gp[0], 2), 2, 0);
        w(s.memory, s.observe, 0xd8cb8u, 0x8u + s.gp[1], 2, s.reg(0, 2, 0));
        s.set(6, s.pop(), 4, 0);
        if (s.services.instruction) s.services.instruction(0xd8cbdu);
        s.pop(); s.gp[4] += 8u; return;
    }
}

void ref_1509b0(WState &s) {
    s.push(kSite, kResume);
    s.push(0x1509b0u, 3u);
    s.push(0x1509b2u, 0x1509b7u);
    // 0xbcdf0
    s.push(0xbcdf0u, s.reg(6, 4, 0));
    s.push(0xbcdf1u, s.reg(7, 4, 0));
    s.set(6, s.reg(0, 4, 0), 4, 0);
    s.set(7, s.flags.logic(0u, 4), 4, 0);
    s.flags.minus(s.reg(6, 4, 0), 0xffffffffu, 4);
    if (!s.flags.zf) {
        s.set(2, r(s.memory, 0x4ecbd0u, 4), 4, 0);
        s.set(0, r(s.memory, 0x38u + s.gp[2], 4), 4, 0);
        s.set(1, s.reg(6, 4, 0), 4, 0);
        s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
        s.flags.minus(s.reg(1, 4, 0), s.reg(0, 4, 0), 4);
        if (s.flags.sf != s.flags.of) {
            s.set(0, r(s.memory, 0x24u + s.gp[2], 4), 4, 0);
            s.set(0, s.flags.product(s.reg(0, 4, 0), s.reg(1, 4, 0)), 4, 0);
            s.set(0, s.flags.plus(s.reg(0, 4, 0), r(s.memory, 0x44u + s.gp[2], 4), 4), 4, 0);
            s.set(1, r(s.memory, s.gp[0], 2), 2, 0);
            s.flags.logic(s.reg(1, 2, 0), 2);
            if (!s.flags.zf) {
                s.set(1, Word(std::int32_t(std::int16_t(s.reg(1, 2, 0)))), 4, 0);
                s.set(6, s.flags.right(s.reg(6, 4, 0), 16u, 4, true), 4, 0);
                s.flags.minus(s.reg(1, 4, 0), s.reg(6, 4, 0), 4);
                if (s.flags.zf) s.set(7, s.reg(0, 4, 0), 4, 0);
            }
        }
    }
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.reg(7, 4, 0), 4);
    if (!s.flags.zf) {
        s.set(1, r(s.memory, 0x3u + s.gp[7], 1), 1, 0);
        s.set(2, 1u, 4, 0);
        s.set(2, s.flags.shift(s.reg(2, 4, 0), s.reg(1, 1, 0), 4), 4, 0);
        s.flags.logic(r(s.memory, 0xcu + s.gp[4], 4) & s.reg(2, 4, 0), 4);
        if (!s.flags.zf) s.set(0, r(s.memory, 0x8u + s.gp[7], 4), 4, 0);
    }
    s.set(7, s.pop(), 4, 0);
    s.set(6, s.pop(), 4, 0);
    s.pop(); s.gp[4] += 4u;
    s.set(1, s.flags.logic(s.reg(1, 4, 0) | 0xffffffffu, 4), 4, 0);
    s.flags.logic(s.reg(0, 4, 0), 4);
    if (!s.flags.zf) {
        s.set(0, r(s.memory, 0x13cu + s.gp[0], 4), 4, 0);
        if (s.services.instruction) s.services.instruction(0x1509c4u);
        s.pop(); return;
    }
    s.set(0, s.reg(1, 4, 0), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1509c7u);
    s.pop();
}

void ref_0b9770(WState &s) {
    s.push(kSite, kResume);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.push(0xb9775u, s.reg(3, 4, 0));
    s.set(3, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[3], 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(0, s.flags.shift(s.reg(0, 4, 0), 2u, 4), 4, 0);
    s.push(0xb9785u, s.reg(6, 4, 0));
    s.set(6, r(s.memory, 0x8u + s.gp[2] + s.gp[0], 4), 4, 0);
    s.set(2, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.reg(1, 4, 0), 4);
    if (!s.flags.zf) {
        s.push(0xb9790u, s.reg(5, 4, 0));
        s.set(5, r(s.memory, s.gp[1], 4), 4, 0);
        s.set(2, 0x88u + s.gp[6], 4, 0);
        w(s.memory, s.observe, 0xb9799u, s.gp[2], 4, s.reg(5, 4, 0));
        s.set(5, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
        w(s.memory, s.observe, 0xb979eu, 0x4u + s.gp[2], 4, s.reg(5, 4, 0));
        s.set(1, r(s.memory, 0x8u + s.gp[1], 4), 4, 0);
        w(s.memory, s.observe, 0xb97a4u, 0x8u + s.gp[2], 4, s.reg(1, 4, 0));
        s.set(2, 0x10u, 4, 0);
        s.set(5, s.pop(), 4, 0);
    }
    s.flags.logic(s.reg(7, 4, 0), 4);
    if (!s.flags.zf) {
        s.set(1, r(s.memory, s.gp[7], 4), 4, 0);
        s.set(6, s.flags.plus(s.reg(6, 4, 0), 0x94u, 4), 4, 0);
        w(s.memory, s.observe, 0xb97b9u, s.gp[6], 4, s.reg(1, 4, 0));
        s.set(1, r(s.memory, 0x4u + s.gp[7], 4), 4, 0);
        w(s.memory, s.observe, 0xb97beu, 0x4u + s.gp[6], 4, s.reg(1, 4, 0));
        s.set(1, r(s.memory, 0x8u + s.gp[7], 4), 4, 0);
        w(s.memory, s.observe, 0xb97c4u, 0x8u + s.gp[6], 4, s.reg(1, 4, 0));
        s.set(2, s.flags.logic(s.reg(2, 4, 0) | 0x20u, 4), 4, 0);
    }
    s.set(1, r(s.memory, 0xcu + s.gp[4], 1), 1, 0);
    s.flags.logic(s.reg(1, 1, 0), 1);
    if (s.flags.zf) {
        s.flags.logic(s.reg(2, 4, 0), 4);
        if (!s.flags.zf) {
            s.set(1, r(s.memory, 0x44u + s.gp[3], 4), 4, 0);
            s.set(0, r(s.memory, 0x8u + s.gp[1] + s.gp[0], 4), 4, 0);
            s.set(0, r(s.memory, 0xd4u + s.gp[0], 4), 4, 0);
            s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
            if (!s.flags.zf) {
                s.push(0xb97e8u, s.reg(2, 4, 0));
                s.push(0xb97e9u, s.reg(0, 4, 0));
                s.push(0xb97eau, 0xb97efu);
                // 0xb7e50
                s.gp[1] = r(s.memory, 0x4dc04cu, 4);
                s.gp[0] = r(s.memory, s.gp[1] + 8u, 4);
                s.flags.minus(s.gp[0], 4u, 4);
                bool cont = s.flags.zf;
                if (!cont) { s.flags.minus(s.gp[0], 5u, 4); cont = s.flags.zf; }
                if (cont) {
                    s.flags.minus(s.gp[0], 3u, 4);
                    if (!s.flags.zf) {
                        s.flags.minus(s.gp[0], 5u, 4);
                        if (!s.flags.zf) {
                            s.gp[0] = r(s.memory, s.gp[1] + 4u, 4);
                            s.gp[1] = r(s.memory, s.gp[4] + 4u, 4);
                            s.gp[2] = r(s.memory, s.gp[0] + 0x20a4u, 4);
                            s.gp[0] = s.flags.plus(s.gp[0], 0x2098u, 4);
                            s.gp[1] = s.flags.logic(s.gp[1] & 0x3ffu, 4);
                            s.flags.logic(r(s.memory, s.gp[2] + 0x44u + s.gp[1] * 8u, 1) & 4u, 1);
                            if (!s.flags.zf) {
                                s.gp[2] = r(s.memory, s.gp[4] + 8u, 4);
                                s.gp[1] = s.gp[1] + s.gp[1] * 8u;
                                s.gp[0] = 0x14u + s.gp[0] + s.gp[1] * 4u;
                                w(s.memory, s.observe, 0xb7e97u, s.gp[0] + 0xcu, 4,
                                  s.flags.logic(r(s.memory, s.gp[0] + 0xcu, 4) | s.gp[2], 4));
                            }
                        }
                    }
                }
                s.pop(); s.gp[4] += 8u;
            }
        }
    }
    s.set(6, s.pop(), 4, 0);
    s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xb97f1u);
    s.pop(); s.gp[4] += 4u;
}

void ref_0d3750(WState &s) {
    s.push(kSite, kResume);
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(1, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x334u + s.gp[1], 4)));
    s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
    if (s.flags.cf || s.flags.zf) { if (s.services.instruction) s.services.instruction(0xd2759u); s.pop(); return; }
    s.set(0, r(s.memory, s.gp[1], 4), 4, 0);
    s.set(2, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x338u + s.gp[1], 4)));
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.flags.shift(s.reg(0, 4, 0), 4u, 4), 4, 0);
    s.set(2, r(s.memory, 0x8u + s.gp[0] + s.gp[2], 4), 4, 0);
    s.flags.scalar_compare(s.xmm[1], s.xmm[0], true);
    s.set(0, s.flags.bits() | 2u, 1, 8);
    s.flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
    if (!s.flags.pf) {
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x1d4u + s.gp[2], 4)));
        s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x334u + s.gp[1], 4))), false);
        if (!s.flags.cf && !s.flags.zf) {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x334u + s.gp[1], 4)));
            s.xmm[0] = _mm_div_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x1d4u + s.gp[2], 4))));
            if (s.services.instruction) s.services.instruction(0xd272bu);
            s.pop(); return;
        }
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
        if (s.services.instruction) s.services.instruction(0xd2734u);
        s.pop(); return;
    }
    s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x334u + s.gp[1], 4)));
    s.flags.scalar_compare(s.xmm[1], _mm_set_ss(f(r(s.memory, 0x338u + s.gp[1], 4))), false);
    if (!s.flags.cf && !s.flags.zf) {
        s.xmm[0] = s.xmm[1];
        s.xmm[0] = _mm_sub_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x338u + s.gp[1], 4))));
        s.xmm[0] = _mm_div_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x1dcu + s.gp[2], 4))));
    }
    if (s.services.instruction) s.services.instruction(0xd2759u);
    s.pop();
}

void ref_0e1b40(WState &s) {
    s.push(kSite, kResume);
    s.set(2, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[2], 4), 4, 0);
    s.push(0xe1b49u, s.reg(3, 4, 0));
    s.push(0xe1b4au, s.reg(5, 4, 0));
    s.set(5, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
    s.push(0xe1b4fu, s.reg(6, 4, 0));
    s.set(6, s.reg(1, 4, 0), 4, 0);
    s.set(1, s.reg(0, 4, 0), 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(1, s.gp[1] + s.gp[1] * 2u, 4, 0);
    s.set(3, r(s.memory, 0x8u + s.gp[2] + s.gp[1] * 4u, 4), 4, 0);
    s.set(1, r(s.memory, s.gp[3], 4), 4, 0);
    s.set(2, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(1, s.flags.shift(s.reg(1, 4, 0), 4u, 4), 4, 0);
    s.push(0xe1b72u, s.reg(7, 4, 0));
    s.set(7, r(s.memory, 0x8u + s.gp[1] + s.gp[2], 4), 4, 0);
    s.push(0xe1b77u, 0xe1b7cu);
    // unattached 0xbbe00
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(0, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.set(1, r(s.memory, 0x14u + s.gp[0], 4), 4, 0);
    s.flags.minus(s.reg(1, 4, 0), 0xffffffffu, 4);
    s.set(0, s.flags.plus(s.reg(0, 4, 0), 0x64u, 4), 4, 0);
    s.set(2, r(s.memory, s.gp[0], 4), 4, 0);
    s.set(1, s.reg(6, 4, 0), 4, 0);
    w(s.memory, s.observe, 0xbbe24u, s.gp[1], 4, s.reg(2, 4, 0));
    s.set(2, r(s.memory, 0x4u + s.gp[0], 4), 4, 0);
    w(s.memory, s.observe, 0xbbe29u, 0x4u + s.gp[1], 4, s.reg(2, 4, 0));
    s.set(0, r(s.memory, 0x8u + s.gp[0], 4), 4, 0);
    w(s.memory, s.observe, 0xbbe2fu, 0x8u + s.gp[1], 4, s.reg(0, 4, 0));
    s.set(0, s.reg(6, 4, 0), 4, 0);
    s.pop();
    s.flags.logic(r(s.memory, 0x264u + s.gp[7], 1) & 1u, 1);
    if (s.flags.zf) {
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x270u + s.gp[7], 4)));
        s.xmm[0] = _mm_add_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x8u + s.gp[6], 4))));
        w(s.memory, s.observe, 0xe1b92u, 0x8u + s.gp[6], 4, u(_mm_cvtss_f32(s.xmm[0])));
    }
    s.set(0, r(s.memory, 0x264u + s.gp[7], 4), 4, 0);
    s.set(0, s.flags.right(s.reg(0, 4, 0), 1u, 4, false), 4, 0);
    s.flags.logic(s.reg(0, 1, 0) & 1u, 1);
    if (!s.flags.zf) {
        s.set(1, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
        s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
        w(s.memory, s.observe, 0xe1baau, s.gp[1], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.set(2, r(s.memory, 0x270u + s.gp[7], 4), 4, 0);
        s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0);
        w(s.memory, s.observe, 0xe1bb6u, s.gp[5], 4, s.reg(2, 4, 0));
        s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
        if (s.services.instruction) s.services.instruction(0xe1bbbu);
        s.pop(); s.gp[4] += 8u; return;
    }
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x26cu + s.gp[7], 4)));
    s.xmm[0] = _mm_sub_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x268u + s.gp[7], 4))));
    s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x2c4u + s.gp[3], 4))));
    s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x270u + s.gp[7], 4)));
    s.xmm[0] = _mm_add_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x268u + s.gp[7], 4))));
    s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 0x46a11cu, 4))));
    s.set(0, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
    s.xmm[0] = _mm_sub_ss(s.xmm[0], s.xmm[1]);
    w(s.memory, s.observe, 0xe1bf6u, s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[0])));
    s.set(1, r(s.memory, 0x270u + s.gp[7], 4), 4, 0);
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0);
    w(s.memory, s.observe, 0xe1c02u, s.gp[5], 4, s.reg(1, 4, 0));
    s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe1c07u);
    s.pop(); s.gp[4] += 8u;
}

void ref_18b480(WState &s) {
    s.push(kSite, kResume);
    s.set(1, r(s.memory, 0x4u + s.gp[4], 4), 4, 0);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.flags.minus(s.reg(1, 2, 0), 0xffffffffu, 2);
    if (!s.flags.zf) {
        s.flags.logic(s.reg(1, 2, 0), 2);
        if (s.flags.sf == s.flags.of) {
            s.set(2, r(s.memory, 0x4ecc1cu, 4), 4, 0);
            s.push(0x18b497u, s.reg(6, 4, 0));
            s.set(6, r(s.memory, 0x150u + s.gp[2], 4), 4, 0);
            s.set(1, Word(std::int32_t(std::int16_t(s.reg(1, 2, 0)))), 4, 0);
            s.flags.minus(s.reg(1, 4, 0), s.reg(6, 4, 0), 4);
            s.set(6, s.pop(), 4, 0);
            if (s.flags.sf != s.flags.of) {
                s.set(0, r(s.memory, 0x154u + s.gp[2], 4), 4, 0);
                s.set(1, s.flags.product(s.reg(1, 4, 0), 0xb4u), 4, 0);
                s.set(1, s.flags.plus(s.reg(1, 4, 0), s.reg(0, 4, 0), 4), 4, 0);
                s.set(0, s.reg(1, 4, 0), 4, 0);
            }
        }
    }
    if (s.services.instruction) s.services.instruction(0x18b4b6u);
    s.pop(); s.gp[4] += 4u;
}

void ref_2f30f0(WState &s) {
    s.push(kSite, kResume);
    s.set(0, r(s.memory, 0x4u + s.gp[4], 1), 1, 0);
    w(s.memory, s.observe, 0x2f30f4u, 0x46e468u, 1, s.reg(0, 1, 0));
    if (s.services.instruction) s.services.instruction(0x2f30f9u);
    s.pop();
}

void ref_220200(WState &s) {
    s.push(kSite, kResume);
    s.push(0x220200u, s.reg(1, 4, 0));
    s.xmm[1] = _mm_xor_ps(s.xmm[1], s.xmm[1]);
    s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
    if (!s.flags.cf && !s.flags.zf) {
        w(s.memory, s.observe, 0x220209u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[1])));
    } else {
        s.xmm[2] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
        s.flags.scalar_compare(s.xmm[0], s.xmm[2], false);
        w(s.memory, s.observe, 0x22021bu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[2])));
        if (s.flags.cf || s.flags.zf)
            w(s.memory, s.observe, 0x220222u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
    }
    s.flags.scalar_compare(s.xmm[0], s.xmm[1], false);
    s.xmm[2] = _mm_set_ss(f(r(s.memory, 0x455b0cu, 4)));
    bool fl = (s.flags.cf || s.flags.zf);
    if (!fl) {
        s.fp.push(ext(f(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
        s.fp.push(halo2::native_frame_sound_gain_to_db::fldlg2_hw()); s.fp.status &= ~0x200u;
        std::swap(s.fp.st(0), s.fp.st(1)); s.fp.status &= ~0x200u;
        std::uint16_t st{};
        s.fp.st(1) = halo2::native_frame_sound_gain_to_db::fyl2x_hw(s.fp.st(1), s.fp.st(0), st);
        s.fp.pop(); s.fp.status = std::uint16_t((s.fp.status & ~0x200u) | (st & 0x200u));
        s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a118u, 4))));
        w(s.memory, s.observe, 0x220243u, s.gp[4], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
        s.fp.push(ext(f(r(s.memory, 0x455b0cu, 4)))); s.fp.status &= ~0x200u;
        s.compare_and_pop(s.fp.st(1));
        s.fp.status &= ~0x200u; s.fp.pop();
        if (!s.flags.cf && !s.flags.zf) fl = true;
        else {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
            s.flags.scalar_compare(s.xmm[0], s.xmm[1], false);
            if (!s.flags.cf && !s.flags.zf) s.xmm[0] = s.xmm[1];
        }
    }
    if (fl) s.xmm[0] = s.xmm[2];
    s.flags.scalar_compare(s.xmm[2], s.xmm[0], false);
    w(s.memory, s.observe, 0x220267u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
    if (!s.flags.cf && !s.flags.zf) {
        s.set(0, 0xc2800000u, 4, 0); s.set(1, s.pop(), 4, 0);
        if (s.services.instruction) s.services.instruction(0x220274u);
        s.pop(); return;
    }
    s.flags.scalar_compare(s.xmm[0], s.xmm[1], false);
    if (!s.flags.cf && !s.flags.zf) {
        s.set(0, s.flags.logic(0u, 4), 4, 0); s.set(1, s.pop(), 4, 0);
        if (s.services.instruction) s.services.instruction(0x22027du);
        s.pop(); return;
    }
    s.set(0, r(s.memory, s.gp[4], 4), 4, 0); s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x220282u);
    s.pop();
}

void ref_2e4690(WState &s) {
    s.push(kSite, kResume);
    s.push(0x2e4690u, s.reg(5, 4, 0));
    s.set(5, s.reg(4, 4, 0), 4, 0);
    s.set(0, r(s.memory, 0xcu + s.gp[5], 4), 4, 0);
    s.xmm[0] = v(s.memory, s.gp[0]);
    s.set(0, r(s.memory, 0x8u + s.gp[5], 4), 4, 0);
    s.xmm[1] = v(s.memory, 0x30u + s.gp[0]);
    s.xmm[3] = v(s.memory, 0x20u + s.gp[0]);
    s.xmm[2] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 170);
    s.xmm[3] = _mm_mul_ps(s.xmm[3], s.xmm[2]);
    s.xmm[2] = v(s.memory, 0x10u + s.gp[0]);
    s.xmm[3] = _mm_add_ps(s.xmm[3], s.xmm[1]);
    s.xmm[1] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 85);
    s.xmm[2] = _mm_mul_ps(s.xmm[2], s.xmm[1]);
    s.xmm[1] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 0);
    s.xmm[0] = v(s.memory, s.gp[0]);
    s.xmm[0] = _mm_mul_ps(s.xmm[0], s.xmm[1]);
    s.xmm[0] = _mm_add_ps(s.xmm[0], s.xmm[2]);
    s.xmm[0] = _mm_add_ps(s.xmm[0], s.xmm[3]);
    s.set(4, s.flags.logic(s.reg(4, 4, 0) & 0xfffffff0u, 4), 4, 0);
    vw(s.memory, s.observe, 0x2e46d5u, s.gp[1], s.xmm[0]);
    s.set(4, s.reg(5, 4, 0), 4, 0);
    s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e46dbu);
    s.pop(); s.gp[4] += 8u;
}

void ref_1d7530(WState &s) {
    s.push(kSite, kResume);
    s.set(2, r(s.memory, 0x34u + s.gp[1], 4), 4, 0);
    s.push(0x1d7533u, s.reg(6, 4, 0));
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.reg(2, 4, 0), 4);
    if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
        s.set(6, r(s.memory, 0x30u + s.gp[1], 4), 4, 0);
        s.set(1, s.reg(6, 4, 0), 4, 0);
        do {
            s.flags.minus(r(s.memory, s.gp[1], 4), 0x2001u, 4);
            if (s.flags.zf) {
                s.set(0, r(s.memory, 0x4u + s.gp[6] + s.gp[0] * 8u, 4), 4, 0);
                s.set(6, s.pop(), 4, 0);
                if (s.services.instruction) s.services.instruction(0x1d7559u);
                s.pop(); return;
            }
            s.set(0, s.flags.increment(s.reg(0, 4, 0), 4, false), 4, 0);
            s.set(1, s.flags.plus(s.reg(1, 4, 0), 8u, 4), 4, 0);
            s.flags.minus(s.reg(0, 4, 0), s.reg(2, 4, 0), 4);
        } while (s.flags.sf != s.flags.of);
    }
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1d7553u);
    s.pop();
}

void ref_2834b0(WState &s) {
    s.push(kSite, kResume);
    s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
    s.push(0x2834b3u, s.reg(3, 4, 0));
    s.push(0x2834b4u, s.reg(5, 4, 0));
    s.push(0x2834b5u, s.reg(6, 4, 0));
    s.set(3, s.flags.logic(0u, 4), 4, 0);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.flags.minus(s.reg(2, 4, 0), 0xffffffffu, 4);
    s.push(0x2834bdu, s.reg(7, 4, 0));
    if (s.flags.zf) {
        s.flags.minus(r(s.memory, 0x10u + s.gp[1], 4), 1u, 4);
        w(s.memory, s.observe, 0x2834c4u, 0x4u + s.gp[1], 4, s.reg(3, 4, 0));
        w(s.memory, s.observe, 0x2834c7u, 0x8u + s.gp[1], 4, s.reg(3, 4, 0));
        if (s.flags.zf) w(s.memory, s.observe, 0x2834ccu, 0x1u + s.gp[1], 1, 1u);
    } else {
        w(s.memory, s.observe, 0x2834d2u, 0x8u + s.gp[1], 4,
          s.flags.increment(r(s.memory, 0x8u + s.gp[1], 4), 4, false));
    }
    s.flags.minus(r(s.memory, 0x1u + s.gp[1], 1), s.reg(3, 1, 0), 1);
    if (!s.flags.zf) goto inact;
    s.set(6, r(s.memory, 0xcu + s.gp[1], 4), 4, 0);
    s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
    s.flags.minus(s.reg(2, 4, 0), r(s.memory, 0xcu + s.gp[6], 4), 4);
    if (s.flags.sf == s.flags.of) goto act_done;
    for (;;) {
        s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
        s.set(7, r(s.memory, 0x8u + s.gp[6], 4), 4, 0);
        s.set(7, r(s.memory, s.gp[7] + s.gp[2] * 4u, 4), 4, 0);
        s.set(5, r(s.memory, 0x8u + s.gp[1], 4), 4, 0);
        s.flags.minus(s.reg(5, 4, 0), r(s.memory, 0x40u + s.gp[7], 4), 4);
        if (s.flags.sf != s.flags.of) { s.set(0, 1u, 1, 0); goto after_act; }
        s.set(2, s.flags.increment(s.reg(2, 4, 0), 4, false), 4, 0);
        w(s.memory, s.observe, 0x2834f7u, 0x4u + s.gp[1], 4, s.reg(2, 4, 0));
        w(s.memory, s.observe, 0x2834fau, 0x8u + s.gp[1], 4, s.reg(3, 4, 0));
        s.set(2, r(s.memory, 0xcu + s.gp[1], 4), 4, 0);
        s.set(7, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
        s.flags.minus(s.reg(7, 4, 0), r(s.memory, 0xcu + s.gp[2], 4), 4);
        if (s.flags.sf == s.flags.of) break;
    }
act_done:
    w(s.memory, s.observe, 0x283508u, 0x1u + s.gp[1], 1, 1u);
    w(s.memory, s.observe, 0x28350cu, 0x4u + s.gp[1], 4, s.reg(3, 4, 0));
    w(s.memory, s.observe, 0x28350fu, 0x8u + s.gp[1], 4, s.reg(3, 4, 0));
after_act:
    s.flags.minus(r(s.memory, 0x1u + s.gp[1], 1), s.reg(3, 1, 0), 1);
    if (s.flags.zf) goto ret62;
inact:
    s.set(2, r(s.memory, 0x10u + s.gp[1], 4), 4, 0);
    s.flags.minus(s.reg(2, 4, 0), 2u, 4);
    if (!s.flags.zf) {
        s.flags.minus(s.reg(2, 4, 0), 1u, 4);
        if (!s.flags.zf) goto ret62;
    }
    s.set(6, r(s.memory, 0xcu + s.gp[1], 4), 4, 0);
    s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
    s.flags.minus(s.reg(2, 4, 0), r(s.memory, 0x18u + s.gp[6], 4), 4);
    if (s.flags.sf == s.flags.of) goto ret62;
    for (;;) {
        s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
        s.set(7, r(s.memory, 0x14u + s.gp[6], 4), 4, 0);
        s.set(7, r(s.memory, s.gp[7] + s.gp[2] * 4u, 4), 4, 0);
        s.set(5, r(s.memory, 0x8u + s.gp[1], 4), 4, 0);
        s.flags.minus(s.reg(5, 4, 0), r(s.memory, 0x40u + s.gp[7], 4), 4);
        if (s.flags.sf != s.flags.of) { s.set(0, 1u, 1, 0); goto ret62; }
        s.set(2, s.flags.increment(s.reg(2, 4, 0), 4, false), 4, 0);
        w(s.memory, s.observe, 0x283542u, 0x4u + s.gp[1], 4, s.reg(2, 4, 0));
        w(s.memory, s.observe, 0x283545u, 0x8u + s.gp[1], 4, s.reg(3, 4, 0));
        s.set(2, r(s.memory, 0xcu + s.gp[1], 4), 4, 0);
        s.set(7, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
        s.flags.minus(s.reg(7, 4, 0), r(s.memory, 0x18u + s.gp[2], 4), 4);
        if (s.flags.sf == s.flags.of) {
            s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0);
            s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
            if (s.services.instruction) s.services.instruction(0x283557u);
            s.pop(); return;
        }
    }
ret62:
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0);
    s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x283562u);
    s.pop();
}

void ref_31c450(WState &s) {
    s.push(kSite, kResume);
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 8u, 4), 4, 0);
    s.push(0x31c453u, s.reg(3, 4, 0));
    s.push(0x31c454u, s.reg(5, 4, 0));
    s.push(0x31c455u, s.reg(6, 4, 0));
    s.set(6, r(s.memory, 0x34u + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.reg(6, 4, 0), 4);
    s.push(0x31c45du, s.reg(7, 4, 0));
    if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
        s.set(7, r(s.memory, 0x30u + s.gp[1], 4), 4, 0);
        s.set(3, r(s.memory, 0x20u + s.gp[4], 4), 4, 0);
        s.set(2, s.reg(7, 4, 0), 4, 0);
        do {
            s.flags.minus(r(s.memory, s.gp[2], 4), s.reg(3, 4, 0), 4);
            if (s.flags.zf) goto hit;
            s.set(0, s.flags.increment(s.reg(0, 4, 0), 4, false), 4, 0);
            s.set(2, s.flags.plus(s.reg(2, 4, 0), 8u, 4), 4, 0);
            s.flags.minus(s.reg(0, 4, 0), s.reg(6, 4, 0), 4);
        } while (s.flags.sf != s.flags.of);
    }
    s.set(0, r(s.memory, 0x1cu + s.gp[4], 4), 4, 0);
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0); s.set(5, s.pop(), 4, 0);
    w(s.memory, s.observe, 0x31c483u, s.gp[0], 4, 0u);
    s.set(3, s.pop(), 4, 0);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 8u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x31c48du);
    s.pop(); s.gp[4] += 8u; return;
hit:
    s.set(5, r(s.memory, 0x34u + s.gp[1], 4), 4, 0);
    s.set(2, r(s.memory, s.gp[7] + s.gp[0] * 8u, 4), 4, 0);
    s.set(7, r(s.memory, 0x4u + s.gp[7] + s.gp[0] * 8u, 4), 4, 0);
    s.set(5, s.flags.increment(s.reg(5, 4, 0), 4, true), 4, 0);
    s.set(6, s.reg(5, 4, 0), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), s.reg(6, 4, 0), 4);
    w(s.memory, s.observe, 0x31c49fu, 0x10u + s.gp[4], 4, s.reg(2, 4, 0));
    w(s.memory, s.observe, 0x31c4a3u, 0x34u + s.gp[1], 4, s.reg(5, 4, 0));
    s.set(2, s.reg(0, 4, 0), 4, 0);
    if (s.flags.sf != s.flags.of) {
        do {
            s.set(0, r(s.memory, 0x30u + s.gp[1], 4), 4, 0);
            s.set(6, r(s.memory, 0x8u + s.gp[0] + s.gp[2] * 8u, 4), 4, 0);
            s.set(0, s.gp[0] + s.gp[2] * 8u, 4, 0);
            w(s.memory, s.observe, 0x31c4bau, s.gp[0], 4, s.reg(6, 4, 0));
            s.set(6, r(s.memory, 0xcu + s.gp[0], 4), 4, 0);
            w(s.memory, s.observe, 0x31c4bfu, 0x4u + s.gp[0], 4, s.reg(6, 4, 0));
            s.set(0, r(s.memory, 0x34u + s.gp[1], 4), 4, 0);
            s.set(2, s.flags.increment(s.reg(2, 4, 0), 4, false), 4, 0);
            s.flags.minus(s.reg(2, 4, 0), s.reg(0, 4, 0), 4);
        } while (s.flags.sf != s.flags.of);
    }
    s.set(0, r(s.memory, 0x1cu + s.gp[4], 4), 4, 0);
    w(s.memory, s.observe, 0x31c4ceu, s.gp[0], 4, s.reg(7, 4, 0));
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0);
    s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 8u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x31c4d7u);
    s.pop(); s.gp[4] += 8u;
}

void ref_06a890(WState &s) {
    s.push(kSite, kResume);
    s.set(1, r(s.memory, 0x4u + s.gp[6], 4), 4, 0);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.flags.logic(s.reg(1, 4, 0), 4);
    if (s.flags.sf == s.flags.of) {
        s.push(0x6a899u, s.reg(3, 4, 0));
        for (;;) {
            s.set(1, r(s.memory, 0x4u + s.gp[6], 4), 4, 0);
            s.flags.minus(s.reg(1, 4, 0), 0xfu, 4);
            if (s.flags.sf == s.flags.of) { s.set(3, s.pop(), 4, 0); break; }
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
                if (s.services.instruction) s.services.instruction(0x6a8cau);
                s.pop(); s.gp[4] += 4u; return;
            }
        }
    }
    if (s.services.instruction) s.services.instruction(0x6a8d6u);
    s.pop(); s.gp[4] += 4u;
}

void ref_19dc50(WState &s) {
    s.push(kSite, kResume);
    s.push(0x19dc50u, s.reg(3, 4, 0));
    s.push(0x19dc51u, s.reg(5, 4, 0));
    s.push(0x19dc52u, s.reg(6, 4, 0));
    s.set(0, s.flags.logic(s.reg(0, 4, 0) | 0xffffffffu, 4), 4, 0);
    s.set(3, s.flags.logic(0u, 4), 4, 0);
    s.push(0x19dc58u, s.reg(7, 4, 0));
    s.set(2, s.flags.plus(s.reg(2, 4, 0), 0xdc24u, 4), 4, 0);
    for (;;) {
        s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
        if (!s.flags.zf) break;
        s.set(1, r(s.memory, 0x6u + s.gp[2], 1), 1, 0);
        s.flags.logic(s.reg(1, 1, 0), 1);
        if (!s.flags.zf) {
            s.set(7, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
            s.set(1, 3u, 4, 0);
            s.set(6, s.reg(2, 4, 0), 4, 0);
            s.set(5, s.flags.logic(0u, 4), 4, 0);
            while (s.gp[1]) {
                s.flags.minus(r(s.memory, s.gp[6], 2), r(s.memory, s.gp[7], 2), 2);
                const Word d = (s.other_flags & 1024u) ? 4294967294u : 2u;
                s.gp[6] += d; s.gp[7] += d; --s.gp[1];
                if (!s.flags.zf) break;
            }
            if (s.flags.zf) s.set(0, s.reg(3, 4, 0), 4, 0);
        }
        s.set(3, s.flags.increment(s.reg(3, 4, 0), 4, false), 4, 0);
        s.set(2, s.flags.plus(s.reg(2, 4, 0), 0xbu, 4), 4, 0);
        s.flags.minus(s.reg(3, 4, 0), 0x10u, 4);
        if (!s.flags.cf) break;
    }
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0);
    s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x19dc8du);
    s.pop(); s.gp[4] += 4u;
}

void ref_1ce5d0(WState &s) {
    s.push(kSite, kResume);
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
    s.set(0, s.reg(1, 4, 0), 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) | 0xffffffffu, 4), 4, 0);
    w(s.memory, s.observe, 0x1ce5d8u, 0x4u + s.gp[0], 2, s.reg(1, 2, 0));
    w(s.memory, s.observe, 0x1ce5dcu, 0x6u + s.gp[0], 2, s.reg(1, 2, 0));
    s.set(2, s.flags.logic(0u, 4), 4, 0);
    w(s.memory, s.observe, 0x1ce5e2u, s.gp[0], 4, s.reg(1, 4, 0));
    w(s.memory, s.observe, 0x1ce5e4u, 0x4u + s.gp[0], 2, s.reg(1, 2, 0));
    w(s.memory, s.observe, 0x1ce5e8u, 0x6u + s.gp[0], 2, s.reg(1, 2, 0));
    w(s.memory, s.observe, 0x1ce5ecu, 0x1cu + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[0])));
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
    w(s.memory, s.observe, 0x1ce5f9u, 0x10u + s.gp[0], 1, s.reg(2, 1, 0));
    w(s.memory, s.observe, 0x1ce5fcu, 0x11u + s.gp[0], 1, s.reg(2, 1, 0));
    w(s.memory, s.observe, 0x1ce5ffu, 0x12u + s.gp[0], 2, s.reg(2, 2, 0));
    w(s.memory, s.observe, 0x1ce603u, 0x18u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[0])));
    w(s.memory, s.observe, 0x1ce608u, 0x14u + s.gp[0], 2, s.reg(2, 2, 0));
    w(s.memory, s.observe, 0x1ce60cu, 0x16u + s.gp[0], 2, s.reg(2, 2, 0));
    w(s.memory, s.observe, 0x1ce610u, 0x8u + s.gp[0], 4, s.reg(1, 4, 0));
    w(s.memory, s.observe, 0x1ce613u, 0xeu + s.gp[0], 2, s.reg(1, 2, 0));
    w(s.memory, s.observe, 0x1ce617u, 0xcu + s.gp[0], 1, s.reg(1, 1, 0));
    w(s.memory, s.observe, 0x1ce61au, 0xdu + s.gp[0], 1, s.reg(1, 1, 0));
    if (s.services.instruction) s.services.instruction(0x1ce61du);
    s.pop();
}

void ref_11e060(WState &s) {
    s.push(kSite, kResume);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.set(1, s.flags.logic(0u, 4), 4, 0);
    s.flags.minus(s.reg(2, 4, 0), 3u, 4);
    if (s.flags.cf || s.flags.zf) {
        const Word jt = r(s.memory, 0x11e09cu + s.gp[2] * 4u, 4);
        if (jt == 0x11e070u) s.set(1, s.flags.logic(0u, 4), 4, 0);
        else s.set(1, 1u, 4, 0);
    }
    s.set(2, r(s.memory, 0x2a8u + s.gp[6], 4), 4, 0);
    s.flags.minus(s.reg(1, 4, 0), s.reg(2, 4, 0), 4);
    if (s.flags.sf != s.flags.of) {
        s.set(0, r(s.memory, 0x2acu + s.gp[6], 4), 4, 0);
        s.set(1, s.flags.shift(s.reg(1, 4, 0), 4u, 4), 4, 0);
        s.set(1, s.flags.plus(s.reg(1, 4, 0), s.reg(0, 4, 0), 4), 4, 0);
        s.set(0, s.reg(1, 4, 0), 4, 0);
        if (s.services.instruction) s.services.instruction(0x11e090u);
        s.pop(); return;
    }
    s.flags.logic(s.reg(2, 4, 0), 4);
    if (!s.flags.zf && (s.flags.sf == s.flags.of)) s.set(0, r(s.memory, 0x2acu + s.gp[6], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x11e09bu);
    s.pop();
}

void ref_108b60(WState &s) {
    s.push(kSite, kResume);
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.set(1, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.push(0x108b77u, s.reg(6, 4, 0));
    s.set(6, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.set(0, r(s.memory, s.gp[6], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.flags.shift(s.reg(0, 4, 0), 4u, 4), 4, 0);
    s.set(2, r(s.memory, 0x8u + s.gp[0] + s.gp[1], 4), 4, 0);
    s.set(1, Word(std::int32_t(std::int16_t(r(s.memory, 0x8u + s.gp[4], 2)))), 4, 0);
    s.set(0, r(s.memory, 0x2ccu + s.gp[2], 4), 4, 0);
    s.set(1, s.flags.shift(s.reg(1, 4, 0), 6u, 4), 4, 0);
    s.set(1, s.flags.plus(s.reg(1, 4, 0), s.reg(0, 4, 0), 4), 4, 0);
    s.set(1, r(s.memory, 0xau + s.gp[1], 2), 2, 0);
    s.flags.minus(s.reg(1, 2, 0), 0xffffffffu, 2);
    s.set(0, 1u, 1, 0);
    if (!s.flags.zf) {
        s.push(0x108ba6u, s.reg(7, 4, 0));
        s.set(7, r(s.memory, 0x2d0u + s.gp[2], 4), 4, 0);
        s.set(1, Word(std::int32_t(std::int16_t(s.reg(1, 2, 0)))), 4, 0);
        s.flags.minus(s.reg(1, 4, 0), s.reg(7, 4, 0), 4);
        s.set(7, s.pop(), 4, 0);
        if (s.flags.sf != s.flags.of) {
            s.set(1, s.flags.product(s.reg(1, 4, 0), 0x34u), 4, 0);
            s.set(2, r(s.memory, 0x1a5u + s.gp[1] + s.gp[6], 1), 1, 0);
            s.flags.logic(s.reg(2, 1, 0), 1);
            if (!s.flags.zf) s.set(0, s.flags.logic(0u, 1), 1, 0);
        }
    }
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x184u + s.gp[6], 4)));
    s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4))), false);
    s.set(6, s.pop(), 4, 0);
    if (!s.flags.cf) s.set(0, s.flags.logic(0u, 1), 1, 0);
    if (s.services.instruction) s.services.instruction(0x108bd9u);
    s.pop(); s.gp[4] += 4u;
}

int total_diff = 0, total_refusal = 0;

template<class ScopeT, class RefFn, class TransferFn, class SetupFn>
bool run_diff(const char *name, int iters, std::mt19937 &rng,
              SetupFn &&setup, RefFn &&ref_fn, TransferFn &&xfer_fn,
              Word check_base, std::size_t check_len) {
    for (int i = 0; i < iters; ++i) {
        Harness hr, hd;
        hr.init_services(); hd.init_services();
        hr.mount(stack, 0x2000u, 0xa5u); hd.mount(stack, 0x2000u, 0xa5u);
        const Word sp = stack + 0x1000u;
        Abi abi = make_random_abi(rng, sp);
        setup(hr, hd, abi, i);
        auto sr = hr.make_state(abi);
        auto sd = hd.make_state(abi);
        ref_fn(sr);
        {
            ScopeT scope(hd.owner(), hd.services, hd);
            auto port = make_port(sd, hd);
            if (!xfer_fn(port)) {
                std::fprintf(stderr, "FAIL %s iter=%d unexpectedly declined\n", name, i);
                return false;
            }
            sd.gp = port.gp;
            sd.flags = port.flags;
        }
        const Abi ar = sr.save(), ad = sd.save();
        if (!abis_equal(ar, ad, name, i)) return false;
        if (hr.pc != hd.pc) {
            std::fprintf(stderr, "FAIL %s iter=%d pc mismatch: ref=0x%x dir=0x%x\n", name, i, hr.pc, hd.pc);
            return false;
        }
        if (!bytes_equal(hr.read_bytes(stack + 0xf80u, 0x100u), hd.read_bytes(stack + 0xf80u, 0x100u), name, "stack", i))
            return false;
        if (check_len && !bytes_equal(hr.read_bytes(check_base, check_len), hd.read_bytes(check_base, check_len), name, "heap", i))
            return false;
        ++total_diff;
    }
    return true;
}

template<class ScopeT, class TransferFn, class SetupFn>
bool run_refusal(const char *name, std::mt19937 &rng, SetupFn &&setup, TransferFn &&xfer_fn,
                 Word check_base, std::size_t check_len) {
    Harness hd;
    hd.init_services();
    hd.mount(stack, 0x2000u, 0x5au);
    const Word sp = stack + 0x1000u;
    Abi abi = make_random_abi(rng, sp);
    setup(hd, abi);
    const auto before_stack = hd.read_bytes(stack + 0xf80u, 0x100u);
    const auto before_heap = check_len ? hd.read_bytes(check_base, check_len) : std::vector<std::byte>{};
    auto sd = hd.make_state(abi);
    const Word before_pc = hd.pc;
    {
        ScopeT scope(hd.owner(), hd.services, hd);
        auto port = make_port(sd, hd);
        if (xfer_fn(port)) {
            std::fprintf(stderr, "FAIL refusal %s unexpectedly accepted\n", name);
            return false;
        }
    }
    if (!abis_equal(abi, sd.save(), name, -1) || hd.pc != before_pc ||
        before_stack != hd.read_bytes(stack + 0xf80u, 0x100u) ||
        (check_len && before_heap != hd.read_bytes(check_base, check_len))) {
        std::fprintf(stderr, "FAIL refusal %s mutated state/memory on decline\n", name);
        return false;
    }
    ++total_refusal;
    return true;
}

} // namespace

int main() {
    std::mt19937 rng(0x20261223u);
    constexpr Word kHeap = 0x300000u;
    constexpr Word kGlob = 0x4ec000u;
    constexpr Word kConst = 0x46a000u;
    constexpr Word kConst2 = 0x455000u;
    constexpr Word kDef = 0x473000u;
    constexpr Word kNet = 0x4dc000u;

    // 1. 0x0d8c20 object_damage_owner_lookup
    if (!run_diff<halo2::native_frame_object_damage_owner_lookup::Scope<Harness>>(
            "0x0d8c20", 160, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word sp = abi.gp[4];
                const Word tbl = kHeap + 0x100u, arr = kHeap + 0x200u;
                const Word obj0 = kHeap + 0x400u, obj1 = kHeap + 0x800u;
                const Word defobj = kHeap + 0xc00u, out = kHeap + 0xd00u;
                const Word mode = Word(i % 5);
                const Word handle = (mode == 0u) ? 0xffffffffu : (0x00010000u | 0u);
                const std::uint8_t kind0 = (mode == 1u) ? 4u : 0u; // bit 0..1 vs non-unit
                const Word parent0 = (mode == 2u) ? (0x00020000u | 1u) : 0xffffffffu;
                const Word f12c = (mode == 3u) ? 0xffffffffu : 0x11223344u;
                const Word f13c = (mode == 3u) ? 0xffffffffu : 0x55667788u;
                const Word w0 = rng(), w1 = rng(), w2 = rng(), w3 = rng();
                const std::uint16_t s0 = std::uint16_t(rng()), s1 = std::uint16_t(rng());
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x2000u, 0xccu);
                    h->mount(kGlob, 0x1000u);
                    h->mount(kDef, 0x1000u);
                    h->write32(0x4ecbd0u, tbl);
                    h->write32(0x473980u, defobj);
                    h->write32(tbl + 0x44u, arr);
                    h->write32(arr + 8u, obj0);
                    h->write32(arr + 12u + 8u, obj1);
                    h->write8(obj0 + 0xaau, kind0);
                    h->write32(obj0 + 0x248u, parent0);
                    h->write32(obj0 + 0x12cu, f12c);
                    h->write32(obj0 + 0x13cu, f13c);
                    h->write16(obj0 + 0x138u, s0);
                    h->write32(obj0 + 0xc4u, w0);
                    h->write32(obj0 + 0xc8u, w1);
                    h->write16(obj0 + 0xc2u, s1);
                    h->write8(obj1 + 0xaau, 1u);
                    h->write32(obj1 + 0x248u, 0xffffffffu);
                    h->write32(obj1 + 0x12cu, w2);
                    h->write32(obj1 + 0x13cu, w3);
                    h->write16(obj1 + 0x138u, s0);
                    h->write32(defobj + 0u, w0);
                    h->write32(defobj + 4u, w1);
                    h->write32(defobj + 8u, w2);
                    h->write32(sp, handle);
                    h->write32(sp + 4u, out);
                }
            },
            ref_0d8c20,
            [](Port &p) { return halo2::native_frame_object_damage_owner_lookup::transfer_port(p, kSite, kResume); },
            kHeap + 0xd00u, 16u)) return 1;

    // Refusal #1: cycle in parent chain
    if (!run_refusal<halo2::native_frame_object_damage_owner_lookup::Scope<Harness>>(
            "0x0d8c20_cycle", rng,
            [&](Harness &h, Abi &abi) {
                const Word tbl = kHeap + 0x100u, arr = kHeap + 0x200u, obj0 = kHeap + 0x400u;
                h.mount(kHeap, 0x1000u); h.mount(kGlob, 0x1000u);
                h.write32(0x4ecbd0u, tbl); h.write32(tbl + 0x44u, arr);
                h.write32(arr + 8u, obj0); h.write8(obj0 + 0xaau, 0u);
                h.write32(obj0 + 0x248u, 0u); // self-parent cycle!
                h.write32(abi.gp[4], 0u); h.write32(abi.gp[4] + 4u, kHeap + 0x800u);
            },
            [](Port &p) { return halo2::native_frame_object_damage_owner_lookup::transfer_port(p, kSite, kResume); },
            kHeap + 0x800u, 16u)) return 1;

    // 2. 0x1509b0 unit_controlling_player_lookup
    if (!run_diff<halo2::native_frame_unit_controlling_player_lookup::Scope<Harness>>(
            "0x1509b0", 160, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word tbl = kHeap + 0x100u, arr = kHeap + 0x200u, obj = kHeap + 0x600u;
                const Word mode = Word(i % 6);
                const std::uint16_t salt = (mode == 2u) ? 0u : 0x1234u;
                const Word datum = (mode == 0u) ? 0xffffffffu
                                 : (mode == 1u) ? 0x12340010u // out of bounds
                                 : (mode == 3u) ? 0x56780002u // salt mismatch
                                 : 0x12340002u;
                const std::uint8_t kind = (mode == 4u) ? 5u : 1u; // mask 3 rejects 5, accepts 0/1
                const Word ctrl = rng();
                abi.gp[0] = datum;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u); h->mount(kGlob, 0x1000u);
                    h->write32(0x4ecbd0u, tbl);
                    h->write32(tbl + 0x38u, 8u);
                    h->write32(tbl + 0x24u, 12u);
                    h->write32(tbl + 0x44u, arr);
                    h->write16(arr + 2u * 12u, salt);
                    h->write8(arr + 2u * 12u + 3u, kind);
                    h->write32(arr + 2u * 12u + 8u, (mode == 5u) ? 0u : obj);
                    h->write32(obj + 0x13cu, ctrl);
                }
            },
            ref_1509b0,
            [](Port &p) { return halo2::native_frame_unit_controlling_player_lookup::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // 3. 0x0b9770 object_velocity_set
    if (!run_diff<halo2::native_frame_object_velocity_set::Scope<Harness>>(
            "0x0b9770", 160, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word tbl = kHeap + 0x100u, arr = kHeap + 0x200u, obj = kHeap + 0x400u;
                const Word lin = kHeap + 0x700u, ang = kHeap + 0x720u;
                const Word net = kHeap + 0x800u, world = kHeap + 0x1000u, sarr = kHeap + 0x4000u;
                const bool has_lin = (i & 1) != 0;
                const bool has_ang = (i & 2) != 0;
                const std::uint8_t suppress = (i & 4) ? 1u : 0u;
                const Word mode = (i % 3 == 0) ? 4u : 2u;
                const Word phys_h = (i % 5 == 0) ? 0xffffffffu : 0x00010003u;
                const std::uint8_t sflags = (i & 8) ? 4u : 0u;
                abi.gp[0] = 0x00010001u;
                abi.gp[1] = has_lin ? lin : 0u;
                abi.gp[7] = has_ang ? ang : 0u;
                const Word v0 = rng(), v1 = rng(), v2 = rng(), v3 = rng(), v4 = rng(), v5 = rng(), init_mask = rng();
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x5000u); h->mount(kGlob, 0x1000u); h->mount(kNet, 0x1000u);
                    h->write32(0x4ecbd0u, tbl); h->write32(tbl + 0x44u, arr);
                    h->write32(arr + 12u + 8u, obj);
                    h->write32(obj + 0xd4u, phys_h);
                    h->write32(lin, v0); h->write32(lin + 4u, v1); h->write32(lin + 8u, v2);
                    h->write32(ang, v3); h->write32(ang + 4u, v4); h->write32(ang + 8u, v5);
                    h->write32(0x4dc04cu, net);
                    h->write32(net + 8u, mode);
                    h->write32(net + 4u, world);
                    h->write32(world + 0x20a4u, sarr);
                    h->write8(sarr + 0x44u + 3u * 8u, sflags);
                    h->write32(world + 0x2098u + 0x14u + 3u * 36u + 0xcu, init_mask);
                    h->write8(abi.gp[4], suppress);
                }
            },
            ref_0b9770,
            [](Port &p) { return halo2::native_frame_object_velocity_set::transfer_port(p, kSite, kResume); },
            kHeap + 0x400u, 0x3000u)) return 1;

    // Refusal #2: site == 0x1101d0u observer guard
    if (!run_refusal<halo2::native_frame_object_velocity_set::Scope<Harness>>(
            "0x0b9770_site_guard", rng,
            [&](Harness &h, Abi &abi) {
                h.mount(kHeap, 0x1000u); h.mount(kGlob, 0x1000u);
                h.write32(0x4ecbd0u, kHeap + 0x100u);
                h.write32(kHeap + 0x144u, kHeap + 0x200u);
                h.write32(kHeap + 0x208u, kHeap + 0x400u);
                abi.gp[0] = 0u; abi.gp[1] = 0u; abi.gp[7] = 0u;
                h.write8(abi.gp[4], 1u);
            },
            [](Port &p) { return halo2::native_frame_object_velocity_set::transfer_port(p, 0x1101d0u, 0x1101d5u); },
            0u, 0u)) return 1;

    // 4. 0x0d3750 vehicle_effect_ratio
    if (!run_diff<halo2::native_frame_vehicle_effect_ratio::Scope<Harness>>(
            "0x0d3750", 160, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word tbl = kHeap + 0x100u, arr = kHeap + 0x200u, obj = kHeap + 0x400u;
                const Word tags = kHeap + 0x800u, tag = kHeap + 0xa00u;
                const float f334 = (i % 5 == 0) ? -0.5f : (i % 5 == 1) ? 0.0f : 0.25f * float((i % 7) + 1);
                const float f338 = (i % 3 == 0) ? 0.0f : 0.5f;
                const float f1d4 = 1.0f, f1dc = 2.0f;
                abi.gp[0] = 0x00010002u;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u); h->mount(kGlob, 0x5000u); h->mount(kConst, 0x1000u);
                    h->write32(0x4ecbd0u, tbl); h->write32(tbl + 0x44u, arr);
                    h->write32(arr + 2u * 12u + 8u, obj);
                    h->write32(obj, 0x00030001u);
                    h->writef(obj + 0x334u, f334);
                    h->writef(obj + 0x338u, f338);
                    h->write32(0x4f0414u, tags);
                    h->write32(tags + 1u * 16u + 8u, tag);
                    h->writef(tag + 0x1d4u, f1d4);
                    h->writef(tag + 0x1dcu, f1dc);
                    h->writef(0x46a0d0u, 1.0f);
                }
            },
            ref_0d3750,
            [](Port &p) { return halo2::native_frame_vehicle_effect_ratio::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // 5. 0x0e1b40 object_bounding_height_get
    if (!run_diff<halo2::native_frame_object_bounding_height_get::Scope<Harness>>(
            "0x0e1b40", 160, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word tbl = kHeap + 0x100u, arr = kHeap + 0x200u, obj = kHeap + 0x400u;
                const Word tags = kHeap + 0x800u, tag = kHeap + 0xa00u;
                const Word out_pos = kHeap + 0xe00u, out_rad = kHeap + 0xe20u, out_h = kHeap + 0xe30u;
                const Word flags = Word(i & 3);
                const float px = -1.5f + float(i % 5), py = 2.25f, pz = 0.5f * float(i % 4);
                const float c268 = 0.75f, c26c = 1.9f, c270 = 0.35f, c2c4 = 0.4f;
                abi.gp[0] = 0x00010001u;
                abi.gp[1] = out_pos;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u); h->mount(kGlob, 0x5000u); h->mount(kConst, 0x1000u);
                    h->write32(0x4ecbd0u, tbl); h->write32(tbl + 0x44u, arr);
                    h->write32(arr + 12u + 8u, obj);
                    h->write32(obj, 0x00010002u);
                    h->write32(obj + 0x14u, 0xffffffffu);
                    h->writef(obj + 0x64u, px); h->writef(obj + 0x68u, py); h->writef(obj + 0x6cu, pz);
                    h->writef(obj + 0x2c4u, c2c4);
                    h->write32(0x4f0414u, tags);
                    h->write32(tags + 2u * 16u + 8u, tag);
                    h->write32(tag + 0x264u, flags);
                    h->writef(tag + 0x268u, c268); h->writef(tag + 0x26cu, c26c); h->writef(tag + 0x270u, c270);
                    h->writef(0x46a11cu, 2.0f);
                    h->write32(abi.gp[4], out_rad);
                    h->write32(abi.gp[4] + 4u, out_h);
                }
            },
            ref_0e1b40,
            [](Port &p) { return halo2::native_frame_object_bounding_height_get::transfer_port(p, kSite, kResume); },
            kHeap + 0xe00u, 0x40u)) return 1;

    // Refusal #3: 0x0e1b40 attached object (parent != -1)
    if (!run_refusal<halo2::native_frame_object_bounding_height_get::Scope<Harness>>(
            "0x0e1b40_attached", rng,
            [&](Harness &h, Abi &abi) {
                const Word tbl = kHeap + 0x100u, arr = kHeap + 0x200u, obj = kHeap + 0x400u;
                h.mount(kHeap, 0x1000u); h.mount(kGlob, 0x5000u);
                h.write32(0x4ecbd0u, tbl); h.write32(tbl + 0x44u, arr);
                h.write32(arr + 8u, obj); h.write32(obj + 0x14u, 0x00010002u);
                abi.gp[0] = 0u; abi.gp[1] = kHeap + 0xe00u;
                h.write32(abi.gp[4], kHeap + 0xe20u); h.write32(abi.gp[4] + 4u, kHeap + 0xe30u);
            },
            [](Port &p) { return halo2::native_frame_object_bounding_height_get::transfer_port(p, kSite, kResume); },
            kHeap + 0xe00u, 0x40u)) return 1;

    // 6. 0x18b480 damage_material_lookup
    if (!run_diff<halo2::native_frame_damage_material_lookup::Scope<Harness>>(
            "0x18b480", 140, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word gptr = kHeap + 0x200u;
                const Word base = 0x200000u;
                const std::int16_t arg = (i % 5 == 0) ? -1 : (i % 5 == 1) ? -5 : (i % 5 == 2) ? 20 : std::int16_t(i % 10);
                const Word arg_w = Word(std::uint16_t(arg)) | (rng() & 0xffff0000u);
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u); h->mount(kGlob, 0x1000u);
                    h->write32(0x4ecc1cu, gptr);
                    h->write32(gptr + 0x150u, 10u);
                    h->write32(gptr + 0x154u, base);
                    h->write32(abi.gp[4], arg_w);
                }
            },
            ref_18b480,
            [](Port &p) { return halo2::native_frame_damage_material_lookup::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // 7. 0x2f30f0 havok_flag_byte_set
    if (!run_diff<halo2::native_frame_havok_flag_byte_set::Scope<Harness>>(
            "0x2f30f0", 120, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int) {
                const std::uint8_t val = std::uint8_t(rng());
                for (auto *h : {&hr, &hd}) {
                    h->mount(0x46e000u, 0x1000u, 0x33u);
                    h->write8(abi.gp[4], val);
                }
            },
            ref_2f30f0,
            [](Port &p) { return halo2::native_frame_havok_flag_byte_set::transfer_port(p, kSite, kResume); },
            0x46e460u, 16u)) return 1;

    // 8. 0x220200 sound_gain_to_db
    if (!run_diff<halo2::native_frame_sound_gain_to_db::Scope<Harness>>(
            "0x220200", 160, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const float gains[] = {-1.0f, 0.0f, 1e-6f, 0.0001f, 0.01f, 0.25f, 0.5f, 0.99f, 1.0f, 2.5f};
                const float g = (i < 10) ? gains[i] : (float(rng() & 0xffffu) / 32768.0f - 0.1f);
                abi.xmm[0][0] = std::bit_cast<Word>(g);
                for (auto *h : {&hr, &hd}) {
                    h->mount(kConst, 0x1000u); h->mount(kConst2, 0x1000u);
                    h->writef(0x46a0d0u, 1.0f);
                    h->writef(0x455b0cu, -64.0f);
                    h->writef(0x46a118u, 20.0f);
                }
            },
            ref_220200,
            [](Port &p) { return halo2::native_frame_sound_gain_to_db::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // 9. 0x2e4690 havok_transform_point
    if (!run_diff<halo2::native_frame_havok_transform_point::Scope<Harness>>(
            "0x2e4690", 140, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int) {
                const Word mat = kHeap + 0x100u, vec = kHeap + 0x200u, dst = kHeap + 0x300u;
                abi.gp[1] = dst;
                std::array<float, 16> m{};
                std::array<float, 4> vv{};
                for (float &x : m) x = float(int(rng() % 200) - 100) * 0.125f;
                for (float &x : vv) x = float(int(rng() % 200) - 100) * 0.25f;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u);
                    for (unsigned k = 0; k < 16u; ++k) h->writef(mat + k * 4u, m[k]);
                    for (unsigned k = 0; k < 4u; ++k) h->writef(vec + k * 4u, vv[k]);
                    h->write32(abi.gp[4], mat);
                    h->write32(abi.gp[4] + 4u, vec);
                }
            },
            ref_2e4690,
            [](Port &p) { return halo2::native_frame_havok_transform_point::transfer_port(p, kSite, kResume); },
            kHeap + 0x300u, 16u)) return 1;

    // 10. 0x1d7530 havok_property_find_2001
    if (!run_diff<halo2::native_frame_havok_property_find_2001::Scope<Harness>>(
            "0x1d7530", 140, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word self = kHeap + 0x100u, arr = kHeap + 0x200u;
                const int cnt = (i % 5 == 0) ? 0 : (i % 5 == 1) ? -2 : (i % 7) + 1;
                const int match = (i % 3 == 0 && cnt > 0) ? (i % cnt) : -1;
                std::vector<std::pair<Word, Word>> pairs;
                for (int k = 0; k < (cnt > 0 ? cnt : 0); ++k)
                    pairs.push_back({k == match ? 0x2001u : (0x1000u + Word(k)), rng()});
                abi.gp[1] = self;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u);
                    h->write32(self + 0x30u, arr);
                    h->write32(self + 0x34u, Word(cnt));
                    for (std::size_t k = 0; k < pairs.size(); ++k) {
                        h->write32(arr + Word(k) * 8u, pairs[k].first);
                        h->write32(arr + Word(k) * 8u + 4u, pairs[k].second);
                    }
                }
            },
            ref_1d7530,
            [](Port &p) { return halo2::native_frame_havok_property_find_2001::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // 11. 0x2834b0 havok_world_island_iter_next
    if (!run_diff<halo2::native_frame_havok_world_island_iter_next::Scope<Harness>>(
            "0x2834b0", 160, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word it = kHeap + 0x100u, world = kHeap + 0x200u;
                const Word act_arr = kHeap + 0x300u, inact_arr = kHeap + 0x400u;
                const Word isl0 = kHeap + 0x500u, isl1 = kHeap + 0x600u, isl2 = kHeap + 0x700u;
                const std::uint8_t phase = std::uint8_t(i & 1);
                const Word isl_idx = (i % 4 == 0) ? 0xffffffffu : Word(i % 3);
                const Word body_idx = Word(i % 4);
                const Word mode = Word(i % 4);
                const Word c0 = Word(i % 3), c1 = Word((i + 1) % 3), c2 = Word((i + 2) % 3);
                abi.gp[1] = it;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u);
                    h->write8(it + 1u, phase);
                    h->write32(it + 4u, isl_idx);
                    h->write32(it + 8u, body_idx);
                    h->write32(it + 0xcu, world);
                    h->write32(it + 0x10u, mode);
                    h->write32(world + 8u, act_arr);
                    h->write32(world + 0xcu, 2u);
                    h->write32(world + 0x14u, inact_arr);
                    h->write32(world + 0x18u, 1u);
                    h->write32(act_arr, isl0); h->write32(act_arr + 4u, isl1);
                    h->write32(inact_arr, isl2);
                    h->write32(isl0 + 0x40u, c0);
                    h->write32(isl1 + 0x40u, c1);
                    h->write32(isl2 + 0x40u, c2);
                }
            },
            ref_2834b0,
            [](Port &p) { return halo2::native_frame_havok_world_island_iter_next::transfer_port(p, kSite, kResume); },
            kHeap + 0x100u, 0x20u)) return 1;

    // 12. 0x31c450 havok_property_remove
    if (!run_diff<halo2::native_frame_havok_property_remove::Scope<Harness>>(
            "0x31c450", 160, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word self = kHeap + 0x100u, arr = kHeap + 0x200u, out = kHeap + 0x600u;
                const int cnt = (i % 5 == 0) ? 0 : (i % 5 == 1) ? -1 : (i % 6) + 1;
                const Word key = 0x3000u + Word(i % 8);
                std::vector<std::pair<Word, Word>> pairs;
                for (int k = 0; k < (cnt > 0 ? cnt : 0); ++k)
                    pairs.push_back({0x3000u + Word(k), rng()});
                abi.gp[1] = self;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u, 0x77u);
                    h->write32(self + 0x30u, arr);
                    h->write32(self + 0x34u, Word(cnt));
                    for (std::size_t k = 0; k < pairs.size(); ++k) {
                        h->write32(arr + Word(k) * 8u, pairs[k].first);
                        h->write32(arr + Word(k) * 8u + 4u, pairs[k].second);
                    }
                    h->write32(abi.gp[4], out);
                    h->write32(abi.gp[4] + 4u, key);
                }
            },
            ref_31c450,
            [](Port &p) { return halo2::native_frame_havok_property_remove::transfer_port(p, kSite, kResume); },
            kHeap + 0x100u, 0x600u)) return 1;

    // 13. 0x06a890 player_slot_mask_next
    if (!run_diff<halo2::native_frame_player_slot_mask_next::Scope<Harness>>(
            "0x06a890", 140, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word iter = kHeap + 0x100u, tbl = kHeap + 0x200u, out = kHeap + 0x800u;
                const std::int32_t start_idx = (i % 5 == 0) ? -1 : (i % 5 == 1) ? 15 : (i % 15);
                const Word mask = rng();
                std::array<Word, 15> ptrs{};
                std::array<std::uint8_t, 15> bits{};
                for (int k = 0; k < 15; ++k) {
                    ptrs[k] = (rng() & 1u) ? (kHeap + 0x400u + Word(k) * 16u) : 0u;
                    bits[k] = std::uint8_t(rng() & 31u);
                }
                abi.gp[6] = iter;
                abi.gp[7] = tbl;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u);
                    h->write32(iter, mask);
                    h->write32(iter + 4u, Word(start_idx));
                    for (int k = 0; k < 15; ++k) {
                        h->write32(tbl + 0x44u + Word(k) * 4u, ptrs[k]);
                        if (ptrs[k]) h->write8(ptrs[k] + 2u, bits[k]);
                    }
                    h->write32(abi.gp[4], out);
                }
            },
            ref_06a890,
            [](Port &p) { return halo2::native_frame_player_slot_mask_next::transfer_port(p, kSite, kResume); },
            kHeap + 0x100u, 0x800u)) return 1;

    // 14. 0x19dc50 session_peer_id_find
    if (!run_diff<halo2::native_frame_session_peer_id_find::Scope<Harness>>(
            "0x19dc50", 140, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word sess = kHeap;
                const Word base = sess + 0xdc24u;
                const Word needle = kHeap + 0x100u;
                std::array<std::uint16_t, 3> target{std::uint16_t(rng()), std::uint16_t(rng()), std::uint16_t(rng())};
                const int match_idx = (i % 3 == 0) ? -1 : (i % 16);
                std::array<std::uint8_t, 16> act{};
                std::array<std::array<std::uint16_t, 3>, 16> ids{};
                for (int k = 0; k < 16; ++k) {
                    act[k] = (k == match_idx) ? 1u : std::uint8_t(rng() & 1u);
                    ids[k] = (k == match_idx) ? target
                           : std::array<std::uint16_t, 3>{std::uint16_t(rng()), std::uint16_t(rng()), std::uint16_t(rng())};
                }
                abi.gp[2] = sess;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0xf000u);
                    for (int w = 0; w < 3; ++w) h->write16(needle + Word(w) * 2u, target[w]);
                    for (int k = 0; k < 16; ++k) {
                        const Word e = base + Word(k) * 11u;
                        for (int w = 0; w < 3; ++w) h->write16(e + Word(w) * 2u, ids[k][w]);
                        h->write8(e + 6u, act[k]);
                    }
                    h->write32(abi.gp[4], needle);
                }
            },
            ref_19dc50,
            [](Port &p) { return halo2::native_frame_session_peer_id_find::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // Refusal #4: 0x19dc50 with DF=1
    if (!run_refusal<halo2::native_frame_session_peer_id_find::Scope<Harness>>(
            "0x19dc50_df1", rng,
            [&](Harness &h, Abi &abi) {
                h.mount(kHeap, 0xf000u);
                abi.gp[2] = kHeap;
                abi.eflags |= 1024u;
                h.write32(abi.gp[4], kHeap + 0x100u);
            },
            [](Port &p) { return halo2::native_frame_session_peer_id_find::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // 15. 0x1ce5d0 anim_state_reset
    if (!run_diff<halo2::native_frame_anim_state_reset::Scope<Harness>>(
            "0x1ce5d0", 120, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int) {
                const Word dst = kHeap + 0x100u;
                abi.gp[1] = dst;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u, 0xbbu);
                    h->mount(kConst, 0x1000u);
                    h->writef(0x46a0d0u, 1.0f);
                }
            },
            ref_1ce5d0,
            [](Port &p) { return halo2::native_frame_anim_state_reset::transfer_port(p, kSite, kResume); },
            kHeap + 0x100u, 0x24u)) return 1;

    // 16. 0x11e060 bsp_render_entry_lookup
    if (!run_diff<halo2::native_frame_bsp_render_entry_lookup::Scope<Harness>>(
            "0x11e060", 140, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word bsp = kHeap + 0x100u;
                const Word sel = Word(i % 6);
                const std::int32_t cnt = (i % 4 == 0) ? -1 : (i % 4 == 1) ? 0 : (i % 4 == 2) ? 1 : 4;
                const Word base = 0x210000u;
                abi.gp[2] = sel;
                abi.gp[6] = bsp;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u);
                    h->mount(0x11e000u, 0x1000u);
                    h->write32(0x11e09cu, 0x11e070u);
                    h->write32(0x11e0a0u, 0x11e074u);
                    h->write32(0x11e0a4u, 0x11e074u);
                    h->write32(0x11e0a8u, 0x11e070u);
                    h->write32(bsp + 0x2a8u, Word(cnt));
                    h->write32(bsp + 0x2acu, base);
                }
            },
            ref_11e060,
            [](Port &p) { return halo2::native_frame_bsp_render_entry_lookup::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // Refusal #5: 0x11e060 unknown jump-table target
    if (!run_refusal<halo2::native_frame_bsp_render_entry_lookup::Scope<Harness>>(
            "0x11e060_bad_jt", rng,
            [&](Harness &h, Abi &abi) {
                h.mount(kHeap, 0x1000u); h.mount(0x11e000u, 0x1000u);
                h.write32(0x11e09cu, 0xdeadbeefu);
                abi.gp[2] = 0u; abi.gp[6] = kHeap + 0x100u;
            },
            [](Port &p) { return halo2::native_frame_bsp_render_entry_lookup::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // 17. 0x108b60 unit_seat_weapon_ready
    if (!run_diff<halo2::native_frame_unit_seat_weapon_ready::Scope<Harness>>(
            "0x108b60", 160, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word tbl = kHeap + 0x100u, arr = kHeap + 0x200u, obj = kHeap + 0x400u;
                const Word tags = kHeap + 0x800u, tag = kHeap + 0xa00u, seats = kHeap + 0xe00u;
                const std::uint16_t seat_arg = std::uint16_t(i % 3);
                const std::uint16_t idx16 = (i % 5 == 0) ? 0xffffu : (i % 5 == 1) ? 4u : std::uint16_t(i % 2);
                const std::uint8_t flag_b = std::uint8_t(i & 1);
                const float f184 = (i % 3 == 0) ? 0.5f : (i % 3 == 1) ? 1.0f : 1.5f;
                abi.gp[0] = 0x00010001u;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x2000u); h->mount(kGlob, 0x5000u); h->mount(kConst, 0x1000u);
                    h->write32(0x4ecbd0u, tbl); h->write32(tbl + 0x44u, arr);
                    h->write32(arr + 12u + 8u, obj);
                    h->write32(obj, 0x00010001u);
                    h->write32(0x4f0414u, tags);
                    h->write32(tags + 16u + 8u, tag);
                    h->write32(tag + 0x2ccu, seats);
                    h->write32(tag + 0x2d0u, 2u);
                    h->write16(seats + Word(seat_arg) * 0x40u + 0xau, idx16);
                    h->write8(obj + 0x1a5u + 0u * 0x34u, flag_b);
                    h->write8(obj + 0x1a5u + 1u * 0x34u, flag_b ^ 1u);
                    h->writef(obj + 0x184u, f184);
                    h->writef(0x46a0d0u, 1.0f);
                    h->write16(abi.gp[4], seat_arg);
                }
            },
            ref_108b60,
            [](Port &p) { return halo2::native_frame_unit_seat_weapon_ready::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // Refusal #6: watched write receipt blocks 0x1ce5d0
    if (!run_refusal<halo2::native_frame_anim_state_reset::Scope<Harness>>(
            "0x1ce5d0_watched", rng,
            [&](Harness &h, Abi &abi) {
                h.mount(kHeap, 0x1000u, 0xbbu); h.mount(kConst, 0x1000u);
                h.writef(0x46a0d0u, 1.0f);
                abi.gp[1] = kHeap + 0x100u;
                h.watching = true;
            },
            [](Port &p) { return halo2::native_frame_anim_state_reset::transfer_port(p, kSite, kResume); },
            kHeap + 0x100u, 0x24u)) return 1;

    std::printf("PASS wave23: %d differential, %d refusal\n", total_diff, total_refusal);
    return 0;
}
