// Differential + refusal + sanitizer test suite for Wave 3 native frame direct transfers:
//   1. native_frame_wake_tree        (0x0bda50 + inline 0x0b9390 & 0x0be7e0, 0..4 children, heap >= 0x80000000)
//   2. native_frame_seat_mode        (0x158340 + inline 0x0bcdf0, unseated fast paths + seated/aliasing refusals)
//   3. native_frame_datum_visit      (0x118760 quiet fast path, depth 1 & depth 2 + walked refusal)
//   4. native_frame_object_updates::Velocity (0x0b9770 arg_pushed=true for 0xfb75d, 0xe0014, 0xe6ef0)
#include "physics/runtime/native_tu15_frame_wake_tree_scope.hpp"
#include "physics/runtime/native_tu15_frame_seat_mode_scope.hpp"
#include "physics/runtime/native_tu15_frame_datum_visit_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_updates_scope.hpp"
#include "gameplay/objects/native_tu15_object_body_source_frame.hpp"
#include "native_tu15_motion_transfer_common.hpp"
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
};

Abi make_abi(std::mt19937 &rng, Word sp) {
    Abi a{};
    for (auto &g : a.gp) g = std::uint32_t(rng());
    a.gp[4] = sp;
    a.eflags = 0x202u | (std::uint32_t(rng()) & 0x8d5u);
    a.fs_base = 0x62300000u;
    a.floating_point = SourcePhysicsFactoryFloatingPoint{0x037fu, 0x1f80u};
    a.x87_status = 0u;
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

void run_ref_b9390(State &s) {
    auto dummy = [](State &) { require(false, "b9390 reference fallback should not run"); };
    const bool ok = halo2::native_wake_chain_detail::bridge(s, dummy);
    require(ok, "b9390 bridge must run");
}

void run_ref_be7e0(State &s) {
    auto dummy = [](State &) { require(false, "be7e0 reference fallback should not run"); };
    auto self_fn = [&](State &v) { run_ref_be7e0(v); };
    const bool ok = halo2::native_wake_children_detail::bridge_children(s, dummy, run_ref_b9390, self_fn);
    require(ok, "be7e0 bridge must run");
}

void run_ref_bda50(State &s) {
    auto dummy = [](State &) { require(false, "bda50 reference fallback should not run"); };
    const bool ok = halo2::native_wake_tree_detail::bridge_wake(s, dummy, dummy, run_ref_b9390, run_ref_be7e0);
    require(ok, "bda50 bridge must run");
}

void test_wake_tree() {
    std::mt19937 rng(0x0bda50u);
    constexpr Word globals_page = 0x004ec000u;
    constexpr Word table_addr = 0x80200000u;   // physical-mapped >= 0x80000000
    constexpr Word datums_addr = 0x80210000u;
    constexpr Word objs_addr = 0x80220000u;

    for (int i = 0; i < 300; ++i) {
        const unsigned nchildren = unsigned(i % 5); // 0..4 children
        const bool active = (i & 1) != 0;
        const bool root_woken = ((i >> 1) & 1) != 0;
        const Word root_idx = Word(rng() % 40u);
        const Word root_handle = (Word(rng() & 0xffffu) << 16) | root_idx;
        const std::uint8_t root_type = root_woken ? std::uint8_t((i & 4) ? 0 : 6) : std::uint8_t(3);
        std::uint8_t root_flags = 0x02u; // awake, not indirect
        if (active) root_flags |= 0x01u;
        if ((i % 7) == 0) root_flags |= 0x04u; // already moved

        std::array<Word, 4> cidx{};
        std::array<Word, 4> chandle{};
        std::array<std::uint8_t, 4> ctype{};
        for (unsigned c = 0; c < nchildren; ++c) {
            cidx[c] = 50u + c * 3u + Word(rng() % 2u);
            chandle[c] = (Word(rng() & 0xffffu) << 16) | cidx[c];
            ctype[c] = ((i + c) & 1) ? std::uint8_t(1) : std::uint8_t(5);
        }

        const Word sp = stack + 0x500u + Word(rng() % 24u) * 4u;
        const Word site = (i & 1) ? 0xfac5eu : 0xbe4f5u;
        const Word resume = site + 5u;
        Abi base = make_abi(rng, sp);
        base.gp[0] = root_handle;

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(globals_page);
            h.mount_page(table_addr);
            h.mount_page(datums_addr);
            h.mount_page(objs_addr);
            h.put32(0x4ecbd0u, table_addr);
            h.put32(table_addr + 0x44u, datums_addr);

            const Word root_obj = objs_addr + 0x40u;
            const Word root_hdr = datums_addr + root_idx * 12u;
            h.put8(root_hdr + 2u, root_flags);
            h.put8(root_hdr + 3u, root_type);
            h.put32(root_hdr + 8u, root_obj);
            h.put32(root_obj + 0x10u, nchildren ? chandle[0] : 0xffffffffu);
            h.put32(root_obj + 0x0cu, 0xffffffffu);

            for (unsigned c = 0; c < nchildren; ++c) {
                const Word cobj = objs_addr + 0x100u + c * 0x40u;
                const Word chdr = datums_addr + cidx[c] * 12u;
                h.put8(chdr + 2u, 0x02u); // awake
                h.put8(chdr + 3u, ctype[c]);
                h.put32(chdr + 8u, cobj);
                h.put32(cobj + 0x10u, 0xffffffffu); // no grandchildren
                h.put32(cobj + 0x0cu, (c + 1u < nchildren) ? chandle[c + 1u] : 0xffffffffu);
            }
            h.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);

        Abi ad = base, ar = base;
        {
            State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
            sd.load(base);
            halo2::native_frame_wake_tree::Scope<Harness> scope(hd.owner(), hd.services, hd);
            const bool ok = halo2::native_frame_wake_tree::transfer_live(sd, site, resume, root_handle);
            require(ok, "wake_tree fast path must succeed");
            ad = sd.save();
        }
        {
            State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
            sr.load(base);
            hr.pc = site;
            sr.push(site, resume);
            run_ref_bda50(sr);
            ar = sr.save();
        }
        assert_equal("wake_tree", ad, ar, hd.pc, hr.pc, hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // Refusal tests (must return false with zero mutation to state or memory)
    auto test_refusal = [&](const char *label, auto mutate_setup) {
        Harness h;
        h.mount_page(stack);
        h.mount_page(globals_page);
        h.mount_page(table_addr);
        h.mount_page(datums_addr);
        h.mount_page(objs_addr);
        h.put32(0x4ecbd0u, table_addr);
        h.put32(table_addr + 0x44u, datums_addr);
        const Word root_handle = 0x12340005u;
        const Word root_hdr = datums_addr + 5u * 12u;
        const Word root_obj = objs_addr + 0x40u;
        h.put8(root_hdr + 2u, 0x03u); // active + awake
        h.put8(root_hdr + 3u, 0u);    // biped (woken)
        h.put32(root_hdr + 8u, root_obj);
        h.put32(root_obj + 0x10u, 0xffffffffu);
        h.init_services();
        mutate_setup(h, root_hdr, root_obj);

        const auto before_mem = h.bank.checkpoint();
        Abi before_abi = make_abi(rng, stack + 0x400u);
        before_abi.gp[0] = root_handle;
        h.pc = 0xfac5eu;
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(before_abi);
        const Abi saved_before = s.save();
        halo2::native_frame_wake_tree::Scope<Harness> scope(h.owner(), h.services, h);
        const bool ok = halo2::native_frame_wake_tree::transfer_live(s, 0xfac5eu, 0xfac63u, root_handle);
        require(!ok, label);
        assert_equal(label, s.save(), saved_before, h.pc, 0xfac5eu, h.bank.checkpoint(), before_mem);
    };

    test_refusal("wake_tree indirect", [](Harness &h, Word hdr, Word) { h.put8(hdr + 2u, 0x83u); });
    test_refusal("wake_tree asleep active", [](Harness &h, Word hdr, Word) { h.put8(hdr + 2u, 0x01u); });
    test_refusal("wake_tree asleep woken", [](Harness &h, Word hdr, Word) { h.put8(hdr + 2u, 0x00u); });
    test_refusal("wake_tree grandchild", [&](Harness &h, Word, Word obj) {
        h.put32(obj + 0x10u, 0x00010010u);
        const Word chdr = datums_addr + 0x10u * 12u;
        const Word cobj = objs_addr + 0x100u;
        h.put8(chdr + 2u, 0x02u);
        h.put8(chdr + 3u, 3u);
        h.put32(chdr + 8u, cobj);
        h.put32(cobj + 0x10u, 0x00020011u);
        h.put32(cobj + 0x0cu, 0xffffffffu);
    });
    test_refusal("wake_tree watching", [](Harness &h, Word, Word) { h.watching = true; });
    std::fprintf(stderr, "wake_tree: 300 differential + 5 refusal cases PASS\n");
}

void run_ref_158340(State &s) {
    auto dummy = [](State &) { require(false, "158340 fallback/child should not run on unseated path"); };
    auto route = [&](State &v, Word target, Word) {
        require(target == 0xbcdf0u, "only 0xbcdf0 expected on unseated path");
        halo2::native_object_body_detail::run_observed(v);
    };
    const bool ok = halo2::native_seat_mode_detail::bridge(s, dummy, route, dummy, dummy);
    require(ok, "158340 bridge must run");
}

void test_seat_mode() {
    std::mt19937 rng(0x158340u);
    constexpr Word globals_page = 0x004ec000u;
    constexpr Word table_addr = 0x80300000u;
    constexpr Word datums_addr = 0x80310000u;
    constexpr Word objs_addr = 0x80320000u;

    for (int i = 0; i < 300; ++i) {
        const int mode_case = i % 6;
        // 0: unit = -1
        // 1: index >= limit
        // 2: salt == 0
        // 3: salt mismatch
        // 4: type bit not in mask 3 (e.g. type = 5)
        // 5: live record (type 0 or 1), vehicle == -1
        const Word idx = mode_case == 1 ? 70u : Word(rng() % 50u);
        const std::uint16_t salt = mode_case == 2 ? 0u : std::uint16_t(1u + (rng() % 0x7ffeu));
        const Word unit = mode_case == 0 ? 0xffffffffu
                        : mode_case == 3 ? ((Word(salt ^ 1u) << 16) | idx)
                                         : ((Word(salt) << 16) | idx);
        const Word sp = stack + 0x400u + Word(rng() % 24u) * 4u;
        const bool heap_mode = (i & 2) != 0;
        const Word mode_addr = heap_mode ? (objs_addr + 0x800u + (Word(rng() % 16u) * 2u))
                                         : (sp + 0x10u + (Word(rng() % 8u) * 4u));
        const Word site = (i & 1) ? 0x158301u : 0x15849bu;
        const Word resume = site + 5u;

        Abi base = make_abi(rng, sp);
        base.gp[3] = unit;

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(globals_page);
            h.mount_page(table_addr);
            h.mount_page(datums_addr);
            h.mount_page(objs_addr);
            h.put32(0x4ecbd0u, table_addr);
            h.put32(table_addr + 0x24u, 12u);
            h.put32(table_addr + 0x38u, 64u);
            h.put32(table_addr + 0x44u, datums_addr);
            h.put32(sp, mode_addr);
            h.put16(mode_addr, 0xbeefu);

            if (mode_case >= 2) {
                const Word row = datums_addr + idx * 12u;
                const Word obj = objs_addr + 0x40u;
                h.put16(row + 0u, salt);
                h.put8(row + 3u, mode_case == 4 ? std::uint8_t(5) : std::uint8_t(i & 1));
                h.put32(row + 8u, obj);
                h.put32(obj + 0x14u, 0xffffffffu); // unseated
            }
            h.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);

        Abi ad = base, ar = base;
        {
            State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
            sd.load(base);
            halo2::native_object_tick_detail::boundary::Port<State> port(sd, &hd.pc, nullptr, {});
            port.load();
            halo2::native_frame_seat_mode::Scope<Harness> scope(hd.owner(), hd.services, hd);
            const bool ok = halo2::native_frame_seat_mode::transfer_port(port, site, resume, unit);
            require(ok, "seat_mode unseated fast path must succeed");
            sd.gp = port.gp;
            sd.flags = port.flags;
            ad = sd.save();
        }
        {
            State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
            sr.load(base);
            hr.pc = site;
            sr.push(site, resume);
            run_ref_158340(sr);
            ar = sr.save();
        }
        assert_equal("seat_mode", ad, ar, hd.pc, hr.pc, hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // Refusals: seated vehicle, mode_addr aliasing stack, mode_addr aliasing record+0x14, watching
    auto test_refusal = [&](const char *label, auto mutate) {
        Harness h;
        h.mount_page(stack);
        h.mount_page(globals_page);
        h.mount_page(table_addr);
        h.mount_page(datums_addr);
        h.mount_page(objs_addr);
        h.put32(0x4ecbd0u, table_addr);
        h.put32(table_addr + 0x24u, 12u);
        h.put32(table_addr + 0x38u, 64u);
        h.put32(table_addr + 0x44u, datums_addr);
        const Word sp = stack + 0x400u;
        const Word unit = 0x00050004u;
        const Word row = datums_addr + 4u * 12u;
        const Word obj = objs_addr + 0x40u;
        h.put32(sp, sp + 0x10u);
        h.put16(row + 0u, 5u);
        h.put8(row + 3u, 0u);
        h.put32(row + 8u, obj);
        h.put32(obj + 0x14u, 0xffffffffu);
        h.init_services();
        mutate(h, sp, obj);

        const auto before_mem = h.bank.checkpoint();
        Abi before_abi = make_abi(rng, sp);
        before_abi.gp[3] = unit;
        h.pc = 0x158301u;
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(before_abi);
        const Abi saved_before = s.save();
        halo2::native_object_tick_detail::boundary::Port<State> port(s, &h.pc, nullptr, {});
        port.load();
        halo2::native_frame_seat_mode::Scope<Harness> scope(h.owner(), h.services, h);
        const bool ok = halo2::native_frame_seat_mode::transfer_port(port, 0x158301u, 0x158306u, unit);
        require(!ok, label);
        assert_equal(label, s.save(), saved_before, h.pc, 0x158301u, h.bank.checkpoint(), before_mem);
    };

    test_refusal("seat_mode seated", [](Harness &h, Word, Word obj) { h.put32(obj + 0x14u, 0x11110002u); });
    test_refusal("seat_mode alias stack", [](Harness &h, Word sp, Word) { h.put32(sp, sp - 8u); });
    test_refusal("seat_mode alias vehicle", [](Harness &h, Word sp, Word obj) { h.put32(sp, obj + 0x14u); });
    test_refusal("seat_mode watching", [](Harness &h, Word, Word) { h.watching = true; });
    std::fprintf(stderr, "seat_mode: 300 differential + 4 refusal cases PASS\n");
}

void run_ref_118760(State &s) {
    auto dummy = [](State &) { require(false, "118760 fallback should not run"); };
    auto route = [](State &, Word, Word) { require(false, "118760 quiet path must not call 47860"); };
    const bool ok = halo2::native_datum_visit_detail::bridge(s, dummy, route);
    require(ok, "118760 bridge must run");
}

void test_datum_visit() {
    std::mt19937 rng(0x118760u);
    for (int i = 0; i < 200; ++i) {
        const bool depth2 = (i & 1) != 0;
        const Word sp = stack + 0x400u + Word(rng() % 24u) * 4u;
        const std::uint16_t quiet = std::uint16_t(1u + (rng() % 0xfffeu));
        const std::uint16_t pad16 = std::uint16_t(rng());
        const Word arg_handle = Word(rng());
        Abi base = make_abi(rng, sp);

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.put16(sp, quiet);
            h.put16(sp + 2u, pad16);
            h.put32(sp + 4u, arg_handle);
            if (depth2) {
                h.execution_depth = 2;
                h.nested_caller_frame = {stack + 0x800u, stack + 0x900u};
                h.body_pose_publication_active = true;
            }
            h.init_services();
        };

        Harness hd, hr;
        setup(hd);
        setup(hr);

        Abi ad = base, ar = base;
        {
            State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
            sd.load(base);
            halo2::native_object_tick_detail::boundary::Port<State> port(sd, &hd.pc, nullptr, {});
            port.load();
            halo2::native_frame_datum_visit::Scope<Harness> scope(hd.owner(), hd.services, hd);
            const bool ok = halo2::native_frame_datum_visit::transfer_port(port, 0xd72d6u, 0xd72d8u);
            require(ok, "datum_visit quiet fast path must succeed");
            sd.gp = port.gp;
            sd.flags = port.flags;
            ad = sd.save();
        }
        {
            State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
            sr.load(base);
            hr.pc = 0xd72d6u;
            sr.push(0xd72d6u, 0xd72d8u);
            run_ref_118760(sr);
            ar = sr.save();
        }
        assert_equal("datum_visit", ad, ar, hd.pc, hr.pc, hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // Refusals: quiet == 0 (walked), watching
    for (int r = 0; r < 2; ++r) {
        Harness h;
        h.mount_page(stack);
        const Word sp = stack + 0x400u;
        h.put16(sp, r == 0 ? 0u : 1u);
        h.put32(sp + 4u, 0x12345678u);
        if (r == 1) h.watching = true;
        h.init_services();
        const auto before_mem = h.bank.checkpoint();
        Abi before_abi = make_abi(rng, sp);
        h.pc = 0xd72d6u;
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(before_abi);
        const Abi saved_before = s.save();
        halo2::native_object_tick_detail::boundary::Port<State> port(s, &h.pc, nullptr, {});
        port.load();
        halo2::native_frame_datum_visit::Scope<Harness> scope(h.owner(), h.services, h);
        const bool ok = halo2::native_frame_datum_visit::transfer_port(port, 0xd72d6u, 0xd72d8u);
        require(!ok, r == 0 ? "datum_visit walked refusal" : "datum_visit watching refusal");
        assert_equal("datum_visit refusal", s.save(), saved_before, h.pc, 0xd72d6u, h.bank.checkpoint(), before_mem);
    }
    std::fprintf(stderr, "datum_visit: 200 differential + 2 refusal cases PASS\n");
}

void run_ref_b9770(State &s) {
    auto &g = s.gp;
    auto at = [&](Word pc) { if (s.services.instruction) s.services.instruction(pc); };
    at(0xb9770u); s.push(0xb9770u, g[3]);
    at(0xb9771u); s.push(0xb9771u, g[6]);
    at(0xb9772u); g[6] = r(s.memory, 0x4ecbd0u, 4);
    at(0xb9778u); g[3] = g[1];
    at(0xb977au); g[1] = r(s.memory, g[6] + 0x44u, 4);
    at(0xb977du); g[0] = s.flags.logic(g[0] & 0xffffu, 4);
    at(0xb9782u); g[0] *= 3u;
    at(0xb9785u); g[0] = s.flags.shift(g[0], 2u, 4);
    at(0xb9788u); g[6] = r(s.memory, g[1] + g[0] + 8u, 4);
    at(0xb978cu); g[2] = s.flags.logic(0u, 4);
    at(0xb978eu); s.flags.logic(g[3], 4);
    at(0xb9790u);
    if (!s.flags.zf) {
        at(0xb9792u); s.push(0xb9792u, g[5]);
        at(0xb9793u); g[5] = g[6] + 0x88u;
        for (Word off = 0; off < 12; off += 4) {
            const Word v = r(s.memory, g[3] + off, 4);
            w(s.memory, s.observe, 0xb979cu + off, g[5] + off, 4, v);
        }
        at(0xb97acu); g[2] = 0x10u;
        at(0xb97b1u); g[5] = s.pop();
    }
    at(0xb97b2u); s.flags.logic(g[7], 4);
    at(0xb97b4u);
    if (!s.flags.zf) {
        for (Word off = 0; off < 12; off += 4) {
            const Word v = r(s.memory, g[7] + off, 4);
            w(s.memory, s.observe, 0xb97bcu + off, g[6] + 0x94u + off, 4, v);
        }
        at(0xb97ccu); g[2] = s.flags.logic(g[2] | 0x20u, 4);
    }
    at(0xb97cfu); s.flags.logic(g[2], 4);
    at(0xb97d1u);
    if (!s.flags.zf) {
        at(0xb97d3u); g[0] = r(s.memory, g[6] + 0xd4u, 4);
        at(0xb97d9u); s.flags.minus(g[0], 0xffffffffu, 4);
        require(s.flags.zf, "ref_b9770 expects notice == -1");
    }
    at(0xb97efu); g[6] = s.pop();
    at(0xb97f0u); g[3] = s.pop();
    at(0xb97f1u); (void)s.pop(); g[4] += 4u;
}

void test_velocity_arg_pushed() {
    std::mt19937 rng(0x0b9770u);
    constexpr Word globals_page = 0x004ec000u;
    constexpr Word table_addr = 0x80400000u;
    constexpr Word datums_addr = 0x80410000u;
    constexpr Word objs_addr = 0x80420000u;

    for (int i = 0; i < 200; ++i) {
        const Word sp = stack + 0x400u + Word(rng() % 24u) * 4u;
        const Word idx = Word(rng() % 50u);
        const Word handle = (Word(rng() & 0xffffu) << 16) | idx;
        const bool has_lin = (i % 4) != 0;
        const bool has_ang = (i % 2) == 0;
        const Word lin = has_lin ? (sp + 0x18u) : 0u;
        const Word ang = has_ang ? (sp + 0x50u) : 0u;
        const Word site = (i % 3 == 0) ? 0xfb75du : (i % 3 == 1) ? 0xe0014u : 0xe6ef0u;
        const Word resume = site + 5u;

        Abi base = make_abi(rng, sp);
        base.gp[0] = handle;
        base.gp[1] = lin;
        base.gp[7] = ang;

        auto setup = [&](Harness &h) {
            h.mount_page(stack);
            h.mount_page(globals_page);
            h.mount_page(table_addr);
            h.mount_page(datums_addr);
            h.mount_page(objs_addr);
            h.put32(0x4ecbd0u, table_addr);
            h.put32(table_addr + 0x44u, datums_addr);
            const Word obj = objs_addr + 0x80u;
            h.put32(datums_addr + idx * 12u + 8u, obj);
            h.put32(obj + 0xd4u, 0xffffffffu);
            h.put32(sp, 0u); // caller's PUSH 0
            if (has_lin) {
                h.put32(lin + 0u, Word(rng()));
                h.put32(lin + 4u, Word(rng()));
                h.put32(lin + 8u, Word(rng()));
            }
            if (has_ang) {
                h.put32(ang + 0u, Word(rng()));
                h.put32(ang + 4u, Word(rng()));
                h.put32(ang + 8u, Word(rng()));
            }
            h.init_services();
        };

        Harness hd, hr;
        std::mt19937 rng_copy = rng;
        setup(hd);
        rng = rng_copy;
        setup(hr);

        Abi ad = base, ar = base;
        {
            State sd(hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15);
            sd.load(base);
            halo2::native_object_tick_detail::boundary::Port<State> port(sd, &hd.pc, nullptr, {});
            port.load();
            halo2::native_frame_object_updates::Scope scope(hd.owner(), hd.services, &hd,
                                                           &Harness::valid_frame_transfer);
            const bool ok = halo2::native_frame_object_updates::transfer(
                port, halo2::native_frame_object_updates::Velocity{handle, lin, ang, resume, true});
            require(ok, "velocity arg_pushed fast path must succeed");
            sd.gp = port.gp;
            sd.flags = port.flags;
            ad = sd.save();
        }
        {
            State sr(hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15);
            sr.load(base);
            hr.pc = site;
            sr.push(site, resume);
            run_ref_b9770(sr);
            ar = sr.save();
        }
        assert_equal("velocity_arg_pushed", ad, ar, hd.pc, hr.pc, hd.bank.checkpoint(), hr.bank.checkpoint());
    }

    // Refusals: nonzero arg at [sp], notice != -1, watching
    for (int r = 0; r < 3; ++r) {
        Harness h;
        h.mount_page(stack);
        h.mount_page(globals_page);
        h.mount_page(table_addr);
        h.mount_page(datums_addr);
        h.mount_page(objs_addr);
        h.put32(0x4ecbd0u, table_addr);
        h.put32(table_addr + 0x44u, datums_addr);
        const Word sp = stack + 0x400u;
        const Word obj = objs_addr + 0x80u;
        h.put32(datums_addr + 8u, obj);
        h.put32(obj + 0xd4u, r == 1 ? 0x00010002u : 0xffffffffu);
        h.put32(sp, r == 0 ? 1u : 0u);
        if (r == 2) h.watching = true;
        h.init_services();
        const auto before_mem = h.bank.checkpoint();
        Abi before_abi = make_abi(rng, sp);
        before_abi.gp[0] = 0x00010000u;
        before_abi.gp[1] = sp + 0x18u;
        before_abi.gp[7] = sp + 0x50u;
        h.pc = 0xfb75du;
        State s(h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(before_abi);
        const Abi saved_before = s.save();
        halo2::native_object_tick_detail::boundary::Port<State> port(s, &h.pc, nullptr, {});
        port.load();
        halo2::native_frame_object_updates::Scope scope(h.owner(), h.services, &h,
                                                       &Harness::valid_frame_transfer);
        const bool ok = halo2::native_frame_object_updates::transfer(
            port, halo2::native_frame_object_updates::Velocity{before_abi.gp[0], before_abi.gp[1],
                                                               before_abi.gp[7], 0xfb762u, true});
        require(!ok, "velocity_arg_pushed refusal");
        assert_equal("velocity refusal", s.save(), saved_before, h.pc, 0xfb75du, h.bank.checkpoint(), before_mem);
    }
    std::fprintf(stderr, "velocity_arg_pushed: 200 differential + 3 refusal cases PASS\n");
}
} // namespace

int main() {
    test_wake_tree();
    test_seat_mode();
    test_datum_visit();
    test_velocity_arg_pushed();
    std::fprintf(stderr, "ALL WAVE 3 TESTS PASSED\n");
    return 0;
}
