// Differential + refusal + sanitizer test suite for Wave 6 native frame direct transfers:
//   1. native_frame_packed_color       (0x18bbc0, all 9 clamp branches + NaN/edges + port flags sync)
//   2. native_frame_vector3_normalize  (0x04efa0, zero_length & scaled + port flags sync)
//   3. native_frame_cluster_pairs      (0x118120, no_references/empty_range/unseen/seen + port flags sync)
//   4. native_frame_integer_queries    (route verification for all 6 new 0x11e060 / 0x0cfb40 sites)
#include "physics/runtime/native_tu15_frame_packed_color_scope.hpp"
#include "physics/runtime/native_tu15_frame_vector3_normalize_scope.hpp"
#include "physics/runtime/native_tu15_frame_cluster_pairs_scope.hpp"
#include "physics/runtime/native_tu15_frame_integer_queries.hpp"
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
        std::fprintf(stderr, "[%s] cursor mismatch: 0x%x vs 0x%x\n", tag, pca, pcb);
        std::exit(1);
    }
    if (ma != mb) {
        std::fprintf(stderr, "[%s] memory mismatch\n", tag);
        std::exit(1);
    }
}

void test_packed_color() {
    std::mt19937 rng(0x18bbc0u);
    constexpr Word rodata_page = 0x0046a000u;
    constexpr Word vec_page = 0x80200000u;
    const float samples[] = {-2.5f, -1.0f, -0.5f, -0.0f, 0.0f, 0.37f, 1.0f, 1.75f,
                             std::numeric_limits<float>::quiet_NaN()};

    for (int i = 0; i < 250; ++i) {
        const Word sp = stack + 0x500u + Word((rng() & 0x3fu) * 4u);
        const Word col_ptr = (i & 1) ? (sp + 0x20u) : (vec_page + Word((rng() & 0x3fu) * 16u));
        const float r_v = samples[i % 9];
        const float g_v = samples[(i / 9) % 9];
        const float b_v = samples[(i / 81 + i) % 9];

        Abi base = make_abi(rng, sp);
        base.gp[0] = col_ptr;

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(rodata_page);
            h.mount_page(vec_page);
            h.putf(0x46a0dcu, -1.0f);
            h.putf(0x46a0d0u, 1.0f);
            h.putf(0x46a338u, 511.5f);
            h.putf(0x46a33cu, 1023.5f);
            h.putf(col_ptr + 0u, r_v);
            h.putf(col_ptr + 4u, g_v);
            h.putf(col_ptr + 8u, b_v);
            h.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);

        State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
        sd.load(base);
        MockPort port{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        sd.flags.cf = !port.flags.cf;
        sd.flags.zf = !port.flags.zf;
        {
            halo2::native_frame_packed_color::Scope<Harness> scope(hd.owner(), hd.services, hd);
            const bool ok = halo2::native_frame_packed_color::transfer_port(port, 0x18fd15u, 0x18fd1au);
            require(ok, "packed_color direct should succeed");
        }
        sd.gp = port.gp;
        sd.flags = port.flags;
        const Abi out_d = sd.save();

        State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
        sr.load(base);
        hr.pc = 0x18fd15u;
        sr.push(0x18fd15u, 0x18fd1au);
        auto dummy = [](State &) { require(false, "packed_color ref fallback must not run"); };
        require(halo2::native_packed_color_detail::bridge(sr, dummy), "packed_color ref bridge must run");
        const Abi out_r = sr.save();

        assert_equal("packed_color", out_d, out_r, hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // Refusal tests: trace=true, fp.count=1
    for (int mode = 0; mode < 2; ++mode) {
        Harness h;
        h.mount_page(stack);
        h.init_services();
        if (mode == 0) h.trace = true;
        Abi base = make_abi(rng, stack + 0x500u);
        if (mode == 1) {
            base.x87_depth = 1u;
            base.x87_status = std::uint16_t(7u << 11u);
            base.x87[0] = 1.0L;
        }
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(base);
        h.pc = 0x111111u;
        const auto before_mem = h.bank.checkpoint();
        {
            halo2::native_frame_packed_color::Scope<Harness> scope(h.owner(), h.services, h);
            const bool ok = halo2::native_frame_packed_color::transfer_live(s, 0x18fd15u, 0x18fd1au);
            require(!ok, "packed_color refusal must decline");
        }
        assert_equal("packed_color refusal", s.save(), base, h.pc, 0x111111u,
                     h.bank.checkpoint(), before_mem);
    }
    std::printf("PASS packed_color (250 differential + 2 refusal)\n");
}

void test_vector3_normalize() {
    std::mt19937 rng(0x04efa0u);
    constexpr Word rodata_page = 0x0046a000u;
    constexpr Word vec_page = 0x80210000u;

    for (int i = 0; i < 250; ++i) {
        const Word sp = stack + 0x500u + Word((rng() & 0x3fu) * 4u);
        const Word vec_ptr = (i & 1) ? (sp + 0x04u) : (vec_page + Word((rng() & 0x3fu) * 16u));
        float vx = 0.0f, vy = 0.0f, vz = 0.0f;
        if (i % 7 == 0) {
            vx = vy = vz = 0.0f;
        } else if (i % 7 == 1) {
            vx = -0.0f; vy = 0.0f; vz = -0.0f;
        } else {
            vx = float(int(rng() % 201) - 100) * 0.05f;
            vy = float(int(rng() % 201) - 100) * 0.05f;
            vz = float(int(rng() % 201) - 100) * 0.05f;
        }

        Abi base = make_abi(rng, sp);
        base.gp[1] = vec_ptr; // ECX = vector

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(rodata_page);
            h.mount_page(vec_page);
            h.putf(0x46a0d0u, 1.0f);
            h.putf(0x46a0d8u, 0.0f);
            h.putf(0x46a0e8u, 0.0001f);
            h.putf(0x46a0ecu, 0.0001f);
            h.putf(vec_ptr + 0u, vx);
            h.putf(vec_ptr + 4u, vy);
            h.putf(vec_ptr + 8u, vz);
            h.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);

        State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
        sd.load(base);
        MockPort port{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        sd.flags.cf = !port.flags.cf;
        sd.flags.zf = !port.flags.zf;
        {
            halo2::native_frame_vector3_normalize::Scope<Harness> scope(hd.owner(), hd.services, hd);
            const bool ok = halo2::native_frame_vector3_normalize::transfer_port(port, 0x252289u, 0x25228eu);
            require(ok, "vector3_normalize direct should succeed");
        }
        sd.gp = port.gp;
        sd.flags = port.flags;
        const Abi out_d = sd.save();

        State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
        sr.load(base);
        hr.pc = 0x252289u;
        sr.push(0x252289u, 0x25228eu);
        auto dummy = [](State &) { require(false, "vector3_normalize ref fallback must not run"); };
        auto spill = [](long double value, std::uint16_t &status) -> std::uint32_t {
            const auto word = halo2::native_live_support::x87::store_single(value);
            status = std::uint16_t((status & ~0x200u) | (word.rounded_up ? 0x200u : 0u));
            return std::uint32_t(word.bits);
        };
        require(halo2::native_vector3_normalize_detail::bridge(sr, dummy, spill),
                "vector3_normalize ref bridge must run");
        const Abi out_r = sr.save();

        assert_equal("vector3_normalize", out_d, out_r, hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // Refusal tests: trace=true, fp.count=1
    for (int mode = 0; mode < 2; ++mode) {
        Harness h;
        h.mount_page(stack);
        h.init_services();
        if (mode == 0) h.trace = true;
        Abi base = make_abi(rng, stack + 0x500u);
        if (mode == 1) {
            base.x87_depth = 1u;
            base.x87_status = std::uint16_t(7u << 11u);
            base.x87[0] = 1.0L;
        }
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(base);
        MockPort port{s, s.gp, s.flags, &h.pc, nullptr};
        h.pc = 0x222222u;
        const auto before_mem = h.bank.checkpoint();
        {
            halo2::native_frame_vector3_normalize::Scope<Harness> scope(h.owner(), h.services, h);
            const bool ok = halo2::native_frame_vector3_normalize::transfer_port(port, 0x252289u, 0x25228eu);
            require(!ok, "vector3_normalize refusal must decline");
        }
        assert_equal("vector3_normalize refusal", s.save(), base, h.pc, 0x222222u,
                     h.bank.checkpoint(), before_mem);
    }
    std::printf("PASS vector3_normalize (250 differential + 2 refusal)\n");
}

void test_cluster_pairs() {
    std::mt19937 rng(0x118120u);
    constexpr Word globals_page = 0x004ec000u;
    constexpr Word obj_table = 0x80300000u;
    constexpr Word obj_datums = 0x80310000u;
    constexpr Word obj_addr = 0x80320000u;
    constexpr Word struct_addr = 0x80330000u;
    constexpr Word block_addr = 0x80340000u;
    constexpr Word indices_addr = 0x80350000u;
    constexpr Word pairs_addr = 0x80360000u;
    constexpr Word bitmap_addr = 0x80370000u;
    constexpr Word seen_addr = 0x80380000u;

    for (int i = 0; i < 250; ++i) {
        const Word sp = stack + 0x500u + Word((rng() & 0x3fu) * 4u);
        const Word obj_idx = 3u + Word(i % 20);
        const Word obj_handle = (Word(rng() & 0xffffu) << 16) | obj_idx;
        const unsigned kind = unsigned(i % 4); // 0=no_refs, 1=unseen, 2=seen(first), 3=seen(second)
        const std::int16_t count = (kind == 0) ? std::int16_t(-(i & 3)) : std::int16_t(1 + (i % 5));
        const std::int16_t first_ref = std::int16_t(2 + (i % 4));
        const int hit_idx = (kind >= 2) ? int(i % count) : -1;

        Abi base = make_abi(rng, sp);

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(globals_page);
            h.mount_page(obj_table);
            h.mount_page(obj_datums);
            h.mount_page(obj_addr);
            h.mount_page(struct_addr);
            h.mount_page(block_addr);
            h.mount_page(indices_addr);
            h.mount_page(pairs_addr);
            h.mount_page(bitmap_addr);
            h.mount_page(seen_addr);
            // 3 stack args at [sp], [sp+4], [sp+8]
            h.put32(sp, obj_handle);
            h.put32(sp + 4u, bitmap_addr);
            h.put32(sp + 8u, seen_addr);
            h.put8(seen_addr, 0u);
            h.put32(0x4ecbd0u, obj_table);
            h.put32(obj_table + 0x44u, obj_datums);
            h.put32(obj_datums + obj_idx * 12u + 8u, obj_addr);
            h.put16(obj_addr + 0x1dau, std::uint16_t(first_ref));
            h.put16(obj_addr + 0x1dcu, std::uint16_t(count));
            h.put32(0x4ecc18u, struct_addr);
            h.put32(struct_addr + 0x60u, pairs_addr);
            h.put32(struct_addr + 0x220u, block_addr);
            h.put32(block_addr + 0x0cu, indices_addr);
            // Bitmap has bit 17 set
            h.put32(bitmap_addr + 0u, (1u << 17u));
            for (int r = 0; r < count; ++r) {
                const Word ref_slot = Word(first_ref + r);
                const std::uint16_t pair_idx = std::uint16_t(r + 1);
                h.put16(indices_addr + ref_slot * 2u, pair_idx);
                const Word pair_at = pairs_addr + Word(pair_idx) * 36u;
                const std::uint16_t c0 = (r == hit_idx && kind == 2) ? 17u : 5u;
                const std::uint16_t c1 = (r == hit_idx && kind == 3) ? 17u : 9u;
                h.put16(pair_at + 0u, c0);
                h.put16(pair_at + 2u, c1);
            }
            h.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);

        State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
        sd.load(base);
        MockPort port{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        sd.flags.cf = !port.flags.cf;
        sd.flags.zf = !port.flags.zf;
        {
            halo2::native_frame_cluster_pairs::Scope<Harness> scope(hd.owner(), hd.services, hd);
            const bool ok = halo2::native_frame_cluster_pairs::transfer_port(port, 0x10de23u, 0x10de25u);
            require(ok, "cluster_pairs direct should succeed");
        }
        sd.gp = port.gp;
        sd.flags = port.flags;
        const Abi out_d = sd.save();

        State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
        sr.load(base);
        hr.pc = 0x10de23u;
        sr.push(0x10de23u, 0x10de25u);
        auto dummy = [](State &) { require(false, "cluster_pairs ref fallback must not run"); };
        require(halo2::native_cluster_pairs_detail::bridge(sr, dummy), "cluster_pairs ref bridge must run");
        const Abi out_r = sr.save();

        assert_equal("cluster_pairs", out_d, out_r, hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // Refusal tests: trace=true, fp.count=1
    for (int mode = 0; mode < 2; ++mode) {
        Harness h;
        h.mount_page(stack);
        h.init_services();
        if (mode == 0) h.trace = true;
        Abi base = make_abi(rng, stack + 0x500u);
        if (mode == 1) {
            base.x87_depth = 1u;
            base.x87_status = std::uint16_t(7u << 11u);
            base.x87[0] = 1.0L;
        }
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(base);
        MockPort port{s, s.gp, s.flags, &h.pc, nullptr};
        h.pc = 0x333333u;
        const auto before_mem = h.bank.checkpoint();
        {
            halo2::native_frame_cluster_pairs::Scope<Harness> scope(h.owner(), h.services, h);
            const bool ok = halo2::native_frame_cluster_pairs::transfer_port(port, 0x10de23u, 0x10de25u);
            require(!ok, "cluster_pairs refusal must decline");
        }
        assert_equal("cluster_pairs refusal", s.save(), base, h.pc, 0x333333u,
                     h.bank.checkpoint(), before_mem);
    }
    std::printf("PASS cluster_pairs (250 differential + 2 refusal)\n");
}

void test_integer_query_routes() {
    using halo2::native_frame_integer_queries::Query;
    using halo2::native_frame_integer_queries::route;
    static_assert(route(0x16b39au, 0x11e060u) == Query::kind);
    static_assert(route(0x10b239u, 0x11e060u) == Query::kind);
    static_assert(route(0x16921fu, 0x11e060u) == Query::kind);
    static_assert(route(0x15389fu, 0xcfb40u) == Query::both);
    static_assert(route(0x16b3e3u, 0xcfb40u) == Query::both);
    static_assert(route(0x10509du, 0xcfb40u) == Query::both);
    static_assert(route(0x16b39au, 0xcfb40u) == Query::none);
    std::printf("PASS integer_query_routes (6 new sites verified)\n");
}

} // namespace

int main() {
    test_packed_color();
    test_vector3_normalize();
    test_cluster_pairs();
    test_integer_query_routes();
    std::printf("ALL WAVE 6 TESTS PASSED\n");
    return 0;
}
