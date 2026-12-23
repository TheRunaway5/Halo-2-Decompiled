// Differential + refusal + sanitizer test suite for Wave 11 native frame direct transfers:
//   1. native_frame_object_hierarchy_root (0x0bbd10, RET 0, header flag / obj flag / root / cycle refusal)
//   2. native_frame_object_root_flag      (0x0bbd50, RET 0, NONE / single / multi-hop + MCC sites 0xbbcba/0xbbcee)
//   3. native_frame_record_search         (0x1e5810, RET 12, empty / found / not-found / signed keys + refusal)
//   4. native_frame_damage_data_init      (0x0d8bb0, RET 4, full 0x88-byte struct init + stack alias / DF=1 refusal)
//   5. native_frame_unit_falling_check    (0x0e65a0, RET 0, all 7 predicate branches + x87 count refusal)
//   6. native_frame_datum_allocate        (0x16e6a0, RET 0, hole scan / grow / full / salt wrap + refusal)
//   7. native_frame_component_island      (0x1d9ec0, RET 0, empty / all inactive / active hit + >64 refusal)
#include "physics/runtime/native_tu15_frame_direct_dispatch.hpp"
#include "physics/runtime/native_tu15_frame_object_hierarchy_root_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_root_flag_scope.hpp"
#include "physics/runtime/native_tu15_frame_record_search_scope.hpp"
#include "physics/runtime/native_tu15_frame_damage_data_init_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_falling_check_scope.hpp"
#include "physics/runtime/native_tu15_frame_datum_allocate_scope.hpp"
#include "physics/runtime/native_tu15_frame_component_island_scope.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include <algorithm>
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
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &c, Abi &a,
                        const Observer &o) const {
            if (c.target == 0x315c90u) {
                State child(m, o, self->services, SourcePhysicsContactImage::TitleUpdate15);
                child.load(a);
                if (!halo2::native_phantom_island_detail::query_body(child)) std::terminate();
                a = child.save();
            }
        }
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
// 1. native_frame_object_hierarchy_root (0x0bbd10)
// ---------------------------------------------------------------------------
void test_object_hierarchy_root() {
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

    std::mt19937 rng(1101);
    for (int i = 0; i < 250; ++i) {
        const int depth = (i % 6) + 1;
        Word prev = 0xffffffffu;
        Word start = 0u;
        for (int d = 0; d < depth; ++d) {
            const Word slot = Word((i + d * 3) & 15);
            const Word body = bodies + slot * 0x40u;
            h.put32(headers + slot * 12u + 8u, body);
            const std::uint8_t hflags = (i % 4 == 0 && d == depth - 1) ? 0x10u : std::uint8_t(rng() & ~0x10u);
            const std::uint8_t oflags = (i % 4 == 1 && d == 0) ? 0x01u : std::uint8_t(rng() & ~0x01u);
            h.put8(headers + slot * 12u + 2u, hflags);
            h.put8(body + 4u, oflags);
            h.put32(body + 0x14u, prev);
            prev = (Word(0x8001u + slot) << 16) | slot;
            start = prev;
        }

        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        Abi in = make_abi(rng, sp);
        in.gp[1] = start;
        const Word site = 0xbbd00u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = site;
            s.push(site, resume);
            require(halo2::native_object_hierarchy_root_detail::bridge(s), "ref bbd10 bridge");
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_object_hierarchy_root::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0xbbd10u),
                    "object_hierarchy_root must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "object_hierarchy_root port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("object_hierarchy_root", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: cycle in parent chain
    {
        h.put32(headers + 8u, bodies);
        h.put8(headers + 2u, 0u);
        h.put8(bodies + 4u, 0u);
        h.put32(bodies + 0x14u, 0x80010000u);
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.gp[1] = 0x80010000u;
        halo2::native_frame_object_hierarchy_root::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x222222u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_object_hierarchy_root::transfer_port(p, 0xbbd00u, 0xbbd05u),
                "object_hierarchy_root cycle must decline");
        require(h.pc == 0x222222u && h.bank.checkpoint() == snap && same(s.save(), in),
                "object_hierarchy_root refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_object_hierarchy_root (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 2. native_frame_object_root_flag (0x0bbd50)
// ---------------------------------------------------------------------------
void run_ref_bbd50(State &s, Word site, Word resume) {
    if (s.services.instruction) s.services.instruction(site);
    s.push(site, resume);
    if (s.services.instruction) s.services.instruction(0xbbd50u);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) | 0xffffffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xbbd53u);
    s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
    if (s.services.instruction) s.services.instruction(0xbbd56u);
    s.push(0xbbd56u, s.reg(6, 4, 0));
    if (s.services.instruction) s.services.instruction(0xbbd57u);
    s.set(6, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    if (!s.flags.zf) {
        if (s.services.instruction) s.services.instruction(0xbbd5fu);
        s.set(2, r(s.memory, 0x44u + s.gp[6], 4), 4, 0);
        do {
            s.set(1, s.reg(0, 4, 0), 4, 0);
            s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
            s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
            s.set(0, r(s.memory, 8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
            s.set(0, r(s.memory, 0x14u + s.gp[0], 4), 4, 0);
            s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
        } while (!s.flags.zf);
    }
    s.set(2, r(s.memory, 0x44u + s.gp[6], 4), 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.set(1, s.gp[1] + s.gp[1] * 2u, 4, 0);
    s.set(0, r(s.memory, 2u + s.gp[2] + s.gp[1] * 4u, 1), 1, 0);
    s.set(6, s.pop(), 4, 0);
    s.set(0, s.flags.right(s.reg(0, 4, 0), 6u, 4, false), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 1u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xbbd91u);
    s.pop();
}

void test_object_root_flag() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x4ec000u, 0x1000u);
    h.mount_page(0x11000000u, 0x2000u);

    const Word pool = 0x11000100u;
    const Word headers = 0x11000200u;
    const Word bodies = 0x11001000u;
    h.put32(0x4ecbd0u, pool);
    h.put32(pool + 0x44u, headers);

    std::mt19937 rng(1102);
    for (int i = 0; i < 250; ++i) {
        const int depth = (i % 6) + 1;
        Word prev = 0xffffffffu;
        Word start = 0u;
        for (int d = 0; d < depth; ++d) {
            const Word slot = Word((i + d * 3) & 15);
            const Word body = bodies + slot * 0x40u;
            h.put32(headers + slot * 12u + 8u, body);
            h.put8(headers + slot * 12u + 2u, std::uint8_t(rng() & 0xffu));
            h.put32(body + 0x14u, prev);
            prev = (Word(0x8001u + slot) << 16) | slot;
            start = prev;
        }
        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        Abi in = make_abi(rng, sp);
        in.gp[0] = start;
        const Word site = 0xbb870u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            run_ref_bbd50(s, site, resume);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_object_root_flag::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0xbbd50u),
                    "object_root_flag must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "object_root_flag port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("object_root_flag", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal tests: MCC sites 0xbbcba & 0xbbcee
    for (Word mcc_site : {Word(0xbbcbau), Word(0xbbceeu)}) {
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.gp[0] = 0x80010000u;
        halo2::native_frame_object_root_flag::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x333333u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_direct_dispatch::try_port(p, mcc_site, mcc_site + 5u, 0xbbd50u),
                "object_root_flag MCC site must decline");
        require(h.pc == 0x333333u && h.bank.checkpoint() == snap && same(s.save(), in),
                "object_root_flag MCC refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_object_root_flag (250 diff + 2 refusal)\n");
}

// ---------------------------------------------------------------------------
// 3. native_frame_record_search (0x1e5810)
// ---------------------------------------------------------------------------
void test_record_search() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x12000000u, 0x2000u);

    const Word table = 0x12000100u;
    const Word records = 0x12000400u;

    std::mt19937 rng(1103);
    for (int i = 0; i < 250; ++i) {
        const Word count = (i == 0) ? 0u : Word(1u + (i % 32u));
        const Word stride = Word(4u + (i % 5) * 4u);
        std::vector<std::int32_t> keys(count);
        for (auto &k : keys) k = std::int32_t(rng()) / 2;
        std::sort(keys.begin(), keys.end());
        h.put32(table, count);
        h.put32(table + 4u, records);
        for (Word k = 0; k < count; ++k)
            h.put32(records + k * stride, std::bit_cast<Word>(keys[k]));

        Word needle = 0u;
        if (count && (i % 3 != 0)) needle = std::bit_cast<Word>(keys[rng() % count]);
        else needle = std::uint32_t(rng());

        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        h.put32(sp, table);
        h.put32(sp + 4u, needle);
        h.put32(sp + 8u, stride);
        Abi in = make_abi(rng, sp);
        const Word site = 0x1e4b00u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = site;
            s.push(site, resume);
            require(halo2::native_record_search_detail::bridge(s), "ref 1e5810 bridge");
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_record_search::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0x1e5810u),
                    "record_search must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "record_search port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("record_search", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: unmapped records array
    {
        h.put32(table, 8u);
        h.put32(table + 4u, 0x99990000u);
        const Word sp = stack + 0x800u;
        h.put32(sp, table);
        h.put32(sp + 4u, 42u);
        h.put32(sp + 8u, 8u);
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, sp);
        halo2::native_frame_record_search::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x444444u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_record_search::transfer_port(p, 0x1e4b00u, 0x1e4b05u),
                "record_search unmapped records must decline");
        require(h.pc == 0x444444u && h.bank.checkpoint() == snap && same(s.save(), in),
                "record_search refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_record_search (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 4. native_frame_damage_data_init (0x0d8bb0)
// ---------------------------------------------------------------------------
void run_ref_d8bb0(State &s, Word site, Word resume) {
    if (s.services.instruction) s.services.instruction(site);
    s.push(site, resume);
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
    s.push(0xd8bb8u, s.reg(7, 4, 0));
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.set(1, 0x22u, 4, 0);
    s.set(7, s.reg(2, 4, 0), 4, 0);
    while (s.gp[1]) {
        w(s.memory, s.observe, 0xd8bc2u, s.gp[7], 4, s.gp[0]);
        s.gp[7] += (s.other_flags & 1024u) ? 0xfffffffcu : 4u;
        --s.gp[1];
    }
    s.set(0, r(s.memory, 8u + s.gp[4], 4), 4, 0);
    w(s.memory, s.observe, 0xd8bc8u, s.gp[2], 4, s.reg(0, 4, 0));
    s.set(1, r(s.memory, 0x48a0b0u, 2), 2, 0);
    w(s.memory, s.observe, 0xd8bd1u, 0x7cu + s.gp[2], 2, s.reg(1, 2, 0));
    s.set(1, r(s.memory, 0x474c24u, 2), 2, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) | 0xffffffffu, 4), 4, 0);
    w(s.memory, s.observe, 0xd8bdfu, 0xcu + s.gp[2], 4, s.reg(0, 4, 0));
    w(s.memory, s.observe, 0xd8be2u, 0x8u + s.gp[2], 4, s.reg(0, 4, 0));
    w(s.memory, s.observe, 0xd8be5u, 0x10u + s.gp[2], 2, s.reg(0, 2, 0));
    w(s.memory, s.observe, 0xd8be9u, 0x14u + s.gp[2], 4, s.reg(0, 4, 0));
    w(s.memory, s.observe, 0xd8becu, 0x1cu + s.gp[2], 4, s.reg(0, 4, 0));
    w(s.memory, s.observe, 0xd8befu, 0x20u + s.gp[2], 2, s.reg(0, 2, 0));
    w(s.memory, s.observe, 0xd8bf3u, 0x22u + s.gp[2], 2, s.reg(1, 2, 0));
    w(s.memory, s.observe, 0xd8bf7u, 0x18u + s.gp[2], 4, s.reg(0, 4, 0));
    w(s.memory, s.observe, 0xd8bfau, 0x54u + s.gp[2], 4, u(_mm_cvtss_f32(s.xmm[0])));
    w(s.memory, s.observe, 0xd8bffu, 0x58u + s.gp[2], 4, u(_mm_cvtss_f32(s.xmm[0])));
    w(s.memory, s.observe, 0xd8c04u, 0x5cu + s.gp[2], 4, u(_mm_cvtss_f32(s.xmm[0])));
    w(s.memory, s.observe, 0xd8c09u, 0x7eu + s.gp[2], 2, s.reg(0, 2, 0));
    w(s.memory, s.observe, 0xd8c0du, 0x84u + s.gp[2], 1, 0u);
    s.set(7, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xd8c15u);
    s.pop();
    s.gp[4] += 4u;
}

void test_damage_data_init() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x474000u, 0x1000u);
    h.mount_page(0x48a000u, 0x1000u);
    h.mount_page(0x13000000u, 0x1000u);

    std::mt19937 rng(1104);
    for (int i = 0; i < 250; ++i) {
        h.putf(0x46a0d0u, (i & 1) ? 1.0f : 2.5f);
        h.put16(0x48a0b0u, std::uint16_t(rng()));
        h.put16(0x474c24u, std::uint16_t(rng()));
        const Word dst = 0x13000100u + Word((i & 7) * 0x90u);
        for (Word off = 0; off < 0x88u; off += 4u) h.put32(dst + off, std::uint32_t(rng()));
        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        h.put32(sp, std::uint32_t(rng()));
        Abi in = make_abi(rng, sp);
        in.gp[2] = dst;
        const Word site = 0x101350u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            run_ref_d8bb0(s, site, resume);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_damage_data_init::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0xd8bb0u),
                    "damage_data_init must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "damage_data_init port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("damage_data_init", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: DF=1
    {
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.gp[2] = 0x13000100u;
        in.eflags |= 0x400u;
        halo2::native_frame_damage_data_init::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x555555u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_damage_data_init::transfer_port(p, 0x101350u, 0x101355u),
                "damage_data_init DF=1 must decline");
        require(h.pc == 0x555555u && h.bank.checkpoint() == snap && same(s.save(), in),
                "damage_data_init refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_damage_data_init (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 5. native_frame_unit_falling_check (0x0e65a0)
// ---------------------------------------------------------------------------
void run_ref_e65a0(State &s, Word site, Word resume) {
    if (s.services.instruction) s.services.instruction(site);
    s.push(site, resume);
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.set(1, r(s.memory, 0xc1u + s.gp[0], 1), 1, 0);
    s.set(2, 1u, 4, 0);
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 8u, 4), 4, 0);
    s.flags.logic(s.reg(2, 1, 0) & s.reg(1, 1, 0), 1);
    if (!s.flags.zf) goto fail;
    s.flags.logic(r(s.memory, 0x348u + s.gp[0], 1) & s.reg(2, 1, 0), 1);
    if (s.flags.zf) goto fail;
    s.set(1, r(s.memory, 0x51df54u, 4), 4, 0);
    s.set(1, Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(r(s.memory, 2u + s.gp[1], 2))))), 4, 0);
    s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], si(s.reg(1, 4, 0)));
    s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a458u, 4))));
    w(s.memory, s.observe, 0xe65e5u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
    s.fp.push(ext(f(r(s.memory, s.gp[4], 4))));
    w(s.memory, s.observe, 0xe65edu, 4u + s.gp[4], 4,
      halo2::physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
    s.fp.pop();
    s.set(1, Word(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(r(s.memory, 0x399u + s.gp[0], 1))))), 4, 0);
    s.flags.minus(s.reg(1, 4, 0), r(s.memory, 4u + s.gp[4], 4), 4);
    if (s.flags.sf != s.flags.of) goto fail;
    s.set(1, r(s.memory, 0x3dcu + s.gp[0], 1), 1, 0);
    s.flags.minus(s.reg(1, 1, 0), s.reg(2, 1, 0), 1);
    if (!s.flags.zf) {
        s.flags.minus(s.reg(1, 1, 0), 3u, 1);
        if (!s.flags.zf) goto fail;
    }
    s.flags.minus(r(s.memory, 0x14u + s.gp[0], 4), 0xffffffffu, 4);
    if (!s.flags.zf) goto fail;
    s.set(0, s.reg(2, 4, 0), 4, 0);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 8u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe6618u);
    s.pop();
    return;
fail:
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 8u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe661eu);
    s.pop();
}

void test_unit_falling_check() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x4ec000u, 0x1000u);
    h.mount_page(0x51d000u, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x14000000u, 0x2000u);

    const Word pool = 0x14000100u;
    const Word headers = 0x14000200u;
    const Word body = 0x14001000u;
    const Word time_globals = 0x14000600u;
    h.put32(0x4ecbd0u, pool);
    h.put32(pool + 0x44u, headers);
    h.put32(0x51df54u, time_globals);
    h.put16(time_globals + 2u, 30u);
    h.putf(0x46a458u, 0.25f);

    std::mt19937 rng(1105);
    for (int i = 0; i < 250; ++i) {
        const Word slot = Word(i & 15);
        h.put32(headers + slot * 12u + 8u, body);
        const int mode = i % 7;
        h.put8(body + 0xc1u, mode == 0 ? 1u : 0u);
        h.put8(body + 0x348u, mode == 1 ? 0u : 1u);
        h.put8(body + 0x399u, mode == 2 ? std::uint8_t(2) : std::uint8_t(mode == 3 ? 0xfeu : 12));
        h.put8(body + 0x3dcu, mode == 4 ? 2u : (mode == 5 ? 3u : 1u));
        h.put32(body + 0x14u, mode == 6 ? 0x12345678u : 0xffffffffu);

        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        Abi in = make_abi(rng, sp);
        in.gp[0] = (Word(0x8001u + slot) << 16) | slot;
        const Word site = 0xe6650u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            run_ref_e65a0(s, site, resume);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_unit_falling_check::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0xe65a0u),
                    "unit_falling_check must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "unit_falling_check port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("unit_falling_check", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: non-empty x87 stack
    {
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.gp[0] = 0x80010000u;
        in.x87_depth = 1u;
        in.x87[0] = 1.0L;
        halo2::native_frame_unit_falling_check::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x666666u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_unit_falling_check::transfer_port(p, 0xe6650u, 0xe6655u),
                "unit_falling_check non-empty x87 must decline");
        require(h.pc == 0x666666u && h.bank.checkpoint() == snap && same(s.save(), in),
                "unit_falling_check refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_unit_falling_check (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 6. native_frame_datum_allocate (0x16e6a0)
// ---------------------------------------------------------------------------
void test_datum_allocate() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x15000000u, 0x4000u);

    const Word pool = 0x15000100u;
    const Word bitmap = 0x15000400u;
    const Word rows = 0x15001000u;

    std::mt19937 rng(1106);
    for (int i = 0; i < 250; ++i) {
        const Word cap = 32u;
        const Word stride = Word(8u + (i % 7) * 5u);
        const Word extent = (i % 5 == 0) ? cap : Word(i % cap);
        const Word cursor = (i % 4 == 0) ? extent : Word(rng() % (extent + 1u));
        const std::uint16_t salt = (i % 9 == 0) ? std::uint16_t(0xfffeu) : std::uint16_t(0x8000u + (i & 0xffu));

        h.put32(pool + 0x20u, cap);
        h.put32(pool + 0x24u, stride);
        h.put32(pool + 0x34u, cursor);
        h.put32(pool + 0x38u, extent);
        h.put32(pool + 0x3cu, extent / 2u);
        h.put16(pool + 0x40u, salt);
        h.put32(pool + 0x44u, rows);
        h.put32(pool + 0x48u, bitmap);

        h.put32(bitmap, (i % 5 == 0) ? 0xffffffffu : (std::uint32_t(rng()) & ~(1u << ((i + 3) & 31))));
        for (Word off = 0; off < cap * stride; off += 4u) h.put32(rows + off, 0xa5a5a5a5u);

        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        Abi in = make_abi(rng, sp);
        in.gp[2] = pool;
        const Word site = 0x16c700u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = site;
            s.push(site, resume);
            Word flags = s.other_flags | s.flags.bits();
            require(halo2::native_effect_datum_allocate_detail::try_native<true>(
                        s.memory, s.gp, flags, s.services, s.observe),
                    "ref 16e6a0 try_native");
            s.other_flags = flags & ~0x8d5u;
            s.flags.load(flags);
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_datum_allocate::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0x16e6a0u),
                    "datum_allocate must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "datum_allocate port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("datum_allocate", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: DF=1
    {
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.gp[2] = pool;
        in.eflags |= 0x400u;
        halo2::native_frame_datum_allocate::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x777777u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_datum_allocate::transfer_port(p, 0x16c700u, 0x16c705u),
                "datum_allocate DF=1 must decline");
        require(h.pc == 0x777777u && h.bank.checkpoint() == snap && same(s.save(), in),
                "datum_allocate refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_datum_allocate (250 diff + 1 refusal)\n");
}

// ---------------------------------------------------------------------------
// 7. native_frame_component_island (0x1d9ec0)
// ---------------------------------------------------------------------------
void test_component_island() {
    Harness h;
    h.init_services();
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x16000000u, 0x4000u);

    const Word comp = 0x16000100u;
    const Word entries = 0x16000400u;
    const Word bodies = 0x16001800u;
    const Word islands = 0x16002800u;

    std::mt19937 rng(1107);
    for (int i = 0; i < 250; ++i) {
        const std::int32_t count = (i == 0) ? 0 : ((i == 1) ? -1 : (i % 8));
        h.put32(comp + 0x70u, entries);
        h.put32(comp + 0x74u, std::bit_cast<Word>(count));
        for (std::int32_t k = 0; k < count; ++k) {
            const Word body = bodies + Word(k) * 0x80u;
            const Word island = (k == 0 && (i % 4 == 0)) ? 0u : (islands + Word(k) * 0x40u);
            h.put32(entries + Word(k) * 0x60u + 0x40u, body);
            h.put32(body + 0x44u, island);
            if (island) {
                const bool active = (i % 3 == 0) && (k == count - 1 || (i % 2 == 0 && k == 0));
                h.put8(island + 0x29u, active ? 1u : 0u);
            }
        }

        const Word sp = stack + 0x800u - Word((i & 7) * 4);
        Abi in = make_abi(rng, sp);
        in.gp[6] = comp;
        const Word site = 0x1dc400u, resume = site + 5u;

        const auto snap = h.bank.checkpoint();
        Abi ref_out{};
        Word ref_pc = 0u;
        {
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = site;
            s.push(site, resume);
            require(halo2::native_phantom_island_detail::query_component(s), "ref 1d9ec0 query_component");
            ref_out = s.save();
            ref_pc = h.pc;
        }
        const auto ref_mem = h.bank.checkpoint();

        h.bank.restore(snap);
        Abi dir_out{};
        Word dir_pc = 0u;
        {
            halo2::native_frame_component_island::Scope scope(h.owner(), h.services, h);
            State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
            s.load(in);
            h.pc = 0x111111u;
            MockPort p{s, s.gp, s.flags, &h.pc};
            require(halo2::native_frame_direct_dispatch::try_port(p, site, resume, 0x1d9ec0u),
                    "component_island must be admitted");
            require(p.gp == s.gp && p.flags.bits() == s.flags.bits(), "component_island port sync");
            dir_out = s.save();
            dir_pc = h.pc;
        }
        const auto dir_mem = h.bank.checkpoint();
        assert_equal("component_island", ref_out, dir_out, ref_pc, dir_pc, ref_mem, dir_mem);
    }

    // Refusal test: count > 64
    {
        h.put32(comp + 0x74u, 65u);
        const auto snap = h.bank.checkpoint();
        Abi in = make_abi(rng, stack + 0x800u);
        in.gp[6] = comp;
        halo2::native_frame_component_island::Scope scope(h.owner(), h.services, h);
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(in);
        h.pc = 0x888888u;
        MockPort p{s, s.gp, s.flags, &h.pc};
        require(!halo2::native_frame_component_island::transfer_port(p, 0x1dc400u, 0x1dc405u),
                "component_island count > 64 must decline");
        require(h.pc == 0x888888u && h.bank.checkpoint() == snap && same(s.save(), in),
                "component_island refusal must not mutate");
    }
    std::printf("  [PASS] native_frame_component_island (250 diff + 1 refusal)\n");
}

} // namespace

int main() {
    test_object_hierarchy_root();
    test_object_root_flag();
    test_record_search();
    test_damage_data_init();
    test_unit_falling_check();
    test_datum_allocate();
    test_component_island();
    std::printf("ALL WAVE 11 TESTS PASSED (1,750 differential + 8 refusal cases).\n");
    return 0;
}
