// Differential + refusal + sanitizer test suite for Wave 5 native frame direct transfers:
//   1. native_frame_root_flag         (0x0bbd50, no-handle/rooted/chained + cycle/watching refusals)
//   2. native_frame_root_words        (0x0bc330, no-handle/rooted/chained, stack & heap out + aliasing refusals)
//   3. native_frame_object_velocity   (0x0bc200, direct & Havok component channels + port flags sync + refusals)
//   4. native_frame_object_updates    (0x0bc190 Frame generic arg_pushed + 0x1d9ec0 Island saves=0 direct)
//   5. prt_cache + resource_resident  (0x2361a -> 0x130980 resident fast path inside prt_cache_detail::bridge)
#include "physics/runtime/native_tu15_frame_root_flag_scope.hpp"
#include "physics/runtime/native_tu15_frame_root_words_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_updates_scope.hpp"
#include "physics/runtime/native_tu15_frame_resource_resident_scope.hpp"
#include "physics/runtime/native_tu15_root_flag.hpp"
#include "physics/runtime/native_tu15_root_words.hpp"
#include "physics/runtime/native_tu15_phantom_island.hpp"
#include "rendering/models/native_tu15_prt_cache.hpp"
#include "rendering/renderer/native_tu15_transform_product.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include <bit>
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

void test_root_flag() {
    std::mt19937 rng(0x0bbd50u);
    constexpr Word globals_page = 0x004ec000u;
    constexpr Word table_addr = 0x80200000u;
    constexpr Word datums_addr = 0x80210000u;
    constexpr Word objs_addr = 0x80300000u;

    for (int i = 0; i < 250; ++i) {
        const unsigned depth = unsigned(i % 5); // 0 = no_handle (-1), 1 = rooted, 2..4 = chained
        const Word sp = stack + 0x400u + Word((rng() & 0x3fu) * 4u);
        std::array<Word, 4> h{};
        for (unsigned k = 0; k < 4; ++k) h[k] = (Word(rng() & 0xffffu) << 16) | (10u + k * 7u + Word(i % 5));
        const Word in_handle = (depth == 0) ? 0xffffffffu : h[0];
        const std::uint8_t root_byte = std::uint8_t((rng() & 0xbfu) | ((i & 1) ? 0x40u : 0x00u));
        Abi base = make_abi(rng, sp);
        base.gp[0] = in_handle;

        auto setup = [&](Harness &harn) {
            harn.mount_page(stack);
            harn.mount_page(globals_page);
            harn.mount_page(table_addr);
            // Mount enough space for index 0xffff * 12 = 0xbfff4 when depth == 0!
            harn.mount_page(datums_addr, 0xc1000u);
            harn.mount_page(objs_addr);
            harn.put32(0x4ecbd0u, table_addr);
            harn.put32(table_addr + 0x44u, datums_addr);
            if (depth == 0) {
                harn.put8(datums_addr + 0xffffu * 12u + 2u, root_byte);
            } else {
                for (unsigned k = 0; k < depth; ++k) {
                    const Word idx = h[k] & 0xffffu;
                    const Word obj = objs_addr + k * 0x100u;
                    harn.put32(datums_addr + idx * 12u + 8u, obj);
                    harn.put32(obj + 0x14u, (k + 1u < depth) ? h[k + 1u] : 0xffffffffu);
                    if (k + 1u == depth) harn.put8(datums_addr + idx * 12u + 2u, root_byte);
                }
            }
            harn.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);

        State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
        sd.load(base);
        {
            halo2::native_frame_root_flag::Scope<Harness> scope(hd.owner(), hd.services, hd);
            const bool ok = halo2::native_frame_root_flag::transfer_live(sd, 0x18efdfu, 0x18efe4u, in_handle);
            require(ok, "root_flag direct should succeed");
        }
        const Abi out_d = sd.save();

        State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
        sr.load(base);
        hr.pc = 0x18efdfu;
        sr.push(0x18efdfu, 0x18efe4u);
        auto dummy = [](State &) { require(false, "root_flag ref fallback must not run"); };
        require(halo2::native_root_flag_detail::bridge(sr, dummy), "root_flag ref bridge must run");
        const Abi out_r = sr.save();

        assert_equal("root_flag", out_d, out_r, hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // Refusal tests: watching, handle mismatch, parent cycle (>16 steps)
    for (int mode = 0; mode < 3; ++mode) {
        Harness h;
        h.mount_page(stack);
        h.mount_page(globals_page);
        h.mount_page(table_addr);
        h.mount_page(datums_addr);
        h.mount_page(objs_addr);
        h.put32(0x4ecbd0u, table_addr);
        h.put32(table_addr + 0x44u, datums_addr);
        h.put32(datums_addr + 12u + 8u, objs_addr);
        h.put32(objs_addr + 0x14u, mode == 2 ? 0x00010001u : 0xffffffffu);
        h.init_services();
        if (mode == 0) h.watching = true;

        const Word sp = stack + 0x400u;
        Abi base = make_abi(rng, sp);
        base.gp[0] = 0x00010001u;
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(base);
        h.pc = 0x111111u;
        const auto before_mem = h.bank.checkpoint();
        {
            halo2::native_frame_root_flag::Scope<Harness> scope(h.owner(), h.services, h);
            const Word passed = (mode == 1) ? 0x00020001u : base.gp[0];
            const bool ok = halo2::native_frame_root_flag::transfer_live(s, 0x18efdfu, 0x18efe4u, passed);
            require(!ok, "root_flag refusal must decline");
        }
        assert_equal("root_flag refusal", s.save(), base, h.pc, 0x111111u,
                     h.bank.checkpoint(), before_mem);
    }
    std::printf("PASS root_flag (250 differential + 3 refusal)\n");
}

void test_root_words() {
    std::mt19937 rng(0x0bc330u);
    constexpr Word globals_page = 0x004ec000u;
    constexpr Word table_addr = 0x80200000u;
    constexpr Word datums_addr = 0x80210000u;
    constexpr Word objs_addr = 0x80300000u;
    constexpr Word out_heap = 0x80310000u;

    for (int i = 0; i < 250; ++i) {
        const unsigned depth = unsigned(i % 5); // 0 = -1, 1 = rooted, 2..4 = chained
        const Word sp = stack + 0x400u + Word((rng() & 0x3fu) * 4u);
        const Word out_ptr = (i & 1) ? (sp + 0x10u) : (out_heap + Word((rng() & 0x3fu) * 8u));
        std::array<Word, 4> h{};
        for (unsigned k = 0; k < 4; ++k) h[k] = (Word(rng() & 0xffffu) << 16) | (10u + k * 7u + Word(i % 5));
        const Word in_handle = (depth == 0) ? 0xffffffffu : h[0];
        const Word w0 = std::uint32_t(rng());
        const Word w1 = std::uint32_t(rng());

        Abi base = make_abi(rng, sp);
        base.gp[0] = out_ptr;
        base.gp[1] = in_handle;

        auto setup = [&](Harness &harn) {
            harn.mount_page(stack);
            harn.mount_page(globals_page);
            harn.mount_page(table_addr);
            harn.mount_page(datums_addr, 0xc1000u);
            harn.mount_page(objs_addr);
            harn.mount_page(out_heap);
            harn.put32(0x4ecbd0u, table_addr);
            harn.put32(table_addr + 0x44u, datums_addr);
            if (depth == 0) {
                harn.put32(datums_addr + 0xffffu * 12u + 8u, objs_addr);
                harn.put32(objs_addr + 0x28u, w0);
                harn.put32(objs_addr + 0x2cu, w1);
            } else {
                for (unsigned k = 0; k < depth; ++k) {
                    const Word idx = h[k] & 0xffffu;
                    const Word obj = objs_addr + k * 0x100u;
                    harn.put32(datums_addr + idx * 12u + 8u, obj);
                    harn.put32(obj + 0x14u, (k + 1u < depth) ? h[k + 1u] : 0xffffffffu);
                    if (k + 1u == depth) {
                        harn.put32(obj + 0x28u, w0);
                        harn.put32(obj + 0x2cu, w1);
                    }
                }
            }
            harn.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);

        State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
        sd.load(base);
        {
            halo2::native_frame_root_words::Scope<Harness> scope(hd.owner(), hd.services, hd);
            const bool ok = halo2::native_frame_root_words::transfer_live(sd, 0x18eff2u, 0x18eff7u, in_handle, out_ptr);
            require(ok, "root_words direct should succeed");
        }
        const Abi out_d = sd.save();

        State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
        sr.load(base);
        hr.pc = 0x18eff2u;
        sr.push(0x18eff2u, 0x18eff7u);
        auto dummy = [](State &) { require(false, "root_words ref fallback must not run"); };
        require(halo2::native_root_words_detail::bridge(sr, dummy), "root_words ref bridge must run");
        const Abi out_r = sr.save();

        assert_equal("root_words", out_d, out_r, hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // Refusal tests: watching, output overlapping stack, handle mismatch, cycle
    for (int mode = 0; mode < 4; ++mode) {
        Harness h;
        h.mount_page(stack);
        h.mount_page(globals_page);
        h.mount_page(table_addr);
        h.mount_page(datums_addr);
        h.mount_page(objs_addr);
        h.mount_page(out_heap);
        h.put32(0x4ecbd0u, table_addr);
        h.put32(table_addr + 0x44u, datums_addr);
        h.put32(datums_addr + 12u + 8u, objs_addr);
        h.put32(objs_addr + 0x14u, mode == 3 ? 0x00010001u : 0xffffffffu);
        h.init_services();
        if (mode == 0) h.watching = true;

        const Word sp = stack + 0x400u;
        const Word out_ptr = (mode == 1) ? (sp - 8u) : out_heap;
        Abi base = make_abi(rng, sp);
        base.gp[0] = out_ptr;
        base.gp[1] = 0x00010001u;
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(base);
        h.pc = 0x222222u;
        const auto before_mem = h.bank.checkpoint();
        {
            halo2::native_frame_root_words::Scope<Harness> scope(h.owner(), h.services, h);
            const Word passed_h = (mode == 2) ? 0x00020001u : base.gp[1];
            const bool ok = halo2::native_frame_root_words::transfer_live(s, 0x18eff2u, 0x18eff7u, passed_h, out_ptr);
            require(!ok, "root_words refusal must decline");
        }
        assert_equal("root_words refusal", s.save(), base, h.pc, 0x222222u,
                     h.bank.checkpoint(), before_mem);
    }
    std::printf("PASS root_words (250 differential + 4 refusal)\n");
}

void test_object_velocity() {
    std::mt19937 rng(0x0bc200u);
    constexpr Word globals_page = 0x004ec000u;
    constexpr Word comp_glob_page = 0x0052b000u;
    constexpr Word def_glob_page = 0x00474000u;
    constexpr Word obj_table = 0x80200000u;
    constexpr Word obj_datums = 0x80210000u;
    constexpr Word objs_addr = 0x80220000u;
    constexpr Word comp_table = 0x80230000u;
    constexpr Word comp_datums = 0x80240000u;
    constexpr Word rows_addr = 0x80250000u;
    constexpr Word desc_addr = 0x80260000u;
    constexpr Word body_data = 0x80270000u;
    constexpr Word zero_vec = 0x80280000u;
    constexpr Word out_page = 0x80290000u;

    for (int i = 0; i < 250; ++i) {
        const unsigned path = unsigned(i % 5);
        // 0: no comp, 1: comp invalid slot, 2: comp selected + obj+0xc1 bit0=1,
        // 3: comp selected + channel flag=0 (live), 4: comp selected + channel flag!=0 (default)
        const bool want_lin = ((i / 5) & 1) != 0;
        const bool want_ang = ((i / 10) & 1) != 0;
        const Word sp = stack + 0x500u + Word((rng() & 0x3fu) * 4u);
        const Word lin_ptr = want_lin ? ((i & 1) ? (sp + 0x20u) : out_page) : 0u;
        const Word ang_ptr = want_ang ? (out_page + 0x40u) : 0u;
        const Word idx0 = 5u + Word(i % 10);
        const Word idx1 = 25u + Word(i % 10);
        const bool chained = (i % 3) == 0;
        const Word h0 = (Word(rng() & 0xffffu) << 16) | idx0;
        const Word h1 = (Word(rng() & 0xffffu) << 16) | idx1;
        const Word comp_idx = Word(i % 6);
        const Word comp_h = (path == 0) ? 0xffffffffu : ((Word(rng() & 0xffffu) << 16) | comp_idx);
        const std::array<Word, 3> obj_lin{std::uint32_t(rng()), std::uint32_t(rng()), std::uint32_t(rng())};
        const std::array<Word, 3> obj_ang{std::uint32_t(rng()), std::uint32_t(rng()), std::uint32_t(rng())};
        const std::array<Word, 3> def_vec{std::uint32_t(rng()), std::uint32_t(rng()), std::uint32_t(rng())};
        const std::array<Word, 3> ch_lin{std::uint32_t(rng()), std::uint32_t(rng()), std::uint32_t(rng())};
        const std::array<Word, 3> ch_ang{std::uint32_t(rng()), std::uint32_t(rng()), std::uint32_t(rng())};

        Abi base = make_abi(rng, sp);
        base.gp[0] = h0;
        base.gp[1] = lin_ptr;

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(globals_page);
            h.mount_page(comp_glob_page);
            h.mount_page(def_glob_page);
            h.mount_page(obj_table);
            h.mount_page(obj_datums);
            h.mount_page(objs_addr);
            h.mount_page(comp_table);
            h.mount_page(comp_datums);
            h.mount_page(rows_addr);
            h.mount_page(desc_addr);
            h.mount_page(body_data);
            h.mount_page(zero_vec);
            h.mount_page(out_page);
            h.put32(sp, ang_ptr);
            h.put32(0x4ecbd0u, obj_table);
            h.put32(obj_table + 0x44u, obj_datums);
            const Word root_obj = chained ? (objs_addr + 0x200u) : objs_addr;
            h.put32(obj_datums + idx0 * 12u + 8u, objs_addr);
            h.put32(objs_addr + 0x14u, chained ? h1 : 0xffffffffu);
            if (chained) {
                h.put32(obj_datums + idx1 * 12u + 8u, root_obj);
                h.put32(root_obj + 0x14u, 0xffffffffu);
            }
            h.put32(root_obj + 0xb4u, comp_h);
            h.put8(root_obj + 0xc1u, path == 2 ? 1u : 0u);
            for (unsigned k = 0; k < 3; ++k) {
                h.put32(root_obj + 0x88u + k * 4u, obj_lin[k]);
                h.put32(root_obj + 0x94u + k * 4u, obj_ang[k]);
                h.put32(zero_vec + k * 4u, def_vec[k]);
                h.put32(body_data + 0x40u + k * 4u, ch_lin[k]);
                h.put32(body_data + 0x50u + k * 4u, ch_ang[k]);
            }
            h.put32(0x474d04u, zero_vec);
            h.put32(0x52be5cu, comp_table);
            h.put32(comp_table + 0x44u, comp_datums);
            const Word comp = comp_datums + ((comp_idx * 5u) << 5u);
            h.put8(comp + 0x18u, path == 1 ? 0xffu : 1u);
            h.put32(comp + 0x70u, rows_addr);
            h.put32(comp + 0x74u, 3u);
            h.put32(rows_addr + 1u * 96u + 0x40u, desc_addr);
            h.put8(desc_addr + 0x40u, path == 4 ? 1u : 0u);
            h.put32(desc_addr + 0x3cu, body_data);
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
            halo2::native_frame_object_velocity::Scope<Harness> scope(hd.owner(), hd.services, hd);
            const bool ok = halo2::native_frame_object_velocity::transfer_port(port, 0x245104u, 0x245109u);
            require(ok, "object_velocity direct should succeed");
        }
        sd.gp = port.gp;
        sd.flags = port.flags;
        const Abi out_d = sd.save();

        State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
        sr.load(base);
        hr.pc = 0x245104u;
        sr.push(0x245104u, 0x245109u);
        halo2::model_light_source_detail::bridge(sr, 0xbc200u);
        const Abi out_r = sr.save();

        assert_equal("object_velocity", out_d, out_r, hd.pc, hr.pc,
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
        h.pc = 0x333333u;
        const auto before_mem = h.bank.checkpoint();
        {
            halo2::native_frame_object_velocity::Scope<Harness> scope(h.owner(), h.services, h);
            const bool ok = halo2::native_frame_object_velocity::transfer_live(s, 0x245104u, 0x245109u);
            require(!ok, "object_velocity refusal must decline");
        }
        assert_equal("object_velocity refusal", s.save(), base, h.pc, 0x333333u,
                     h.bank.checkpoint(), before_mem);
    }
    std::printf("PASS object_velocity (250 differential + 2 refusal)\n");
}

// Reference for 0x0bc190 (basis 144bf0 + optional transform product 145560)
void run_ref_bc190(State &s) {
    auto &g = s.gp;
    auto &fl = s.flags;
    const auto at = [&](Word pc) { s.services.instruction(pc); };
    const Word top = g[4] + 8u; // caller pushed output, then call pushed resume
    const Word out_addr = r(s.memory, top - 4u);
    s.push(0xbc190u, g[3]);
    s.push(0xbc191u, g[5]);
    s.push(0xbc192u, g[6]);
    s.push(0xbc193u, g[7]);
    const Word handle = g[0];
    const Word table = r(s.memory, 0x4ecbd0u);
    const Word rows = r(s.memory, table + 0x44u);
    const Word obj = r(s.memory, rows + (handle & 0xffffu) * 12u + 8u);
    // Call 144bf0: writes [top-28]=0xbc1bd, [top-32]=out_addr, [top-36]=table, [top-40]=obj
    s.push(0xbc1b8u, 0xbc1bdu);
    s.push(0x144bf0u, out_addr);
    s.push(0x144bf1u, table);
    s.push(0x144bf2u, obj);
    g[4] += 12u;
    (void)s.pop(); // return from 144bf0
    // Build basis into out_addr using native_basis_matrix::basis_matrix::compose
    namespace basis = halo2::native_basis_matrix::basis_matrix;
    struct RefMem {
        State &st;
        Word obj_addr;
        Word load32(basis::Access role, Word offset) const {
            return role == basis::Access::one
                ? r(st.memory, 0x46a0d0u) : r(st.memory, obj_addr + 0x64u + offset);
        }
        void store32(basis::Access, Word addr, Word v) {
            w(st.memory, st.observe, 0x144c00u, addr, 4, v);
        }
        void cleared() { st.xmm[0] = _mm_setzero_ps(); }
        void crossed(const basis::Left &left) {
            st.xmm[1] = _mm_set_ss(std::bit_cast<float>(left.y));
            st.xmm[2] = _mm_set_ss(std::bit_cast<float>(left.x));
            st.xmm[3] = _mm_set_ss(std::bit_cast<float>(left.uz_fy));
        }
    } rm{s, obj};
    basis::compose(rm, rm, 12, 24, 0, out_addr);

    const Word parent = r(s.memory, obj + 0x14u);
    if (parent == 0xffffffffu) {
        g[0] = out_addr;
        g[1] = r(s.memory, obj + 0x64u + 8u);
        g[2] = r(s.memory, obj + 0x64u + 4u);
        fl.minus(parent, 0xffffffffu, 4);
    } else {
        const Word parent_obj = r(s.memory, rows + (parent & 0xffffu) * 12u + 8u);
        const std::int8_t idx = std::bit_cast<std::int8_t>(std::uint8_t(r(s.memory, obj + 0x18u, 1)));
        const std::int16_t start = std::bit_cast<std::int16_t>(std::uint16_t(r(s.memory, parent_obj + 0x116u, 2)));
        const Word offset = Word(std::int64_t(parent_obj) + 52 * idx);
        const Word relative = Word(start);
        const Word node = fl.plus(relative, offset, 4);
        g[1] = node;
        g[2] = out_addr;
        s.push(0xbc1e6u, out_addr);
        s.push(0xbc1e9u, 0xbc1eeu);
        auto dummy = [](State &) { require(false, "transform_product fallback must not run"); };
        require(halo2::native_transform_product_detail::bridge(s, dummy), "145560 bridge must run");
    }
    g[7] = s.pop();
    g[6] = s.pop();
    g[5] = s.pop();
    g[3] = s.pop();
    (void)s.pop(); // ret
    g[4] += 4u;    // ret 4
    at(0xbc1f4u);
}

void test_object_updates_extensions() {
    std::mt19937 rng(0x0bc190u);
    constexpr Word globals_page = 0x004ec000u;
    constexpr Word rodata_page = 0x0046a000u;
    constexpr Word table_addr = 0x80200000u;
    constexpr Word datums_addr = 0x80210000u;
    constexpr Word objs_addr = 0x80220000u;
    constexpr Word out_heap = 0x80230000u;

    // 1. Frame (0x0bc190) generic arg_pushed = true (0x212cf8 & 0xdf63c)
    for (int i = 0; i < 200; ++i) {
        const bool parented = (i & 1) != 0;
        const bool heap_out = ((i >> 1) & 1) != 0;
        const Word sp = stack + 0x500u + Word((rng() & 0x3fu) * 4u);
        const Word out_ptr = heap_out ? (out_heap + Word((rng() & 0x1fu) * 64u)) : (sp + 0x20u);
        const Word idx0 = 4u + Word(i % 15);
        const Word idx1 = 30u + Word(i % 15);
        const Word h0 = (Word(rng() & 0xffffu) << 16) | idx0;
        const Word h1 = (Word(rng() & 0xffffu) << 16) | idx1;
        std::array<float, 9> vecs{};
        for (int k = 0; k < 9; ++k) vecs[k] = float((int(rng() % 21) - 10)) * 0.25f;
        std::array<float, 13> left_mat{};
        for (int k = 0; k < 13; ++k) left_mat[k] = float((int(rng() % 21) - 10)) * 0.2f;

        Abi base = make_abi(rng, sp - 4u); // arg already pushed at [sp - 4]
        base.gp[0] = h0;
        base.gp[2] = out_ptr;

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(globals_page);
            h.mount_page(rodata_page);
            h.mount_page(table_addr);
            h.mount_page(datums_addr);
            h.mount_page(objs_addr);
            h.mount_page(out_heap);
            h.putf(0x46a0d0u, 1.0f);
            h.put32(sp - 4u, out_ptr);
            h.put32(0x4ecbd0u, table_addr);
            h.put32(table_addr + 0x44u, datums_addr);
            const Word obj0 = objs_addr;
            const Word obj1 = objs_addr + 0x200u;
            h.put32(datums_addr + idx0 * 12u + 8u, obj0);
            h.put32(datums_addr + idx1 * 12u + 8u, obj1);
            for (int k = 0; k < 9; ++k) h.putf(obj0 + 0x64u + Word(k) * 4u, vecs[k]);
            h.put32(obj0 + 0x14u, parented ? h1 : 0xffffffffu);
            h.put8(obj0 + 0x18u, 1u);
            h.put16(obj1 + 0x116u, 0x140u);
            const Word node = obj1 + 0x140u + 52u;
            for (int k = 0; k < 13; ++k) h.putf(node + Word(k) * 4u, left_mat[k]);
            h.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);

        State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
        sd.load(base);
        {
            halo2::native_frame_object_updates::Scope scope(hd.owner(), hd.services, &hd, Harness::valid_frame_transfer);
            const Word site = (i & 4) ? 0x212cf8u : 0xdf63cu;
            const bool ok = halo2::native_frame_object_updates::attempt(
                sd, &hd.pc, sd.gp, halo2::native_frame_object_updates::Frame{site, h0, out_ptr, true});
            require(ok, "object_updates::Frame generic arg_pushed should succeed");
        }
        const Abi out_d = sd.save();

        State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
        sr.load(base);
        const Word site = (i & 4) ? 0x212cf8u : 0xdf63cu;
        hr.pc = site;
        sr.push(site, site + 5u);
        run_ref_bc190(sr);
        const Abi out_r = sr.save();

        assert_equal("object_updates::Frame", out_d, out_r, hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // 2. Island (0x1d9ec0) direct saves == 0 (0xe00bb & 0x1fa033)
    constexpr Word comp_addr = 0x80400000u;
    constexpr Word entries_addr = 0x80410000u;
    constexpr Word bodies_addr = 0x80420000u;
    constexpr Word islands_addr = 0x80430000u;

    for (int i = 0; i < 200; ++i) {
        const std::int32_t count = (i % 5 == 0) ? -(i % 3) : int(i % 6);
        const int active_at = (count > 0 && (i & 1)) ? int(i % count) : -1;
        const Word sp = stack + 0x500u + Word((rng() & 0x3fu) * 4u);
        const Word site = (i & 2) ? 0xe00bbu : 0x1fa033u;
        Abi base = make_abi(rng, sp);
        base.gp[6] = comp_addr;

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(comp_addr);
            h.mount_page(entries_addr);
            h.mount_page(bodies_addr);
            h.mount_page(islands_addr);
            h.put32(comp_addr + 0x70u, entries_addr);
            h.put32(comp_addr + 0x74u, Word(count));
            for (int b = 0; b < count; ++b) {
                const Word body = bodies_addr + Word(b) * 0x80u;
                const Word island = (b == active_at || (b & 1)) ? (islands_addr + Word(b) * 0x40u) : 0u;
                h.put32(entries_addr + Word(b) * 0x60u + 0x40u, body);
                h.put32(body + 0x44u, island);
                if (island) h.put8(island + 0x29u, b == active_at ? 1u : 0u);
            }
            h.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);
        hr.services.required_owner = [&hr](SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &call,
                                           Abi &abi, const Observer &) {
            require(call.target == 0x315c90u, "only 0x315c90 expected");
            State child(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
            child.load(abi);
            require(halo2::native_phantom_island_detail::query_body(child), "0x315c90 bridge must run");
            abi = child.save();
        };

        State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
        sd.load(base);
        {
            halo2::native_frame_object_updates::Scope scope(hd.owner(), hd.services, &hd, Harness::valid_frame_transfer);
            const bool ok = halo2::native_frame_object_updates::attempt(
                sd, &hd.pc, sd.gp, halo2::native_frame_object_updates::Island{site, comp_addr});
            require(ok, "object_updates::Island direct should succeed");
        }
        const Abi out_d = sd.save();

        State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
        sr.load(base);
        hr.pc = site;
        sr.push(site, site + 5u);
        require(halo2::native_phantom_island_detail::query_component(sr), "0x1d9ec0 bridge must run");
        const Abi out_r = sr.save();

        assert_equal("object_updates::Island", out_d, out_r, hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }
    std::printf("PASS object_updates extensions (200 Frame + 200 Island differential)\n");
}

void test_prt_cache_resource_resident() {
    std::mt19937 rng(0x02361au);
    constexpr Word globals_page = 0x004ec000u;
    constexpr Word tags_glob_page = 0x004f0000u;
    constexpr Word cache_glob_page = 0x004f2000u;
    constexpr Word tags_addr = 0x80500000u;
    constexpr Word def_addr = 0x80510000u;
    constexpr Word sel_tbl = 0x80520000u;
    constexpr Word sections_addr = 0x80530000u;
    constexpr Word geom_addr = 0x80540000u;
    constexpr Word lod_sel_addr = 0x80550000u;
    constexpr Word obj_table = 0x80560000u;
    constexpr Word obj_datums = 0x80570000u;
    constexpr Word model_addr = 0x80580000u;
    constexpr Word cache_addr = 0x80590000u;
    constexpr Word rec_table = 0x805a0000u;
    constexpr Word rec_rows = 0x805b0000u;

    for (int i = 0; i < 50; ++i) {
        const Word sp = stack + 0x500u + Word((rng() & 0x1fu) * 4u);
        const Word tag_h = (Word(rng() & 0xffffu) << 16) | Word(3u + (i % 10));
        const Word obj_h = (Word(rng() & 0xffffu) << 16) | Word(4u + (i % 10));
        const Word res_idx = Word(2u + (i % 12));
        const Word age = 100u + Word(i * 7);

        Abi base = make_abi(rng, sp);
        base.gp[0] = tag_h;
        base.gp[1] = obj_h;

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(globals_page);
            h.mount_page(tags_glob_page);
            h.mount_page(cache_glob_page);
            h.mount_page(tags_addr);
            h.mount_page(def_addr);
            h.mount_page(sel_tbl);
            h.mount_page(sections_addr);
            h.mount_page(geom_addr);
            h.mount_page(lod_sel_addr);
            h.mount_page(obj_table);
            h.mount_page(obj_datums);
            h.mount_page(model_addr);
            h.mount_page(cache_addr);
            h.mount_page(rec_table);
            h.mount_page(rec_rows);
            // Stack frame for 0x235e0: [sp]=ret, [sp+4]=sel_tbl, [sp+8]=sel_idx, [sp+12]=lod_slot
            h.put32(sp, 0x00123456u);
            h.put32(sp + 4u, sel_tbl);
            h.put32(sp + 8u, 2u);
            h.put32(sp + 12u, 1u);
            h.put32(0x4f0414u, tags_addr);
            h.put32(tags_addr + (tag_h & 0xffffu) * 16u + 8u, def_addr);
            h.put8(sel_tbl + 2u, 1u);
            h.put32(def_addr + 0x28u, sections_addr);
            const Word sec_row = sections_addr + 1u * 0x5cu;
            h.put32(sec_row + 0x34u, geom_addr);
            h.put32(geom_addr + 0x68u, lod_sel_addr);
            h.put8(lod_sel_addr + 1u, 2u);
            // Resident resource header at sec_row + 0x38
            h.put8(sec_row + 0x38u + 0x1eu, 1u);
            h.put16(sec_row + 0x38u + 0x20u, std::uint16_t(res_idx));
            h.put32(0x4f2d6cu, cache_addr);
            h.put32(cache_addr + 0x64u, rec_table);
            h.put32(cache_addr + 0x38u, age);
            h.put32(rec_table + 0x44u, rec_rows);
            h.put32(0x4ecbd0u, obj_table);
            h.put32(obj_table + 0x44u, obj_datums);
            h.put32(obj_datums + (obj_h & 0xffffu) * 12u + 8u, model_addr);
            h.put16(model_addr + 0x116u, 0x0100u);
            h.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);
        // On hr, emulate exact resident 0x130980 through required_owner
        hr.services.required_owner = [&hr](SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                                           Abi &abi, const Observer &) {
            require(call.target == 0x130980u && call.instruction == 0x2361au, "expected 0x130980");
            const Word top = abi.gp[4] + 4u;
            const Word header = abi.gp[1];
            const Word idx = r(m, header + 0x20u, 2) & 0xffffu;
            const Word cache = r(m, 0x4f2d6cu);
            const Word records = r(m, cache + 0x64u);
            const Word age_v = r(m, cache + 0x38u);
            const Word rows_v = r(m, records + 0x44u);
            const Word edi_v = abi.gp[7];
            m.write(top - 20u, std::as_bytes(std::span(&edi_v, 1)));
            m.write(rows_v + idx * 24u + 20u, std::as_bytes(std::span(&age_v, 1)));
            abi.gp[0] = (age_v & 0xffffff00u) | 1u;
            abi.gp[1] = idx * 3u;
            abi.gp[2] = rows_v;
            abi.gp[4] = top;
            State tmp(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
            tmp.load(abi);
            (void)tmp.flags.plus(top - 16u, 12u, 4);
            abi = tmp.save();
            hr.pc = 0x1309b2u;
        };

        State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
        sd.load(base);
        {
            halo2::native_frame_resource_resident::Scope<Harness> scope(hd.owner(), hd.services, hd);
            halo2::prt_cache_detail::bridge(sd);
        }
        const Abi out_d = sd.save();

        State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
        sr.load(base);
        halo2::prt_cache_detail::bridge(sr);
        const Abi out_r = sr.save();

        assert_equal("prt_cache_resource_resident", out_d, out_r, hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }
    std::printf("PASS prt_cache_resource_resident (50 differential)\n");
}

} // namespace

int main() {
    test_root_flag();
    test_root_words();
    test_object_velocity();
    test_object_updates_extensions();
    test_prt_cache_resource_resident();
    std::printf("ALL WAVE 5 TESTS PASSED\n");
    return 0;
}
