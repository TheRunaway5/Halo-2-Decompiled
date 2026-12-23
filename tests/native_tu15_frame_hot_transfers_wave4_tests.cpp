// Differential + refusal + sanitizer test suite for Wave 4 native frame direct transfers:
//   1. native_frame_vehicle_contact_active (0x0f6850, pure leaf, idle/active_yes/active_no + heap >= 0x80000000)
//   2. native_frame_light_shape            (0x0c3ab0, sphere & frustum/cone + mismatched port flags + x87 depth <= 6)
//   3. native_frame_component_velocities   (0x1cd6a0, Path A no-component + Path B asleep empty/bodies via 0x1d9ec0)
//   4. native_frame_countdown_step         (0x1ceb70, counted/disabled/blocked + stepped/aliasing refusals)
#include "physics/runtime/native_tu15_frame_vehicle_contact_active_scope.hpp"
#include "physics/runtime/native_tu15_frame_light_shape_scope.hpp"
#include "physics/runtime/native_tu15_frame_component_velocities_scope.hpp"
#include "physics/runtime/native_tu15_frame_countdown_step_scope.hpp"
#include "physics/runtime/native_tu15_component_updates.hpp"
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

// Exact TU1.5 reference for 0x0f6850 (MapPack11 0xf5930 + 0xf20, thresholds 0x473e1c/0x473e20).
void run_ref_f6850(State &s) {
    auto &gp = s.gp;
    auto &fl = s.flags;
    auto &x = s.xmm;
    const auto at = [&](Word pc) { s.services.instruction(pc); };
    at(0xf6850u);
    gp[0] = fl.logic(gp[0] & 0xffffu, 4);
    gp[1] = r(s.memory, 0x4ecbd0u);
    gp[2] = r(s.memory, gp[1] + 0x44u);
    gp[0] = gp[0] * 3u;
    gp[1] = r(s.memory, gp[2] + gp[0] * 4u + 8u);
    s.set(2, r(s.memory, gp[1] + 0x350u, 1), 1);
    s.set(0, fl.logic(0u, 1), 1);
    fl.logic(gp[2] & 0xffu, 1);
    if (!fl.zf) {
        gp[0] = r(s.memory, gp[1] + 0x351u, 1);
        s.set(1, r(s.memory, gp[1] + 0x350u, 1), 1);
        gp[2] = r(s.memory, 0x51df54u);
        fl.logic(gp[1] & 0xffu, 1);
        x[1] = _mm_cvtsi32_ss(x[1], std::int32_t(gp[0]));
        x[1] = _mm_mul_ss(x[1], _mm_set_ss(std::bit_cast<float>(r(s.memory, gp[2] + 4u))));
        if (fl.cf || fl.zf) {
            x[0] = _mm_setzero_ps();
        } else {
            fl.minus(gp[1] & 0xffu, 2u, 1);
            if (fl.cf || fl.zf) {
                x[0] = _mm_set_ss(std::bit_cast<float>(r(s.memory, 0x473e20u)));
            } else {
                fl.minus(gp[1] & 0xffu, 3u, 1);
                if (fl.zf) {
                    x[0] = _mm_set_ss(std::bit_cast<float>(r(s.memory, 0x473e1cu)));
                } else {
                    x[0] = _mm_setzero_ps();
                }
            }
        }
        fl.scalar_compare(x[0], x[1], false);
        if (!fl.cf && !fl.zf) {
            s.set(0, 1u, 1);
            at(0xf68b9u);
            s.pop();
            return;
        }
        s.set(0, fl.logic(0u, 1), 1);
    }
    at(0xf68bcu);
    s.pop();
}

void test_vehicle_contact_active() {
    std::mt19937 rng(0x0f6850u);
    constexpr Word globals_page = 0x004ec000u;
    constexpr Word time_page = 0x0051d000u;
    constexpr Word rodata_page = 0x00473000u;
    constexpr Word table_addr = 0x80200000u;
    constexpr Word datums_addr = 0x80210000u;
    constexpr Word obj_addr = 0x80220000u;
    constexpr Word gtime_addr = 0x80230000u;

    for (int i = 0; i < 250; ++i) {
        const Word idx = Word(rng() % 50u);
        const Word handle = (Word(rng() & 0xffffu) << 16) | idx;
        const std::uint8_t state = std::uint8_t(i % 6); // 0,1,2,3,4,5
        const std::uint8_t ticks = (i % 13 == 0) ? 0u : (i % 13 == 1 ? 255u : std::uint8_t(rng() & 0xffu));
        const float dt = (i % 11 == 0) ? 0.0f : (i % 11 == 1 ? -0.01666667f : (1.0f / 30.0f) * float((i % 5) + 1));
        const float t_low = (i % 7 == 0) ? float(ticks) * dt : 0.25f;
        const float t_mid = (i % 9 == 0) ? float(ticks) * dt : 0.75f;
        const Word sp = stack + 0x400u + Word((rng() & 0x3fu) * 4u);
        Abi base = make_abi(rng, sp);
        base.gp[0] = handle;

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(globals_page);
            h.mount_page(time_page);
            h.mount_page(rodata_page);
            h.mount_page(table_addr);
            h.mount_page(datums_addr);
            h.mount_page(obj_addr);
            h.mount_page(gtime_addr);
            h.put32(0x4ecbd0u, table_addr);
            h.put32(table_addr + 0x44u, datums_addr);
            h.put32(datums_addr + idx * 12u + 8u, obj_addr);
            h.put8(obj_addr + 0x350u, state);
            h.put8(obj_addr + 0x351u, ticks);
            h.put32(0x51df54u, gtime_addr);
            h.putf(gtime_addr + 4u, dt);
            h.putf(0x473e1cu, t_mid);
            h.putf(0x473e20u, t_low);
            h.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);

        State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
        sd.load(base);
        {
            halo2::native_frame_vehicle_contact_active::Scope<Harness> scope(hd.owner(), hd.services, hd);
            const auto *prov = halo2::native_frame_vehicle_contact_active::Provider::current;
            require(prov != nullptr, "vehicle_contact_active provider active");
            const bool ok = prov->invoke(prov->context, sd, {sd.gp, &hd.pc, 0xc73ffu, 0xc7404u, handle});
            require(ok, "vehicle_contact_active direct should succeed");
        }
        const Abi out_d = sd.save();

        State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
        sr.load(base);
        hr.pc = 0xc73ffu;
        sr.push(0xc73ffu, 0xc7404u);
        run_ref_f6850(sr);
        const Abi out_r = sr.save();

        assert_equal("vehicle_contact_active", out_d, out_r, hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // Refusal tests: watched, handle mismatch, stack-object alias.
    for (int mode = 0; mode < 3; ++mode) {
        Harness h;
        h.mount_page(stack);
        h.mount_page(0x004ec000u);
        h.mount_page(0x80200000u);
        h.mount_page(0x80210000u);
        h.mount_page(0x80220000u);
        h.put32(0x4ecbd0u, 0x80200000u);
        h.put32(0x80200044u, 0x80210000u);
        const Word sp = stack + 0x400u;
        h.put32(0x80210008u, mode == 2 ? (sp - 0x354u) : 0x80220000u);
        h.init_services();
        if (mode == 0) h.watching = true;
        Abi base = make_abi(rng, sp);
        base.gp[0] = 0x12340000u;
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(base);
        h.pc = 0x111111u;
        const auto before_mem = h.bank.checkpoint();
        {
            halo2::native_frame_vehicle_contact_active::Scope<Harness> scope(h.owner(), h.services, h);
            const auto *prov = halo2::native_frame_vehicle_contact_active::Provider::current;
            const Word passed_h = (mode == 1) ? 0x99990000u : base.gp[0];
            const bool ok = prov->invoke(prov->context, s, {s.gp, &h.pc, 0xc73ffu, 0xc7404u, passed_h});
            require(!ok, "vehicle_contact_active refusal must decline");
        }
        assert_equal("vehicle_contact_active refusal", s.save(), base, h.pc, 0x111111u,
                     h.bank.checkpoint(), before_mem);
    }
    std::printf("PASS vehicle_contact_active (250 differential + 3 refusal)\n");
}

struct MockPort {
    State &s;
    std::array<Word, 8> gp;
    decltype(State::flags) flags;
    Word *cursor;
    void *trace = nullptr;
};

void test_light_shape() {
    std::mt19937 rng(0x0c3ab0u);
    constexpr Word globals_page = 0x004ec000u;
    constexpr Word rodata_page = 0x0046a000u;
    constexpr Word tag_table_addr = 0x80300000u;
    constexpr Word tag_data_addr = 0x80310000u;
    constexpr Word xform_addr = 0x80320000u;
    constexpr Word shape_addr = 0x80330000u;
    constexpr Word def_addr = 0x80340000u;

    for (int i = 0; i < 250; ++i) {
        const bool is_sphere = (i & 1) != 0;
        const Word sp = stack + 0x500u + Word((rng() & 0x3fu) * 4u);
        Abi base = make_abi(rng, sp);
        base.gp[1] = xform_addr; // ECX = LightTransform
        base.gp[2] = shape_addr; // EDX = LightVolumeShape
        // Exercise x87 empty stack with varying TOP 0..7
        base.x87_depth = 0u;
        base.x87_status = std::uint16_t((unsigned(i) & 7u) << 11u);

        const float rx = 1.0f + float(i % 5);
        const float ry = 0.5f + float((i / 5) % 4);
        const float rz = 2.0f + float((i / 20) % 3);
        const float fov = (i % 17 == 0) ? 0.0f : (0.1f + 0.05f * float(i % 20));
        const float aspect = 0.5f + 0.25f * float(i % 5);
        const float near_d = 0.1f * float((i % 7) + 1);
        const float far_d = near_d + 1.0f + float(i % 9);

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(globals_page);
            h.mount_page(rodata_page);
            h.mount_page(tag_table_addr);
            h.mount_page(tag_data_addr);
            h.mount_page(xform_addr);
            h.mount_page(shape_addr);
            h.mount_page(def_addr);
            // Constant table values used by 0xc3ab0 (0x46a0d0..0x46a100)
            h.putf(0x46a0d0u, 1.0f);
            h.putf(0x46a0d4u, 0.5f);
            h.putf(0x46a0d8u, 0.0f);
            h.putf(0x46a0dcu, -1.0f);
            h.putf(0x46a0e0u, 2.0f);
            h.putf(0x46a0e4u, 3.14159265f);
            h.putf(0x46a0e8u, 0.0001f);
            h.putf(0x46a0ecu, 0.0001f);
            // Put def_addr as stack arg 0 at [sp]
            h.put32(sp, def_addr);
            // Transform fields (position + basis)
            h.putf(xform_addr + 0x00u, 1.0f);
            h.putf(xform_addr + 0x04u, 2.0f);
            h.putf(xform_addr + 0x08u, 3.0f);
            h.putf(xform_addr + 0x0cu, 1.0f);
            h.putf(xform_addr + 0x10u, 0.0f);
            h.putf(xform_addr + 0x14u, 0.0f);
            h.putf(xform_addr + 0x18u, 0.0f);
            h.putf(xform_addr + 0x1cu, 0.0f);
            h.putf(xform_addr + 0x20u, 1.0f);
            // LightDefinition
            h.put32(def_addr + 0x00u, is_sphere ? 2u : 0u);
            h.putf(def_addr + 0x04u, rx);
            h.putf(def_addr + 0x08u, ry);
            h.putf(def_addr + 0x0cu, rz);
            h.putf(def_addr + 0x10u, fov);
            h.putf(def_addr + 0x14u, aspect);
            h.putf(def_addr + 0x18u, near_d);
            h.putf(def_addr + 0x1cu, far_d);
            h.put32(def_addr + 0x20u, 0xffffffffu); // no bitmap tag
            h.put32(0x4ec968u, tag_table_addr);
            h.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);

        // Intentionally make sd.flags DIFFER from Port's flags to prove Flags sync works!
        State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
        sd.load(base);
        MockPort port{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        sd.flags.cf = !port.flags.cf;
        sd.flags.zf = !port.flags.zf;
        sd.flags.af = !port.flags.af;
        {
            halo2::native_frame_light_shape::Scope<Harness> scope(hd.owner(), hd.services, hd);
            const bool ok = halo2::native_frame_light_shape::transfer_port(port, 0xc38a9u, 0xc38aeu);
            require(ok, "light_shape direct should succeed");
        }
        sd.gp = port.gp;
        sd.flags = port.flags;
        const Abi out_d = sd.save();

        State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
        sr.load(base);
        hr.pc = 0xc38a9u;
        sr.push(0xc38a9u, 0xc38aeu);
        require(halo2::native_light_shape_detail::bridge(sr), "light_shape reference bridge must run");
        const Abi out_r = sr.save();

        assert_equal("light_shape", out_d, out_r, hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // Refusal tests: x87 count == 7, trace == true
    for (int mode = 0; mode < 2; ++mode) {
        Harness h;
        h.mount_page(stack);
        h.init_services();
        const Word sp = stack + 0x500u;
        Abi base = make_abi(rng, sp);
        if (mode == 0) {
            base.x87_depth = 7u;
            base.x87_status = std::uint16_t(1u << 11u);
            for (unsigned k = 0; k < 7u; ++k) base.x87[k] = static_cast<long double>(k) + 1.0L;
        } else {
            h.trace = true;
        }
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(base);
        h.pc = 0x222222u;
        const auto before_mem = h.bank.checkpoint();
        MockPort port{s, s.gp, s.flags, &h.pc, nullptr};
        {
            halo2::native_frame_light_shape::Scope<Harness> scope(h.owner(), h.services, h);
            const bool ok = halo2::native_frame_light_shape::transfer_port(port, 0xc4a0du, 0xc4a12u);
            require(!ok, "light_shape refusal must decline");
        }
        assert_equal("light_shape refusal", s.save(), base, h.pc, 0x222222u,
                     h.bank.checkpoint(), before_mem);
    }
    std::printf("PASS light_shape (250 differential + 2 refusal)\n");
}

struct SelectedWorldState : halo2::physics_world_runtime_detail::WorldState {
    bool selected_observation_pcs = true;
    SelectedWorldState(SourcePhysicsContactMemory &m, const Observer &o, const Services &sv,
                       SourcePhysicsContactImage img)
        : halo2::physics_world_runtime_detail::WorldState(m, o, sv, img) {}
};

void run_ref_1cd6a0(SelectedWorldState &s) {
    struct RefDispatch {
        void operator()(SelectedWorldState &v, Word target, Word /*site*/, bool /*indirect*/) const {
            if (target == 0x1d9ec0u) {
                require(halo2::native_phantom_island_detail::query_component(v), "0x1d9ec0 bridge must run");
            } else if (target == 0x315c90u) {
                require(halo2::native_phantom_island_detail::query_body(v), "0x315c90 bridge must run");
            } else {
                std::fprintf(stderr, "Unexpected child target 0x%x in 1cd6a0 test\n", target);
                std::exit(1);
            }
        }
    };
    halo2::native_component_updates::velocities(s, RefDispatch{});
}

void test_component_velocities() {
    std::mt19937 rng(0x1cd6a0u);
    constexpr Word globals_page = 0x004ec000u;
    constexpr Word comp_glob_page = 0x0052b000u;
    constexpr Word obj_table_addr = 0x80400000u;
    constexpr Word obj_datums_addr = 0x80410000u;
    constexpr Word obj_addr = 0x80420000u;
    constexpr Word comp_table_addr = 0x80430000u;
    constexpr Word comp_datums_addr = 0x80440000u;
    constexpr Word entries_addr = 0x80450000u;
    constexpr Word bodies_addr = 0x80460000u;
    constexpr Word islands_addr = 0x80470000u;

    for (int i = 0; i < 250; ++i) {
        const Word obj_idx = Word(rng() % 30u);
        const Word obj_handle = (Word(rng() & 0xffffu) << 16) | obj_idx;
        const bool no_comp = (i % 3) == 0;
        const Word comp_idx = Word(rng() % 12u);
        const Word comp_handle = no_comp ? 0xffffffffu : ((Word(rng() & 0xffffu) << 16) | comp_idx);
        const std::int32_t count = no_comp ? 0 : ((i % 5 == 0) ? -(i % 3) : int((i % 7)));
        std::array<bool, 8> has_island{};
        for (int b = 0; b < 8; ++b) has_island[b] = ((rng() & 1u) != 0);
        const Word sp = stack + 0x500u + Word((rng() & 0x3fu) * 4u);
        Abi base = make_abi(rng, sp);
        base.gp[0] = obj_handle;

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(globals_page);
            h.mount_page(comp_glob_page);
            h.mount_page(obj_table_addr);
            h.mount_page(obj_datums_addr);
            h.mount_page(obj_addr);
            h.mount_page(comp_table_addr);
            h.mount_page(comp_datums_addr);
            h.mount_page(entries_addr);
            h.mount_page(bodies_addr);
            h.mount_page(islands_addr);
            h.put32(0x4ecbd0u, obj_table_addr);
            h.put32(obj_table_addr + 0x44u, obj_datums_addr);
            h.put32(obj_datums_addr + obj_idx * 12u + 8u, obj_addr);
            h.put32(obj_addr + 0xb4u, comp_handle);
            // Stack args: [sp] = angular_ptr, [sp + 4] = force_wake (0 for fast path B)
            h.put32(sp, 0x80400800u);
            h.put32(sp + 4u, 0u);
            if (!no_comp) {
                h.put32(0x52be5cu, comp_table_addr);
                h.put32(comp_table_addr + 0x44u, comp_datums_addr);
                const Word comp = comp_datums_addr + ((comp_idx * 5u) << 5u);
                h.put32(comp + 0x70u, entries_addr);
                h.put32(comp + 0x74u, Word(count));
                for (int b = 0; b < count; ++b) {
                    const Word body = bodies_addr + Word(b) * 0x80u;
                    const Word island = has_island[b] ? (islands_addr + Word(b) * 0x40u) : 0u;
                    h.put32(entries_addr + Word(b) * 0x60u + 0x40u, body);
                    h.put32(body + 0x44u, island);
                    if (island) h.put8(island + 0x29u, 0u); // asleep
                }
            }
            h.init_services();
            // Wire required_owner for 0x315c90 called by native_phantom_island_detail::query_component
            h.services.required_owner = [&h](SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &call,
                                             Abi &abi, const Observer &) {
                require(call.target == 0x315c90u, "only 0x315c90 required child expected");
                State child(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
                child.load(abi);
                require(halo2::native_phantom_island_detail::query_body(child), "0x315c90 must succeed");
                abi = child.save();
            };
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);
        // Restore DummyRequired on hd so valid_frame_transfer admits hd!
        hd.init_services();

        State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
        sd.load(base);
        {
            halo2::native_frame_component_velocities::Scope<Harness> scope(hd.owner(), hd.services, hd);
            const auto *prov = halo2::native_frame_component_velocities::Provider::current;
            const bool ok = prov->invoke(prov->context, sd, {sd.gp, &hd.pc, 0xfb76du, 0xfb772u, obj_handle});
            require(ok, "component_velocities direct should succeed");
        }
        const Abi out_d = sd.save();

        SelectedWorldState sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
        sr.load(base);
        hr.pc = 0xfb76du;
        sr.push(0xfb76du, 0xfb772u);
        run_ref_1cd6a0(sr);
        const Abi out_r = sr.save();

        assert_equal("component_velocities", out_d, out_r, hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // Refusal tests: force_wake != 0, active island, count > 32, watching
    for (int mode = 0; mode < 4; ++mode) {
        Harness h;
        h.mount_page(stack);
        h.mount_page(globals_page);
        h.mount_page(comp_glob_page);
        h.mount_page(obj_table_addr);
        h.mount_page(obj_datums_addr);
        h.mount_page(obj_addr);
        h.mount_page(comp_table_addr);
        h.mount_page(comp_datums_addr);
        h.mount_page(entries_addr);
        h.mount_page(bodies_addr);
        h.mount_page(islands_addr);
        const Word sp = stack + 0x500u;
        h.put32(0x4ecbd0u, obj_table_addr);
        h.put32(obj_table_addr + 0x44u, obj_datums_addr);
        h.put32(obj_datums_addr + 8u, obj_addr);
        h.put32(obj_addr + 0xb4u, 0x00010000u);
        h.put32(sp, 0u);
        h.put32(sp + 4u, mode == 0 ? 1u : 0u);
        h.put32(0x52be5cu, comp_table_addr);
        h.put32(comp_table_addr + 0x44u, comp_datums_addr);
        h.put32(comp_datums_addr + 0x70u, entries_addr);
        h.put32(comp_datums_addr + 0x74u, mode == 2 ? 33u : 2u);
        h.put32(entries_addr + 0x40u, bodies_addr);
        h.put32(entries_addr + 0x60u + 0x40u, bodies_addr + 0x80u);
        h.put32(bodies_addr + 0x44u, 0u);
        h.put32(bodies_addr + 0x80u + 0x44u, islands_addr);
        h.put8(islands_addr + 0x29u, mode == 1 ? 1u : 0u);
        h.init_services();
        if (mode == 3) h.watching = true;

        Abi base = make_abi(rng, sp);
        base.gp[0] = 0x00010000u;
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(base);
        h.pc = 0x333333u;
        const auto before_mem = h.bank.checkpoint();
        {
            halo2::native_frame_component_velocities::Scope<Harness> scope(h.owner(), h.services, h);
            const auto *prov = halo2::native_frame_component_velocities::Provider::current;
            const bool ok = prov->invoke(prov->context, s, {s.gp, &h.pc, 0xfb76du, 0xfb772u, base.gp[0]});
            require(!ok, "component_velocities refusal must decline");
        }
        assert_equal("component_velocities refusal", s.save(), base, h.pc, 0x333333u,
                     h.bank.checkpoint(), before_mem);
    }
    std::printf("PASS component_velocities (250 differential + 4 refusal)\n");
}

void test_countdown_step() {
    std::mt19937 rng(0x1ceb70u);
    constexpr Word rec_page = 0x80500000u;

    for (int i = 0; i < 250; ++i) {
        const Word rec = rec_page + Word((rng() & 0x3fu) * 0x20u);
        const Word sp = stack + 0x500u + Word((rng() & 0x3fu) * 4u);
        const int branch_kind = i % 3; // 0=counted, 1=disabled, 2=blocked
        const std::uint8_t count = (branch_kind == 0)
            ? std::uint8_t((i % 7 == 0) ? 1u : ((i % 7 == 1) ? 0xffu : (1u + (rng() % 254u))))
            : 0u;
        const std::uint8_t enabled = (branch_kind == 1)
            ? std::uint8_t(rng() & ~halo2::native_countdown_step::enabled_bit)
            : std::uint8_t(rng() | halo2::native_countdown_step::enabled_bit);
        const std::uint8_t blocking = (branch_kind == 2)
            ? std::uint8_t((rng() & ~halo2::native_countdown_step::blocking_bits) |
                           ((i & 4) ? 0x01u : 0x08u))
            : std::uint8_t(rng());
        const Word prev_val = std::uint32_t(rng());

        Abi base = make_abi(rng, sp);
        base.gp[0] = rec;

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(rec_page);
            h.put8(rec + 0x10u, count);
            h.put8(rec + 0x11u, blocking);
            h.put8(rec + 0x12u, enabled);
            h.put8(rec + 0x13u, 0xa5u);
            h.put32(rec + 0x14u, prev_val);
            h.put32(sp, 0x3f800000u);
            h.put32(sp + 4u, 0x3f800000u);
            h.put32(sp + 8u, 0x3f800000u);
            h.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);

        State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
        sd.load(base);
        {
            halo2::native_frame_countdown_step::Scope<Harness> scope(hd.owner(), hd.services, hd);
            const auto *prov = halo2::native_frame_countdown_step::Provider::current;
            const bool ok = prov->invoke(prov->context, sd, {sd.gp, &hd.pc, 0x1d39fbu, 0x1d3a00u, rec});
            require(ok, "countdown_step direct should succeed");
        }
        const Abi out_d = sd.save();

        State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
        sr.load(base);
        hr.pc = 0x1d39fbu;
        sr.push(0x1d39fbu, 0x1d3a00u);
        auto dummy = [](State &) { require(false, "countdown_step reference fallback should not run"); };
        auto step_fail = [](State &) { require(false, "countdown_step stepped child should not run"); };
        require(halo2::native_countdown_step_detail::bridge(sr, dummy, step_fail),
                "countdown_step reference bridge must run");
        const Abi out_r = sr.save();

        assert_equal("countdown_step", out_d, out_r, hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // Refusal tests: stepped (count=0, enabled, unblocked), stack/record alias, watching, record!=eax
    for (int mode = 0; mode < 4; ++mode) {
        Harness h;
        h.mount_page(stack);
        h.mount_page(rec_page);
        const Word sp = stack + 0x500u;
        const Word rec = (mode == 1) ? (sp - 0x14u) : rec_page;
        h.put8(rec + 0x10u, mode == 0 ? 0u : 3u);
        h.put8(rec + 0x11u, 0u);
        h.put8(rec + 0x12u, halo2::native_countdown_step::enabled_bit);
        h.init_services();
        if (mode == 2) h.watching = true;

        Abi base = make_abi(rng, sp);
        base.gp[0] = rec;
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(base);
        h.pc = 0x444444u;
        const auto before_mem = h.bank.checkpoint();
        {
            halo2::native_frame_countdown_step::Scope<Harness> scope(h.owner(), h.services, h);
            const auto *prov = halo2::native_frame_countdown_step::Provider::current;
            const Word passed = (mode == 3) ? (rec + 4u) : rec;
            const bool ok = prov->invoke(prov->context, s, {s.gp, &h.pc, 0x1d39fbu, 0x1d3a00u, passed});
            require(!ok, "countdown_step refusal must decline");
        }
        assert_equal("countdown_step refusal", s.save(), base, h.pc, 0x444444u,
                     h.bank.checkpoint(), before_mem);
    }
    std::printf("PASS countdown_step (250 differential + 4 refusal)\n");
}

} // namespace

int main() {
    test_vehicle_contact_active();
    test_light_shape();
    test_component_velocities();
    test_countdown_step();
    std::printf("ALL WAVE 4 TESTS PASSED\n");
    return 0;
}
