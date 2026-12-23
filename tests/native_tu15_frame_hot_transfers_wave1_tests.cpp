// Differential + refusal + sanitizer test suite for Wave 1 native frame direct transfers:
//   1. native_frame_unit_override  (0x0cd520 -> 0x0e3310)
//   2. native_frame_slot_kinds     (0x1addd5 -> 0x106230)
//   3. native_frame_emitter_flags  (0x179f5d -> 0x22ad50, 0x179f68 -> 0x22ad40)
//   4. native_frame_wake_chain     (0x0b9390, non-tail and tail)
//   5. native_frame_item_notice    (0x1cd7db/0x0bbc29 -> 0x1d9f10 + 0x315cb0)
//   6. native_frame_motion_kind    (0x1cd74d -> 0x1d8eb0 + 0x2e8cf0/0x31dd70)
#include "physics/runtime/native_tu15_frame_unit_override_scope.hpp"
#include "physics/runtime/native_tu15_frame_slot_kinds_scope.hpp"
#include "physics/runtime/native_tu15_frame_emitter_flags_scope.hpp"
#include "physics/runtime/native_tu15_frame_wake_chain_scope.hpp"
#include "physics/runtime/native_tu15_frame_item_notice_scope.hpp"
#include "physics/runtime/native_tu15_frame_motion_kind_scope.hpp"
#include "physics/runtime/native_tu15_frame_item_detach_scope.hpp"
#include "physics/runtime/native_tu15_frame_fixed_queries_scope.hpp"
#include "physics/runtime/native_tu15_update_motion.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include <cstdio>
#include <cstring>
#include <random>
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
    bool trace{}, second_trace{}, nested_caller_frame{}, body_pose_publication_active{};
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

void test_unit_override() {
    std::mt19937 rng(0xe3310u);
    unsigned hits[4]{};
    for (unsigned n = 0; n < 400; ++n) {
        const Word sp = stack + 0x400u + (rng() % 32u) * 4u;
        const Word handle = (rng() & 0xffff0000u) | (rng() % 32u);
        const Word idx = handle & 0xffffu;
        const Word table = 0x10010000u, datums = 0x10020000u, unit = 0x10030000u;
        const unsigned branch = n % 4u;
        const std::uint8_t state_b = (branch == 0u) ? std::uint8_t(rng() % 6u) : 6u;
        const std::uint8_t active_b = (branch == 1u) ? 0u : std::uint8_t((rng() % 255u) + 1u);
        const std::uint16_t bits_w = (branch == 2u)
            ? std::uint16_t(rng() & ~(1u << 13u))
            : std::uint16_t(rng() | (1u << 13u));

        Abi base_abi = make_abi(rng, sp);
        base_abi.gp[0] = handle;

        auto setup = [&](Harness &h) {
            h.init_services();
            h.mount_page(stack);
            h.mount_page(0x4ec000u);
            h.mount_page(table);
            h.mount_page(datums);
            h.mount_page(unit);
            h.put32(0x4ecbd0u, table);
            h.put32(table + 0x44u, datums);
            h.put32(datums + idx * 12u + 8u, unit);
            h.put8(unit + 0x3dcu, state_b);
            h.put8(unit + 0x3f8u, active_b);
            h.put16(unit + 0x348u, bits_w);
            for (Word a = stack + 0x200u; a < stack + 0x600u; a += 4u) h.put32(a, 0xa5a5a5a5u);
        };

        // Direct run
        Harness hd;
        setup(hd);
        State sd{hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15};
        sd.load(base_abi);
        {
            halo2::native_frame_unit_override::Scope<Harness> sc(hd.owner(), hd.services, hd);
            halo2::native_object_tick_detail::boundary::Port<State> port{sd, &hd.pc, nullptr, {}};
            port.load();
            const bool ok = halo2::native_frame_unit_override::transfer(port, 0xcd520u, 0xcd525u, handle);
            require(ok, "unit_override direct transfer refused unexpectedly");
            port.publish(hd.pc);
        }

        // Reference run (canonical Query adapter)
        Harness hr;
        setup(hr);
        State sr{hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15};
        sr.load(base_abi);
        sr.push(0xcd520u, 0xcd525u);
        {
            halo2::native_unit_override_detail::Query<State> q{sr, &hr.pc, nullptr};
            q.load();
            q.run();
        }

        assert_equal("unit_override", sd.save(), sr.save(), hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
        ++hits[branch];
    }

    // Refusal checks: unwatched, stack alias, DF=1, execution_depth=2, mmx, active x87
    for (unsigned rmode = 0; rmode < 6; ++rmode) {
        Harness h;
        h.init_services();
        h.mount_page(stack);
        h.mount_page(0x4ec000u);
        h.mount_page(0x10010000u);
        h.mount_page(0x10020000u);
        h.mount_page(0x10030000u);
        h.put32(0x4ecbd0u, 0x10010000u);
        h.put32(0x10010044u, 0x10020000u);
        const Word sp = stack + 0x400u;
        h.put32(0x10020008u, rmode == 1 ? (sp - 4u - 0x3dcu) : 0x10030000u);
        h.put8(0x100303dcu, 6u);
        Abi a = make_abi(rng, sp);
        a.gp[0] = 0u;
        if (rmode == 0) h.watching = true;
        if (rmode == 2) a.eflags |= 0x400u;
        if (rmode == 3) h.execution_depth = 2;
        if (rmode == 4) { a.active_mmx.emplace(); a.x87_status &= ~0x3800u; }
        if (rmode == 5) { a.x87_depth = 1; a.x87[0] = 1.5L; }
        State s{h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15};
        s.load(a);
        const auto before_abi = s.save();
        const auto before_mem = h.bank.checkpoint();
        const auto before_pc = h.pc;
        const auto before_serial = h.serial.load();
        halo2::native_frame_unit_override::Scope<Harness> sc(h.owner(), h.services, h);
        halo2::native_object_tick_detail::boundary::Port<State> port{s, &h.pc, nullptr, {}};
        port.load();
        const bool ok = halo2::native_frame_unit_override::transfer(port, 0xcd520u, 0xcd525u, 0u);
        require(!ok, "unit_override refusal should have declined");
        require(same(s.save(), before_abi) && h.bank.checkpoint() == before_mem &&
                h.pc == before_pc && h.serial.load() == before_serial,
                "unit_override refusal mutated state");
    }
    std::printf("PASS unit_override (%u/%u/%u/%u branches + 6 refusals)\n",
                hits[0], hits[1], hits[2], hits[3]);
}

void test_slot_kinds() {
    std::mt19937 rng(0x106230u);
    unsigned counts[4]{};
    for (unsigned n = 0; n < 400; ++n) {
        const Word sp = stack + 0x400u + (rng() % 32u) * 4u;
        const Word handle = (rng() & 0xffff0000u) | (rng() % 16u);
        const Word idx = handle & 0xffffu;
        const Word tag_handle = (rng() & 0xffff0000u) | (rng() % 16u);
        const Word tag_idx = tag_handle & 0xffffu;
        const Word table = 0x10110000u, datums = 0x10120000u, obj = 0x10130000u;
        const Word instances = 0x10140000u, tag_data = 0x10150000u;
        const unsigned sc = n % 4u;
        const Word slot_cnt = (sc == 0u) ? 0u : ((rng() % 5u) + 1u);
        std::vector<std::uint8_t> kinds(slot_cnt, 1u);
        std::uint16_t cflag = 0u;
        if (sc == 1u) kinds[rng() % slot_cnt] = std::array<std::uint8_t, 4>{3, 7, 5, 6}[rng() % 4u];
        else if (sc == 2u) { kinds[rng() % slot_cnt] = 2u; cflag = 1u; }
        else if (sc == 3u) { kinds[rng() % slot_cnt] = 2u; cflag = 0u; }

        Abi base_abi = make_abi(rng, sp);
        base_abi.gp[0] = handle;

        auto setup = [&](Harness &h) {
            h.init_services();
            h.mount_page(stack);
            h.mount_page(0x4ec000u);
            h.mount_page(0x4f0000u);
            h.mount_page(table);
            h.mount_page(datums);
            h.mount_page(obj);
            h.mount_page(instances);
            h.mount_page(tag_data);
            h.put32(0x4ecbd0u, table);
            h.put32(table + 0x44u, datums);
            h.put32(datums + idx * 12u + 8u, obj);
            h.put32(obj, tag_handle);
            h.put32(0x4f0414u, instances);
            h.put32(instances + (tag_idx << 4u) + 8u, tag_data);
            h.put32(tag_data + 0x2c8u, slot_cnt);
            h.put16(tag_data + 0x294u, cflag);
            for (Word i = 0; i < slot_cnt; ++i)
                h.put8(obj + 0x20cu + i * 0xcu, kinds[i]);
            for (Word a = stack + 0x200u; a < stack + 0x600u; a += 4u) h.put32(a, 0x5a5a5a5au);
        };

        Harness hd; setup(hd);
        State sd{hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15};
        sd.load(base_abi);
        {
            halo2::native_frame_slot_kinds::Scope<Harness> s_scope(hd.owner(), hd.services, hd);
            halo2::native_object_tick_detail::boundary::Port<State> port{sd, &hd.pc, nullptr, {}};
            port.load();
            require(halo2::native_frame_slot_kinds::transfer(port, 0x1addd5u, 0x1adddau, handle),
                    "slot_kinds direct transfer refused");
            port.publish(hd.pc);
        }

        Harness hr; setup(hr);
        State sr{hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15};
        sr.load(base_abi);
        sr.push(0x1addd5u, 0x1adddau);
        {
            halo2::native_slot_kinds_detail::Kinds<State> k{sr, &hr.pc, nullptr};
            k.load();
            k.run();
        }

        assert_equal("slot_kinds", sd.save(), sr.save(), hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
        ++counts[sc];
    }
    std::printf("PASS slot_kinds (%u/%u/%u/%u scenarios)\n", counts[0], counts[1], counts[2], counts[3]);
}

void test_emitter_flags() {
    std::mt19937 rng(0x22ad50u);
    for (unsigned n = 0; n < 300; ++n) {
        const bool is_bit8 = (n & 1u) != 0u;
        const Word site = is_bit8 ? 0x179f5du : 0x179f68u;
        const Word target = is_bit8 ? 0x22ad50u : 0x22ad40u;
        const Word sp = stack + 0x400u + (rng() % 32u) * 4u;
        const Word holder = 0x10210000u, def = 0x10220000u;
        const Word fl_val = std::uint32_t(rng());
        Abi base_abi = make_abi(rng, sp);
        base_abi.gp[1] = holder;

        auto setup = [&](Harness &h) {
            h.init_services();
            h.mount_page(stack);
            h.mount_page(holder);
            h.mount_page(def);
            h.put32(holder + 8u, def);
            h.put32(def, fl_val);
            for (Word a = stack + 0x200u; a < stack + 0x600u; a += 4u) h.put32(a, 0x3c3c3c3cu);
        };

        Harness hd; setup(hd);
        Abi ad = base_abi;
        {
            halo2::native_frame_emitter_flags::Scope sc(hd.owner(), hd.services);
            require(halo2::native_frame_emitter_flags::complete(hd.bank, ad, hd.empty_obs, hd.services, site, target),
                    "emitter_flags refused");
        }

        Harness hr; setup(hr);
        State sr{hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15};
        sr.load(base_abi);
        sr.push(site, site + 3u);
        if (is_bit8) {
            halo2::native_effect_particle_frame_test_emitter_flag_bit8_detail::Adapter<State> a{sr, &hr.pc, nullptr};
            a.load(); a.run();
        } else {
            halo2::native_effect_particle_frame_test_emitter_flag_bit7_detail::Adapter<State> a{sr, &hr.pc, nullptr};
            a.load(); a.run();
        }
        assert_equal("emitter_flags", ad, sr.save(), hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }
    std::printf("PASS emitter_flags (300 bit7/bit8 cases)\n");
}

void test_wake_chain() {
    std::mt19937 rng(0xb9390u);
    unsigned modes[4]{};
    for (unsigned n = 0; n < 400; ++n) {
        const bool tail = (n % 5u) == 4u;
        const unsigned sc = n % 4u; // 0=awake, 1=no_object, 2=single woken, 3=3-node parent chain
        const Word sp = stack + 0x400u + (rng() % 32u) * 4u;
        const Word table = 0x10310000u, datums = 0x10320000u, objs = 0x10500000u;
        const Word handle = (sc == 1u) ? 0xffffffffu : (0x12340000u | 2u);

        Abi base_abi = make_abi(rng, sp);
        base_abi.gp[0] = handle;

        auto setup = [&](Harness &h) {
            h.init_services();
            h.mount_page(stack);
            h.mount_page(0x4ec000u);
            h.mount_page(table);
            h.mount_page(datums, 0xd0000u); // covers index 0xffff * 12
            h.mount_page(objs);
            h.put32(0x4ecbd0u, table);
            h.put32(table + 0x44u, datums);
            // Index 0xffff for no_object: flags bit 2 = 0
            h.put8(datums + 0xffffu * 12u + 2u, 0u);
            // Chain: 2 -> 5 -> none (2-node parent chain fits in 3-extent write window)
            for (Word idx : {2u, 5u}) {
                h.put8(datums + idx * 12u + 2u, (sc == 0u && idx == 2u) ? 2u : 0x05u);
                h.put32(datums + idx * 12u + 8u, objs + idx * 0x40u);
            }
            h.put32(objs + 2u * 0x40u + 0x14u, (sc == 3u) ? (0x22220000u | 5u) : 0xffffffffu);
            h.put32(objs + 5u * 0x40u + 0x14u, 0xffffffffu);
            for (Word a = stack + 0x200u; a < stack + 0x600u; a += 4u) h.put32(a, 0x77777777u);
        };

        Harness hd; setup(hd);
        State sd{hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15};
        sd.load(base_abi);
        {
            halo2::native_frame_wake_chain::Scope<Harness> s_scope(hd.owner(), hd.services, hd);
            const bool ok = halo2::native_frame_wake_chain::transfer_live(
                sd, tail ? 0xbc42du : 0xb9692u, tail ? 0u : 0xb9697u, handle, tail);
            require(ok, "wake_chain direct transfer refused");
        }

        Harness hr; setup(hr);
        State sr{hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15};
        sr.load(base_abi);
        if (!tail) sr.push(0xb9692u, 0xb9697u);
        {
            halo2::native_wake_chain_detail::Wake<State> w{sr, &hr.pc, nullptr};
            w.load();
            w.run();
        }
        assert_equal("wake_chain", sd.save(), sr.save(), hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
        ++modes[sc];
    }
    // Cycle refusal check (2 -> 2)
    {
        Harness h; h.init_services();
        h.mount_page(stack); h.mount_page(0x4ec000u);
        h.mount_page(0x10310000u); h.mount_page(0x10320000u); h.mount_page(0x10330000u);
        h.put32(0x4ecbd0u, 0x10310000u); h.put32(0x10310044u, 0x10320000u);
        h.put8(0x10320000u + 2u * 12u + 2u, 0u);
        h.put32(0x10320000u + 2u * 12u + 8u, 0x10330000u);
        h.put32(0x10330014u, 2u); // self-cycle
        Abi a = make_abi(rng, stack + 0x400u); a.gp[0] = 2u;
        State s{h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15}; s.load(a);
        const auto bm = h.bank.checkpoint(); const auto ba = s.save();
        halo2::native_frame_wake_chain::Scope<Harness> sc(h.owner(), h.services, h);
        require(!halo2::native_frame_wake_chain::transfer_live(s, 0xb9692u, 0xb9697u, 2u, false),
                "wake_chain cycle should decline");
        require(same(s.save(), ba) && h.bank.checkpoint() == bm, "wake_chain cycle mutated state");
    }
    std::printf("PASS wake_chain (%u/%u/%u/%u scenarios + cycle refusal)\n",
                modes[0], modes[1], modes[2], modes[3]);
}

void test_item_notice() {
    std::mt19937 rng(0x1d9f10u);
    unsigned modes[5]{};
    for (unsigned n = 0; n < 400; ++n) {
        const unsigned sc = n % 5u; // 0=quiet, 1=empty, 2=noticed world=0, 3=noticed world empty, 4=noticed world absent
        const Word sp = stack + 0x400u + (rng() % 32u) * 4u;
        const Word record = 0x10410000u, items = 0x10420000u, bodies = 0x10430000u;
        const Word world = 0x10440000u, wtable = 0x10450000u, island = 0x10460000u;
        const Word cnt = (sc == 1u) ? 0u : ((sc >= 2u) ? ((rng() % 3u) + 1u) : 2u);
        const Word site = (n & 1u) ? 0x1cd7dbu : 0xbbc29u;
        const Word resume = (n & 1u) ? 0x1cd7e0u : 0xbbc2eu;
        const Word flag_val = (sc == 0u) ? (std::uint32_t(rng()) & ~0x20u) : (std::uint32_t(rng()) | 0x20u);

        Abi base_abi = make_abi(rng, sp);
        base_abi.gp[6] = record;

        auto setup = [&](Harness &h) {
            h.init_services();
            h.mount_page(stack);
            h.mount_page(record); h.mount_page(items); h.mount_page(bodies);
            h.mount_page(world); h.mount_page(wtable); h.mount_page(island);
            h.put32(record + 4u, flag_val);
            h.put32(record + 0x70u, items);
            h.put32(record + 0x74u, cnt);
            h.put32(world + 0x10cu, (sc == 4u) ? 3u : 0u);
            h.put32(world + 0x108u, wtable);
            h.put32(wtable + 0u, 0xdead0001u);
            h.put32(wtable + 4u, 0xdead0002u);
            h.put32(wtable + 8u, 0xdead0003u);
            h.put8(island + 0x29u, (n & 2u) ? 1u : 0u);
            h.put32(island + 0x24u, 0xffffffffu);
            for (Word i = 0; i < cnt; ++i) {
                const Word body = bodies + i * 0x80u;
                h.put32(items + i * 0x60u + 0x40u, body);
                h.put32(body + 8u, (sc == 2u) ? 0u : world);
                h.put32(body + 0x44u, island);
            }
            for (Word a = stack + 0x200u; a < stack + 0x600u; a += 4u) h.put32(a, 0x42424242u);
        };

        Harness hd; setup(hd);
        State sd{hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15};
        sd.load(base_abi);
        {
            halo2::native_frame_item_notice::Scope<Harness> s_scope(hd.owner(), hd.services, hd);
            require(halo2::native_frame_item_notice::transfer_live(sd, site, resume, record),
                    "item_notice direct transfer refused");
        }

        Harness hr; setup(hr);
        State sr{hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15};
        sr.load(base_abi);
        sr.push(site, resume);
        {
            const auto fp = *base_abi.floating_point;
            halo2::native_frame_item_detach::Scope<Harness> detach_scope(hr.owner(), hr.services, hr, fp);
            auto route = [](State &, Word, Word) { require(false, "unexpected fallback in item_notice ref"); };
            halo2::native_item_notice_detail::Adapter<State, decltype(route)> ad{sr, &hr.pc, nullptr, route};
            ad.load();
            ad.run();
        }
        assert_equal("item_notice", sd.save(), sr.save(), hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
        ++modes[sc];
    }

    // Refusal checks: body is a member in world table, secondary island index != -1, body_pose_publication_active
    for (unsigned rmode = 0; rmode < 3; ++rmode) {
        Harness h; h.init_services();
        h.mount_page(stack); h.mount_page(0x10410000u); h.mount_page(0x10420000u);
        h.mount_page(0x10430000u); h.mount_page(0x10440000u); h.mount_page(0x10450000u); h.mount_page(0x10460000u);
        h.put32(0x10410004u, 0x20u); h.put32(0x10410070u, 0x10420000u); h.put32(0x10410074u, 1u);
        h.put32(0x10420040u, 0x10430000u); h.put32(0x10430008u, 0x10440000u); h.put32(0x10430044u, 0x10460000u);
        h.put32(0x1044010cu, 1u); h.put32(0x10440108u, 0x10450000u);
        h.put32(0x10450000u, rmode == 0 ? 0x10430000u : 0xdeadbeefu);
        h.put8(0x10460029u, 0u);
        h.put32(0x10460024u, rmode == 1 ? 7u : 0xffffffffu);
        if (rmode == 2) h.body_pose_publication_active = true;
        Abi a = make_abi(rng, stack + 0x400u); a.gp[6] = 0x10410000u;
        State s{h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15}; s.load(a);
        const auto bm = h.bank.checkpoint(); const auto ba = s.save();
        halo2::native_frame_item_notice::Scope<Harness> sc(h.owner(), h.services, h);
        require(!halo2::native_frame_item_notice::transfer_live(s, 0x1cd7dbu, 0x1cd7e0u, 0x10410000u),
                "item_notice refusal should decline");
        require(same(s.save(), ba) && h.bank.checkpoint() == bm, "item_notice refusal mutated state");
    }
    std::printf("PASS item_notice (%u/%u/%u/%u/%u scenarios + 3 refusals)\n",
                modes[0], modes[1], modes[2], modes[3], modes[4]);
}

void test_motion_kind() {
    std::mt19937 rng(0x1d8eb0u);
    for (unsigned n = 0; n < 300; ++n) {
        const Word sp = stack + 0x400u + (rng() % 32u) * 4u;
        const Word slot = rng() % 8u;
        const Word comp = 0x10510000u, btable = 0x10520000u, body = 0x10530000u;
        const Word motion = 0x10540000u, vtable = 0x10550000u;
        const Word target = (n & 1u) ? 0x2e8cf0u : 0x31dd70u;

        Abi base_abi = make_abi(rng, sp);
        base_abi.gp[0] = slot;
        base_abi.gp[1] = comp;

        auto setup = [&](Harness &h) {
            h.init_services();
            h.mount_page(stack);
            h.mount_page(comp); h.mount_page(btable); h.mount_page(body);
            h.mount_page(motion); h.mount_page(vtable);
            h.put32(comp + 0x70u, btable);
            h.put32(btable + ((3u * slot) << 5u) + 0x40u, body);
            h.put32(body + 0x3cu, motion);
            h.put32(motion, vtable);
            h.put32(vtable + 0x18u, target);
            for (Word a = stack + 0x200u; a < stack + 0x600u; a += 4u) h.put32(a, 0x99999999u);
        };

        Harness hd; setup(hd);
        State sd{hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15};
        sd.load(base_abi);
        {
            halo2::native_frame_motion_kind::Scope<Harness> s_scope(hd.owner(), hd.services, hd);
            require(halo2::native_frame_motion_kind::transfer_live(sd, 0x1cd74du, 0x1cd752u),
                    "motion_kind direct transfer refused");
        }

        Harness hr; setup(hr);
        State sr{hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15};
        sr.load(base_abi);
        sr.push(0x1cd74du, 0x1cd752u);
        {
            const auto fp = *base_abi.floating_point;
            halo2::native_frame_fixed_queries::Scope<Harness> fq(hr.owner(), hr.services, hr, fp);
            auto route = [](State &, Word, Word) { require(false, "unexpected fallback in motion_kind ref"); };
            halo2::native_update_motion::Frame<0x1d8eb0u, State> frame{sr, &hr.pc, nullptr};
            frame.load();
            frame.motion_kind(route);
            frame.publish(0x1d8ecdu);
        }
        assert_equal("motion_kind", sd.save(), sr.save(), hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }
    // Unknown target refusal
    {
        Harness h; h.init_services();
        h.mount_page(stack); h.mount_page(0x10510000u); h.mount_page(0x10520000u);
        h.mount_page(0x10530000u); h.mount_page(0x10540000u); h.mount_page(0x10550000u);
        h.put32(0x10510070u, 0x10520000u); h.put32(0x10520040u, 0x10530000u);
        h.put32(0x1053003cu, 0x10540000u); h.put32(0x10540000u, 0x10550000u);
        h.put32(0x10550018u, 0x123456u); // unknown vtable method
        Abi a = make_abi(rng, stack + 0x400u); a.gp[0] = 0u; a.gp[1] = 0x10510000u;
        State s{h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15}; s.load(a);
        const auto bm = h.bank.checkpoint(); const auto ba = s.save();
        halo2::native_frame_motion_kind::Scope<Harness> sc(h.owner(), h.services, h);
        require(!halo2::native_frame_motion_kind::transfer_live(s, 0x1cd74du, 0x1cd752u),
                "motion_kind unknown target should decline");
        require(same(s.save(), ba) && h.bank.checkpoint() == bm, "motion_kind refusal mutated state");
    }
    std::printf("PASS motion_kind (300 cases + unknown-target refusal)\n");
}
} // namespace

int main() try {
    test_unit_override();
    test_slot_kinds();
    test_emitter_flags();
    test_wake_chain();
    test_item_notice();
    test_motion_kind();
    std::printf("ALL WAVE 1 DIRECT TRANSFER TESTS PASSED\n");
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "FAILED: %s\n", e.what());
    return 1;
}
