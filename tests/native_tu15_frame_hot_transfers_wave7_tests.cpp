// Differential + refusal + sanitizer test suite for Wave 7 native frame direct transfers:
//   1. native_frame_perpendicular        (0x11fa50, horizontal / short_length / zero_length + Port flags sync)
//   2. native_frame_quaternion_matrix    (0x144910, scaled / degenerate + Port flags sync)
//   3. native_frame_session_variant      (0x15dd10, all 5 branches + transfer_port & transfer_live)
//   4. native_frame_unit_direction_table (0x148de0, LCG + table copy + tick::Port & world::Port + remapped refusal)
//   5. native_frame_unit_override        (0x0e3310, transfer_live across all 4 branches + refusal)
#include "physics/runtime/native_tu15_frame_perpendicular_scope.hpp"
#include "physics/runtime/native_tu15_frame_quaternion_matrix_scope.hpp"
#include "physics/runtime/native_tu15_frame_session_variant_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_direction_table_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_override_scope.hpp"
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

struct MockWorldPublication {
    Word *cursor{};
    std::span<const Word> remapped{};
};

struct MockWorldPort {
    State &s;
    MockWorldPublication publication;
    void *trace = nullptr;
    std::array<Word, 8> gp;
    decltype(State::flags) flags;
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
// 1. native_frame_perpendicular (0x11fa50)
// ---------------------------------------------------------------------------
void test_perpendicular() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x474000u, 0x1000u);
    h.mount_page(0x10000000u, 0x1000u);

    h.putf(0x46a0d0u, 1.0f);
    h.putf(0x46a0ecu, 0.0001f);
    const Word axis_addr = 0x10000040u;
    h.put32(0x474d08u, axis_addr);
    h.putf(axis_addr + 0u, 1.0f);
    h.putf(axis_addr + 4u, 0.0f);
    h.putf(axis_addr + 8u, 0.0f);

    const Word vec_addr = 0x10000100u;
    const Word out_addr = 0x10000200u;
    const Word sp = stack + 0x800u;
    const Word site = 0x2450c8u, resume = 0x2450cdu;

    std::mt19937 rng(7001);
    std::uniform_real_distribution<float> dist(-5.0f, 5.0f);

    halo2::native_frame_perpendicular::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        float vx = dist(rng), vy = dist(rng), vz = dist(rng);
        if (i % 6 == 0) { vx = 0.0f; vy = 0.0f; vz = 1.0f; }                     // zero_length / short_length
        else if (i % 6 == 1) { vx = 1e-6f; vy = -2e-6f; vz = 1.0f; }             // short_length
        else if (i % 6 == 2) { vx = 0.0f; vy = 0.0f; vz = 0.0f; }                // all zero
        else if (i % 6 == 3) { vx = -0.0f; vy = 0.0f; vz = -1.0f; }              // signed zero
        else if (i % 6 == 4) { vx = std::numeric_limits<float>::quiet_NaN(); }   // NaN

        h.putf(vec_addr + 0u, vx);
        h.putf(vec_addr + 4u, vy);
        h.putf(vec_addr + 8u, vz);
        h.put32(out_addr + 0u, 0xdeadbeefu);
        h.put32(out_addr + 4u, 0xdeadbeefu);
        h.put32(out_addr + 8u, 0xdeadbeefu);

        Abi a = make_abi(rng, sp);
        a.gp[1] = vec_addr; // ECX
        a.gp[2] = out_addr; // EDX
        a.x87_status = std::uint16_t((i & 7) << 11);
        const auto base_mem = h.bank.checkpoint();

        // Direct path via Port (with mismatched s.flags to verify port flags sync)
        h.pc = 0x111111u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
        s_dir.flags.cf = !port.flags.cf;
        s_dir.flags.zf = !port.flags.zf;
        const bool ok = halo2::native_frame_perpendicular::transfer_port(port, site, resume);
        require(ok, "perpendicular direct transfer declined");
        s_dir.gp = port.gp;
        s_dir.flags = port.flags;
        const Abi out_dir = s_dir.save();
        const Word pc_dir = h.pc;
        const auto mem_dir = h.bank.checkpoint();

        // Reference path
        h.bank.restore(base_mem);
        h.pc = site;
        State s_ref(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_ref.load(a);
        s_ref.push(site, resume);
        auto unreachable = [](State &) { std::terminate(); };
        require(halo2::native_perpendicular_detail::bridge(s_ref, unreachable), "perpendicular ref bridge failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("perpendicular", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    // Refusals: zero mutation guaranteed
    auto check_refusal = [&](const char *why, auto mutate_setup, Word bad_sp) {
        const auto mem0 = h.bank.checkpoint();
        Abi a = make_abi(rng, bad_sp);
        a.gp[1] = vec_addr;
        a.gp[2] = out_addr;
        h.pc = 0x999999u;
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(a);
        MockPort port{s, s.gp, s.flags, &h.pc, nullptr};
        mutate_setup(s, port);
        const auto before_gp = s.gp;
        const bool ok = halo2::native_frame_perpendicular::transfer_port(port, site, resume);
        require(!ok, why);
        require(s.gp == before_gp, "perpendicular mutated s.gp on decline");
        require(h.pc == 0x999999u, "perpendicular mutated pc on decline");
        require(h.bank.checkpoint() == mem0, "perpendicular mutated memory on decline");
    };
    check_refusal("perpendicular bad alignment", [](State &, MockPort &) {}, sp - 2u);
    check_refusal("perpendicular insufficient stack (<24)", [](State &, MockPort &) {}, stack + 20u);
    check_refusal("perpendicular non-empty x87", [](State &s, MockPort &) { s.fp.push(1.0L); }, sp);
    check_refusal("perpendicular trace active", [](State &, MockPort &p) { p.trace = reinterpret_cast<void *>(1); }, sp);
    h.execution_depth = 2;
    check_refusal("perpendicular nested depth", [](State &, MockPort &) {}, sp);
    h.execution_depth = 1;
    check_refusal("perpendicular other_flags", [](State &s, MockPort &) { s.other_flags = 0x400u; }, sp);
    std::printf("  [PASS] native_frame_perpendicular: 250 differential + 6 refusal cases\n");
}

// ---------------------------------------------------------------------------
// 2. native_frame_quaternion_matrix (0x144910)
// ---------------------------------------------------------------------------
void test_quaternion_matrix() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x10000000u, 0x1000u);

    h.putf(0x46a0d0u, 1.0f);
    h.putf(0x46a0ecu, 0.0001f);
    h.putf(0x46a11cu, 2.0f);

    const Word q_addr = 0x10000100u;
    const Word m_addr = 0x10000200u;
    const Word sp = stack + 0x800u;
    const Word site = 0x144cb3u, resume = 0x144cb8u;

    std::mt19937 rng(7002);
    std::uniform_real_distribution<float> dist(-2.0f, 2.0f);

    halo2::native_frame_quaternion_matrix::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        float qx = dist(rng), qy = dist(rng), qz = dist(rng), qw = dist(rng);
        if (i % 5 == 0) { qx = qy = qz = qw = 0.0f; }                      // degenerate
        else if (i % 5 == 1) { qx = 1e-4f; qy = 0.0f; qz = 0.0f; qw = 0.0f; } // degenerate <= least
        else if (i % 5 == 2) { qx = std::numeric_limits<float>::quiet_NaN(); } // NaN
        else if (i % 5 == 3) { qx = 0.0f; qy = 0.0f; qz = 0.0f; qw = 1.0f; }   // identity

        h.putf(q_addr + 0u, qx);
        h.putf(q_addr + 4u, qy);
        h.putf(q_addr + 8u, qz);
        h.putf(q_addr + 12u, qw);
        for (Word off = 0; off < 36u; off += 4u) h.put32(m_addr + off, 0xbaadf00du);

        Abi a = make_abi(rng, sp);
        a.gp[1] = q_addr; // ECX
        a.gp[0] = m_addr; // EAX
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x222222u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
        s_dir.flags.cf = !port.flags.cf;
        require(halo2::native_frame_quaternion_matrix::transfer_port(port, site, resume), "quat_matrix declined");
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
        require(halo2::native_quaternion_matrix_detail::bridge(s_ref, unreachable), "quat_matrix ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("quaternion_matrix", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    // Refusals
    const auto mem0 = h.bank.checkpoint();
    Abi bad = make_abi(rng, stack + 12u);
    bad.gp[1] = q_addr; bad.gp[0] = m_addr;
    h.pc = 0x777777u;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_quaternion_matrix::transfer_live(s_bad, site, resume), "quat_matrix <16B stack");
    require(h.pc == 0x777777u && h.bank.checkpoint() == mem0, "quat_matrix mutated on decline");

    h.execution_depth = 2;
    Abi ok_a = make_abi(rng, sp);
    ok_a.gp[1] = q_addr; ok_a.gp[0] = m_addr;
    s_bad.load(ok_a);
    require(!halo2::native_frame_quaternion_matrix::transfer_live(s_bad, site, resume), "quat_matrix nested depth");
    h.execution_depth = 1;
    std::printf("  [PASS] native_frame_quaternion_matrix: 250 differential + 2 refusal cases\n");
}

// ---------------------------------------------------------------------------
// 3. native_frame_session_variant (0x15dd10)
// ---------------------------------------------------------------------------
void test_session_variant() {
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
    const Word site = 0x15e71eu, resume = 0x15e723u;
    std::mt19937 rng(7003);

    halo2::native_frame_session_variant::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        const Word idx = Word(i % 8);
        h.put32(session_addr + 0xc14u, idx);
        const int branch = i % 5;
        h.put32(0x56dfa0u + 4u * idx, branch == 0 ? 0u : 0x12345678u);
        h.put16(session_addr + 0x6cu, branch == 1 ? 2u : 1u);
        h.put8(game_state_addr + 0xcu, branch == 2 ? 4u : 2u);
        h.put32(session_addr + 0xc04u, branch == 3 ? 1u : 0u);

        Abi a = make_abi(rng, sp);
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x333333u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        if (i & 1) {
            MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
            require(halo2::native_frame_session_variant::transfer_port(port, site, resume), "session_variant port declined");
            s_dir.gp = port.gp;
            s_dir.flags = port.flags;
        } else {
            require(halo2::native_frame_session_variant::transfer_live(s_dir, site, resume), "session_variant live declined");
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
        require(halo2::native_session_variant_detail::bridge(s_ref, unreachable), "session_variant ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("session_variant", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    const auto mem0 = h.bank.checkpoint();
    Abi bad = make_abi(rng, stack + 4u);
    h.pc = 0x888888u;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_session_variant::transfer_live(s_bad, site, resume), "session_variant <8B stack");
    require(h.pc == 0x888888u && h.bank.checkpoint() == mem0, "session_variant mutated on decline");
    std::printf("  [PASS] native_frame_session_variant: 250 differential + 1 refusal case\n");
}

// ---------------------------------------------------------------------------
// 4. native_frame_unit_direction_table (0x148de0)
// ---------------------------------------------------------------------------
void test_unit_direction_table() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    // Direction table: 0x44b8e8 .. 0x44b8e8 + 0x402 * 12 = 0x44e900
    h.mount_page(0x44b000u, 0x4000u);
    h.mount_page(0x10000000u, 0x1000u);

    std::mt19937 rng(7004);
    for (Word idx = 0; idx < 0x402u; ++idx) {
        const Word base = 0x44b8e8u + idx * 12u;
        h.put32(base + 0u, std::uint32_t(rng()));
        h.put32(base + 4u, std::uint32_t(rng()));
        h.put32(base + 8u, std::uint32_t(rng()));
    }

    const Word seed_addr = 0x10000100u;
    const Word out_addr = 0x10000200u;
    const Word sp = stack + 0x800u;
    const Word site = 0x252879u, resume = 0x25287eu;

    halo2::native_frame_unit_direction_table::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        h.put32(seed_addr, std::uint32_t(rng()));
        h.put32(out_addr + 0u, 0xdeadbeefu);
        h.put32(out_addr + 4u, 0xdeadbeefu);
        h.put32(out_addr + 8u, 0xdeadbeefu);

        Abi a = make_abi(rng, sp);
        a.gp[2] = seed_addr; // EDX
        a.gp[0] = out_addr;  // EAX
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x444444u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        if (i & 1) {
            // Exercise world::Port shape (publication.cursor, empty remapped)
            MockWorldPort wport{s_dir, MockWorldPublication{&h.pc, {}}, nullptr, s_dir.gp, s_dir.flags};
            s_dir.flags.cf = !wport.flags.cf;
            require(halo2::native_frame_unit_direction_table::transfer_port(wport, site, resume), "unit_dir world port declined");
            s_dir.gp = wport.gp;
            s_dir.flags = wport.flags;
        } else {
            MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
            require(halo2::native_frame_unit_direction_table::transfer_port(port, site, resume), "unit_dir port declined");
            s_dir.gp = port.gp;
            s_dir.flags = port.flags;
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
        require(halo2::native_effect_particle_frame_sample_unit_direction_table_detail::bridge(s_ref, unreachable), "unit_dir ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("unit_direction_table", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    // Refusal: non-empty remapped in world::Port + <8B stack
    const auto mem0 = h.bank.checkpoint();
    Abi a = make_abi(rng, sp);
    a.gp[2] = seed_addr; a.gp[0] = out_addr;
    h.pc = 0x555555u;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(a);
    const Word dummy_remap[1]{1u};
    MockWorldPort wbad{s_bad, MockWorldPublication{&h.pc, dummy_remap}, nullptr, s_bad.gp, s_bad.flags};
    require(!halo2::native_frame_unit_direction_table::transfer_port(wbad, site, resume), "unit_dir remapped refusal");
    require(h.pc == 0x555555u && h.bank.checkpoint() == mem0, "unit_dir mutated on remapped decline");

    a.gp[4] = stack + 4u;
    s_bad.load(a);
    require(!halo2::native_frame_unit_direction_table::transfer_live(s_bad, site, resume), "unit_dir <8B stack");
    std::printf("  [PASS] native_frame_unit_direction_table: 250 differential + 2 refusal cases\n");
}

// ---------------------------------------------------------------------------
// 5. native_frame_unit_override::transfer_live (0x0e3310)
// ---------------------------------------------------------------------------
void test_unit_override_live() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x4ec000u, 0x1000u);
    h.mount_page(0x10000000u, 0x2000u);

    const Word table_addr = 0x10000100u;
    const Word datums_addr = 0x10000200u;
    const Word unit_addr = 0x10001000u;
    h.put32(0x4ecbd0u, table_addr);
    h.put32(table_addr + 0x44u, datums_addr);

    const Word sp = stack + 0x800u;
    const Word site = 0xe4dccu, resume = 0xe4dd1u;
    std::mt19937 rng(7005);

    halo2::native_frame_unit_override::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        const Word slot = Word(i % 16);
        const Word handle = 0xe0000000u | slot;
        h.put32(datums_addr + 12u * slot + 8u, unit_addr);
        const int branch = i % 4;
        h.put8(unit_addr + 0x3dcu, branch == 0 ? 3u : 6u);
        h.put8(unit_addr + 0x3f8u, branch == 1 ? 0u : 1u);
        h.put16(unit_addr + 0x348u, branch == 3 ? std::uint16_t(1u << 13) : std::uint16_t(0u));

        Abi a = make_abi(rng, sp);
        a.gp[0] = handle;
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x666666u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        require(halo2::native_frame_unit_override::transfer_live(s_dir, site, resume, handle), "unit_override live declined");
        const Abi out_dir = s_dir.save();
        const Word pc_dir = h.pc;
        const auto mem_dir = h.bank.checkpoint();

        h.bank.restore(base_mem);
        h.pc = site;
        State s_ref(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_ref.load(a);
        s_ref.push(site, resume);
        auto unreachable = [](State &) { std::terminate(); };
        require(halo2::native_unit_override_detail::bridge(s_ref, unreachable), "unit_override ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("unit_override_live", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    Abi bad = make_abi(rng, stack + 2u);
    bad.gp[0] = 0xe0000000u;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_unit_override::transfer_live(s_bad, site, resume, bad.gp[0]), "unit_override bad sp");
    std::printf("  [PASS] native_frame_unit_override::transfer_live: 250 differential + 1 refusal case\n");
}
} // namespace

int main() {
    test_perpendicular();
    test_quaternion_matrix();
    test_session_variant();
    test_unit_direction_table();
    test_unit_override_live();
    std::printf("ALL WAVE 7 DIFFERENTIAL & REFUSAL TESTS PASSED\n");
    return 0;
}
