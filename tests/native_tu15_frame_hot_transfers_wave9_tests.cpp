// Differential + refusal + sanitizer test suite for Wave 9 native frame direct transfers:
//   1. native_frame_object_body           (0x0bcdf0, RET 4, all branches + MCC site 0x27e777 refusal)
//   2. native_frame_affine_inverse        (0x144090, RET 0, zero / unit / scaled + Port flags sync)
//   3. native_frame_child_unit            (0x0cb440, RET 4, childless / found / none_matched)
//   4. native_frame_datum_try_get         (0x16e940, RET 0, all 5 branches)
//   5. native_frame_compute_perpendicular (0x11f9c0, RET 0, x_smallest / y_smallest / z_smallest)
//   6. native_frame_vector_normalize      (0x1e1010, RET 0, RSQRTSS service + null-service refusal)
#include "physics/runtime/native_tu15_frame_object_body_scope.hpp"
#include "physics/runtime/native_tu15_frame_affine_inverse_scope.hpp"
#include "physics/runtime/native_tu15_frame_child_unit_scope.hpp"
#include "physics/runtime/native_tu15_frame_datum_try_get_scope.hpp"
#include "physics/runtime/native_tu15_frame_compute_perpendicular_scope.hpp"
#include "physics/runtime/native_tu15_frame_vector_normalize_scope.hpp"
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

    static std::uint32_t host_rsqrt(std::uint32_t bits) noexcept {
        const __m128 v = _mm_castsi128_ps(_mm_cvtsi32_si128(int(bits)));
        const __m128 r = _mm_rsqrt_ss(v);
        return std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(r)));
    }

    void init_services(bool with_rsqrt = true) {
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
        if (with_rsqrt) services.reciprocal_sqrt = host_rsqrt;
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
// 1. native_frame_object_body (0x0bcdf0)
// ---------------------------------------------------------------------------
void test_object_body() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x4ec000u, 0x1000u);
    h.mount_page(0x10000000u, 0x2000u);

    const Word pool_addr = 0x10000100u;
    const Word data_addr = 0x10000400u;
    h.put32(0x4ecbd0u, pool_addr);
    h.put32(pool_addr + 0x24u, 12u);       // element_size
    h.put32(pool_addr + 0x38u, 16u);       // first_unallocated
    h.put32(pool_addr + 0x44u, data_addr); // data

    const Word sp = stack + 0x800u;
    const Word site = 0x24511du, resume = 0x245122u;
    std::mt19937 rng(9001);

    halo2::native_frame_object_body::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        const Word idx = Word(i % 16);
        const Word row = data_addr + 12u * idx;
        const std::uint16_t salt = std::uint16_t(0xe001u + (i % 7));
        const int mode = i % 6;
        Word handle = (Word(salt) << 16) | idx;
        Word mask = 0xffffffffu;
        h.put16(row + 0u, salt);
        h.put8(row + 3u, std::uint8_t(i % 12));
        h.put32(row + 8u, 0x20000000u + 0x100u * idx);

        if (mode == 0) handle = 0xffffffffu;
        else if (mode == 1) handle = (Word(salt) << 16) | 20u; // index >= limit
        else if (mode == 2) h.put16(row + 0u, 0u);             // free slot
        else if (mode == 3) h.put16(row + 0u, std::uint16_t(salt ^ 1u)); // salt mismatch
        else if (mode == 4) mask = 1u << ((i % 12 + 1) % 12);  // type mask mismatch
        else mask = 1u << (i % 12);                            // type mask hit

        h.put32(sp, mask);
        Abi a = make_abi(rng, sp);
        a.gp[0] = handle;
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x111111u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
        s_dir.flags.cf = !port.flags.cf;
        require(halo2::native_frame_object_body::transfer_port(port, site, resume), "object_body declined");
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
        require(halo2::native_object_body_owner_detail::bridge<true>(s_ref) == 0xffffffffu, "object_body ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("object_body", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    // Refusals: MCC-intercepted site 0x27e777, <12B stack, nested depth
    const auto mem0 = h.bank.checkpoint();
    Abi a = make_abi(rng, sp);
    a.gp[0] = 0xe0010000u;
    h.pc = 0x999999u;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(a);
    require(!halo2::native_frame_object_body::transfer_live(s_bad, 0x27e777u, 0x27e77cu), "object_body MCC site 0x27e777");
    require(h.pc == 0x999999u && h.bank.checkpoint() == mem0, "object_body mutated on MCC refusal");
    a.gp[4] = stack + 8u;
    s_bad.load(a);
    require(!halo2::native_frame_object_body::transfer_live(s_bad, site, resume), "object_body <12B stack");
    h.execution_depth = 2;
    a.gp[4] = sp;
    s_bad.load(a);
    require(!halo2::native_frame_object_body::transfer_live(s_bad, site, resume), "object_body nested depth");
    h.execution_depth = 1;
    std::printf("  [PASS] native_frame_object_body: 250 differential + 3 refusal cases\n");
}

// ---------------------------------------------------------------------------
// 2. native_frame_affine_inverse (0x144090)
// ---------------------------------------------------------------------------
void test_affine_inverse() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x10000000u, 0x1000u);
    h.putf(0x46a0d0u, 1.0f);

    const Word src_addr = 0x10000100u;
    const Word dst_addr = 0x10000200u;
    const Word sp = stack + 0x800u;
    const Word site = 0x16cfb6u, resume = 0x16cfbbu;
    std::mt19937 rng(9002);
    std::uniform_real_distribution<float> dist(-3.0f, 3.0f);

    halo2::native_frame_affine_inverse::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        const int mode = i % 4;
        float sc = (mode == 0) ? 0.0f : (mode == 1) ? 1.0f : (mode == 2) ? 2.5f : std::numeric_limits<float>::quiet_NaN();
        h.putf(src_addr + 0u, sc);
        for (Word k = 1; k < 13u; ++k) h.putf(src_addr + 4u * k, dist(rng));
        for (Word k = 0; k < 13u; ++k) h.put32(dst_addr + 4u * k, 0xbaadf00du);

        Abi a = make_abi(rng, sp);
        a.gp[1] = src_addr; // ECX
        a.gp[0] = dst_addr; // EAX
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x222222u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
        s_dir.flags.zf = !port.flags.zf;
        require(halo2::native_frame_affine_inverse::transfer_port(port, site, resume), "affine_inverse declined");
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
        require(halo2::native_affine_inverse_detail::bridge(s_ref, halo2::native_affine_inverse_detail::Observation::actual),
                "affine_inverse ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("affine_inverse", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    const auto mem0 = h.bank.checkpoint();
    Abi bad = make_abi(rng, stack + 4u);
    bad.gp[1] = src_addr; bad.gp[0] = dst_addr;
    h.pc = 0x777777u;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_affine_inverse::transfer_live(s_bad, site, resume), "affine_inverse <8B stack");
    require(h.pc == 0x777777u && h.bank.checkpoint() == mem0, "affine_inverse mutated on decline");
    std::printf("  [PASS] native_frame_affine_inverse: 250 differential + 1 refusal case\n");
}

// ---------------------------------------------------------------------------
// 3. native_frame_child_unit (0x0cb440)
// ---------------------------------------------------------------------------
void test_child_unit() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x4ec000u, 0x1000u);
    h.mount_page(0x10000000u, 0x4000u);

    const Word table_addr = 0x10000100u;
    const Word datums_addr = 0x10000200u;
    const Word parent_obj = 0x10001000u;
    const Word child0 = 0x10001400u;
    const Word child1 = 0x10001800u;
    h.put32(0x4ecbd0u, table_addr);
    h.put32(table_addr + 0x44u, datums_addr);
    h.put32(datums_addr + 12u * 0u + 8u, parent_obj);
    h.put32(datums_addr + 12u * 1u + 8u, child0);
    h.put32(datums_addr + 12u * 2u + 8u, child1);

    const Word sp = stack + 0x800u;
    const Word site = 0x15ba53u, resume = 0x15ba58u;
    std::mt19937 rng(9003);

    halo2::native_frame_child_unit::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        const std::uint16_t want = std::uint16_t(i % 4);
        const int mode = i % 3;
        if (mode == 0) {
            h.put32(parent_obj + 0x10u, 0xffffffffu); // childless
        } else if (mode == 1) {
            // child0 (weapon, skipped) -> child1 (biped, matches want)
            h.put32(parent_obj + 0x10u, 0xe0010001u);
            h.put32(child0 + 0xcu, 0xe0020002u);
            h.put8(child0 + 0xaau, 2u);
            h.put32(child1 + 0xcu, 0xffffffffu);
            h.put8(child1 + 0xaau, 0u);
            h.put16(child1 + 0x1fcu, want);
        } else {
            // child0 (biped, wrong word) -> NONE
            h.put32(parent_obj + 0x10u, 0xe0010001u);
            h.put32(child0 + 0xcu, 0xffffffffu);
            h.put8(child0 + 0xaau, 1u);
            h.put16(child0 + 0x1fcu, std::uint16_t(want + 1u));
        }

        h.put32(sp, Word(want));
        Abi a = make_abi(rng, sp);
        a.gp[0] = 0xe0000000u; // parent handle
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x333333u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
        require(halo2::native_frame_child_unit::transfer_port(port, site, resume), "child_unit declined");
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
        require(halo2::native_child_unit_detail::bridge(s_ref, unreachable), "child_unit ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("child_unit", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    Abi bad = make_abi(rng, stack + 12u);
    bad.gp[0] = 0xe0000000u;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_child_unit::transfer_live(s_bad, site, resume), "child_unit <16B stack");
    std::printf("  [PASS] native_frame_child_unit: 250 differential + 1 refusal case\n");
}

// ---------------------------------------------------------------------------
// 4. native_frame_datum_try_get (0x16e940)
// ---------------------------------------------------------------------------
void test_datum_try_get() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x10000000u, 0x2000u);

    const Word arr_addr = 0x10000100u;
    const Word data_addr = 0x10000400u;
    h.put32(arr_addr + 0x24u, 24u);       // stride
    h.put32(arr_addr + 0x38u, 16u);       // first_unallocated
    h.put32(arr_addr + 0x44u, data_addr); // data

    const Word sp = stack + 0x800u;
    const Word site = 0x17907au, resume = 0x17907fu;
    std::mt19937 rng(9004);

    halo2::native_frame_datum_try_get::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        const Word idx = Word(i % 16);
        const std::uint16_t salt = std::uint16_t(0xe101u + (i % 9));
        const int mode = i % 5;
        Word handle = (Word(salt) << 16) | idx;
        h.put16(data_addr + 24u * idx, salt);
        if (mode == 0) handle = 0xffffffffu;
        else if (mode == 1) handle = (Word(salt) << 16) | 20u;
        else if (mode == 2) h.put16(data_addr + 24u * idx, 0u);
        else if (mode == 3) h.put16(data_addr + 24u * idx, std::uint16_t(salt ^ 2u));

        Abi a = make_abi(rng, sp);
        a.gp[0] = handle;   // EAX
        a.gp[6] = arr_addr; // ESI
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x444444u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
        require(halo2::native_frame_datum_try_get::transfer_port(port, site, resume), "datum_try_get declined");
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
        require(halo2::native_datum_array_try_get_detail::bridge(s_ref, unreachable), "datum_try_get ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("datum_try_get", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    Abi bad = make_abi(rng, stack + 4u);
    bad.gp[0] = 0xe1010000u; bad.gp[6] = arr_addr;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_datum_try_get::transfer_live(s_bad, site, resume), "datum_try_get <8B stack");
    std::printf("  [PASS] native_frame_datum_try_get: 250 differential + 1 refusal case\n");
}

// ---------------------------------------------------------------------------
// 5. native_frame_compute_perpendicular (0x11f9c0)
// ---------------------------------------------------------------------------
void test_compute_perpendicular() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x10000000u, 0x1000u);

    const Word in_addr = 0x10000100u;
    const Word out_addr = 0x10000200u;
    const Word sp = stack + 0x800u;
    const Word site = 0x17b772u, resume = 0x17b777u;
    std::mt19937 rng(9005);
    std::uniform_real_distribution<float> dist(-5.0f, 5.0f);

    halo2::native_frame_compute_perpendicular::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        float vx = dist(rng), vy = dist(rng), vz = dist(rng);
        if (i % 4 == 0) { vx = 0.01f; vy = 2.0f; vz = 3.0f; }
        else if (i % 4 == 1) { vx = 2.0f; vy = -0.01f; vz = 3.0f; }
        else if (i % 4 == 2) { vx = 2.0f; vy = 3.0f; vz = 0.01f; }
        h.putf(in_addr + 0u, vx);
        h.putf(in_addr + 4u, vy);
        h.putf(in_addr + 8u, vz);
        h.put32(out_addr + 0u, 0xdeadbeefu);
        h.put32(out_addr + 4u, 0xdeadbeefu);
        h.put32(out_addr + 8u, 0xdeadbeefu);

        Abi a = make_abi(rng, sp);
        a.gp[1] = in_addr;  // ECX
        a.gp[0] = out_addr; // EAX
        a.x87_status = std::uint16_t((i & 7) << 11);
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x555555u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
        require(halo2::native_frame_compute_perpendicular::transfer_port(port, site, resume), "compute_perp declined");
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
        require(halo2::native_effect_particle_frame_compute_perpendicular_vector_detail::bridge(s_ref, unreachable),
                "compute_perp ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("compute_perpendicular", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    Abi bad = make_abi(rng, stack + 12u);
    bad.gp[1] = in_addr; bad.gp[0] = out_addr;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_compute_perpendicular::transfer_live(s_bad, site, resume), "compute_perp <16B stack");
    std::printf("  [PASS] native_frame_compute_perpendicular: 250 differential + 1 refusal case\n");
}

// ---------------------------------------------------------------------------
// 6. native_frame_vector_normalize (0x1e1010)
// ---------------------------------------------------------------------------
void test_vector_normalize() {
    Harness h;
    h.init_services(true);
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x475000u, 0x1000u);
    h.mount_page(0x10000000u, 0x1000u);
    // Vector normalize constants: check 0x46a0cc (0.5f) / 0x46a0d0 (1.0f) / 0x46a100 (3.0f) etc.
    h.putf(0x46a0ccu, 0.5f);
    h.putf(0x46a0d0u, 1.0f);
    h.putf(0x46a128u, 3.0f);
    h.putf(0x46a20cu, 3.0f);
    h.putf(0x4753d0u, 0.5f);
    h.putf(0x4753d4u, 3.0f);

    const Word vec_addr = 0x10000100u; // 16-byte aligned
    const Word sp = stack + 0x800u;
    const Word site = 0x1df3f0u, resume = 0x1df3f5u;
    std::mt19937 rng(9006);
    std::uniform_real_distribution<float> dist(-5.0f, 5.0f);

    halo2::native_frame_vector_normalize::Scope<Harness> scope(h.owner(), h.services, h);
    for (int i = 0; i < 250; ++i) {
        for (Word k = 0; k < 4u; ++k) h.putf(vec_addr + 4u * k, dist(rng) + 0.1f);
        Abi a = make_abi(rng, sp - Word((i % 4) * 4u)); // test all 4 mod-16 alignments!
        a.gp[1] = vec_addr; // ECX
        const auto base_mem = h.bank.checkpoint();

        h.pc = 0x666666u;
        State s_dir(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s_dir.load(a);
        MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
        require(halo2::native_frame_vector_normalize::transfer_port(port, site, resume), "vec_norm declined");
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
        require(halo2::native_vector_normalize_detail::bridge(s_ref, unreachable), "vec_norm ref failed");
        s_ref.fp.status = s_ref.fp.word();
        const Abi out_ref = s_ref.save();
        const Word pc_ref = h.pc;
        const auto mem_ref = h.bank.checkpoint();

        assert_equal("vector_normalize", out_dir, out_ref, pc_dir, pc_ref, mem_dir, mem_ref);
        h.bank.restore(base_mem);
    }

    // Refusals: <36B stack + null reciprocal_sqrt service
    Abi bad = make_abi(rng, stack + 32u);
    bad.gp[1] = vec_addr;
    State s_bad(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
    s_bad.load(bad);
    require(!halo2::native_frame_vector_normalize::transfer_live(s_bad, site, resume), "vec_norm <36B stack");

    Harness h2;
    h2.init_services(false);
    h2.mount_page(stack, 0x1000u);
    halo2::native_frame_vector_normalize::Scope<Harness> scope2(h2.owner(), h2.services, h2);
    Abi ok_a = make_abi(rng, sp);
    ok_a.gp[1] = vec_addr;
    State s_no_rsqrt(h2.bank, h2.empty_obs, h2.services, SourcePhysicsContactImage::TitleUpdate15);
    s_no_rsqrt.load(ok_a);
    require(!halo2::native_frame_vector_normalize::transfer_live(s_no_rsqrt, site, resume), "vec_norm null rsqrt");
    std::printf("  [PASS] native_frame_vector_normalize: 250 differential + 2 refusal cases\n");
}
} // namespace

int main() {
    test_object_body();
    test_affine_inverse();
    test_child_unit();
    test_datum_try_get();
    test_compute_perpendicular();
    test_vector_normalize();
    std::printf("ALL WAVE 9 DIFFERENTIAL & REFUSAL TESTS PASSED\n");
    return 0;
}
