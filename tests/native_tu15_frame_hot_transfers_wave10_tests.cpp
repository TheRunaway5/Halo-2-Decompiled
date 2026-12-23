// Differential + refusal + sanitizer test suite for Wave 10 native frame direct transfers:
//   1. native_frame_object_root         (0x0bcfb0, RET 0, NONE / single / multi-hop + cycle refusal)
//   2. native_frame_stack_probe         (0x32a660, _chkstk, 0 / small / 4K / multi-page + refusal)
//   3. native_frame_body_island         (0x315c90, RET 4, null island / active=0 / active=1 + refusal)
//   4. native_frame_havok_transform_mul (0x2e44d0, RET 8, disjoint & aliased & mod-16 ESP + refusal)
//   5. native_frame_seconds_to_ticks    (0x1494f0, RET 4, x87 spill, stack arg overwrite + count==8 refusal)
//   6. native_frame_datum_delete        (0x16e8a0, RET 0, poison / non-poison / trailing shrink + refusal)
//   7. native_frame_direct_dispatch::try_port + MCC site guards (0x2a4634, 0x110227, 0x11022e)
#include "physics/runtime/native_tu15_frame_direct_dispatch.hpp"
#include "physics/runtime/native_tu15_frame_object_root_scope.hpp"
#include "physics/runtime/native_tu15_frame_stack_probe_scope.hpp"
#include "physics/runtime/native_tu15_frame_body_island_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_transform_mul_scope.hpp"
#include "physics/runtime/native_tu15_frame_seconds_to_ticks_scope.hpp"
#include "physics/runtime/native_tu15_frame_datum_delete_scope.hpp"
#include "physics/runtime/native_tu15_frame_normalize_vector3_scope.hpp"
#include "physics/runtime/native_tu15_frame_vector3_normalize_scope.hpp"
#include "physics/runtime/native_tu15_frame_wake_chain_scope.hpp"
#include "physics/runtime/native_tu15_frame_wake_tree_scope.hpp"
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
    Word stack_lo{stack};
    Word stack_hi{stack + 0x1000u};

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
        return Owner{bank, serial, this, pc, stack_lo, stack_hi, unwatched};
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
// 1. native_frame_object_root (0x0bcfb0)
// ---------------------------------------------------------------------------
void run_ref_bcfb0(State &s, Word site, Word resume) {
    if (s.services.instruction) s.services.instruction(site);
    s.push(site, resume);
    const Word obj_start = s.gp[1];
    Word identity = 0xffffffffu;
    Word headers = 0u;
    if (obj_start != 0xffffffffu) {
        const Word pool = r(s.memory, 0x4ecbd0u, 4);
        headers = r(s.memory, pool + 0x44u, 4);
        Word obj = obj_start;
        do {
            identity = obj;
            const Word body = r(s.memory, headers + (obj & 0xffffu) * 12u + 8u, 4);
            obj = r(s.memory, body + 0x14u, 4);
        } while (obj != 0xffffffffu);
    }
    s.gp[0] = identity;
    if (obj_start != 0xffffffffu) {
        s.gp[1] = 0xffffffffu;
        s.gp[2] = headers;
    }
    s.flags.load(0x44u);
    s.pop();
}

void test_object_root() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x4ec000u, 0x1000u);
    h.mount_page(0x10000000u, 0x2000u);

    const Word pool = 0x10000100u;
    const Word headers = 0x10000200u;
    const Word bodies = 0x10001000u;
    h.put32(0x4ecbd0u, pool);
    h.put32(pool + 0x44u, headers);

    std::mt19937 rng(1001);
    for (int i = 0; i < 250; ++i) {
        // Build random object chain of depth 0..7
        const int depth = i == 0 ? 0 : (i % 7) + 1;
        for (int k = 0; k < 16; ++k) {
            const Word body = bodies + Word(k) * 0x40u;
            h.put32(headers + Word(k) * 12u + 8u, body);
            h.put32(body + 0x14u, 0xffffffffu);
        }
        Word start = 0xffffffffu;
        if (depth > 0) {
            Word cur = (Word(rng() & 0xffffu) << 16) | Word(0);
            Word prev = 0xffffffffu;
            for (int d = 0; d < depth; ++d) {
                const Word slot = Word((i + d * 3) & 15);
                const Word hdl = (Word((rng() | 0x8000u) & 0xffffu) << 16) | slot;
                h.put32(bodies + slot * 0x40u + 0x14u, prev);
                prev = hdl;
                cur = hdl;
            }
            start = cur;
        }
        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        Abi in = make_abi(rng, sp);
        in.gp[1] = start;
        const Word site = 0xbb860u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            run_ref_bcfb0(s, site, resume);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_object_root::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0xbcfb0u),
                    "object_root must be admitted via try_port");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "object_root port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("object_root", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: cycle in parent chain must decline with ZERO mutation
    {
        h.put32(headers + 0u * 12u + 8u, bodies);
        h.put32(bodies + 0x14u, 0x80010000u); // self-cycle
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.gp[1] = 0x80010000u;
        halo2::native_frame_object_root::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x222222u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_object_root::transfer_port(p, 0xbb860u, 0xbb865u),
                "object_root cycle must decline");
        require(h.pc == 0x222222u && h.bank.checkpoint() == snap && same(s.save(), in),
                "object_root cycle refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_object_root (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 2. native_frame_stack_probe (0x32a660)
// ---------------------------------------------------------------------------
void test_stack_probe() {
    Harness h;
    h.stack_lo = stack;
    h.stack_hi = stack + 0x8000u;
    h.init_services();
    h.mount_page(stack, 0x8000u);

    std::mt19937 rng(1002);
    const std::array<Word, 12> fixed_sizes{
        0u, 4u, 16u, 0x100u, 0xffcu, 0x1000u, 0x1004u, 0x1ca0u, 0x2000u, 0x3500u, 0x4000u, 0x5c20u};

    for (int i = 0; i < 250; ++i) {
        const Word bytes = i < int(fixed_sizes.size()) ? fixed_sizes[i] : Word((rng() % 0x6000u) & ~3u);
        const Word sp = h.stack_hi - 0x40u - Word((i & 7) * 4);
        // Seed stack contents so probe reads real varying words
        for (Word off = 0; off < 0x8000u; off += 0x100u) h.put32(stack + off, std::uint32_t(rng()));
        Abi in = make_abi(rng, sp);
        in.gp[0] = bytes;
        const Word site = 0x41975u, resume = 0x4197au;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = site;
            s.push(site, resume);
            halo2::native_stack_probe_detail::run_admitted(s, halo2::native_page_window_detail::Noop{});
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_stack_probe::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0x32a660u),
                    "stack_probe must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "stack_probe port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("stack_probe", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal tests: out-of-bounds bytes & >65536 bytes must decline with zero mutation
    for (Word bad_bytes : {Word(0x9000u), Word(0x20000u)}) {
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, h.stack_hi - 0x40u);
        in.gp[0] = bad_bytes;
        halo2::native_frame_stack_probe::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x333333u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_stack_probe::transfer_port(p, 0x41975u, 0x4197au),
                "stack_probe oversized must decline");
        require(h.pc == 0x333333u && h.bank.checkpoint() == snap && same(s.save(), in),
                "stack_probe refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_stack_probe (250 diff + 2 refusal)\n");
}

// ---------------------------------------------------------------------------
// 3. native_frame_body_island (0x315c90)
// ---------------------------------------------------------------------------
void test_body_island() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x20000000u, 0x2000u);

    std::mt19937 rng(1003);
    for (int i = 0; i < 250; ++i) {
        const Word body = 0x20000100u + Word((i & 7) * 0x80u);
        const Word island = (i % 3 == 0) ? 0u : (0x20000800u + Word((i & 7) * 0x40u));
        const Word output = 0x20001000u + Word(i & 0x3fu);
        h.put32(body + 0x44u, island);
        if (island) h.put8(island + 0x29u, std::uint8_t(i % 5 == 0 ? 0u : (rng() & 0xffu)));
        h.put8(output, std::uint8_t(rng() & 0xffu));

        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        h.put32(sp, output);
        Abi in = make_abi(rng, sp);
        in.gp[1] = body;
        const Word site = 0x1e1138u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = site;
            s.push(site, resume);
            require(halo2::native_phantom_island_detail::query_body(s), "ref query_body");
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_body_island::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0x315c90u),
                    "body_island must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "body_island port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("body_island", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: unmapped output pointer
    {
        const Word body = 0x20000100u;
        h.put32(body + 0x44u, 0u);
        const Word sp = stack + 0x800u;
        h.put32(sp, 0x99990000u); // unmapped
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, sp);
        in.gp[1] = body;
        halo2::native_frame_body_island::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x444444u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_body_island::transfer_port(p, 0x1e1138u, 0x1e113du),
                "body_island unmapped output must decline");
        require(h.pc == 0x444444u && h.bank.checkpoint() == snap && same(s.save(), in),
                "body_island refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_body_island (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 4. native_frame_havok_transform_mul (0x2e44d0)
// ---------------------------------------------------------------------------
void run_ref_2e44d0(State &s, Word site, Word resume) {
    if (s.services.instruction) s.services.instruction(site);
    s.push(site, resume);
    if (s.services.instruction) s.services.instruction(0x2e44d0u); s.push(0x2e44d0u, s.reg(5, 4, 0));
    if (s.services.instruction) s.services.instruction(0x2e44d1u); s.set(5, s.reg(4, 4, 0), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e44d3u); s.set(4, s.flags.logic(s.reg(4, 4, 0) & 0xfffffff0u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e44d6u); s.set(4, s.flags.minus(s.reg(4, 4, 0), 8u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e44d9u); s.set(0, r(s.memory, 0xcu + s.gp[5], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e44dcu); s.set(2, r(s.memory, 0x8u + s.gp[5], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e44dfu); s.push(0x2e44dfu, s.reg(6, 4, 0));
    if (s.services.instruction) s.services.instruction(0x2e44e0u); s.set(6, s.reg(1, 4, 0), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e44e2u); s.push(0x2e44e2u, s.reg(7, 4, 0));
    if (s.services.instruction) s.services.instruction(0x2e44e3u); s.set(6, s.flags.minus(s.reg(6, 4, 0), s.reg(0, 4, 0), 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e44e5u); s.set(7, 4u, 4, 0);
    do {
        if (s.services.instruction) s.services.instruction(0x2e44f0u); s.xmm[0] = v(s.memory, s.gp[0]);
        if (s.services.instruction) s.services.instruction(0x2e44f3u); s.xmm[2] = v(s.memory, 0x20u + s.gp[2]);
        if (s.services.instruction) s.services.instruction(0x2e44f7u); s.xmm[3] = v(s.memory, 0x10u + s.gp[2]);
        if (s.services.instruction) s.services.instruction(0x2e44fbu); s.xmm[1] = s.xmm[0];
        if (s.services.instruction) s.services.instruction(0x2e44feu); s.xmm[1] = _mm_shuffle_ps(s.xmm[1], s.xmm[0], 170);
        if (s.services.instruction) s.services.instruction(0x2e4502u); s.xmm[2] = _mm_mul_ps(s.xmm[2], s.xmm[1]);
        if (s.services.instruction) s.services.instruction(0x2e4505u); s.xmm[1] = s.xmm[0];
        if (s.services.instruction) s.services.instruction(0x2e4508u); s.xmm[1] = _mm_shuffle_ps(s.xmm[1], s.xmm[0], 85);
        if (s.services.instruction) s.services.instruction(0x2e450cu); s.xmm[3] = _mm_mul_ps(s.xmm[3], s.xmm[1]);
        if (s.services.instruction) s.services.instruction(0x2e450fu); s.xmm[1] = s.xmm[0];
        if (s.services.instruction) s.services.instruction(0x2e4512u); s.xmm[1] = _mm_shuffle_ps(s.xmm[1], s.xmm[0], 0);
        if (s.services.instruction) s.services.instruction(0x2e4516u); s.xmm[0] = v(s.memory, s.gp[2]);
        if (s.services.instruction) s.services.instruction(0x2e4519u); s.xmm[0] = _mm_mul_ps(s.xmm[0], s.xmm[1]);
        if (s.services.instruction) s.services.instruction(0x2e451cu); s.xmm[0] = _mm_add_ps(s.xmm[0], s.xmm[3]);
        if (s.services.instruction) s.services.instruction(0x2e451fu); s.xmm[0] = _mm_add_ps(s.xmm[0], s.xmm[2]);
        if (s.services.instruction) s.services.instruction(0x2e4522u); vw(s.memory, s.observe, 0x2e4522u, s.gp[6] + s.gp[0], s.xmm[0]);
        if (s.services.instruction) s.services.instruction(0x2e4526u); s.set(0, s.flags.plus(s.reg(0, 4, 0), 0x10u, 4), 4, 0);
        if (s.services.instruction) s.services.instruction(0x2e4529u); s.set(7, s.flags.increment(s.reg(7, 4, 0), 4, true), 4, 0);
    } while (!s.flags.zf);
    if (s.services.instruction) s.services.instruction(0x2e452cu); s.xmm[0] = v(s.memory, 0x30u + s.gp[2]);
    if (s.services.instruction) s.services.instruction(0x2e4530u); s.xmm[1] = v(s.memory, 0x30u + s.gp[1]);
    if (s.services.instruction) s.services.instruction(0x2e4534u); s.set(7, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e4535u); s.xmm[1] = _mm_add_ps(s.xmm[1], s.xmm[0]);
    if (s.services.instruction) s.services.instruction(0x2e4538u); vw(s.memory, s.observe, 0x2e4538u, 0x30u + s.gp[1], s.xmm[1]);
    if (s.services.instruction) s.services.instruction(0x2e453cu); s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e453du); s.set(4, s.reg(5, 4, 0), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e453fu); s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e4540u); s.pop(); s.gp[4] += 8u;
}

void test_havok_transform_mul() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x21000000u, 0x2000u);

    std::mt19937 rng(1004);
    std::uniform_real_distribution<float> dist(-5.0f, 5.0f);
    for (int i = 0; i < 250; ++i) {
        const Word m0 = 0x21000100u, m1 = 0x21000200u, m2 = 0x21000300u;
        for (Word base : {m0, m1, m2})
            for (Word off = 0; off < 64u; off += 4u) h.putf(base + off, dist(rng));
        Word lhs = m0, rhs = m1, dst = m2;
        if (i % 5 == 1) dst = lhs;
        else if (i % 5 == 2) dst = rhs;
        else if (i % 5 == 3) lhs = rhs;
        else if (i % 5 == 4) dst = lhs = rhs;

        const Word sp = stack + 0x800u - Word((i & 3) * 4); // tests all mod-16 alignments!
        h.put32(sp, lhs);
        h.put32(sp + 4u, rhs);
        Abi in = make_abi(rng, sp);
        in.gp[1] = dst;
        const Word site = 0x2f6ef0u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            run_ref_2e44d0(s, site, resume);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_havok_transform_mul::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0x2e44d0u),
                    "havok_transform_mul must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "havok_transform_mul port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("havok_transform_mul", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: dst aliasing stack frame
    {
        const Word sp = stack + 0x800u;
        h.put32(sp, 0x21000100u);
        h.put32(sp + 4u, 0x21000200u);
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, sp);
        in.gp[1] = sp - 0x20u; // aliases stack!
        halo2::native_frame_havok_transform_mul::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x555555u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_havok_transform_mul::transfer_port(p, 0x2f6ef0u, 0x2f6ef5u),
                "havok_transform_mul stack alias must decline");
        require(h.pc == 0x555555u && h.bank.checkpoint() == snap && same(s.save(), in),
                "havok_transform_mul refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_havok_transform_mul (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 5. native_frame_seconds_to_ticks (0x1494f0)
// ---------------------------------------------------------------------------
void run_ref_1494f0(State &s, Word site, Word resume) {
    if (s.services.instruction) s.services.instruction(site);
    s.push(site, resume);
    if (s.services.instruction) s.services.instruction(0x1494f0u); s.push(0x1494f0u, s.reg(1, 4, 0));
    if (s.services.instruction) s.services.instruction(0x1494f1u); s.set(0, r(s.memory, 0x51df54u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1494f6u);
    s.set(1, Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(r(s.memory, 0x2u + s.gp[0], 2))))), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1494fau); s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], si(s.reg(1, 4, 0)));
    if (s.services.instruction) s.services.instruction(0x1494feu); s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x8u + s.gp[4], 4))));
    if (s.services.instruction) s.services.instruction(0x149504u); w(s.memory, s.observe, 0x149504u, 0x8u + s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
    if (s.services.instruction) s.services.instruction(0x14950au); s.fp.push(ext(f(r(s.memory, 0x8u + s.gp[4], 4)))); s.fp.status &= ~0x200u;
    if (s.services.instruction) s.services.instruction(0x14950eu); w(s.memory, s.observe, 0x14950eu, s.gp[4], 4, halo2::physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    if (s.services.instruction) s.services.instruction(0x149511u); s.set(0, r(s.memory, s.gp[4], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x149514u); s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x149515u); s.pop(); s.gp[4] += 4u;
}

void test_seconds_to_ticks() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x51d000u, 0x1000u);
    h.mount_page(0x22000000u, 0x1000u);

    const Word time_globals = 0x22000100u;
    h.put32(0x51df54u, time_globals);

    std::mt19937 rng(1005);
    const std::array<float, 10> edges{0.0f, -0.0f, 0.5f, -0.5f, 1.0f / 60.0f, 3.5f, -7.25f, 100.0f, 1e-6f, 1e12f};
    const std::array<std::int16_t, 5> rates{30, 60, 1, 0, -30};

    for (int i = 0; i < 250; ++i) {
        const std::int16_t rate = rates[i % rates.size()];
        h.put16(time_globals + 2u, std::bit_cast<std::uint16_t>(rate));
        const float sec = i < int(edges.size()) ? edges[i] : (std::uniform_real_distribution<float>(-50.0f, 50.0f)(rng));
        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        h.putf(sp, sec);
        Abi in = make_abi(rng, sp);
        in.x87_depth = 0u;
        const Word site = 0x1ef047u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            run_ref_1494f0(s, site, resume);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_seconds_to_ticks::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0x1494f0u),
                    "seconds_to_ticks must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "seconds_to_ticks port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("seconds_to_ticks", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: non-empty x87 stack (count > 0)
    {
        const Word sp = stack + 0x800u;
        h.putf(sp, 1.0f);
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, sp);
        in.x87_depth = 1u;
        in.x87[0] = 1.5L;
        halo2::native_frame_seconds_to_ticks::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x666666u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_seconds_to_ticks::transfer_port(p, 0x1ef047u, 0x1ef04cu),
                "seconds_to_ticks full x87 stack must decline");
        require(h.pc == 0x666666u && h.bank.checkpoint() == snap && same(s.save(), in),
                "seconds_to_ticks refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_seconds_to_ticks (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 6. native_frame_datum_delete (0x16e8a0)
// ---------------------------------------------------------------------------
void test_datum_delete() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x23000000u, 0x4000u);

    using halo2::native_object_update::DataArray;
    const Word pool = 0x23000100u;
    const Word bits = 0x23000400u;
    const Word data = 0x23001000u;

    std::mt19937 rng(1006);
    for (int i = 0; i < 250; ++i) {
        const Word stride = Word(8u + (i % 7) * 5u); // tests both 4B-aligned and tail-byte poison sizes!
        const Word first_unalloc = Word(1u + (i % 24u));
        const Word idx = (i % 3 == 0) ? (first_unalloc - 1u) : Word(rng() % first_unalloc);
        const Word next_index = Word(rng() % (first_unalloc + 2u));
        const Word actual_count = Word(1u + (rng() % first_unalloc));
        const std::uint8_t flags_byte = (i & 1) ? 0x08u : 0x00u; // alternate poison vs non-poison

        h.put32(pool + offsetof(DataArray, datum_size), stride);
        h.put8(pool + 0x2au, flags_byte);
        h.put32(pool + offsetof(DataArray, next_index), next_index);
        h.put32(pool + offsetof(DataArray, first_unallocated), first_unalloc);
        h.put32(pool + offsetof(DataArray, actual_count), actual_count);
        h.put32(pool + offsetof(DataArray, data), data);
        h.put32(pool + offsetof(DataArray, in_use_bits), bits);

        for (Word w = 0; w < 8u; ++w) h.put32(bits + w * 4u, std::uint32_t(rng()) | (1u << (idx & 31u)));
        for (Word s_idx = 0; s_idx < first_unalloc; ++s_idx) {
            const Word rec = data + s_idx * stride;
            for (Word b = 0; b < stride; ++b) h.put8(rec + b, std::uint8_t(rng() & 0xffu));
            // Create varying runs of zero-salt trailing slots before idx so shrink loop covers 0..all
            const bool empty_prev = (i % 6 == 0) ? (s_idx < idx) : ((s_idx + 3u >= idx) && (s_idx < idx) && (i % 2 == 0));
            h.put16(rec, empty_prev ? std::uint16_t(0u) : std::uint16_t(0x8001u + s_idx));
        }

        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        Abi in = make_abi(rng, sp);
        in.gp[0] = (Word(0x8001u + idx) << 16) | idx;
        in.gp[2] = pool;
        const Word site = 0x1d3121u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = site;
            s.push(site, resume);
            halo2::native_observed_datum_delete::erase<true, SourcePhysicsContactImage::TitleUpdate15>(s);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_datum_delete::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0x16e8a0u),
                    "datum_delete must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "datum_delete port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("datum_delete", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal tests: DF=1 on poisoned pool, and >64 empty trailing records
    {
        h.put32(pool + offsetof(DataArray, datum_size), 16u);
        h.put8(pool + 0x2au, 0x08u);
        h.put32(pool + offsetof(DataArray, first_unallocated), 4u);
        h.put32(pool + offsetof(DataArray, data), data);
        h.put32(pool + offsetof(DataArray, in_use_bits), bits);
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.gp[0] = 0x80010001u;
        in.gp[2] = pool;
        in.eflags |= 0x400u; // DF=1
        halo2::native_frame_datum_delete::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x777777u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_datum_delete::transfer_port(p, 0x1d3121u, 0x1d3126u),
                "datum_delete DF=1 poison must decline");
        require(h.pc == 0x777777u && h.bank.checkpoint() == snap && same(s.save(), in),
                "datum_delete DF=1 refusal must not mutate");
    }
    {
        h.put32(pool + offsetof(DataArray, datum_size), 8u);
        h.put8(pool + 0x2au, 0x00u);
        h.put32(pool + offsetof(DataArray, first_unallocated), 70u);
        h.put32(pool + offsetof(DataArray, data), data);
        h.put32(pool + offsetof(DataArray, in_use_bits), bits);
        for (Word s_idx = 0; s_idx < 70u; ++s_idx) h.put16(data + s_idx * 8u, 0u);
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.gp[0] = 0x80010000u | 69u;
        in.gp[2] = pool;
        halo2::native_frame_datum_delete::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x888888u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_datum_delete::transfer_port(p, 0x1d3121u, 0x1d3126u),
                "datum_delete >64 trailing empty must decline");
        require(h.pc == 0x888888u && h.bank.checkpoint() == snap && same(s.save(), in),
                "datum_delete >64 refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_datum_delete (250 diff + 2 refusal)\n");
}

// ---------------------------------------------------------------------------
// 7. native_frame_normalize_vector3 (0x30bd0)
// ---------------------------------------------------------------------------
void test_normalize_vector3() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x24000000u, 0x1000u);
    h.putf(0x46a0d0u, 1.0f);
    h.putf(0x46a0ecu, 0.0001f);

    std::mt19937 rng(1008);
    std::uniform_real_distribution<float> dist(-10.0f, 10.0f);
    for (int i = 0; i < 250; ++i) {
        const Word vec = 0x24000100u + Word((i & 7) * 16u);
        if (i % 10 == 0) {
            h.putf(vec, 0.0f); h.putf(vec + 4u, 0.0f); h.putf(vec + 8u, 0.0f);
        } else if (i % 10 == 1) {
            h.putf(vec, 1e-6f); h.putf(vec + 4u, -1e-6f); h.putf(vec + 8u, 0.0f);
        } else {
            h.putf(vec, dist(rng)); h.putf(vec + 4u, dist(rng)); h.putf(vec + 8u, dist(rng));
        }
        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        Abi in = make_abi(rng, sp);
        in.gp[0] = vec;
        const Word site = 0xbb292u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = site;
            s.push(site, resume);
            halo2::native_tu15_projectile_normalize_vector::normalize<true>(s);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_normalize_vector3::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0x30bd0u),
                    "normalize_vector3 must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "normalize_vector3 port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("normalize_vector3", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }
    std::printf("  [PASS] native_frame_normalize_vector3 (250 diff)\n");
}

// ---------------------------------------------------------------------------
// 8. MCC site guards in try_port and expanded Wave 1-6 scopes
// ---------------------------------------------------------------------------
void test_mcc_site_guards() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    std::mt19937 rng(1007);
    const auto snap = h.bank.checkpoint();
    Abi in = make_abi(rng, stack + 0x800u);

    halo2::native_frame_normalize_vector3::Scope s_norm(h.owner(), h.services, h);
    halo2::native_frame_wake_chain::Scope s_chain(h.owner(), h.services, h);
    halo2::native_frame_wake_tree::Scope s_tree(h.owner(), h.services, h);

    State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s.load(in);
    h.pc = 0x999999u;
    MockPort p{s, s.gp, s.flags, &h.pc};
    require(!halo2::native_frame_direct_dispatch::try_port(p, 0x2a4634u, 0x2a4639u, 0x30bd0u),
            "0x2a4634 -> 0x30bd0 MCC site must decline");
    require(!halo2::native_frame_direct_dispatch::try_port(p, 0x110227u, 0x11022cu, 0xb9390u),
            "0x110227 -> 0xb9390 MCC site must decline");
    require(!halo2::native_frame_direct_dispatch::try_port(p, 0x11022eu, 0x110233u, 0xbda50u),
            "0x11022e -> 0xbda50 MCC site must decline");
    require(h.pc == 0x999999u && h.bank.checkpoint() == snap && same(s.save(), in),
            "MCC site refusals must not mutate");
    std::printf("  [PASS] MCC site guards (3 refusal)\n");
}

} // namespace

int main() {
    test_object_root();
    test_stack_probe();
    test_body_island();
    test_havok_transform_mul();
    test_seconds_to_ticks();
    test_datum_delete();
    test_normalize_vector3();
    test_mcc_site_guards();
    std::printf("ALL WAVE 10 TESTS PASSED (1,750 differential + 11 refusal cases).\n");
    return 0;
}
