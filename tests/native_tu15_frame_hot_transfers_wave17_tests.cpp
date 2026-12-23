// Differential + refusal + sanitizer test suite for Wave 17 native frame direct transfers:
//   1. native_frame_u16_ne_ret8         (0x25bc70, RET 8, tail-call and direct call)
//   2. native_frame_box_support         (0x306790, RET 8, pure SSE, x87 depth 0..7)
//   3. native_frame_box_aabb            (0x306760 + 0x306690, RET 12, SSE + x87, depth 0..7)
//   4. native_frame_collector_flush_fast(0x30ca60, RET 0, count==0 fast path + busy refusal)
//   5. native_frame_polygon_support     (0x1f6610, wrapper compile + refusal check)
//   6. native_frame_simplex_initialize  (0x30e930, wrapper compile + refusal check)
#include "physics/runtime/native_tu15_frame_u16_ne_ret8_scope.hpp"
#include "physics/runtime/native_tu15_frame_box_support_scope.hpp"
#include "physics/runtime/native_tu15_frame_box_aabb_scope.hpp"
#include "physics/runtime/native_tu15_frame_collector_flush_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_polygon_support_scope.hpp"
#include "physics/runtime/native_tu15_frame_simplex_initialize_scope.hpp"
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
    void mount_page(Word base, std::size_t size = 0x1000u) {
        std::vector<std::byte> zeros(size, std::byte{0});
        bank.mount(base, zeros, Access::ReadWrite, "test");
    }
    void put32(Word addr, Word v) { bank.write(addr, std::as_bytes(std::span(&v, 1))); }
    void put16(Word addr, std::uint16_t v) { bank.write(addr, std::as_bytes(std::span(&v, 1))); }
    void putf(Word addr, float v) { put32(addr, std::bit_cast<Word>(v)); }
};

struct MockPort {
    WState &s;
    std::array<Word, 8> gp;
    decltype(WState::flags) flags;
    Word *cursor;
    void *trace = nullptr;
};

Abi make_abi(std::mt19937 &rng, Word sp, unsigned x87_depth = 0) {
    Abi a{};
    for (auto &g : a.gp) g = std::uint32_t(rng());
    a.gp[4] = sp;
    a.eflags = 0x202u | (std::uint32_t(rng()) & 0x8d5u);
    a.floating_point = halo2::SourcePhysicsFactoryFloatingPoint{0x27fu, 0x1f80u};
    a.x87_depth = static_cast<std::uint8_t>(x87_depth);
    a.x87_status = static_cast<std::uint16_t>(((8u - x87_depth) & 7u) << 11u);
    for (unsigned i = 0; i < x87_depth; ++i) a.x87[i] = static_cast<long double>(int(rng() % 100) - 50) * 0.25L;
    for (auto &x : a.xmm) {
        for (auto &w : x) w = Word(rng());
    }
    return a;
}

float rand_f(std::mt19937 &rng) {
    return (static_cast<float>(static_cast<int>(rng() % 2001) - 1000)) * 0.05f;
}

void assert_eq(const char *tag, const Abi &ref, const Abi &dir, Word ref_pc, Word dir_pc,
               const Harness &hr, const Harness &hd, std::initializer_list<std::pair<Word, std::size_t>> mems) {
    if (ref.gp != dir.gp) {
        std::fprintf(stderr, "FAIL %s: GP mismatch\n", tag);
        for (int i = 0; i < 8; ++i)
            if (ref.gp[i] != dir.gp[i]) std::fprintf(stderr, "  gp[%d]: ref=0x%08x dir=0x%08x\n", i, ref.gp[i], dir.gp[i]);
        std::exit(1);
    }
    if ((ref.eflags & 0x8d5u) != (dir.eflags & 0x8d5u)) {
        std::fprintf(stderr, "FAIL %s: EFLAGS ref=0x%x dir=0x%x\n", tag, ref.eflags, dir.eflags);
        std::exit(1);
    }
    if (ref.xmm != dir.xmm) {
        std::fprintf(stderr, "FAIL %s: XMM mismatch\n", tag);
        std::exit(1);
    }
    if (ref.x87_depth != dir.x87_depth || ref.x87_status != dir.x87_status) {
        std::fprintf(stderr, "FAIL %s: x87 depth/status ref=(%u,0x%x) dir=(%u,0x%x)\n",
                     tag, ref.x87_depth, ref.x87_status, dir.x87_depth, dir.x87_status);
        std::exit(1);
    }
    for (unsigned i = 0; i < ref.x87_depth; ++i) {
        if (std::memcmp(&ref.x87[i], &dir.x87[i], 10) != 0) {
            std::fprintf(stderr, "FAIL %s: x87[%u] mismatch\n", tag, i);
            std::exit(1);
        }
    }
    if (ref_pc != dir_pc) {
        std::fprintf(stderr, "FAIL %s: cursor ref=0x%x dir=0x%x\n", tag, ref_pc, dir_pc);
        std::exit(1);
    }
    for (auto [addr, len] : mems) {
        std::vector<std::byte> a(len), b(len);
        hr.bank.read(addr, a);
        hd.bank.read(addr, b);
        if (a != b) {
            std::fprintf(stderr, "FAIL %s: mem [0x%x..+0x%zx] mismatch\n", tag, addr, len);
            std::exit(1);
        }
    }
}

void ref_25bc70(WState &s) {
    if (s.services.instruction) s.services.instruction(0x25bc70u);
    s.set(1, r(s.memory, 4u + s.gp[4], 2), 2, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) ^ s.reg(0, 4, 0), 4), 4, 0);
    s.flags.minus(s.reg(1, 2, 0), r(s.memory, 8u + s.gp[4], 2), 2);
    s.set(0, !s.flags.zf, 1, 0);
    if (s.services.instruction) s.services.instruction(0x25bc7fu);
    s.pop(); s.gp[4] += 8u;
}

void ref_306790(WState &s) {
    s.push(0x306790u, s.reg(5, 4, 0));
    s.set(5, s.reg(4, 4, 0), 4, 0);
    s.xmm[0] = v(s.memory, 0x10u + s.gp[1]);
    s.set(0, r(s.memory, 0xcu + s.gp[5], 4), 4, 0);
    s.set(1, r(s.memory, 0x8u + s.gp[5], 4), 4, 0);
    vw(s.memory, s.observe, 0x30679du, s.gp[0], s.xmm[0]);
    s.xmm[1] = v(s.memory, 0x461960u);
    s.xmm[2] = v(s.memory, s.gp[1]);
    s.xmm[2] = _mm_and_ps(s.xmm[2], s.xmm[1]);
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[2]);
    s.set(2, std::uint32_t(_mm_movemask_ps(s.xmm[0])), 4, 0);
    s.set(2, s.flags.logic(s.reg(2, 4, 0) & 7u, 4), 4, 0);
    s.set(4, s.flags.logic(s.reg(4, 4, 0) & 0xfffffff0u, 4), 4, 0);
    s.set(2, s.flags.logic(s.reg(2, 4, 0) | 0x3f000000u, 4), 4, 0);
    vw(s.memory, s.observe, 0x3067bfu, s.gp[0], s.xmm[0]);
    w(s.memory, s.observe, 0x3067c2u, 0xcu + s.gp[0], 4, s.reg(2, 4, 0));
    s.set(4, s.reg(5, 4, 0), 4, 0);
    s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x3067c8u);
    s.pop(); s.gp[4] += 8u;
}

void ref_306690(WState &s) {
    s.push(0x306690u, s.reg(5, 4, 0));
    s.set(5, s.reg(4, 4, 0), 4, 0);
    s.set(4, s.flags.logic(s.reg(4, 4, 0) & 0xfffffff0u, 4), 4, 0);
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 0x10u, 4), 4, 0);
    s.set(1, r(s.memory, 0xcu + s.gp[5], 4), 4, 0);
    s.xmm[0] = v(s.memory, s.gp[1]);
    s.set(1, r(s.memory, 8u + s.gp[5], 4), 4, 0);
    s.xmm[2] = v(s.memory, 0x20u + s.gp[1]);
    s.xmm[3] = v(s.memory, 0x461950u);
    s.set(2, r(s.memory, 0x10u + s.gp[5], 4), 4, 0);
    s.set(0, r(s.memory, 0x14u + s.gp[5], 4), 4, 0);
    s.xmm[4] = s.xmm[0];
    s.xmm[4] = _mm_shuffle_ps(s.xmm[4], s.xmm[0], 170);
    s.xmm[4] = _mm_mul_ps(s.xmm[4], s.xmm[2]);
    s.xmm[2] = s.xmm[4];
    s.xmm[4] = s.xmm[0];
    s.xmm[4] = _mm_shuffle_ps(s.xmm[4], s.xmm[0], 85);
    w(s.memory, s.observe, 0x3066c7u, 0xcu + s.gp[4], 4, s.reg(2, 4, 0));
    s.xmm[1] = _mm_set_ss(f(r(s.memory, 0xcu + s.gp[4], 4)));
    s.xmm[1] = _mm_shuffle_ps(s.xmm[1], s.xmm[1], 0);
    s.xmm[5] = s.xmm[0];
    s.xmm[5] = _mm_shuffle_ps(s.xmm[5], s.xmm[0], 0);
    s.xmm[2] = _mm_and_ps(s.xmm[2], s.xmm[3]);
    s.xmm[2] = _mm_add_ps(s.xmm[2], s.xmm[1]);
    s.xmm[1] = v(s.memory, 0x10u + s.gp[1]);
    s.xmm[4] = _mm_mul_ps(s.xmm[4], s.xmm[1]);
    s.xmm[1] = v(s.memory, s.gp[1]);
    s.xmm[5] = _mm_mul_ps(s.xmm[5], s.xmm[1]);
    s.xmm[5] = _mm_and_ps(s.xmm[5], s.xmm[3]);
    s.xmm[4] = _mm_and_ps(s.xmm[4], s.xmm[3]);
    s.xmm[0] = s.xmm[5];
    s.xmm[0] = _mm_add_ps(s.xmm[0], s.xmm[4]);
    s.xmm[0] = _mm_add_ps(s.xmm[0], s.xmm[2]);
    vw(s.memory, s.observe, 0x3066feu, 0x10u + s.gp[0], s.xmm[0]);
    s.xmm[1] = v(s.memory, 0x461960u);
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[1]);
    vw(s.memory, s.observe, 0x30670cu, s.gp[0], s.xmm[0]);
    s.xmm[0] = v(s.memory, 0x30u + s.gp[1]);
    s.xmm[1] = v(s.memory, 0x10u + s.gp[0]);
    s.xmm[1] = _mm_add_ps(s.xmm[1], s.xmm[0]);
    vw(s.memory, s.observe, 0x30671au, 0x10u + s.gp[0], s.xmm[1]);
    s.xmm[0] = v(s.memory, 0x30u + s.gp[1]);
    s.xmm[1] = v(s.memory, s.gp[0]);
    s.xmm[1] = _mm_add_ps(s.xmm[1], s.xmm[0]);
    vw(s.memory, s.observe, 0x306728u, s.gp[0], s.xmm[1]);
    s.set(4, s.reg(5, 4, 0), 4, 0);
    s.set(5, s.pop(), 4, 0);
    s.pop();
}

void ref_306760(WState &s) {
    s.set(0, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    s.fp.push(ext(f(r(s.memory, 8u + s.gp[4], 4))));
    s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0xcu + s.gp[1], 4))));
    s.push(0x30676bu, s.reg(0, 4, 0));
    s.push(0x30676cu, s.reg(1, 4, 0));
    s.set(1, s.flags.plus(s.reg(1, 4, 0), 0x10u, 4), 4, 0);
    w(s.memory, s.observe, 0x306770u, s.gp[4], 4, u(spill(s.fp.st(0)))); s.fp.pop();
    s.push(0x306773u, s.reg(1, 4, 0));
    s.set(1, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
    s.push(0x306778u, s.reg(1, 4, 0));
    s.push(0x306779u, 0x30677eu); ref_306690(s);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 0x10u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x306781u);
    s.pop(); s.gp[4] += 12u;
}

void ref_30ca60(WState &s) {
    s.push(0x30ca60u, s.reg(6, 4, 0));
    s.set(6, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    s.flags.minus(r(s.memory, s.gp[6], 4), 0u, 4);
    if (!s.flags.zf) std::exit(2);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x30ca98u);
    s.pop();
}
} // namespace

int main() {
    std::mt19937 rng(0x20261224u);
    int diff = 0, ref_tests = 0;

    // 1. 0x25bc70 (u16_ne_ret8, direct + tail-call simulation)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        hr.mount_page(stack, 0x2000u); hd.mount_page(stack, 0x2000u);
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu);
        const Word site = 0x250000u + Word(t), resume = (t % 2) ? 0x123456u : (site + 5u);
        const Word a0 = rng(), a1 = (t % 3 == 0) ? a0 : rng();
        hr.put32(sp, a0); hd.put32(sp, a0);
        hr.put32(sp + 4u, a1); hd.put32(sp + 4u, a1);
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_25bc70(sr);
        halo2::native_frame_u16_ne_ret8::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort port{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_u16_ne_ret8::transfer_port(port, site, resume)) {
            std::fprintf(stderr, "FAIL 0x25bc70 declined t=%d\n", t); return 1;
        }
        assert_eq("0x25bc70", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 2. 0x306790 (box_support)
    for (int t = 0; t < 250; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x461000u); h->mount_page(0x300000u, 0x2000u);
            for (int k = 0; k < 4; ++k) h->put32(0x461960u + k * 4u, 0x80000000u);
        }
        const Word self = 0x300100u, dir = 0x300200u, out = 0x300300u;
        for (int k = 0; k < 4; ++k) {
            const float e = std::fabs(rand_f(rng)) + 0.01f, d = rand_f(rng);
            hr.putf(self + 0x10u + k * 4u, e); hd.putf(self + 0x10u + k * 4u, e);
            hr.putf(dir + k * 4u, d); hd.putf(dir + k * 4u, d);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu);
        const Word site = 0x301000u + Word(t), resume = site + 5u;
        hr.put32(sp, dir); hd.put32(sp, dir);
        hr.put32(sp + 4u, out); hd.put32(sp + 4u, out);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = self;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_306790(sr);
        halo2::native_frame_box_support::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort port{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_box_support::transfer_port(port, site, resume)) {
            std::fprintf(stderr, "FAIL 0x306790 declined t=%d\n", t); return 1;
        }
        assert_eq("0x306790", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x300000u, 0x1000u}});
        ++diff;
    }

    // 3. 0x306760 (box_aabb + 0x306690)
    for (int t = 0; t < 250; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x461000u); h->mount_page(0x300000u, 0x2000u);
            for (int k = 0; k < 4; ++k) {
                h->put32(0x461950u + k * 4u, 0x7fffffffu);
                h->put32(0x461960u + k * 4u, 0x80000000u);
            }
        }
        const Word self = 0x300100u, xform = 0x300200u, out = 0x300300u;
        const float rad = std::fabs(rand_f(rng)), tol = std::fabs(rand_f(rng));
        hr.putf(self + 0xcu, rad); hd.putf(self + 0xcu, rad);
        for (int k = 0; k < 4; ++k) {
            const float e = std::fabs(rand_f(rng));
            hr.putf(self + 0x10u + k * 4u, e); hd.putf(self + 0x10u + k * 4u, e);
        }
        for (int k = 0; k < 16; ++k) {
            const float m = rand_f(rng);
            hr.putf(xform + k * 4u, m); hd.putf(xform + k * 4u, m);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu);
        const Word site = 0x302000u + Word(t), resume = site + 5u;
        hr.put32(sp, xform); hd.put32(sp, xform);
        hr.putf(sp + 4u, tol); hd.putf(sp + 4u, tol);
        hr.put32(sp + 8u, out); hd.put32(sp + 8u, out);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = self;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_306760(sr);
        halo2::native_frame_box_aabb::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort port{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_box_aabb::transfer_port(port, site, resume)) {
            std::fprintf(stderr, "FAIL 0x306760 declined t=%d\n", t); return 1;
        }
        assert_eq("0x306760", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x300000u, 0x1000u}});
        ++diff;
    }

    // 4. 0x30ca60 (collector_flush_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        hr.mount_page(stack, 0x2000u); hd.mount_page(stack, 0x2000u);
        hr.mount_page(0x300000u); hd.mount_page(0x300000u);
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu);
        const Word site = 0x2f8e70u, resume = site + 5u;
        hr.put32(sp + 4u, 0x300100u); hd.put32(sp + 4u, 0x300100u);
        hr.put32(0x300100u, 0u); hd.put32(0x300100u, 0u);
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_30ca60(sr);
        halo2::native_frame_collector_flush_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort port{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_collector_flush_fast::transfer_port(port, site, resume)) {
            std::fprintf(stderr, "FAIL 0x30ca60 declined t=%d\n", t); return 1;
        }
        assert_eq("0x30ca60", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // Refusal tests (busy, watching, unaligned, wrapper instantiation)
    {
        // 0x30ca60 busy (count != 0)
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x300000u);
        h.put32(stack + 0x1004u, 0x300100u); h.put32(0x300100u, 3u);
        Abi abi = make_abi(rng, stack + 0x1000u);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_collector_flush_fast::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_collector_flush_fast::transfer_port(p, 0x2f8e70u, 0x2f8e75u)) return 1;
        ++ref_tests;
    }
    {
        // 0x306790 unaligned output refusal
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x461000u); h.mount_page(0x300000u);
        h.put32(stack + 0x1000u, 0x300200u); h.put32(stack + 0x1004u, 0x300304u); // unaligned!
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[1] = 0x300100u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_box_support::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_box_support::transfer_port(p, 0x301000u, 0x301005u)) return 1;
        ++ref_tests;
    }
    {
        // 0x306760 watching refusal
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x461000u); h.mount_page(0x300000u);
        h.watching = true;
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[1] = 0x300100u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_box_aabb::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_box_aabb::transfer_port(p, 0x302000u, 0x302005u)) return 1;
        ++ref_tests;
    }
    {
        // 0x1f6610 + 0x30e930 wrapper instantiation & watching refusal
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u);
        h.watching = true;
        Abi abi = make_abi(rng, stack + 0x1000u);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_polygon_support::Scope<Harness> sc1(h.owner(), h.services, h);
        halo2::native_frame_simplex_initialize::Scope<Harness> sc2(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_polygon_support::transfer_port(p, 0x2f8000u, 0x2f8005u)) return 1;
        if (halo2::native_frame_simplex_initialize::transfer_port(p, 0x2f849au, 0x2f849fu)) return 1;
        ref_tests += 2;
    }

    std::printf("PASS wave17: %d differential, %d refusal\n", diff, ref_tests);
    return 0;
}
