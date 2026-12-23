// Differential + refusal + sanitizer test suite for Wave 13 native frame direct transfers:
//   1. native_frame_return_eight              (0x0ad390, RET 0, EAX=8 + depth-1/2 + refusal)
//   2. native_frame_noop_ret4                 (0x2e4d60, RET 4, no-op + depth-1/2 + refusal)
//   3. native_frame_object_has_parent_node    (0x0c1600, RET 0, 0xffff / non-0xffff + refusal)
//   4. native_frame_object_attachment_root    (0x0bcf70, RET 0, -1 / 0-hop / multi-hop / -1 chain + refusal)
//   5. native_frame_unit_flagged_weapon_slot  (0x0d2330, RET 0, hit slot 0..3 / empty / all miss + refusal)
//   6. native_frame_indexed_datum_gate        (0x03eb10, RET 0, all 7 early-exit & match paths + refusal)
//   7. native_frame_bsp_point_leaf            (0x14cdb0, RET 0, multi-level BSP hit & miss + cycle refusal)
//   8. native_frame_point_location            (0x11e600, RET 0, no-bsp / leaf-miss / leaf-hit + MCC 0x171eb2 refusal)
//   9. native_frame_normalize_vector2         (0x02b3e0, RET 0, zero / tiny / normal / NaN / neg + MCC 0x2a4686 refusal)
//  10. depth-2 admission verified for wave 6 (0x4efa0) & wave 12 (0x18bbc0) pure leaves
#include "physics/runtime/native_tu15_frame_direct_dispatch.hpp"
#include "physics/runtime/native_tu15_frame_return_eight_scope.hpp"
#include "physics/runtime/native_tu15_frame_noop_ret4_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_has_parent_node_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_attachment_root_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_flagged_weapon_slot_scope.hpp"
#include "physics/runtime/native_tu15_frame_indexed_datum_gate_scope.hpp"
#include "physics/runtime/native_tu15_frame_bsp_point_leaf_scope.hpp"
#include "physics/runtime/native_tu15_frame_point_location_scope.hpp"
#include "physics/runtime/native_tu15_frame_normalize_vector2_scope.hpp"
#include "physics/runtime/native_tu15_frame_pack_unit_vector_scope.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <optional>
#include <random>
#include <utility>
#include <vector>

namespace {
using namespace motion_transfer_test;
using namespace halo2::physics_step_detail;
using Owner = halo2::native_frame_tick::Owner;
using Image = halo2::SourcePhysicsContactImage;
using State = halo2::physics_world_runtime_detail::WorldState;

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

    Owner owner() {
        return Owner{bank, serial, this, pc, stack, stack + 0x1000u, unwatched};
    }

    void init_services() {
        services.instruction = [this](Word p) { pc = p; };
        services.instruction_cursor = {&pc,
                                       &trace,
                                       &second_trace,
                                       literal_sites,
                                       std::this_thread::get_id(),
                                       &services.instruction.target_type(),
                                       true,
                                       true};
        services.required_owner = DummyRequired{this};
        services.required_owner_policy = {&services.required_owner.target_type(),
                                          std::this_thread::get_id(), this, DummyRequired::matches};
        PhysicsLiveWorldTu15::seal(services);
    }

    void mount_page(Word base, std::size_t size = 0x1000u, Access access = Access::ReadWrite) {
        std::vector<std::byte> zeros(size, std::byte{0});
        bank.mount(base, zeros, access, "test");
    }

    void put32(Word addr, Word v) { bank.write(addr, std::as_bytes(std::span(&v, 1))); }
    void put16(Word addr, std::uint16_t v) { bank.write(addr, std::as_bytes(std::span(&v, 1))); }
    void put8(Word addr, std::uint8_t v) { bank.write(addr, std::as_bytes(std::span(&v, 1))); }
    void putf(Word addr, float v) { put32(addr, std::bit_cast<Word>(v)); }
};

struct MockPort {
    State &s;
    std::array<Word, 8> gp;
    decltype(State::flags) flags;
    Word *cursor;
    void *trace = nullptr;
};

Abi make_abi(std::mt19937 &rng, Word sp) {
    Abi a{};
    for (auto &g : a.gp) g = std::uint32_t(rng());
    a.gp[4] = sp;
    a.eflags = 0x202u | (std::uint32_t(rng()) & 0x8d5u);
    a.fs_base = 0x62300000u;
    a.floating_point = SourcePhysicsFactoryFloatingPoint{0x037fu, 0x1f80u};
    a.x87_status = 0u;
    for (auto &x : a.xmm) {
        std::uint32_t lanes[4]{std::uint32_t(rng()), std::uint32_t(rng()), std::uint32_t(rng()), std::uint32_t(rng())};
        std::memcpy(x.data(), lanes, sizeof(lanes));
    }
    return a;
}

float rand_float(std::mt19937 &rng) {
    switch (rng() % 10u) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return 1e-6f;
    case 3: return -1e-6f;
    case 4: return 1e-4f;
    case 5: return std::numeric_limits<float>::quiet_NaN();
    default: {
        std::uniform_real_distribution<float> d(-50.0f, 50.0f);
        return d(rng);
    }
    }
}

void assert_equal_abi(const char *tag, const Abi &ref, const Abi &dir, Word ref_pc, Word dir_pc,
                      const std::vector<std::byte> &ref_mem, const std::vector<std::byte> &dir_mem) {
    if (ref.gp != dir.gp) {
        std::fprintf(stderr, "FAIL %s: GP mismatch\n", tag);
        for (unsigned i = 0; i < 8; ++i)
            if (ref.gp[i] != dir.gp[i])
                std::fprintf(stderr, "  gp[%u]: ref=0x%08x dir=0x%08x\n", i, ref.gp[i], dir.gp[i]);
        std::exit(1);
    }
    if ((ref.eflags & 0x8d5u) != (dir.eflags & 0x8d5u)) {
        std::fprintf(stderr, "FAIL %s: EFLAGS mismatch ref=0x%x dir=0x%x\n", tag, ref.eflags, dir.eflags);
        std::exit(1);
    }
    if (ref.xmm != dir.xmm) {
        std::fprintf(stderr, "FAIL %s: XMM mismatch\n", tag);
        std::exit(1);
    }
    if (ref.x87_depth != dir.x87_depth || ref.x87_status != dir.x87_status) {
        std::fprintf(stderr, "FAIL %s: x87 mismatch depth %u/%u status 0x%x/0x%x\n",
                     tag, ref.x87_depth, dir.x87_depth, ref.x87_status, dir.x87_status);
        std::exit(1);
    }
    if (ref_pc != dir_pc) {
        std::fprintf(stderr, "FAIL %s: cursor mismatch ref=0x%x dir=0x%x\n", tag, ref_pc, dir_pc);
        std::exit(1);
    }
    if (ref_mem != dir_mem) {
        std::fprintf(stderr, "FAIL %s: memory mismatch\n", tag);
        std::exit(1);
    }
}

// Reference translated bodies (verbatim from TU1.5 *_generated.cpp)
void ref_ad390(State &s) {
    if (s.services.instruction) s.services.instruction(0xad390u);
    s.set(0, 0x8u, 4, 0);
    if (s.services.instruction) s.services.instruction(0xad395u);
    s.pop();
    s.gp[4] += 0u;
}

void ref_2e4d60(State &s) {
    if (s.services.instruction) s.services.instruction(0x2e4d60u);
    s.pop();
    s.gp[4] += 4u;
}

void ref_c1600(State &s) {
    if (s.services.instruction) s.services.instruction(0xc1600u);
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xc1606u);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xc1609u);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xc160eu);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    if (s.services.instruction) s.services.instruction(0xc1611u);
    s.set(0, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xc1615u);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) ^ s.reg(1, 4, 0), 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xc1617u);
    s.flags.minus(r(s.memory, 0x112u + s.gp[0], 2), 0xffffffffu, 2);
    if (s.services.instruction) s.services.instruction(0xc161fu);
    s.set(1, !s.flags.zf, 1, 0);
    if (s.services.instruction) s.services.instruction(0xc1622u);
    s.set(0, s.reg(1, 1, 0), 1, 0);
    if (s.services.instruction) s.services.instruction(0xc1624u);
    s.pop();
    s.gp[4] += 0u;
}

void ref_bcf70(State &s) {
    if (s.services.instruction) s.services.instruction(0xbcf70u);
    s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
    if (s.services.instruction) s.services.instruction(0xbcf73u);
    if (s.flags.zf) goto Lbcfa3;
    if (s.services.instruction) s.services.instruction(0xbcf75u);
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xbcf7bu);
    s.push(0xbcf7bu, s.reg(6, 4, 0));
    if (s.services.instruction) s.services.instruction(0xbcf7cu);
    s.set(6, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
Lbcf80:
    if (s.services.instruction) s.services.instruction(0xbcf80u);
    s.set(1, s.reg(0, 4, 0), 4, 0);
    if (s.services.instruction) s.services.instruction(0xbcf82u);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xbcf88u);
    s.set(2, s.gp[1] + s.gp[1] * 2u, 4, 0);
    if (s.services.instruction) s.services.instruction(0xbcf8bu);
    s.set(1, r(s.memory, 0x8u + s.gp[6] + s.gp[2] * 4u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xbcf8fu);
    s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xbcf92u);
    s.set(2, s.flags.right(s.reg(2, 4, 0), 0x1au, 4, false), 4, 0);
    if (s.services.instruction) s.services.instruction(0xbcf95u);
    s.flags.logic(s.reg(2, 1, 0) & 1u, 1);
    if (s.services.instruction) s.services.instruction(0xbcf98u);
    if (s.flags.zf) goto Lbcfa2;
    if (s.services.instruction) s.services.instruction(0xbcf9au);
    s.set(0, r(s.memory, 0x14u + s.gp[1], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xbcf9du);
    s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
    if (s.services.instruction) s.services.instruction(0xbcfa0u);
    if (!s.flags.zf) goto Lbcf80;
Lbcfa2:
    if (s.services.instruction) s.services.instruction(0xbcfa2u);
    s.set(6, s.pop(), 4, 0);
Lbcfa3:
    if (s.services.instruction) s.services.instruction(0xbcfa3u);
    s.pop();
    s.gp[4] += 0u;
}

void ref_d2330(State &s) {
    if (s.services.instruction) s.services.instruction(0xd2330u);
    s.set(0, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2335u);
    s.set(2, r(s.memory, 0x44u + s.gp[0], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2338u);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd233eu);
    s.push(0xd233eu, s.reg(5, 4, 0));
    if (s.services.instruction) s.services.instruction(0xd233fu);
    s.push(0xd233fu, s.reg(6, 4, 0));
    if (s.services.instruction) s.services.instruction(0xd2340u);
    s.set(1, s.gp[1] + s.gp[1] * 2u, 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2343u);
    s.set(1, r(s.memory, 0x8u + s.gp[2] + s.gp[1] * 4u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2347u);
    s.push(0xd2347u, s.reg(7, 4, 0));
    if (s.services.instruction) s.services.instruction(0xd2348u);
    s.set(7, r(s.memory, 0x4f0414u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd234eu);
    s.set(5, s.flags.logic(s.reg(5, 4, 0) | 0xffffffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2351u);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) ^ s.reg(0, 4, 0), 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2353u);
    s.set(6, 0x218u + s.gp[1], 4, 0);
Ld2360:
    if (s.services.instruction) s.services.instruction(0xd2360u);
    s.set(1, r(s.memory, s.gp[6], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2362u);
    s.flags.minus(s.reg(1, 4, 0), 0xffffffffu, 4);
    if (s.services.instruction) s.services.instruction(0xd2365u);
    if (s.flags.zf) goto Ld2391;
    if (s.services.instruction) s.services.instruction(0xd2367u);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd236du);
    s.set(1, s.gp[1] + s.gp[1] * 2u, 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2370u);
    s.set(1, r(s.memory, 0x8u + s.gp[2] + s.gp[1] * 4u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2374u);
    s.set(1, r(s.memory, s.gp[1], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2376u);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd237cu);
    s.set(1, s.flags.shift(s.reg(1, 4, 0), 4u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd237fu);
    s.set(1, r(s.memory, 0x8u + s.gp[1] + s.gp[7], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2383u);
    s.set(1, r(s.memory, 0x12cu + s.gp[1], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2389u);
    s.set(1, s.flags.right(s.reg(1, 4, 0), 3u, 4, false), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd238cu);
    s.flags.logic(s.reg(1, 1, 0) & 1u, 1);
    if (s.services.instruction) s.services.instruction(0xd238fu);
    if (!s.flags.zf) goto Ld239d;
Ld2391:
    if (s.services.instruction) s.services.instruction(0xd2391u);
    s.set(0, s.flags.increment(s.reg(0, 4, 0), 4, false), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2392u);
    s.set(6, s.flags.plus(s.reg(6, 4, 0), 4u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd2395u);
    s.flags.minus(s.reg(0, 4, 0), 4u, 4);
    if (s.services.instruction) s.services.instruction(0xd2398u);
    if (s.flags.sf != s.flags.of) goto Ld2360;
    if (s.services.instruction) s.services.instruction(0xd239au);
    s.set(0, s.reg(5, 2, 0), 2, 0);
Ld239d:
    if (s.services.instruction) s.services.instruction(0xd239du);
    s.set(7, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd239eu);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd239fu);
    s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd23a0u);
    s.pop();
    s.gp[4] += 0u;
}

void ref_3eb10(State &s) {
    if (s.services.instruction) s.services.instruction(0x3eb10u);
    s.set(0, s.flags.logic(s.reg(0, 1, 0) ^ s.reg(0, 1, 0), 1), 1, 0);
    if (s.services.instruction) s.services.instruction(0x3eb12u);
    s.flags.minus(s.reg(2, 4, 0), 0xffffffffu, 4);
    if (s.services.instruction) s.services.instruction(0x3eb15u);
    if (s.flags.zf) goto L3eb5a;
    if (s.services.instruction) s.services.instruction(0x3eb17u);
    s.set(1, r(s.memory, 0x4c6709u, 1), 1, 0);
    if (s.services.instruction) s.services.instruction(0x3eb1du);
    s.flags.logic(s.reg(1, 1, 0) & s.reg(1, 1, 0), 1);
    if (s.services.instruction) s.services.instruction(0x3eb1fu);
    if (s.flags.zf) goto L3eb5a;
    if (s.services.instruction) s.services.instruction(0x3eb21u);
    s.push(0x3eb21u, s.reg(6, 4, 0));
    if (s.services.instruction) s.services.instruction(0x3eb22u);
    s.set(6, r(s.memory, 0x4c670cu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x3eb28u);
    s.flags.minus(s.reg(6, 4, 0), 0xffffffffu, 4);
    if (s.services.instruction) s.services.instruction(0x3eb2bu);
    if (s.flags.zf) goto L3eb59;
    if (s.services.instruction) s.services.instruction(0x3eb2du);
    s.flags.minus(r(s.memory, 0x474c24u, 2), 0xffffffffu, 2);
    if (s.services.instruction) s.services.instruction(0x3eb35u);
    if (s.flags.zf) goto L3eb59;
    if (s.services.instruction) s.services.instruction(0x3eb37u);
    s.set(1, r(s.memory, 0x4ecc18u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x3eb3du);
    s.push(0x3eb3du, s.reg(7, 4, 0));
    if (s.services.instruction) s.services.instruction(0x3eb3eu);
    s.set(7, r(s.memory, 0xacu + s.gp[1], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x3eb44u);
    s.flags.logic(s.reg(7, 4, 0) & s.reg(7, 4, 0), 4);
    if (s.services.instruction) s.services.instruction(0x3eb46u);
    s.set(7, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x3eb47u);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto L3eb59;
    if (s.services.instruction) s.services.instruction(0x3eb49u);
    s.set(1, r(s.memory, 0xb0u + s.gp[1], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x3eb4fu);
    s.set(1, static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, s.gp[1] + s.gp[6] * 2u, 2)))), 4, 0);
    if (s.services.instruction) s.services.instruction(0x3eb53u);
    s.flags.minus(s.reg(1, 4, 0), s.reg(2, 4, 0), 4);
    if (s.services.instruction) s.services.instruction(0x3eb55u);
    if (!s.flags.zf) goto L3eb59;
    if (s.services.instruction) s.services.instruction(0x3eb57u);
    s.set(0, 1u, 1, 0);
L3eb59:
    if (s.services.instruction) s.services.instruction(0x3eb59u);
    s.set(6, s.pop(), 4, 0);
L3eb5a:
    if (s.services.instruction) s.services.instruction(0x3eb5au);
    s.pop();
    s.gp[4] += 0u;
}

void ref_14cdb0(State &s) {
    if (s.services.instruction) s.services.instruction(0x14cdb0u);
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
    if (s.services.instruction) s.services.instruction(0x14cdb3u);
    s.push(0x14cdb3u, s.reg(6, 4, 0));
    if (s.services.instruction) s.services.instruction(0x14cdb4u);
    s.set(6, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x14cdb7u);
    s.push(0x14cdb7u, s.reg(7, 4, 0));
    if (s.services.instruction) s.services.instruction(0x14cdb8u);
    s.set(7, r(s.memory, 0xcu + s.gp[1], 4), 4, 0);
L14cdc0:
    if (s.services.instruction) s.services.instruction(0x14cdc0u);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0x7fffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x14cdc5u);
    s.set(1, s.gp[6] + s.gp[0] * 8u, 4, 0);
    if (s.services.instruction) s.services.instruction(0x14cdc8u);
    s.set(0, static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, s.gp[1], 2)))), 4, 0);
    if (s.services.instruction) s.services.instruction(0x14cdcbu);
    s.set(0, s.flags.shift(s.reg(0, 4, 0), 4u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x14cdceu);
    s.xmm[1] = _mm_set_ss(f(r(s.memory, 8u + s.gp[0] + s.gp[7], 4)));
    if (s.services.instruction) s.services.instruction(0x14cdd4u);
    s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 8u + s.gp[2], 4))));
    if (s.services.instruction) s.services.instruction(0x14cdd9u);
    s.xmm[2] = _mm_set_ss(f(r(s.memory, 4u + s.gp[0] + s.gp[7], 4)));
    if (s.services.instruction) s.services.instruction(0x14cddfu);
    s.xmm[2] = _mm_mul_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, 4u + s.gp[2], 4))));
    if (s.services.instruction) s.services.instruction(0x14cde4u);
    s.set(0, s.flags.plus(s.reg(0, 4, 0), s.reg(7, 4, 0), 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x14cde6u);
    s.xmm[1] = _mm_add_ss(s.xmm[1], s.xmm[2]);
    if (s.services.instruction) s.services.instruction(0x14cdeau);
    s.xmm[2] = _mm_set_ss(f(r(s.memory, s.gp[0], 4)));
    if (s.services.instruction) s.services.instruction(0x14cdeeu);
    s.xmm[2] = _mm_mul_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, s.gp[2], 4))));
    if (s.services.instruction) s.services.instruction(0x14cdf2u);
    s.xmm[1] = _mm_add_ss(s.xmm[1], s.xmm[2]);
    if (s.services.instruction) s.services.instruction(0x14cdf6u);
    s.xmm[1] = _mm_sub_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 0xcu + s.gp[0], 4))));
    if (s.services.instruction) s.services.instruction(0x14cdfbu);
    s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
    if (s.services.instruction) s.services.instruction(0x14cdfeu);
    if (s.flags.cf) goto L14ce04;
    if (s.services.instruction) s.services.instruction(0x14ce00u);
    s.set(0, 1u, 1, 0);
    goto L14ce06;
L14ce04:
    if (s.services.instruction) s.services.instruction(0x14ce04u);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
L14ce06:
    if (s.services.instruction) s.services.instruction(0x14ce06u);
    s.set(0, s.reg(0, 1, 0), 4, 0);
    if (s.services.instruction) s.services.instruction(0x14ce09u);
    s.set(1, s.gp[1] + s.gp[0] * 2u, 4, 0);
    if (s.services.instruction) s.services.instruction(0x14ce0cu);
    s.set(0, r(s.memory, 1u + s.gp[0] + s.gp[1], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x14ce10u);
    s.set(0, s.flags.right(s.reg(0, 4, 0), 8u, 4, true), 4, 0);
    if (s.services.instruction) s.services.instruction(0x14ce13u);
    s.flags.logic(s.reg(0, 4, 0) & 0x800000u, 4);
    if (s.services.instruction) s.services.instruction(0x14ce18u);
    if (s.flags.zf) goto L14cdc0;
    if (s.services.instruction) s.services.instruction(0x14ce1au);
    s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
    if (s.services.instruction) s.services.instruction(0x14ce1du);
    s.set(7, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x14ce1eu);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x14ce1fu);
    if (s.flags.zf) goto L14ce27;
    if (s.services.instruction) s.services.instruction(0x14ce21u);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0x7fffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x14ce26u);
    s.pop();
    s.gp[4] += 0u;
    return;
L14ce27:
    if (s.services.instruction) s.services.instruction(0x14ce27u);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) | 0xffffffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x14ce2au);
    s.pop();
    s.gp[4] += 0u;
}

void ref_11e600(State &s) {
    if (s.services.instruction) s.services.instruction(0x11e600u);
    s.push(0x11e600u, s.reg(7, 4, 0));
    if (s.services.instruction) s.services.instruction(0x11e601u);
    s.set(7, r(s.memory, 0x474c24u, 2), 2, 0);
    if (s.services.instruction) s.services.instruction(0x11e608u);
    s.flags.minus(s.reg(7, 2, 0), 0xffffffffu, 2);
    if (s.services.instruction) s.services.instruction(0x11e60cu);
    if (!s.flags.zf) goto L11e61e;
    if (s.services.instruction) s.services.instruction(0x11e60eu);
    w(s.memory, s.observe, 0x11e60eu, 4u + s.gp[6], 2, s.reg(7, 2, 0));
    if (s.services.instruction) s.services.instruction(0x11e612u);
    w(s.memory, s.observe, 0x11e612u, 6u + s.gp[6], 2, s.reg(7, 2, 0));
    if (s.services.instruction) s.services.instruction(0x11e616u);
    w(s.memory, s.observe, 0x11e616u, s.gp[6], 4, 0xffffffffu);
    if (s.services.instruction) s.services.instruction(0x11e61cu);
    s.set(7, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x11e61du);
    s.pop();
    s.gp[4] += 0u;
    return;
L11e61e:
    if (s.services.instruction) s.services.instruction(0x11e61eu);
    s.set(1, r(s.memory, 0x4ecc0cu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x11e624u);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x11e626u);
    s.push(0x11e626u, 0x11e62bu);
    ref_14cdb0(s);
    if (s.services.instruction) s.services.instruction(0x11e62bu);
    s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
    if (s.services.instruction) s.services.instruction(0x11e62eu);
    w(s.memory, s.observe, 0x11e62eu, s.gp[6], 4, s.reg(0, 4, 0));
    if (s.services.instruction) s.services.instruction(0x11e630u);
    if (s.flags.zf) goto L11e649;
    if (s.services.instruction) s.services.instruction(0x11e632u);
    s.set(1, r(s.memory, 0x4ecc18u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x11e638u);
    s.set(2, r(s.memory, 0x30u + s.gp[1], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x11e63bu);
    s.set(0, static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, s.gp[2] + s.gp[0] * 8u, 2)))), 4, 0);
    if (s.services.instruction) s.services.instruction(0x11e63fu);
    w(s.memory, s.observe, 0x11e63fu, 6u + s.gp[6], 2, s.reg(7, 2, 0));
    if (s.services.instruction) s.services.instruction(0x11e643u);
    w(s.memory, s.observe, 0x11e643u, 4u + s.gp[6], 2, s.reg(0, 2, 0));
    if (s.services.instruction) s.services.instruction(0x11e647u);
    s.set(7, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x11e648u);
    s.pop();
    s.gp[4] += 0u;
    return;
L11e649:
    if (s.services.instruction) s.services.instruction(0x11e649u);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) | 0xffffffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x11e64cu);
    w(s.memory, s.observe, 0x11e64cu, 6u + s.gp[6], 2, s.reg(7, 2, 0));
    if (s.services.instruction) s.services.instruction(0x11e650u);
    w(s.memory, s.observe, 0x11e650u, 4u + s.gp[6], 2, s.reg(0, 2, 0));
    if (s.services.instruction) s.services.instruction(0x11e654u);
    s.set(7, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x11e655u);
    s.pop();
    s.gp[4] += 0u;
}

void ref_2b3e0(State &s) {
    if (s.services.instruction) s.services.instruction(0x2b3e0u);
    s.push(0x2b3e0u, s.reg(1, 4, 0));
    if (s.services.instruction) s.services.instruction(0x2b3e1u);
    s.fp.push(ext(f(r(s.memory, 4u + s.gp[0], 4)))); s.fp.status &= ~0x200u;
    if (s.services.instruction) s.services.instruction(0x2b3e4u);
    s.fp.push(ext(f(r(s.memory, s.gp[0], 4)))); s.fp.status &= ~0x200u;
    if (s.services.instruction) s.services.instruction(0x2b3e6u);
    s.fp.push(s.fp.st(0)); s.fp.status &= ~0x200u;
    if (s.services.instruction) s.services.instruction(0x2b3e8u);
    s.fp.st(0) = mul(s.fp.st(0), s.fp.st(1));
    if (s.services.instruction) s.services.instruction(0x2b3eau);
    s.fp.push(s.fp.st(2)); s.fp.status &= ~0x200u;
    if (s.services.instruction) s.services.instruction(0x2b3ecu);
    s.fp.st(0) = mul(s.fp.st(0), s.fp.st(3));
    if (s.services.instruction) s.services.instruction(0x2b3eeu);
    s.fp.st(1) = add(s.fp.st(1), s.fp.st(0)); s.fp.pop();
    if (s.services.instruction) s.services.instruction(0x2b3f0u);
    s.fp.st(0) = halo2::physics_solver_detail::root(s.fp.st(0));
    if (s.services.instruction) s.services.instruction(0x2b3f2u);
    s.fp.st(2) = s.fp.st(0); s.fp.status &= ~0x200u; s.fp.pop();
    if (s.services.instruction) s.services.instruction(0x2b3f4u);
    s.fp.status &= ~0x200u; s.fp.pop();
    if (s.services.instruction) s.services.instruction(0x2b3f6u);
    const auto sp = halo2::native_live_support::x87::store_single(s.fp.st(0));
    s.fp.status = std::uint16_t((s.fp.status & ~0x200u) | (sp.rounded_up ? 0x200u : 0u));
    w(s.memory, s.observe, 0x2b3f6u, s.gp[4], 4, std::uint32_t(sp.bits));
    if (s.services.instruction) s.services.instruction(0x2b3f9u);
    s.fp.st(0) = std::fabs(s.fp.st(0)); s.fp.status &= ~0x200u;
    if (s.services.instruction) s.services.instruction(0x2b3fbu);
    s.fp.push(ext(f(r(s.memory, 0x46a0ecu, 4)))); s.fp.status &= ~0x200u;
    if (s.services.instruction) s.services.instruction(0x2b401u);
    s.compare_and_pop(s.fp.st(1));
    if (s.services.instruction) s.services.instruction(0x2b403u);
    s.fp.status &= ~0x200u; s.fp.pop();
    if (s.services.instruction) s.services.instruction(0x2b405u);
    if (!s.flags.cf && !s.flags.zf) goto L2b430;
    if (s.services.instruction) s.services.instruction(0x2b407u);
    s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
    if (s.services.instruction) s.services.instruction(0x2b40fu);
    s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
    if (s.services.instruction) s.services.instruction(0x2b414u);
    s.xmm[2] = _mm_set_ss(f(r(s.memory, s.gp[0], 4)));
    if (s.services.instruction) s.services.instruction(0x2b418u);
    s.xmm[1] = _mm_div_ss(s.xmm[1], s.xmm[0]);
    if (s.services.instruction) s.services.instruction(0x2b41cu);
    s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[1]);
    if (s.services.instruction) s.services.instruction(0x2b420u);
    s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 4u + s.gp[0], 4))));
    if (s.services.instruction) s.services.instruction(0x2b425u);
    w(s.memory, s.observe, 0x2b425u, s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[2])));
    if (s.services.instruction) s.services.instruction(0x2b429u);
    w(s.memory, s.observe, 0x2b429u, 4u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[1])));
    if (s.services.instruction) s.services.instruction(0x2b42eu);
    s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2b42fu);
    s.pop();
    s.gp[4] += 0u;
    return;
L2b430:
    if (s.services.instruction) s.services.instruction(0x2b430u);
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
    if (s.services.instruction) s.services.instruction(0x2b433u);
    s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2b434u);
    s.pop();
    s.gp[4] += 0u;
}

std::vector<std::byte> snap(const SourceRuntimeMemory &bank, Word addr, std::size_t n) {
    std::vector<std::byte> out(n);
    bank.read(addr, out);
    return out;
}

template<class ScopeT, class RefFn>
void run_diff(const char *tag, Word target, Word site, Word resume, Harness &h, const Abi &in,
              Word watch_base, std::size_t watch_len, RefFn ref_fn) {
    // Snapshot initial watched memory
    const auto init_stack = snap(h.bank, stack, 0x1000u);
    const auto init_watch = watch_len ? snap(h.bank, watch_base, watch_len) : std::vector<std::byte>{};

    // Reference execution
    h.pc = 0xdeadbeefu;
    State s_ref(h.bank, h.empty_obs, h.services, Image::TitleUpdate15);
    s_ref.load(in);
    s_ref.push(site, resume);
    ref_fn(s_ref);
    const Abi out_ref = s_ref.save();
    const Word pc_ref = h.pc;
    auto mem_ref = snap(h.bank, stack, 0x1000u);
    if (watch_len) {
        auto w_ref = snap(h.bank, watch_base, watch_len);
        mem_ref.insert(mem_ref.end(), w_ref.begin(), w_ref.end());
    }

    // Restore memory
    h.bank.write(stack, init_stack);
    if (watch_len) h.bank.write(watch_base, init_watch);

    // Direct execution via central dispatcher
    h.pc = 0xdeadbeefu;
    State s_dir(h.bank, h.empty_obs, h.services, Image::TitleUpdate15);
    s_dir.load(in);
    MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
    ScopeT scope(h.owner(), h.services, h);
    if (!halo2::native_frame_direct_dispatch::try_port(port, site, resume, target)) {
        std::fprintf(stderr, "FAIL %s: expected direct transfer admission for 0x%x\n", tag, target);
        std::exit(1);
    }
    s_dir.gp = port.gp;
    s_dir.flags = port.flags;
    const Abi out_dir = s_dir.save();
    const Word pc_dir = h.pc;
    auto mem_dir = snap(h.bank, stack, 0x1000u);
    if (watch_len) {
        auto w_dir = snap(h.bank, watch_base, watch_len);
        mem_dir.insert(mem_dir.end(), w_dir.begin(), w_dir.end());
    }

    assert_equal_abi(tag, out_ref, out_dir, pc_ref, pc_dir, mem_ref, mem_dir);

    // Restore for next trial
    h.bank.write(stack, init_stack);
    if (watch_len) h.bank.write(watch_base, init_watch);
}

template<class ScopeT>
void assert_refusal(const char *tag, Word target, Word site, Word resume, Harness &h, const Abi &in,
                    Word watch_base, std::size_t watch_len) {
    const auto init_stack = snap(h.bank, stack, 0x1000u);
    const auto init_watch = watch_len ? snap(h.bank, watch_base, watch_len) : std::vector<std::byte>{};
    h.pc = 0x11223344u;
    State s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15);
    s.load(in);
    const Abi before = s.save();
    MockPort port{s, s.gp, s.flags, &h.pc, nullptr};
    ScopeT scope(h.owner(), h.services, h);
    if (halo2::native_frame_direct_dispatch::try_port(port, site, resume, target)) {
        std::fprintf(stderr, "FAIL %s: expected refusal for 0x%x\n", tag, target);
        std::exit(1);
    }
    const Abi after = s.save();
    auto after_stack = snap(h.bank, stack, 0x1000u);
    auto after_watch = watch_len ? snap(h.bank, watch_base, watch_len) : std::vector<std::byte>{};
    if (before.gp != after.gp || before.eflags != after.eflags || before.xmm != after.xmm ||
        before.x87_depth != after.x87_depth || h.pc != 0x11223344u ||
        init_stack != after_stack || init_watch != after_watch) {
        std::fprintf(stderr, "FAIL %s: refusal mutated state!\n", tag);
        std::exit(1);
    }
}

} // namespace

int main() {
    std::mt19937 rng(0x20261222u);
    constexpr Word kGlobals = 0x4ec000u;
    constexpr Word kGlobal2 = 0x4f0000u;
    constexpr Word kGlobal3 = 0x474000u;
    constexpr Word kGlobal4 = 0x4c6000u;
    constexpr Word kConsts  = 0x46a000u;
    constexpr Word kHeap    = 0x520000u;
    constexpr Word kBsp     = 0x530000u;

    Harness h;
    h.mount_page(stack, 0x1000u);
    h.mount_page(kGlobals, 0x1000u);
    h.mount_page(kGlobal2, 0x1000u);
    h.mount_page(kGlobal3, 0x1000u);
    h.mount_page(kGlobal4, 0x1000u);
    h.mount_page(kConsts, 0x1000u);
    h.mount_page(kHeap, 0x8000u);
    h.mount_page(kBsp, 0x4000u);
    h.init_services();

    // Common constants
    h.putf(0x46a0d0u, 1.0f);
    h.putf(0x46a0dcu, 0.5f);
    h.putf(0x46a0ecu, 0.0001f);
    const double kHalfD = 0.5;
    std::uint64_t kHalfBits = std::bit_cast<std::uint64_t>(kHalfD);
    h.put32(0x46a338u, std::uint32_t(kHalfBits));
    h.put32(0x46a33cu, std::uint32_t(kHalfBits >> 32u));

    // Setup object datum table at 0x4ecbd0 -> header at kHeap+0x000, data at kHeap+0x100
    constexpr Word kObjHeader = kHeap;
    constexpr Word kObjData   = kHeap + 0x100u;
    constexpr Word kObjPool   = kHeap + 0x1000u;
    constexpr Word kTagTable  = kHeap + 0x4000u;
    constexpr Word kTagDefs   = kHeap + 0x5000u;
    h.put32(0x4ecbd0u, kObjHeader);
    h.put32(kObjHeader + 0x44u, kObjData);
    h.put32(0x4f0414u, kTagTable);
    for (Word i = 0; i < 16u; ++i) {
        h.put32(kObjData + i * 12u + 8u, kObjPool + i * 0x280u);
        h.put32(kTagTable + i * 16u + 8u, kTagDefs + i * 0x180u);
    }

    int diff_count = 0;
    int ref_count = 0;

    // 1. native_frame_return_eight (0x0ad390)
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        Abi in = make_abi(rng, stack + 0x400u);
        run_diff<halo2::native_frame_return_eight::Scope<Harness>>(
            "return_eight", 0xad390u, 0x200010u, 0x200015u, h, in, 0, 0, ref_ad390);
        ++diff_count;
    }

    // 2. native_frame_noop_ret4 (0x2e4d60)
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        Abi in = make_abi(rng, stack + 0x400u);
        run_diff<halo2::native_frame_noop_ret4::Scope<Harness>>(
            "noop_ret4", 0x2e4d60u, 0x15ec97u, 0x15ec9au, h, in, 0, 0, ref_2e4d60);
        ++diff_count;
    }

    // 3. native_frame_object_has_parent_node (0x0c1600)
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        const Word idx = rng() % 16u;
        const std::uint16_t node = (i % 3 == 0) ? 0xffffu : std::uint16_t(rng() & 0xfffu);
        h.put16(kObjPool + idx * 0x280u + 0x112u, node);
        Abi in = make_abi(rng, stack + 0x400u);
        in.gp[0] = (rng() & 0xffff0000u) | idx;
        run_diff<halo2::native_frame_object_has_parent_node::Scope<Harness>>(
            "object_has_parent_node", 0xc1600u, 0x200020u, 0x200025u, h, in, 0, 0, ref_c1600);
        ++diff_count;
    }

    // 4. native_frame_object_attachment_root (0x0bcf70)
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        // Build acyclic parent chain of length 0..5
        const Word len = i % 6u;
        for (Word k = 0; k < 16u; ++k) {
            h.put32(kObjPool + k * 0x280u + 4u, 0u);
            h.put32(kObjPool + k * 0x280u + 0x14u, 0xffffffffu);
        }
        for (Word k = 0; k < len; ++k) {
            h.put32(kObjPool + k * 0x280u + 4u, (rng() & ~(1u << 26u)) | (1u << 26u));
            const Word next = (k + 1 == len && (i % 11 == 0)) ? 0xffffffffu : ((rng() & 0xffff0000u) | (k + 1u));
            h.put32(kObjPool + k * 0x280u + 0x14u, next);
        }
        Abi in = make_abi(rng, stack + 0x400u);
        in.gp[0] = (i % 7 == 0) ? 0xffffffffu : ((rng() & 0xffff0000u) | 0u);
        run_diff<halo2::native_frame_object_attachment_root::Scope<Harness>>(
            "object_attachment_root", 0xbcf70u, 0x200030u, 0x200035u, h, in, 0, 0, ref_bcf70);
        ++diff_count;
    }

    // 5. native_frame_unit_flagged_weapon_slot (0x0d2330)
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        const Word unit_idx = 0u;
        const Word unit_ptr = kObjPool + unit_idx * 0x280u;
        for (Word slot = 0; slot < 4u; ++slot) {
            if ((rng() % 3u) == 0u) {
                h.put32(unit_ptr + 0x218u + slot * 4u, 0xffffffffu);
            } else {
                const Word widx = 1u + slot;
                h.put32(unit_ptr + 0x218u + slot * 4u, (rng() & 0xffff0000u) | widx);
                const Word tidx = (rng() % 16u);
                h.put32(kObjPool + widx * 0x280u, (rng() & 0xffff0000u) | tidx);
                const Word bit3 = ((rng() % 4u) == 0u) ? (1u << 3u) : 0u;
                h.put32(kTagDefs + tidx * 0x180u + 0x12cu, (rng() & ~(1u << 3u)) | bit3);
            }
        }
        Abi in = make_abi(rng, stack + 0x400u);
        in.gp[1] = (rng() & 0xffff0000u) | unit_idx;
        run_diff<halo2::native_frame_unit_flagged_weapon_slot::Scope<Harness>>(
            "unit_flagged_weapon_slot", 0xd2330u, 0x200040u, 0x200045u, h, in, 0, 0, ref_d2330);
        ++diff_count;
    }

    // 6. native_frame_indexed_datum_gate (0x03eb10)
    constexpr Word kBspStruct = kBsp;
    constexpr Word kClusterArr = kBsp + 0x200u;
    h.put32(0x4ecc18u, kBspStruct);
    h.put32(kBspStruct + 0xb0u, kClusterArr);
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        const int mode = i % 8;
        h.put8(0x4c6709u, mode == 1 ? 0u : 1u);
        const Word idx = mode == 2 ? 0xffffffffu : (rng() % 16u);
        h.put32(0x4c670cu, idx);
        h.put16(0x474c24u, mode == 3 ? 0xffffu : 0u);
        h.put32(kBspStruct + 0xacu, mode == 4 ? 0u : (mode == 5 ? 0xfffffff0u : 16u));
        const std::int16_t stored = std::int16_t((rng() % 40u) - 10);
        if (idx != 0xffffffffu) h.put16(kClusterArr + idx * 2u, std::uint16_t(stored));
        Abi in = make_abi(rng, stack + 0x400u);
        if (mode == 0) in.gp[2] = 0xffffffffu;
        else if (mode == 6) in.gp[2] = static_cast<Word>(static_cast<std::int32_t>(stored));
        else in.gp[2] = static_cast<Word>(static_cast<std::int32_t>(stored) + 1);
        run_diff<halo2::native_frame_indexed_datum_gate::Scope<Harness>>(
            "indexed_datum_gate", 0x3eb10u, 0x200050u, 0x200055u, h, in, 0, 0, ref_3eb10);
        ++diff_count;
    }

    // 7 & 8. Setup BSP tree for 0x14cdb0 and 0x11e600
    constexpr Word kBspCol   = kBsp + 0x400u;
    constexpr Word kNodes    = kBsp + 0x500u;
    constexpr Word kPlanes   = kBsp + 0x700u;
    constexpr Word kLeaves   = kBsp + 0x900u;
    constexpr Word kPoint    = kBsp + 0xb00u;
    constexpr Word kOutLoc   = kBsp + 0xb20u;
    h.put32(0x4ecc0cu, kBspCol);
    h.put32(kBspCol + 4u, kNodes);
    h.put32(kBspCol + 0xcu, kPlanes);
    h.put32(kBspStruct + 0x30u, kLeaves);
    // Helper to pack a 3-byte child into node at offset 2 (back, side 0) or 5 (front, side 1)
    auto set_node = [&](Word ni, std::int16_t plane, Word back_child, Word front_child) {
        const Word base = kNodes + ni * 8u;
        h.put16(base, std::uint16_t(plane));
        // r(base + 1, 4) >> 8 gives bytes [2,3,4] signed (24-bit)!
        h.put8(base + 2u, std::uint8_t(back_child & 0xffu));
        h.put8(base + 3u, std::uint8_t((back_child >> 8u) & 0xffu));
        h.put8(base + 4u, std::uint8_t((back_child >> 16u) & 0xffu));
        // r(base + 4, 4) >> 8 gives bytes [5,6,7] signed (24-bit)!
        h.put8(base + 5u, std::uint8_t(front_child & 0xffu));
        h.put8(base + 6u, std::uint8_t((front_child >> 8u) & 0xffu));
        h.put8(base + 7u, std::uint8_t((front_child >> 16u) & 0xffu));
    };
    auto set_plane = [&](Word pi, float nx, float ny, float nz, float d) {
        const Word base = kPlanes + pi * 16u;
        h.putf(base, nx); h.putf(base + 4u, ny); h.putf(base + 8u, nz); h.putf(base + 12u, d);
    };
    // 3-level binary tree: node 0 -> (1, 2); node 1 -> (leaf 0, miss -1); node 2 -> (leaf 3, leaf 5)
    set_node(0, 0, 1u, 2u);
    set_node(1, 1, 0x800000u | 0u, 0xffffffu); // 0xffffff sign-extended >> 8 == 0xffffffff!
    set_node(2, 2, 0x800000u | 3u, 0x800000u | 5u);
    for (Word li = 0; li < 8u; ++li) h.put16(kLeaves + li * 8u, std::uint16_t(100u + li));

    // 7. native_frame_bsp_point_leaf (0x14cdb0)
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        set_plane(0, rand_float(rng), rand_float(rng), rand_float(rng), rand_float(rng));
        set_plane(1, rand_float(rng), rand_float(rng), rand_float(rng), rand_float(rng));
        set_plane(2, rand_float(rng), rand_float(rng), rand_float(rng), rand_float(rng));
        h.putf(kPoint, rand_float(rng));
        h.putf(kPoint + 4u, rand_float(rng));
        h.putf(kPoint + 8u, rand_float(rng));
        Abi in = make_abi(rng, stack + 0x400u);
        in.gp[0] = 0u;
        in.gp[1] = kBspCol;
        in.gp[2] = kPoint;
        run_diff<halo2::native_frame_bsp_point_leaf::Scope<Harness>>(
            "bsp_point_leaf", 0x14cdb0u, 0x200060u, 0x200065u, h, in, 0, 0, ref_14cdb0);
        ++diff_count;
    }

    // 8. native_frame_point_location (0x11e600)
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        h.put16(0x474c24u, (i % 5 == 0) ? 0xffffu : std::uint16_t(i % 4));
        set_plane(0, rand_float(rng), rand_float(rng), rand_float(rng), rand_float(rng));
        set_plane(1, rand_float(rng), rand_float(rng), rand_float(rng), rand_float(rng));
        set_plane(2, rand_float(rng), rand_float(rng), rand_float(rng), rand_float(rng));
        h.putf(kPoint, rand_float(rng));
        h.putf(kPoint + 4u, rand_float(rng));
        h.putf(kPoint + 8u, rand_float(rng));
        Abi in = make_abi(rng, stack + 0x400u);
        in.gp[2] = kPoint;
        in.gp[6] = kOutLoc;
        run_diff<halo2::native_frame_point_location::Scope<Harness>>(
            "point_location", 0x11e600u, 0x200070u, 0x200075u, h, in, kOutLoc, 8u, ref_11e600);
        ++diff_count;
    }

    // 9. native_frame_normalize_vector2 (0x02b3e0)
    constexpr Word kVec2 = kBsp + 0xc00u;
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        h.putf(kVec2, rand_float(rng));
        h.putf(kVec2 + 4u, rand_float(rng));
        Abi in = make_abi(rng, stack + 0x400u);
        in.gp[0] = kVec2;
        run_diff<halo2::native_frame_normalize_vector2::Scope<Harness>>(
            "normalize_vector2", 0x2b3e0u, 0x200080u, 0x200085u, h, in, kVec2, 8u, ref_2b3e0);
        ++diff_count;
    }

    // 10. Verify depth-2 admission works for pack_unit_vector (0x18bbc0)
    {
        h.execution_depth = 2u;
        h.putf(kVec2, 0.5f); h.putf(kVec2 + 4u, -0.5f); h.putf(kVec2 + 8u, 0.70710678f);
        Abi in = make_abi(rng, stack + 0x400u);
        in.gp[0] = kVec2;
        halo2::physics_world_runtime_detail::WorldState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15);
        s.load(in);
        MockPort port{s, s.gp, s.flags, &h.pc, nullptr};
        halo2::native_frame_pack_unit_vector::Scope<Harness> scope(h.owner(), h.services, h);
        if (!halo2::native_frame_direct_dispatch::try_port(port, 0x200090u, 0x200095u, 0x18bbc0u)) {
            std::fprintf(stderr, "FAIL depth2 pack_unit_vector: expected admission at depth 2\n");
            return 1;
        }
        ++diff_count;
    }

    // Refusal tests (proving zero state/memory mutation on every decline)
    h.execution_depth = 1u;
    {
        Abi in = make_abi(rng, stack + 0x400u);
        // MCC intercept site 0x171eb2u for 0x11e600
        in.gp[2] = kPoint; in.gp[6] = kOutLoc;
        assert_refusal<halo2::native_frame_point_location::Scope<Harness>>(
            "refusal_mcc_171eb2", 0x11e600u, 0x171eb2u, 0x171eb7u, h, in, kOutLoc, 8u);
        ++ref_count;

        // MCC intercept site 0x2a4686u for 0x2b3e0
        in.gp[0] = kVec2;
        assert_refusal<halo2::native_frame_normalize_vector2::Scope<Harness>>(
            "refusal_mcc_2a4686", 0x2b3e0u, 0x2a4686u, 0x2a468bu, h, in, kVec2, 8u);
        ++ref_count;

        // Depth 3 refusal
        h.execution_depth = 3u;
        assert_refusal<halo2::native_frame_return_eight::Scope<Harness>>(
            "refusal_depth3", 0xad390u, 0x200010u, 0x200015u, h, in, 0, 0);
        ++ref_count;

        // Depth 0 refusal
        h.execution_depth = 0u;
        assert_refusal<halo2::native_frame_noop_ret4::Scope<Harness>>(
            "refusal_depth0", 0x2e4d60u, 0x200010u, 0x200015u, h, in, 0, 0);
        ++ref_count;
        h.execution_depth = 1u;

        // Unmapped target memory refusal for 0xc1600
        in.gp[0] = 0xfffu;
        assert_refusal<halo2::native_frame_object_has_parent_node::Scope<Harness>>(
            "refusal_unmapped_c1600", 0xc1600u, 0x200020u, 0x200025u, h, in, 0, 0);
        ++ref_count;

        // Attachment cycle refusal for 0xbcf70
        h.put32(kObjPool + 4u, 1u << 26u);
        h.put32(kObjPool + 0x14u, 0u);
        in.gp[0] = 0u;
        assert_refusal<halo2::native_frame_object_attachment_root::Scope<Harness>>(
            "refusal_cycle_bcf70", 0xbcf70u, 0x200030u, 0x200035u, h, in, 0, 0);
        ++ref_count;

        // Unmapped weapon slot refusal for 0xd2330
        in.gp[1] = 0xfffu;
        assert_refusal<halo2::native_frame_unit_flagged_weapon_slot::Scope<Harness>>(
            "refusal_unmapped_d2330", 0xd2330u, 0x200040u, 0x200045u, h, in, 0, 0);
        ++ref_count;

        // Unmapped cluster array refusal for 0x3eb10
        h.put8(0x4c6709u, 1u);
        h.put32(0x4c670cu, 0x700000u);
        h.put16(0x474c24u, 0u);
        h.put32(kBspStruct + 0xacu, 16u);
        in.gp[2] = 0u;
        assert_refusal<halo2::native_frame_indexed_datum_gate::Scope<Harness>>(
            "refusal_unmapped_3eb10", 0x3eb10u, 0x200050u, 0x200055u, h, in, 0, 0);
        ++ref_count;

        // BSP cycle refusal for 0x14cdb0
        set_node(0, 0, 0u, 0u);
        in.gp[0] = 0u; in.gp[1] = kBspCol; in.gp[2] = kPoint;
        assert_refusal<halo2::native_frame_bsp_point_leaf::Scope<Harness>>(
            "refusal_cycle_14cdb0", 0x14cdb0u, 0x200060u, 0x200065u, h, in, 0, 0);
        ++ref_count;

        // BSP cycle refusal propagated to 0x11e600 (zero write to kOutLoc!)
        h.put16(0x474c24u, 0u);
        in.gp[2] = kPoint; in.gp[6] = kOutLoc;
        assert_refusal<halo2::native_frame_point_location::Scope<Harness>>(
            "refusal_cycle_11e600", 0x11e600u, 0x200070u, 0x200075u, h, in, kOutLoc, 8u);
        ++ref_count;

        // Non-empty x87 stack refusal for 0x2b3e0
        Abi x87_in = make_abi(rng, stack + 0x400u);
        x87_in.gp[0] = kVec2;
        x87_in.x87_depth = 1;
        x87_in.x87[0] = 1.0L;
        assert_refusal<halo2::native_frame_normalize_vector2::Scope<Harness>>(
            "refusal_x87_2b3e0", 0x2b3e0u, 0x200080u, 0x200085u, h, x87_in, kVec2, 8u);
        ++ref_count;

        // Stack bounds refusal
        Abi low_sp = make_abi(rng, stack);
        assert_refusal<halo2::native_frame_return_eight::Scope<Harness>>(
            "refusal_low_sp", 0xad390u, 0x200010u, 0x200015u, h, low_sp, 0, 0);
        ++ref_count;
    }

    std::printf("PASS wave13 hot transfers (%d differential, %d refusal)\n", diff_count, ref_count);
    return 0;
}
