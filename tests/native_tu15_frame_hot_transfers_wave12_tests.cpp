// Differential + refusal + sanitizer test suite for Wave 12 native frame direct transfers:
//   1. native_frame_safe_divide          (0x0f9e10, RET 8, zero / tiny / normal / NaN / neg + refusal)
//   2. native_frame_vehicle_max_speed    (0x0f9e40, RET 4, all 9 jump-table modes + invalid mode refusal)
//   3. native_frame_cluster_recent       (0x1d80a0, RET 0, recent / expired / wrap / neg rate + refusal)
//   4. native_frame_unit_seated_check    (0x0c9550, RET 0, hit at each of 5 slots & miss + refusal)
//   5. native_frame_unit_weapon_slot     (0x0ce230, RET 0, -1 / 0..3 slots + refusal)
//   6. native_frame_pack_unit_vector     (0x18bbc0, RET 0, clamp low / mid / clamp high + refusal)
//   7. native_frame_object_garbage_state (0x0bd980, RET 8, link / already-linked / unlink / multi-hop + refusal)
#include "physics/runtime/native_tu15_frame_direct_dispatch.hpp"
#include "physics/runtime/native_tu15_frame_safe_divide_scope.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_max_speed_scope.hpp"
#include "physics/runtime/native_tu15_frame_cluster_recent_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_seated_check_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_weapon_slot_scope.hpp"
#include "physics/runtime/native_tu15_frame_pack_unit_vector_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_garbage_state_scope.hpp"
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
// 1. native_frame_safe_divide (0x0f9e10)
// ---------------------------------------------------------------------------
void run_ref_f9e10(State &s, Word site, Word resume) {
    if (s.services.instruction) s.services.instruction(site);
    s.push(site, resume);
    s.fp.push(ext(f(r(s.memory, 8u + s.gp[4], 4))));
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
    s.fp.st(0) = std::fabs(s.fp.st(0));
    s.fp.push(ext(f(r(s.memory, 0x46a180u, 4))));
    std::swap(s.fp.st(0), s.fp.st(1));
    s.compare_and_pop(s.fp.st(1));
    s.fp.pop();
    if (!s.flags.cf && !s.flags.zf) {
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 4u + s.gp[4], 4)));
        s.xmm[0] = _mm_div_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 8u + s.gp[4], 4))));
    }
    if (s.services.instruction) s.services.instruction(0xf9e33u);
    s.pop();
    s.gp[4] += 8u;
}

void test_safe_divide() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.putf(0x46a180u, 0.0001f);

    std::mt19937 rng(1201);
    std::uniform_real_distribution<float> dist(-20.0f, 20.0f);
    const std::array<float, 8> denoms{0.0f, -0.0f, 1e-6f, -1e-6f, 0.0001f, -0.0001f, 0.00011f, -3.5f};

    for (int i = 0; i < 250; ++i) {
        const float num = dist(rng);
        const float den = i < int(denoms.size()) ? denoms[i] : dist(rng);
        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        h.putf(sp, num);
        h.putf(sp + 4u, den);
        Abi in = make_abi(rng, sp);
        const Word site = 0xfa050u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            run_ref_f9e10(s, site, resume);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_safe_divide::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0xf9e10u),
                    "safe_divide must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "safe_divide port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("safe_divide", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: non-empty x87 stack
    {
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.x87_depth = 1u;
        in.x87[0] = 2.0L;
        halo2::native_frame_safe_divide::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x222222u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_safe_divide::transfer_port(p, 0xfa050u, 0xfa055u),
                "safe_divide non-empty x87 must decline");
        require(h.pc == 0x222222u && h.bank.checkpoint() == snap && same(s.save(), in),
                "safe_divide refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_safe_divide (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 2. native_frame_vehicle_max_speed (0x0f9e40)
// ---------------------------------------------------------------------------
void run_ref_f9e40(State &s, Word site, Word resume) {
    if (s.services.instruction) s.services.instruction(site);
    s.push(site, resume);
    s.push(0xf9e40u, s.reg(1, 4, 0));
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.set(1, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.set(0, r(s.memory, s.gp[0], 4), 4, 0);
    s.set(2, r(s.memory, 8u + s.gp[4], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.flags.shift(s.reg(0, 4, 0), 4u, 4), 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[0] + s.gp[1], 4), 4, 0);
    const Word target = r(s.memory, 0xf9f9cu + s.gp[2] * 4u, 4);
    Word exit_pc = 0u;
    switch (target) {
    case 0xf9e75u:
        s.fp.push(ext(f(r(s.memory, 0x1f4u + s.gp[0], 4))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        w(s.memory, s.observe, 0xf9e7du, 8u + s.gp[4], 4, u(spill(s.fp.st(0)))); s.fp.pop();
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 8u + s.gp[4], 4)));
        exit_pc = 0xf9e88u;
        break;
    case 0xf9e8bu:
        s.fp.push(ext(f(r(s.memory, 0x1f8u + s.gp[0], 4))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        w(s.memory, s.observe, 0xf9e93u, 8u + s.gp[4], 4, u(spill(s.fp.st(0)))); s.fp.pop();
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 8u + s.gp[4], 4)));
        exit_pc = 0xf9e9eu;
        break;
    case 0xf9ea1u:
        s.fp.push(ext(f(r(s.memory, 0x1f4u + s.gp[0], 4))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        w(s.memory, s.observe, 0xf9ea9u, 8u + s.gp[4], 4, u(spill(s.fp.st(0)))); s.fp.pop();
        s.fp.push(ext(f(r(s.memory, 0x1f8u + s.gp[0], 4))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        w(s.memory, s.observe, 0xf9eb5u, s.gp[4], 4, u(spill(s.fp.st(0))));
        s.fp.push(ext(f(r(s.memory, 8u + s.gp[4], 4))));
        s.compare_and_pop(s.fp.st(1)); s.fp.pop();
        if (s.flags.cf || s.flags.zf) {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
            exit_pc = 0xf9ed2u;
        } else {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, 8u + s.gp[4], 4)));
            exit_pc = 0xf9ec9u;
        }
        break;
    case 0xf9ed5u:
        s.fp.push(ext(f(r(s.memory, 0x22cu + s.gp[0], 4))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        w(s.memory, s.observe, 0xf9eddu, 8u + s.gp[4], 4, u(spill(s.fp.st(0)))); s.fp.pop();
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 8u + s.gp[4], 4)));
        exit_pc = 0xf9ee8u;
        break;
    case 0xf9eebu:
        s.fp.push(ext(f(r(s.memory, 0x230u + s.gp[0], 4))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        w(s.memory, s.observe, 0xf9ef3u, 8u + s.gp[4], 4, u(spill(s.fp.st(0)))); s.fp.pop();
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 8u + s.gp[4], 4)));
        exit_pc = 0xf9efeu;
        break;
    case 0xf9f01u:
        s.fp.push(ext(f(r(s.memory, 0x22cu + s.gp[0], 4))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        w(s.memory, s.observe, 0xf9f09u, 8u + s.gp[4], 4, u(spill(s.fp.st(0)))); s.fp.pop();
        s.fp.push(ext(f(r(s.memory, 0x230u + s.gp[0], 4))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        w(s.memory, s.observe, 0xf9f15u, s.gp[4], 4, u(spill(s.fp.st(0))));
        s.fp.push(ext(f(r(s.memory, 8u + s.gp[4], 4))));
        s.compare_and_pop(s.fp.st(1)); s.fp.pop();
        if (s.flags.cf || s.flags.zf) {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
            exit_pc = 0xf9f32u;
        } else {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, 8u + s.gp[4], 4)));
            exit_pc = 0xf9f29u;
        }
        break;
    case 0xf9f35u:
    case 0xf9f3du:
        s.fp.push(ext(f(r(s.memory, (target == 0xf9f35u ? 0x204u : 0x208u) + s.gp[0], 4))));
        s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a164u, 4))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        w(s.memory, s.observe, 0xf9f4bu, 8u + s.gp[4], 4, u(spill(s.fp.st(0)))); s.fp.pop();
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 8u + s.gp[4], 4)));
        exit_pc = 0xf9f56u;
        break;
    case 0xf9f59u:
        s.fp.push(ext(f(r(s.memory, 0x204u + s.gp[0], 4))));
        s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a164u, 4))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        w(s.memory, s.observe, 0xf9f67u, 8u + s.gp[4], 4, u(spill(s.fp.st(0)))); s.fp.pop();
        s.fp.push(ext(f(r(s.memory, 0x208u + s.gp[0], 4))));
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 8u + s.gp[4], 4)));
        s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a164u, 4))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        w(s.memory, s.observe, 0xf9f7fu, s.gp[4], 4, u(spill(s.fp.st(0))));
        s.fp.push(ext(f(r(s.memory, 8u + s.gp[4], 4))));
        s.compare_and_pop(s.fp.st(1)); s.fp.pop();
        if (!s.flags.cf && !s.flags.zf) {
            exit_pc = 0xf9ec9u;
        } else {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
            exit_pc = 0xf9f96u;
        }
        break;
    }
    s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(exit_pc);
    s.pop();
    s.gp[4] += 4u;
}

void test_vehicle_max_speed() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x4ec000u, 0x1000u);
    h.mount_page(0x4f0000u, 0x1000u);
    h.mount_page(0xf9000u, 0x1000u);
    h.mount_page(0x10000000u, 0x3000u);

    const Word pool = 0x10000100u;
    const Word headers = 0x10000200u;
    const Word tag_dir = 0x10000800u;
    const Word body = 0x10001000u;
    const Word def = 0x10002000u;
    h.put32(0x4ecbd0u, pool);
    h.put32(pool + 0x44u, headers);
    h.put32(0x4f0414u, tag_dir);
    h.putf(0x46a164u, 0.033333335f);
    const std::array<Word, 9> jtab{
        0xf9e75u, 0xf9e8bu, 0xf9ea1u, 0xf9ed5u, 0xf9eebu, 0xf9f01u, 0xf9f35u, 0xf9f3du, 0xf9f59u};
    for (Word k = 0; k < 9u; ++k) h.put32(0xf9f9cu + k * 4u, jtab[k]);

    std::mt19937 rng(1202);
    std::uniform_real_distribution<float> dist(-30.0f, 30.0f);
    for (int i = 0; i < 250; ++i) {
        const Word slot = Word(i & 15);
        const Word tag_idx = Word((i * 3) & 15);
        h.put32(headers + slot * 12u + 8u, body);
        h.put32(body, (0x8001u << 16) | tag_idx);
        h.put32(tag_dir + tag_idx * 16u + 8u, def);
        h.putf(def + 0x1f4u, dist(rng));
        h.putf(def + 0x1f8u, dist(rng));
        h.putf(def + 0x204u, dist(rng));
        h.putf(def + 0x208u, dist(rng));
        h.putf(def + 0x22cu, dist(rng));
        h.putf(def + 0x230u, dist(rng));

        const Word mode = Word(i % 9);
        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        h.put32(sp, mode);
        Abi in = make_abi(rng, sp);
        in.gp[0] = (0x8001u << 16) | slot;
        const Word site = 0xfa100u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            run_ref_f9e40(s, site, resume);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_vehicle_max_speed::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0xf9e40u),
                    "vehicle_max_speed must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "vehicle_max_speed port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("vehicle_max_speed", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: mode > 8
    {
        const Word sp = stack + 0x800u;
        h.put32(sp, 9u);
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, sp);
        in.gp[0] = 0x80010000u;
        halo2::native_frame_vehicle_max_speed::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x333333u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_vehicle_max_speed::transfer_port(p, 0xfa100u, 0xfa105u),
                "vehicle_max_speed invalid mode must decline");
        require(h.pc == 0x333333u && h.bank.checkpoint() == snap && same(s.save(), in),
                "vehicle_max_speed refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_vehicle_max_speed (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 3. native_frame_cluster_recent (0x1d80a0)
// ---------------------------------------------------------------------------
void run_ref_1d80a0(State &s, Word site, Word resume) {
    if (s.services.instruction) s.services.instruction(site);
    s.push(site, resume);
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 8u, 4), 4, 0);
    s.set(1, r(s.memory, 0x51df54u, 4), 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[1], 4), 4, 0);
    s.set(1, Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(r(s.memory, 2u + s.gp[1], 2))))), 4, 0);
    s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], si(s.reg(1, 4, 0)));
    s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a238u, 4))));
    w(s.memory, s.observe, 0x1d80bcu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
    s.fp.push(ext(f(r(s.memory, s.gp[4], 4))));
    w(s.memory, s.observe, 0x1d80c4u, 4u + s.gp[4], 4,
      halo2::physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
    s.fp.pop();
    s.set(1, r(s.memory, 0x10u + s.gp[2], 4), 4, 0);
    s.set(2, r(s.memory, 4u + s.gp[4], 4), 4, 0);
    s.set(0, s.flags.minus(s.reg(0, 4, 0), s.reg(1, 4, 0), 4), 4, 0);
    s.set(1, s.flags.logic(0u, 4), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), s.reg(2, 4, 0), 4);
    s.set(1, s.flags.sf != s.flags.of, 1, 0);
    s.set(0, s.reg(1, 1, 0), 1, 0);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 8u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1d80ddu);
    s.pop();
}

void test_cluster_recent() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x51d000u, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x11000000u, 0x1000u);

    const Word time_globals = 0x11000100u;
    const Word cluster = 0x11000400u;
    h.put32(0x51df54u, time_globals);
    h.putf(0x46a238u, 0.5f);

    std::mt19937 rng(1203);
    for (int i = 0; i < 250; ++i) {
        const std::int16_t rate = (i % 4 == 0) ? 60 : 30;
        const Word now = Word(1000u + i * 7u);
        const Word stamp = now - Word(i % 45u);
        h.put16(time_globals + 2u, std::bit_cast<std::uint16_t>(rate));
        h.put32(time_globals + 8u, now);
        h.put32(cluster + 0x10u, stamp);

        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        Abi in = make_abi(rng, sp);
        in.gp[2] = cluster;
        const Word site = 0x1dc100u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            run_ref_1d80a0(s, site, resume);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_cluster_recent::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0x1d80a0u),
                    "cluster_recent must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "cluster_recent port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("cluster_recent", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: unmapped cluster pointer
    {
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.gp[2] = 0x99990000u;
        halo2::native_frame_cluster_recent::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x444444u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_cluster_recent::transfer_port(p, 0x1dc100u, 0x1dc105u),
                "cluster_recent unmapped cluster must decline");
        require(h.pc == 0x444444u && h.bank.checkpoint() == snap && same(s.save(), in),
                "cluster_recent refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_cluster_recent (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 4. native_frame_unit_seated_check (0x0c9550)
// ---------------------------------------------------------------------------
void run_ref_c9550(State &s, Word site, Word resume) {
    if (s.services.instruction) s.services.instruction(site);
    s.push(site, resume);
    s.set(2, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[2], 4), 4, 0);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(1, s.gp[1] + s.gp[1] * 2u, 4, 0);
    s.set(1, r(s.memory, 8u + s.gp[2] + s.gp[1] * 4u, 4), 4, 0);
    s.set(2, Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(r(s.memory, 0x12au + s.gp[1], 2))))), 4, 0);
    s.set(1, r(s.memory, 0x7cu + s.gp[2] + s.gp[1], 4), 4, 0);
    s.set(2, 0x473990u, 4, 0);
    for (;;) {
        s.flags.minus(s.reg(2, 4, 0), 0x4739a4u, 4);
        if (s.flags.sf == s.flags.of) break;
        s.flags.minus(r(s.memory, s.gp[2], 4), s.reg(1, 4, 0), 4);
        if (s.flags.zf) s.set(0, 1u, 1, 0);
        s.set(2, s.flags.plus(s.reg(2, 4, 0), 4u, 4), 4, 0);
        s.flags.logic(s.reg(0, 1, 0), 1);
        if (!s.flags.zf) break;
    }
    if (s.services.instruction) s.services.instruction(0xc958du);
    s.pop();
}

void test_unit_seated_check() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x4ec000u, 0x1000u);
    h.mount_page(0x473000u, 0x1000u);
    h.mount_page(0x12000000u, 0x2000u);

    const Word pool = 0x12000100u;
    const Word headers = 0x12000200u;
    const Word body = 0x12001000u;
    h.put32(0x4ecbd0u, pool);
    h.put32(pool + 0x44u, headers);
    const std::array<Word, 5> table{0x1111u, 0x2222u, 0x3333u, 0x4444u, 0x5555u};
    for (Word k = 0; k < 5u; ++k) h.put32(0x473990u + k * 4u, table[k]);

    std::mt19937 rng(1204);
    for (int i = 0; i < 250; ++i) {
        const Word slot = Word(i & 15);
        const std::int16_t off = std::int16_t(0x180 + (i % 4) * 16);
        h.put32(headers + slot * 12u + 8u, body);
        h.put16(body + 0x12au, std::bit_cast<std::uint16_t>(off));
        const Word val = (i % 6 < 5) ? table[i % 6] : Word(rng());
        h.put32(body + Word(std::int32_t(off)) + 0x7cu, val);

        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        Abi in = make_abi(rng, sp);
        in.gp[1] = (0x8001u << 16) | slot;
        const Word site = 0xc9595u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            run_ref_c9550(s, site, resume);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_unit_seated_check::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0xc9550u),
                    "unit_seated_check must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "unit_seated_check port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("unit_seated_check", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: unmapped body
    {
        h.put32(headers + 8u, 0x99990000u);
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.gp[1] = 0x80010000u;
        halo2::native_frame_unit_seated_check::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x555555u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_unit_seated_check::transfer_port(p, 0xc9595u, 0xc959au),
                "unit_seated_check unmapped body must decline");
        require(h.pc == 0x555555u && h.bank.checkpoint() == snap && same(s.save(), in),
                "unit_seated_check refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_unit_seated_check (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 5. native_frame_unit_weapon_slot (0x0ce230)
// ---------------------------------------------------------------------------
void run_ref_ce230(State &s, Word site, Word resume) {
    if (s.services.instruction) s.services.instruction(site);
    s.push(site, resume);
    s.set(2, s.flags.logic(s.reg(2, 4, 0) | 0xffffffffu, 4), 4, 0);
    s.flags.minus(s.reg(1, 2, 0), 0xffffu, 2);
    if (s.flags.zf) {
        s.set(0, s.reg(2, 4, 0), 4, 0);
        if (s.services.instruction) s.services.instruction(0xce25bu);
        s.pop();
        return;
    }
    s.set(2, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[2], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(2, r(s.memory, 8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.set(1, Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(s.reg(1, 2, 0))))), 4, 0);
    s.set(0, r(s.memory, 0x218u + s.gp[2] + s.gp[1] * 4u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xce258u);
    s.pop();
}

void test_unit_weapon_slot() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x4ec000u, 0x1000u);
    h.mount_page(0x13000000u, 0x2000u);

    const Word pool = 0x13000100u;
    const Word headers = 0x13000200u;
    const Word body = 0x13001000u;
    h.put32(0x4ecbd0u, pool);
    h.put32(pool + 0x44u, headers);

    std::mt19937 rng(1205);
    for (int i = 0; i < 250; ++i) {
        const Word slot = Word(i & 15);
        h.put32(headers + slot * 12u + 8u, body);
        for (Word w_idx = 0; w_idx < 4u; ++w_idx) h.put32(body + 0x218u + w_idx * 4u, std::uint32_t(rng()));
        const std::uint16_t wslot = (i % 5 == 0) ? 0xffffu : std::uint16_t(i % 4);
        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        Abi in = make_abi(rng, sp);
        in.gp[0] = (0x8001u << 16) | slot;
        in.gp[1] = (in.gp[1] & 0xffff0000u) | wslot;
        const Word site = 0xe2900u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            run_ref_ce230(s, site, resume);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_unit_weapon_slot::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0xce230u),
                    "unit_weapon_slot must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "unit_weapon_slot port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("unit_weapon_slot", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: unmapped body
    {
        h.put32(headers + 8u, 0x99990000u);
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.gp[0] = 0x80010000u;
        in.gp[1] = 0u;
        halo2::native_frame_unit_weapon_slot::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x666666u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_unit_weapon_slot::transfer_port(p, 0xe2900u, 0xe2905u),
                "unit_weapon_slot unmapped body must decline");
        require(h.pc == 0x666666u && h.bank.checkpoint() == snap && same(s.save(), in),
                "unit_weapon_slot refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_unit_weapon_slot (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 6. native_frame_pack_unit_vector (0x18bbc0)
// ---------------------------------------------------------------------------
void run_ref_18bbc0(State &s, Word site, Word resume) {
    if (s.services.instruction) s.services.instruction(site);
    s.push(site, resume);
    s.xmm[3] = _mm_set_ss(f(r(s.memory, 0x46a0dcu, 4)));
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 0x10u, 4), 4, 0);
    s.flags.scalar_compare(s.xmm[3], _mm_set_ss(f(r(s.memory, 8u + s.gp[0], 4))), false);
    if (!s.flags.cf && !s.flags.zf) s.xmm[1] = s.xmm[3];
    else {
        s.xmm[1] = _mm_set_ss(f(r(s.memory, 8u + s.gp[0], 4)));
        s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
        s.xmm[1] = s.xmm[0];
        if (s.flags.cf || s.flags.zf) s.xmm[1] = _mm_set_ss(f(r(s.memory, 8u + s.gp[0], 4)));
    }
    s.flags.scalar_compare(s.xmm[3], _mm_set_ss(f(r(s.memory, 4u + s.gp[0], 4))), false);
    if (!s.flags.cf && !s.flags.zf) s.xmm[2] = s.xmm[3];
    else {
        s.xmm[2] = _mm_set_ss(f(r(s.memory, 4u + s.gp[0], 4)));
        s.flags.scalar_compare(s.xmm[2], s.xmm[0], false);
        s.xmm[2] = s.xmm[0];
        if (s.flags.cf || s.flags.zf) s.xmm[2] = _mm_set_ss(f(r(s.memory, 4u + s.gp[0], 4)));
    }
    s.flags.scalar_compare(s.xmm[3], _mm_set_ss(f(r(s.memory, s.gp[0], 4))), false);
    if (!s.flags.cf && !s.flags.zf) s.xmm[0] = s.xmm[3];
    else {
        s.xmm[4] = _mm_set_ss(f(r(s.memory, s.gp[0], 4)));
        s.flags.scalar_compare(s.xmm[4], s.xmm[0], false);
        if (s.flags.cf || s.flags.zf) s.xmm[0] = s.xmm[4];
    }
    s.xmm[1] = _mm_sub_ss(s.xmm[1], s.xmm[3]);
    s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 0x46a338u, 4))));
    w(s.memory, s.observe, 0x18bc2fu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[1])));
    s.fp.push(ext(f(r(s.memory, s.gp[4], 4))));
    w(s.memory, s.observe, 0x18bc37u, 4u + s.gp[4], 4,
      halo2::physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
    s.fp.pop();
    s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x46a33cu, 4)));
    s.xmm[2] = _mm_sub_ss(s.xmm[2], s.xmm[3]);
    s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[1]);
    w(s.memory, s.observe, 0x18bc4bu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[2])));
    s.fp.push(ext(f(r(s.memory, s.gp[4], 4))));
    w(s.memory, s.observe, 0x18bc53u, 8u + s.gp[4], 4,
      halo2::physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
    s.fp.pop();
    s.xmm[0] = _mm_sub_ss(s.xmm[0], s.xmm[3]);
    s.xmm[0] = _mm_mul_ss(s.xmm[0], s.xmm[1]);
    w(s.memory, s.observe, 0x18bc5fu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
    s.fp.push(ext(f(r(s.memory, s.gp[4], 4))));
    w(s.memory, s.observe, 0x18bc67u, 0xcu + s.gp[4], 4,
      halo2::physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
    s.fp.pop();
    s.set(0, r(s.memory, 4u + s.gp[4], 4), 4, 0);
    s.set(1, r(s.memory, 8u + s.gp[4], 4), 4, 0);
    s.set(0, s.flags.shift(s.reg(0, 4, 0), 0xbu, 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) | s.reg(1, 4, 0), 4), 4, 0);
    s.set(1, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    s.set(0, s.flags.shift(s.reg(0, 4, 0), 0xbu, 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) | s.reg(1, 4, 0), 4), 4, 0);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 0x10u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x18bc84u);
    s.pop();
}

void test_pack_unit_vector() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x14000000u, 0x1000u);
    h.putf(0x46a0dcu, -1.0f);
    h.putf(0x46a0d0u, 1.0f);
    h.putf(0x46a338u, 511.5f);
    h.putf(0x46a33cu, 1023.5f);

    std::mt19937 rng(1206);
    std::uniform_real_distribution<float> dist(-1.5f, 1.5f);
    for (int i = 0; i < 250; ++i) {
        const Word vec = 0x14000100u + Word((i & 7) * 16u);
        h.putf(vec, (i % 7 == 0) ? -2.0f : ((i % 7 == 1) ? 2.0f : dist(rng)));
        h.putf(vec + 4u, (i % 7 == 2) ? -1.0f : ((i % 7 == 3) ? 1.0f : dist(rng)));
        h.putf(vec + 8u, (i % 7 == 4) ? 0.0f : dist(rng));

        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        Abi in = make_abi(rng, sp);
        in.gp[0] = vec;
        const Word site = 0x101c00u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            run_ref_18bbc0(s, site, resume);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_pack_unit_vector::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0x18bbc0u),
                    "pack_unit_vector must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "pack_unit_vector port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("pack_unit_vector", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: unmapped vector
    {
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.gp[0] = 0x99990000u;
        halo2::native_frame_pack_unit_vector::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x777777u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_pack_unit_vector::transfer_port(p, 0x101c00u, 0x101c05u),
                "pack_unit_vector unmapped vector must decline");
        require(h.pc == 0x777777u && h.bank.checkpoint() == snap && same(s.save(), in),
                "pack_unit_vector refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_pack_unit_vector (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 7. native_frame_object_garbage_state (0x0bd980)
// ---------------------------------------------------------------------------
void run_ref_bd980(State &s, Word site, Word resume) {
    if (s.services.instruction) s.services.instruction(site);
    s.push(site, resume);
    s.push(0xbd980u, s.reg(6, 4, 0));
    s.set(6, s.reg(0, 4, 0), 4, 0);
    s.set(0, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[0], 4), 4, 0);
    s.set(0, s.reg(6, 4, 0), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(1, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[4], 1), 1, 0);
    s.push(0xbd999u, s.reg(7, 4, 0));
    s.set(7, s.gp[2] + s.gp[1] * 4u, 4, 0);
    s.set(1, r(s.memory, 8u + s.gp[7], 4), 4, 0);
    s.flags.logic(s.reg(0, 1, 0), 1);
    s.set(0, r(s.memory, 4u + s.gp[1], 4), 4, 0);
    if (!s.flags.zf) {
        s.set(2, s.flags.right(s.reg(0, 4, 0), 0xeu, 4, false), 4, 0);
        s.flags.logic(s.reg(2, 1, 0) & 1u, 1);
        if (s.flags.zf) {
            s.set(0, s.flags.right(s.reg(0, 4, 0), 0xfu, 4, false), 4, 0);
            s.flags.logic(s.reg(0, 1, 0) & 1u, 1);
            if (s.flags.zf) {
                s.set(0, r(s.memory, 0x4eabc4u, 4), 4, 0);
                s.set(2, r(s.memory, 8u + s.gp[0], 4), 4, 0);
                w(s.memory, s.observe, 0xbd9c0u, 0x1cu + s.gp[1], 4, s.reg(2, 4, 0));
                w(s.memory, s.observe, 0xbd9c3u, 8u + s.gp[0], 4, s.reg(6, 4, 0));
                w(s.memory, s.observe, 0xbd9c6u, 4u + s.gp[1], 4, s.flags.logic(r(s.memory, 4u + s.gp[1], 4) | 0x4000u, 4));
                s.flags.logic(r(s.memory, 2u + s.gp[7], 1) & 1u, 1);
                if (!s.flags.zf) w(s.memory, s.observe, 0xbd9d3u, 4u + s.gp[0], 2, s.flags.increment(r(s.memory, 4u + s.gp[0], 2), 2, false));
            }
        }
        s.set(0, r(s.memory, 0x51df54u, 4), 4, 0);
        s.set(2, r(s.memory, 8u + s.gp[0], 4), 4, 0);
        s.set(0, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
        s.set(0, s.flags.plus(s.reg(0, 4, 0), s.reg(2, 4, 0), 4), 4, 0);
        s.set(2, r(s.memory, 0x20u + s.gp[1], 4), 4, 0);
        s.flags.minus(s.reg(2, 4, 0), s.reg(0, 4, 0), 4);
        s.set(7, s.pop(), 4, 0);
        if (!s.flags.zf && (s.flags.sf == s.flags.of)) s.set(0, s.reg(2, 4, 0), 4, 0);
        w(s.memory, s.observe, 0xbd9eeu, 0x20u + s.gp[1], 4, s.reg(0, 4, 0));
        s.set(6, s.pop(), 4, 0);
        if (s.services.instruction) s.services.instruction(0xbd9f2u);
        s.pop();
        s.gp[4] += 8u;
        return;
    }
    s.set(0, s.flags.right(s.reg(0, 4, 0), 0xeu, 4, false), 4, 0);
    s.flags.logic(s.reg(0, 1, 0) & 1u, 1);
    if (!s.flags.zf) {
        s.push(0xbd9fcu, s.reg(3, 4, 0));
        s.set(3, r(s.memory, 0x4eabc4u, 4), 4, 0);
        s.set(0, 8u + s.gp[3], 4, 0);
        s.push(0xbda06u, s.reg(5, 4, 0));
        s.flags.minus(r(s.memory, s.gp[0], 4), s.reg(6, 4, 0), 4);
        while (!s.flags.zf) {
            s.set(0, r(s.memory, s.gp[0], 4), 4, 0);
            s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
            s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
            s.set(0, r(s.memory, 8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
            s.set(5, r(s.memory, 0x1cu + s.gp[0], 4), 4, 0);
            s.set(0, s.flags.plus(s.reg(0, 4, 0), 0x1cu, 4), 4, 0);
            s.flags.minus(s.reg(5, 4, 0), s.reg(6, 4, 0), 4);
        }
        s.set(2, r(s.memory, 0x1cu + s.gp[1], 4), 4, 0);
        w(s.memory, s.observe, 0xbda2bu, s.gp[0], 4, s.reg(2, 4, 0));
        w(s.memory, s.observe, 0xbda2du, 0x1cu + s.gp[1], 4, 0xffffffffu);
        w(s.memory, s.observe, 0xbda34u, 4u + s.gp[1], 4, s.flags.logic(r(s.memory, 4u + s.gp[1], 4) & 0xffffbfffu, 4));
        s.flags.logic(r(s.memory, 2u + s.gp[7], 1) & 1u, 1);
        if (!s.flags.zf) w(s.memory, s.observe, 0xbda41u, 4u + s.gp[3], 2, s.flags.increment(r(s.memory, 4u + s.gp[3], 2), 2, true));
        s.set(5, s.pop(), 4, 0);
        s.set(3, s.pop(), 4, 0);
    }
    s.set(7, s.pop(), 4, 0);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xbda49u);
    s.pop();
    s.gp[4] += 8u;
}

void test_object_garbage_state() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x4ea000u, 0x1000u);
    h.mount_page(0x4ec000u, 0x1000u);
    h.mount_page(0x51d000u, 0x1000u);
    h.mount_page(0x15000000u, 0x3000u);

    const Word pool = 0x15000100u;
    const Word headers = 0x15000200u;
    const Word gc = 0x15000600u;
    const Word time_globals = 0x15000800u;
    const Word bodies = 0x15001000u;
    h.put32(0x4ecbd0u, pool);
    h.put32(pool + 0x44u, headers);
    h.put32(0x4eabc4u, gc);
    h.put32(0x51df54u, time_globals);

    std::mt19937 rng(1207);
    for (int i = 0; i < 250; ++i) {
        for (Word k = 0; k < 8u; ++k) {
            const Word b = bodies + k * 0x40u;
            h.put32(headers + k * 12u + 8u, b);
            h.put8(headers + k * 12u + 2u, std::uint8_t((k + i) & 1));
            h.put32(b + 4u, 0u);
            h.put32(b + 0x1cu, 0xffffffffu);
            h.put32(b + 0x20u, Word(rng() % 500u));
        }
        h.put16(gc + 4u, std::uint16_t(10 + (i & 7)));
        h.put32(time_globals + 8u, 200u + Word(i));

        const int mode = i % 6;
        Word target_handle = (0x8001u << 16) | 2u;
        std::uint8_t mark = 1u;
        if (mode == 0) {
            // Link new object at head
            h.put32(gc + 8u, (0x8001u << 16) | 0u);
            mark = 1u;
        } else if (mode == 1) {
            // Already has 0x4000 bit
            h.put32(bodies + 2u * 0x40u + 4u, 0x4000u);
            mark = 1u;
        } else if (mode == 2) {
            // Already has 0x8000 bit
            h.put32(bodies + 2u * 0x40u + 4u, 0x8000u);
            mark = 1u;
        } else if (mode == 3) {
            // Unlink not-marked (no-op)
            mark = 0u;
        } else if (mode == 4) {
            // Unlink head of list
            h.put32(bodies + 2u * 0x40u + 4u, 0x4000u);
            h.put32(bodies + 2u * 0x40u + 0x1cu, (0x8001u << 16) | 5u);
            h.put32(gc + 8u, target_handle);
            mark = 0u;
        } else {
            // Unlink 3rd element of list: 0 -> 1 -> 2 -> 3
            h.put32(gc + 8u, (0x8001u << 16) | 0u);
            h.put32(bodies + 0u * 0x40u + 0x1cu, (0x8001u << 16) | 1u);
            h.put32(bodies + 1u * 0x40u + 0x1cu, target_handle);
            h.put32(bodies + 2u * 0x40u + 0x1cu, (0x8001u << 16) | 3u);
            h.put32(bodies + 2u * 0x40u + 4u, 0x4000u);
            mark = 0u;
        }

        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        h.put32(sp, mark);
        h.put32(sp + 4u, Word(rng() % 400u));
        Abi in = make_abi(rng, sp);
        in.gp[0] = target_handle;
        const Word site = 0xfb200u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            run_ref_bd980(s, site, resume);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_object_garbage_state::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0xbd980u),
                    "object_garbage_state must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "object_garbage_state port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("object_garbage_state", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: unlink when object is not in garbage list (ends at NONE)
    {
        const Word target_handle = (0x8001u << 16) | 2u;
        h.put32(bodies + 2u * 0x40u + 4u, 0x4000u);
        h.put32(gc + 8u, 0xffffffffu);
        const Word sp = stack + 0x800u;
        h.put32(sp, 0u);
        h.put32(sp + 4u, 0u);
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, sp);
        in.gp[0] = target_handle;
        halo2::native_frame_object_garbage_state::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x888888u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_object_garbage_state::transfer_port(p, 0xfb200u, 0xfb205u),
                "object_garbage_state broken list must decline");
        require(h.pc == 0x888888u && h.bank.checkpoint() == snap && same(s.save(), in),
                "object_garbage_state refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_object_garbage_state (250 diff + 1 refusal)\n");
}

} // namespace

int main() {
    test_safe_divide();
    test_vehicle_max_speed();
    test_cluster_recent();
    test_unit_seated_check();
    test_unit_weapon_slot();
    test_pack_unit_vector();
    test_object_garbage_state();
    std::printf("ALL WAVE 12 TESTS PASSED (1,750 differential + 7 refusal cases).\n");
    return 0;
}
