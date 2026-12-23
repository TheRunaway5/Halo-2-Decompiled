// Differential + refusal + sanitizer test suite for Wave 8 native frame direct transfers:
//   1. native_frame_transform_product   (0x145560, RET 4, 52B transforms + Port flags sync)
//   2. native_frame_basis_matrix        (0x144bf0, RET 0, forward/up/pos -> 52B matrix + Port flags sync)
//   3. native_frame_rotation_quaternion (0x2e4350, RET 4, positive / major_x / major_y / major_z + x87 C1)
//   4. native_frame_unit_chain          (0x0d2b00, RET 0, empty / passed / ended / found)
//   5. native_frame_charge_gate         (0x105fd0, RET 0, all 6 outcomes: charged/no_entries/empty_entry/second/first/closed)
//   6. native_frame_variant_option      (0x161530, RET 0, unvaried / varied-0 / varied-1)
#include "physics/runtime/native_tu15_frame_transform_product_scope.hpp"
#include "physics/runtime/native_tu15_frame_basis_matrix_scope.hpp"
#include "physics/runtime/native_tu15_frame_rotation_quaternion_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_chain_scope.hpp"
#include "physics/runtime/native_tu15_frame_charge_gate_scope.hpp"
#include "physics/runtime/native_tu15_frame_variant_option_scope.hpp"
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

void assert_equal(const char *tag, const Abi &a, const Abi &b, Word pca, Word pcb,
                  const SourceRuntimeMemory::Checkpoint &ma, const SourceRuntimeMemory::Checkpoint &mb) {
    if (!same(a, b)) {
        std::fprintf(stderr, "[%s] ABI mismatch\n", tag);
        differences(a, b);
        std::exit(1);
    }
    if (pca != pcb) {
        std::fprintf(stderr, "[%s] cursor mismatch: %#x vs %#x\n", tag, pca, pcb);
        std::exit(1);
    }
    if (ma != mb) {
        std::fprintf(stderr, "[%s] memory mismatch\n", tag);
        std::exit(1);
    }
}

void require(bool cond, const char *msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        std::exit(1);
    }
}

// ---------------------------------------------------------------------------
// 1. native_frame_transform_product (0x145560)
// ---------------------------------------------------------------------------
void test_transform_product() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x10000000u, 0x1000u);

    const Word left_addr = 0x10000100u;
    const Word right_addr = 0x10000200u;
    const Word out_addr = 0x10000300u;
    const Word sp = stack + 0x800u;
    const Word site = 0x16b28fu, resume = 0x16b294u;

    std::mt19937 rng(8001);
    std::uniform_real_distribution<float> dist(-4.0f, 4.0f);

    halo2::native_frame_transform_product::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        for (Word k = 0; k < 13u; ++k) {
            float lv = (i % 7 == 0 && k == 3) ? std::numeric_limits<float>::quiet_NaN() : dist(rng);
            float rv = (i % 7 == 1 && k == 0) ? 0.0f : dist(rng);
            h.putf(left_addr + 4u * k, lv);
            h.putf(right_addr + 4u * k, rv);
            h.put32(out_addr + 4u * k, 0xbaadf00du);
        }
        // In-place aliasing case (out == right) on every 4th iteration
        const Word dst = (i % 4 == 0) ? right_addr : out_addr;
        h.put32(sp, dst); // [ESP+0] before CALL becomes [ESP+4] inside 0x145560

        Abi a = make_abi(rng, sp);
        a.gp[1] = left_addr;  // ECX
        a.gp[2] = right_addr; // EDX
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x111111u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
        s_dir.flags.cf = !port.flags.cf;
        require(halo2::native_frame_transform_product::transfer_port(port, site, resume), "transform_product declined");
        s_dir.gp = port.gp;
        s_dir.flags = port.flags;
        const Abi out_dir = s_dir.save();
        const Word pc_dir = h.pc;
        const auto mem_dir = h.bank.checkpoint();

        h.bank.restore(base_mem);
        h.pc = site;
        State s_ref(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_ref.load(a);
        s_ref.push(site, resume);
        auto unreachable = [](State &) { std::terminate(); };
        require(halo2::native_transform_product_detail::bridge(s_ref, unreachable), "transform_product ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("transform_product", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    // Refusals: sp at top boundary (no room for [top] stack arg), nested depth
    const auto mem0 = h.bank.checkpoint();
    Abi bad = make_abi(rng, stack + 0x1000u);
    bad.gp[1] = left_addr; bad.gp[2] = right_addr;
    h.pc = 0x999999u;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_transform_product::transfer_live(s_bad, site, resume), "transform_product top OOB");
    require(h.pc == 0x999999u && h.bank.checkpoint() == mem0, "transform_product mutated on decline");
    h.execution_depth = 2;
    bad.gp[4] = sp;
    s_bad.load(bad);
    require(!halo2::native_frame_transform_product::transfer_live(s_bad, site, resume), "transform_product nested depth");
    h.execution_depth = 1;
    std::printf("  [PASS] native_frame_transform_product: 250 differential + 2 refusal cases\n");
}

// ---------------------------------------------------------------------------
// 2. native_frame_basis_matrix (0x144bf0)
// ---------------------------------------------------------------------------
void test_basis_matrix() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x10000000u, 0x1000u);
    h.putf(0x46a0d0u, 1.0f);

    const Word fwd_addr = 0x10000100u;
    const Word up_addr = 0x10000140u;
    const Word pos_addr = 0x10000180u;
    const Word mat_addr = 0x10000200u;
    const Word sp = stack + 0x800u;
    const Word site = 0x168f27u, resume = 0x168f2cu;

    std::mt19937 rng(8002);
    std::uniform_real_distribution<float> dist(-3.0f, 3.0f);

    halo2::native_frame_basis_matrix::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        for (Word k = 0; k < 3u; ++k) {
            h.putf(fwd_addr + 4u * k, (i % 8 == 0 && k == 1) ? std::numeric_limits<float>::quiet_NaN() : dist(rng));
            h.putf(up_addr + 4u * k, dist(rng));
            h.putf(pos_addr + 4u * k, dist(rng));
        }
        for (Word k = 0; k < 13u; ++k) h.put32(mat_addr + 4u * k, 0xdeadbeefu);

        Abi a = make_abi(rng, sp);
        a.gp[1] = fwd_addr; // ECX
        a.gp[0] = up_addr;  // EAX
        a.gp[6] = pos_addr; // ESI
        a.gp[2] = mat_addr; // EDX
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x222222u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
        s_dir.flags.zf = !port.flags.zf;
        require(halo2::native_frame_basis_matrix::transfer_port(port, site, resume), "basis_matrix declined");
        s_dir.gp = port.gp;
        s_dir.flags = port.flags;
        const Abi out_dir = s_dir.save();
        const Word pc_dir = h.pc;
        const auto mem_dir = h.bank.checkpoint();

        h.bank.restore(base_mem);
        h.pc = site;
        State s_ref(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_ref.load(a);
        s_ref.push(site, resume);
        auto unreachable = [](State &) { std::terminate(); };
        require(halo2::native_basis_matrix_detail::bridge(s_ref, unreachable), "basis_matrix ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("basis_matrix", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    const auto mem0 = h.bank.checkpoint();
    Abi bad = make_abi(rng, stack + 12u);
    bad.gp[1] = fwd_addr; bad.gp[0] = up_addr; bad.gp[6] = pos_addr; bad.gp[2] = mat_addr;
    h.pc = 0x777777u;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_basis_matrix::transfer_live(s_bad, site, resume), "basis_matrix <16B stack");
    require(h.pc == 0x777777u && h.bank.checkpoint() == mem0, "basis_matrix mutated on decline");
    s_bad.other_flags = 0x400u;
    bad.gp[4] = sp;
    s_bad.load(bad);
    s_bad.other_flags = 0x400u;
    require(!halo2::native_frame_basis_matrix::transfer_live(s_bad, site, resume), "basis_matrix other_flags");
    std::printf("  [PASS] native_frame_basis_matrix: 250 differential + 2 refusal cases\n");
}

// ---------------------------------------------------------------------------
// 3. native_frame_rotation_quaternion (0x2e4350)
// ---------------------------------------------------------------------------
void test_rotation_quaternion() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x10000000u, 0x1000u);
    h.putf(0x46a0e8u, 0.0f);
    h.putf(0x46a0d0u, 1.0f);
    h.putf(0x46a0ccu, 0.5f);

    const Word mat_addr = 0x10000100u;
    const Word quat_addr = 0x10000200u;
    const Word sp = stack + 0x800u;
    const Word site = 0x1d9287u, resume = 0x1d928cu;

    std::mt19937 rng(8003);
    std::uniform_real_distribution<float> dist(-1.0f, 1.0f);

    halo2::native_frame_rotation_quaternion::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        // Construct orthonormal rotation matrices covering positive trace + major_x/y/z
        float m[12]{};
        const int mode = i % 5;
        if (mode == 0) {
            // Identity / small angle -> positive trace
            float ax = dist(rng) * 0.4f, ay = dist(rng) * 0.4f, az = dist(rng) * 0.4f;
            float qx = ax, qy = ay, qz = az, qw = 1.0f;
            float n = std::sqrt(qx*qx + qy*qy + qz*qz + qw*qw);
            qx /= n; qy /= n; qz /= n; qw /= n;
            m[0] = 1 - 2*(qy*qy + qz*qz); m[1] = 2*(qx*qy + qz*qw);     m[2] = 2*(qx*qz - qy*qw);
            m[4] = 2*(qx*qy - qz*qw);     m[5] = 1 - 2*(qx*qx + qz*qz); m[6] = 2*(qy*qz + qx*qw);
            m[8] = 2*(qx*qz + qy*qw);     m[9] = 2*(qy*qz - qx*qw);     m[10] = 1 - 2*(qx*qx + qy*qy);
        } else if (mode == 1) {
            // 180 deg around X -> major_x (m00 = 1, m11 = -1, m22 = -1, trace = -1)
            m[0] = 1.0f; m[5] = -1.0f; m[10] = -1.0f;
            m[1] = dist(rng) * 0.05f; m[4] = -m[1];
        } else if (mode == 2) {
            // 180 deg around Y -> major_y
            m[0] = -1.0f; m[5] = 1.0f; m[10] = -1.0f;
            m[2] = dist(rng) * 0.05f; m[8] = -m[2];
        } else if (mode == 3) {
            // 180 deg around Z -> major_z
            m[0] = -1.0f; m[5] = -1.0f; m[10] = 1.0f;
            m[6] = dist(rng) * 0.05f; m[9] = -m[6];
        } else {
            // Arbitrary random unit quaternion
            float qx = dist(rng), qy = dist(rng), qz = dist(rng), qw = dist(rng);
            float n = std::sqrt(qx*qx + qy*qy + qz*qz + qw*qw) + 1e-6f;
            qx /= n; qy /= n; qz /= n; qw /= n;
            m[0] = 1 - 2*(qy*qy + qz*qz); m[1] = 2*(qx*qy + qz*qw);     m[2] = 2*(qx*qz - qy*qw);
            m[4] = 2*(qx*qy - qz*qw);     m[5] = 1 - 2*(qx*qx + qz*qz); m[6] = 2*(qy*qz + qx*qw);
            m[8] = 2*(qx*qz + qy*qw);     m[9] = 2*(qy*qz - qx*qw);     m[10] = 1 - 2*(qx*qx + qy*qy);
        }
        for (Word k = 0; k < 12u; ++k) h.putf(mat_addr + 4u * k, m[k]);
        for (Word k = 0; k < 4u; ++k) h.put32(quat_addr + 4u * k, 0xdeadbeefu);
        h.put32(sp, mat_addr);

        Abi a = make_abi(rng, sp);
        a.gp[1] = quat_addr; // ECX
        a.x87_status = std::uint16_t((i & 7) << 11);
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x333333u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
        s_dir.flags.cf = !port.flags.cf;
        require(halo2::native_frame_rotation_quaternion::transfer_port(port, site, resume), "rot_quat declined");
        s_dir.gp = port.gp;
        s_dir.flags = port.flags;
        const Abi out_dir = s_dir.save();
        const Word pc_dir = h.pc;
        const auto mem_dir = h.bank.checkpoint();

        h.bank.restore(base_mem);
        h.pc = site;
        State s_ref(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_ref.load(a);
        s_ref.push(site, resume);
        auto unreachable = [](State &) { std::terminate(); };
        require(halo2::native_rotation_quaternion_detail::bridge(s_ref, unreachable), "rot_quat ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("rotation_quaternion", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    const auto mem0 = h.bank.checkpoint();
    Abi bad = make_abi(rng, stack + 32u);
    bad.gp[1] = quat_addr;
    h.pc = 0x666666u;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_rotation_quaternion::transfer_live(s_bad, site, resume), "rot_quat <36B stack");
    require(h.pc == 0x666666u && h.bank.checkpoint() == mem0, "rot_quat mutated on decline");
    bad.gp[4] = sp;
    s_bad.load(bad);
    s_bad.fp.push(1.0L);
    require(!halo2::native_frame_rotation_quaternion::transfer_live(s_bad, site, resume), "rot_quat non-empty x87");
    std::printf("  [PASS] native_frame_rotation_quaternion: 250 differential + 2 refusal cases\n");
}

// ---------------------------------------------------------------------------
// 4. native_frame_unit_chain (0x0d2b00)
// ---------------------------------------------------------------------------
void test_unit_chain() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x4ec000u, 0x1000u);
    h.mount_page(0x10000000u, 0x4000u);

    const Word table_addr = 0x10000100u;
    const Word datums_addr = 0x10000200u;
    const Word cursor_addr = 0x10000400u;
    const Word obj0 = 0x10001000u;
    const Word obj1 = 0x10001400u;
    const Word obj2 = 0x10001800u;
    h.put32(0x4ecbd0u, table_addr);
    h.put32(table_addr + 0x44u, datums_addr);
    h.put32(datums_addr + 12u * 0u + 8u, obj0);
    h.put32(datums_addr + 12u * 1u + 8u, obj1);
    h.put32(datums_addr + 12u * 2u + 8u, obj2);

    const Word sp = stack + 0x800u;
    const Word site = 0x1ae750u, resume = 0x1ae755u;
    std::mt19937 rng(8004);

    halo2::native_frame_unit_chain::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        const int mode = i % 4;
        h.put32(cursor_addr + 4u, 0xaaaaaaaau);
        h.put16(cursor_addr + 8u, 0xbbbbu);
        if (mode == 0) {
            // empty
            h.put32(cursor_addr + 0xcu, 0xffffffffu);
        } else if (mode == 1) {
            // first object is biped (type 0) -> found immediately
            h.put32(cursor_addr + 0xcu, 0xe0000000u);
            h.put32(obj0 + 0xcu, 0xffffffffu);
            h.put8(obj0 + 0xaau, 0u);
            h.put16(obj0 + 0x1fcu, std::uint16_t(0x100u + i));
        } else if (mode == 2) {
            // obj0 (type 2 = weapon, skipped) -> obj1 (type 1 = vehicle, found) -> obj2
            h.put32(cursor_addr + 0xcu, 0xe0000000u);
            h.put32(obj0 + 0xcu, 0xe0010001u);
            h.put8(obj0 + 0xaau, 2u);
            h.put32(obj1 + 0xcu, 0xe0020002u);
            h.put8(obj1 + 0xaau, 1u);
            h.put16(obj1 + 0x1fcu, std::uint16_t(0x200u + i));
        } else {
            // obj0 (type 5) -> obj1 (type 7) -> NONE (ended)
            h.put32(cursor_addr + 0xcu, 0xe0000000u);
            h.put32(obj0 + 0xcu, 0xe0010001u);
            h.put8(obj0 + 0xaau, 5u);
            h.put32(obj1 + 0xcu, 0xffffffffu);
            h.put8(obj1 + 0xaau, 7u);
        }

        Abi a = make_abi(rng, sp);
        a.gp[6] = cursor_addr; // ESI
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x444444u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
        require(halo2::native_frame_unit_chain::transfer_port(port, site, resume), "unit_chain declined");
        s_dir.gp = port.gp;
        s_dir.flags = port.flags;
        const Abi out_dir = s_dir.save();
        const Word pc_dir = h.pc;
        const auto mem_dir = h.bank.checkpoint();

        h.bank.restore(base_mem);
        h.pc = site;
        State s_ref(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_ref.load(a);
        s_ref.push(site, resume);
        auto unreachable = [](State &) { std::terminate(); };
        require(halo2::native_unit_chain_detail::bridge(s_ref, unreachable), "unit_chain ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("unit_chain", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    const auto mem0 = h.bank.checkpoint();
    Abi bad = make_abi(rng, stack + 8u);
    bad.gp[6] = cursor_addr;
    h.pc = 0x555555u;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_unit_chain::transfer_live(s_bad, site, resume), "unit_chain <12B stack");
    require(h.pc == 0x555555u && h.bank.checkpoint() == mem0, "unit_chain mutated on decline");
    h.execution_depth = 2;
    bad.gp[4] = sp;
    s_bad.load(bad);
    require(!halo2::native_frame_unit_chain::transfer_live(s_bad, site, resume), "unit_chain nested depth");
    h.execution_depth = 1;
    std::printf("  [PASS] native_frame_unit_chain: 250 differential + 2 refusal cases\n");
}

// ---------------------------------------------------------------------------
// 5. native_frame_charge_gate (0x105fd0)
// ---------------------------------------------------------------------------
void test_charge_gate() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x4ec000u, 0x1000u);
    h.mount_page(0x4f0000u, 0x1000u);
    h.mount_page(0x10000000u, 0x4000u);

    h.putf(0x46a0d0u, 1.0f);
    const Word table_addr = 0x10000100u;
    const Word datums_addr = 0x10000200u;
    const Word tags_addr = 0x10000400u;
    const Word obj_addr = 0x10001000u;
    const Word def_addr = 0x10002000u;
    const Word entries_addr = 0x10002800u;
    h.put32(0x4ecbd0u, table_addr);
    h.put32(table_addr + 0x44u, datums_addr);
    h.put32(0x4f0414u, tags_addr);

    const Word sp = stack + 0x800u;
    const Word site = 0x15c5ceu, resume = 0x15c5d3u;
    std::mt19937 rng(8005);

    halo2::native_frame_charge_gate::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        const Word slot = Word(i % 16);
        const Word handle = 0xe1000000u | slot;
        const Word tag_slot = Word((i * 3) % 16);
        const Word tag_handle = 0xe2000000u | tag_slot;
        h.put32(datums_addr + 12u * slot + 8u, obj_addr);
        h.put32(obj_addr + 0u, tag_handle);
        h.put32(tags_addr + 16u * tag_slot + 8u, def_addr);

        const int outcome = i % 6;
        float ch = (outcome == 0) ? ((i & 1) ? 1.0f : std::numeric_limits<float>::quiet_NaN()) : 0.25f;
        h.putf(obj_addr + 0x184u, ch);
        h.put32(def_addr + 0x2c0u, outcome == 1 ? 0u : 2u);
        h.put32(def_addr + 0x2c4u, entries_addr);
        h.put16(entries_addr + 0xau, outcome == 2 ? std::uint16_t(0u) : std::uint16_t(5u));
        h.put16(obj_addr + 0x22cu, outcome == 3 ? std::uint16_t(1u) : std::uint16_t(0u));
        h.put16(obj_addr + 0x22au, outcome == 4 ? std::uint16_t(1u) : std::uint16_t(0u));

        Abi a = make_abi(rng, sp);
        a.gp[0] = handle; // EAX
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x555555u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
        require(halo2::native_frame_charge_gate::transfer_port(port, site, resume), "charge_gate declined");
        s_dir.gp = port.gp;
        s_dir.flags = port.flags;
        const Abi out_dir = s_dir.save();
        const Word pc_dir = h.pc;
        const auto mem_dir = h.bank.checkpoint();

        h.bank.restore(base_mem);
        h.pc = site;
        State s_ref(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_ref.load(a);
        s_ref.push(site, resume);
        auto unreachable = [](State &) { std::terminate(); };
        require(halo2::native_charge_gate_detail::bridge(s_ref, unreachable), "charge_gate ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("charge_gate", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    const auto mem0 = h.bank.checkpoint();
    Abi bad = make_abi(rng, stack + 4u);
    bad.gp[0] = 0xe1000000u;
    h.pc = 0x888888u;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_charge_gate::transfer_live(s_bad, site, resume), "charge_gate <8B stack");
    require(h.pc == 0x888888u && h.bank.checkpoint() == mem0, "charge_gate mutated on decline");
    h.trace = true;
    bad.gp[4] = sp;
    s_bad.load(bad);
    require(!halo2::native_frame_charge_gate::transfer_live(s_bad, site, resume), "charge_gate trace active");
    h.trace = false;
    std::printf("  [PASS] native_frame_charge_gate: 250 differential + 2 refusal cases\n");
}

// ---------------------------------------------------------------------------
// 6. native_frame_variant_option (0x161530)
// ---------------------------------------------------------------------------
void test_variant_option() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x4f3000u, 0x1000u);
    h.mount_page(0x4f6000u, 0x1000u);
    h.mount_page(0x56d000u, 0x2000u);
    h.mount_page(0x10000000u, 0x2000u);

    const Word session_addr = 0x10000100u;
    const Word game_state_addr = 0x10001200u;
    h.put32(0x4f63b8u, session_addr);
    h.put32(0x4f3218u, game_state_addr);

    const Word sp = stack + 0x800u;
    const Word site = 0x1f01e0u, resume = 0x1f01e5u;
    std::mt19937 rng(8006);

    halo2::native_frame_variant_option::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        const Word idx = Word(i % 8);
        h.put32(session_addr + 0xc14u, idx);
        const int mode = i % 3;
        h.put32(0x56dfa0u + 4u * idx, mode == 0 ? 0u : 0x20000000u);
        h.put8(game_state_addr + 0x184u, mode == 2 ? 0x55u : 0x54u);

        Abi a = make_abi(rng, sp);
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x666666u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        if (i & 1) {
            MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
            require(halo2::native_frame_variant_option::transfer_port(port, site, resume), "variant_option port declined");
            s_dir.gp = port.gp;
            s_dir.flags = port.flags;
        } else {
            require(halo2::native_frame_variant_option::transfer_live(s_dir, site, resume), "variant_option live declined");
        }
        const Abi out_dir = s_dir.save();
        const Word pc_dir = h.pc;
        const auto mem_dir = h.bank.checkpoint();

        h.bank.restore(base_mem);
        h.pc = site;
        State s_ref(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_ref.load(a);
        s_ref.push(site, resume);
        auto unreachable = [](State &) { std::terminate(); };
        require(halo2::native_variant_option_detail::bridge(s_ref, unreachable), "variant_option ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("variant_option", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    const auto mem0 = h.bank.checkpoint();
    Abi bad = make_abi(rng, stack);
    h.pc = 0x444444u;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_variant_option::transfer_live(s_bad, site, resume), "variant_option <4B stack");
    require(h.pc == 0x444444u && h.bank.checkpoint() == mem0, "variant_option mutated on decline");
    bad.gp[4] = sp + 2u;
    s_bad.load(bad);
    require(!halo2::native_frame_variant_option::transfer_live(s_bad, site, resume), "variant_option unaligned sp");
    std::printf("  [PASS] native_frame_variant_option: 250 differential + 2 refusal cases\n");
}
} // namespace

int main() {
    test_transform_product();
    test_basis_matrix();
    test_rotation_quaternion();
    test_unit_chain();
    test_charge_gate();
    test_variant_option();
    std::printf("ALL WAVE 8 DIFFERENTIAL & REFUSAL TESTS PASSED\n");
    return 0;
}
