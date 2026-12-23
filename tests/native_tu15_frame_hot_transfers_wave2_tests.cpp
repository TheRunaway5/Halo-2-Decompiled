// Differential + refusal + sanitizer test suite for Wave 2 native frame direct transfers:
//   1. native_frame_resource_resident  (0x130980 resident fast path, depth 1 & depth 2)
//   2. native_frame_object_position    (0x0bbe00 unattached fast path + attached refusal)
//   3. native_frame_root_point         (0x0bbf20 copied / no_cluster / no_entry + remapped VehicleState)
//   4. native_frame_light_shape_source (0x0c3a20 + inline 0x0c3960 / 0x0c39b0)
//   5. native_frame_hostility_relation (0x160a7b -> 0x25bc70 + 0x198680)
#include "physics/runtime/native_tu15_frame_resource_resident_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_position_scope.hpp"
#include "physics/runtime/native_tu15_frame_root_point_scope.hpp"
#include "physics/runtime/native_tu15_frame_light_shape_source_scope.hpp"
#include "physics/runtime/native_tu15_frame_hostility_relation_scope.hpp"
#include "rendering/native_tu15_geometry_request_abi.hpp"
#include "gameplay/multiplayer/native_tu15_hostility_children.hpp"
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

void run_ref_bbe00(State &s) {
    auto &g = s.gp;
    auto at = [&](Word pc) { if (s.services.instruction) s.services.instruction(pc); };
    at(0xbbe00u); g[1] = r(s.memory, 0x4ecbd0u, 4);
    at(0xbbe06u); g[2] = r(s.memory, g[1] + 0x44u, 4);
    at(0xbbe09u); g[0] = s.flags.logic(g[0] & 0xffffu, 4);
    at(0xbbe0eu); g[0] *= 3u;
    at(0xbbe11u); g[0] = r(s.memory, g[2] + g[0] * 4u + 8u, 4);
    at(0xbbe15u); g[1] = r(s.memory, g[0] + 0x14u, 4);
    at(0xbbe18u); s.flags.minus(g[1], 0xffffffffu, 4);
    at(0xbbe1bu);
    require(s.flags.zf, "ref_bbe00 expects unattached object");
    at(0xbbe1du); g[0] = s.flags.plus(g[0], 0x64u, 4);
    at(0xbbe20u); g[2] = r(s.memory, g[0], 4);
    at(0xbbe22u); g[1] = g[6];
    at(0xbbe24u); w(s.memory, s.observe, 0xbbe24u, g[1], 4, g[2]);
    at(0xbbe26u); g[2] = r(s.memory, g[0] + 4u, 4);
    at(0xbbe29u); w(s.memory, s.observe, 0xbbe29u, g[1] + 4u, 4, g[2]);
    at(0xbbe2cu); g[0] = r(s.memory, g[0] + 8u, 4);
    at(0xbbe2fu); w(s.memory, s.observe, 0xbbe2fu, g[1] + 8u, 4, g[0]);
    at(0xbbe32u); g[0] = g[6];
    at(0xbbe34u); (void)s.pop();
}

void test_resource_resident() {
    std::mt19937 rng(0x130980u);
    for (int i = 0; i < 200; ++i) {
        const bool depth2 = (i & 1) != 0;
        const Word header = 0x10400000u + (Word(rng()) & 0x3f0u);
        const Word cache = 0x10410000u;
        const Word records = 0x10420000u;
        const Word rows = 0x10430000u;
        const std::uint16_t index = std::uint16_t(rng() % 100u);
        const Word age = Word(rng());
        const Word mode = (i % 3 == 0) ? 0u : 3u;
        const Word sp = stack + 0x400u + (Word(rng() % 32u) * 4u);
        Abi base = make_abi(rng, sp);
        base.gp[0] = mode;
        base.gp[1] = header;

        auto setup = [&](Harness &h) {
            h.init_services();
            if (depth2) {
                h.execution_depth = 2;
                h.nested_caller_frame = std::pair{sp, sp + 0x100u};
            }
            h.mount_page(stack);
            h.mount_page(0x4f2000u);
            h.mount_page(0x10400000u);
            h.mount_page(cache);
            h.mount_page(records);
            h.mount_page(rows);
            h.put32(0x4f2d6cu, cache);
            h.put32(cache + 0x64u, records);
            h.put32(cache + 0x38u, age);
            h.put32(records + 0x44u, rows);
            h.put8(header + 0x1eu, 1u);
            h.put16(header + 0x20u, index);
            h.put32(rows + Word(index) * 24u + 20u, 0xdeadbeefu);
        };

        Harness hd; setup(hd);
        State sd{hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15};
        sd.load(base);
        {
            halo2::native_frame_resource_resident::Scope<Harness> sc(hd.owner(), hd.services, hd);
            require(halo2::native_frame_resource_resident::transfer_live(sd, 0x14d807u, 0x14d80cu, header),
                    "resource_resident direct refused");
        }

        Harness hr; setup(hr);
        State sr{hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15};
        sr.load(base);
        sr.push(0x14d807u, 0x14d80cu);
        auto no_call = [](State &, Word, Word) { require(false, "unexpected miss in resident ref"); };
        require(halo2::native_geometry_request_detail::run(sr, no_call), "ref 130980 failed");

        assert_equal("resource_resident", sd.save(), sr.save(), hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }
    // Non-resident refusal (ready == 0) + zero mutation
    {
        Harness h; h.init_services();
        h.mount_page(stack); h.mount_page(0x10400000u);
        h.put8(0x1040001eu, 0u);
        Abi a = make_abi(rng, stack + 0x400u); a.gp[0] = 3u; a.gp[1] = 0x10400000u;
        State s{h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15}; s.load(a);
        const auto bm = h.bank.checkpoint(); const auto ba = s.save(); const Word bpc = h.pc;
        halo2::native_frame_resource_resident::Scope<Harness> sc(h.owner(), h.services, h);
        require(!halo2::native_frame_resource_resident::transfer_live(s, 0x14d807u, 0x14d80cu, 0x10400000u),
                "non-resident should decline");
        require(same(s.save(), ba) && h.bank.checkpoint() == bm && h.pc == bpc, "non-resident mutated state");
    }
    std::printf("PASS resource_resident (200 depth1/depth2 cases + non-resident refusal)\n");
}

void test_object_position() {
    std::mt19937 rng(0xbbe00u);
    for (int i = 0; i < 200; ++i) {
        const Word table = 0x10300000u, datums = 0x10310000u, obj = 0x10320000u;
        const Word handle = (Word(rng()) & 0xffff0000u) | (Word(rng()) % 120u);
        const Word dst = stack + 0x100u + (Word(rng() % 32u) * 4u);
        const Word sp = stack + 0x500u + (Word(rng() % 32u) * 4u);
        const Word px = Word(rng()), py = Word(rng()), pz = Word(rng());
        Abi base = make_abi(rng, sp);
        base.gp[0] = handle;
        base.gp[6] = dst;

        auto setup = [&](Harness &h) {
            h.init_services();
            h.mount_page(stack); h.mount_page(0x4ec000u);
            h.mount_page(table); h.mount_page(datums); h.mount_page(obj);
            h.put32(0x4ecbd0u, table);
            h.put32(table + 0x44u, datums);
            h.put32(datums + (handle & 0xffffu) * 12u + 8u, obj);
            h.put32(obj + 0x14u, 0xffffffffu);
            h.put32(obj + 0x64u, px);
            h.put32(obj + 0x68u, py);
            h.put32(obj + 0x6cu, pz);
        };

        Harness hd; setup(hd);
        State sd{hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15};
        sd.load(base);
        {
            halo2::native_frame_object_position::Scope<Harness> sc(hd.owner(), hd.services, hd);
            require(halo2::native_frame_object_position::transfer_live(sd, 0xcd519u, 0xcd51eu, handle, dst),
                    "object_position direct refused");
        }

        Harness hr; setup(hr);
        State sr{hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15};
        sr.load(base);
        sr.push(0xcd519u, 0xcd51eu);
        run_ref_bbe00(sr);

        assert_equal("object_position", sd.save(), sr.save(), hd.pc, hr.pc,
                     hd.bank.checkpoint(), hr.bank.checkpoint());
    }
    // Attached object refusal + zero mutation
    {
        Harness h; h.init_services();
        h.mount_page(stack); h.mount_page(0x4ec000u);
        h.mount_page(0x10300000u); h.mount_page(0x10310000u); h.mount_page(0x10320000u);
        h.put32(0x4ecbd0u, 0x10300000u); h.put32(0x10300044u, 0x10310000u);
        h.put32(0x10310008u, 0x10320000u); h.put32(0x10320014u, 0x00010002u);
        Abi a = make_abi(rng, stack + 0x500u); a.gp[0] = 0u; a.gp[6] = stack + 0x100u;
        State s{h.bank, h.empty_obs, h.services, SourcePhysicsContactImage::TitleUpdate15}; s.load(a);
        const auto bm = h.bank.checkpoint(); const auto ba = s.save();
        halo2::native_frame_object_position::Scope<Harness> sc(h.owner(), h.services, h);
        require(!halo2::native_frame_object_position::transfer_live(s, 0xcd519u, 0xcd51eu, 0u, stack + 0x100u),
                "attached object should decline");
        require(same(s.save(), ba) && h.bank.checkpoint() == bm, "attached refusal mutated state");
    }
    std::printf("PASS object_position (200 cases + attached refusal)\n");
}

void test_root_point() {
    std::mt19937 rng(0xbbf20u);
    for (int mode = 0; mode < 3; ++mode) { // 0=copied, 1=no_cluster, 2=no_entry
        for (int i = 0; i < 80; ++i) {
            const Word table = 0x10300000u, datums = 0x10310000u, obj = 0x10320000u;
            const Word ctable = 0x10330000u, cdata = 0x10340000u, entries = 0x10350000u;
            const Word link = 0x10360000u, src = 0x10370000u;
            const Word handle = (Word(rng()) & 0xffff0000u) | (Word(rng()) % 50u);
            const Word dst = stack + 0x100u + (Word(rng() % 32u) * 4u);
            const Word sp = stack + 0x600u + (Word(rng() % 32u) * 4u);
            const Word px = Word(rng()), py = Word(rng()), pz = Word(rng());
            const Word cx = Word(rng()), cy = Word(rng()), cz = Word(rng());
            const Word cluster_h = (mode == 1) ? 0xffffffffu : (0x00010000u | 2u);
            const std::uint8_t entry_idx = (mode == 2) ? std::uint8_t(0xffu) : std::uint8_t(1u);
            const bool remapped = (i & 1) != 0;
            Abi base = make_abi(rng, sp);
            base.gp[0] = handle;
            base.gp[1] = dst;

            auto setup = [&](Harness &h) {
                h.init_services();
                h.mount_page(stack); h.mount_page(0x4ec000u); h.mount_page(0x52b000u);
                h.mount_page(table); h.mount_page(datums); h.mount_page(obj);
                h.mount_page(ctable); h.mount_page(cdata); h.mount_page(entries);
                h.mount_page(link); h.mount_page(src);
                h.put32(0x4ecbd0u, table);
                h.put32(table + 0x44u, datums);
                h.put32(datums + (handle & 0xffffu) * 12u + 8u, obj);
                h.put32(obj + 0x14u, 0xffffffffu);
                h.put32(obj + 0xb4u, cluster_h);
                h.put32(obj + 0x64u, px); h.put32(obj + 0x68u, py); h.put32(obj + 0x6cu, pz);
                h.put32(0x52be5cu, ctable);
                h.put32(ctable + 0x44u, cdata);
                const Word rec = cdata + 2u * Word(sizeof(halo2::native_root_point::ClusterRecord));
                h.put8(rec + 0x18u, entry_idx);
                h.put32(rec + 0x74u, 4u);
                h.put32(rec + 0x70u, entries);
                h.put32(entries + 1u * 0x60u + 0x40u, link);
                h.put32(link + 0x3cu, src);
                h.put32(src + 0x70u, cx); h.put32(src + 0x74u, cy); h.put32(src + 0x78u, cz);
            };

            static constexpr halo2::PhysicsInstructionRemapTu15::Binding kBindings[] = {
                {0xf1cc2u, 0xf2be2u},
            };

            Harness hd; setup(hd);
            Services wrapped = hd.services;
            if (remapped) wrapped.instruction = halo2::PhysicsInstructionRemapTu15{&hd.services, kBindings};
            State sd{hd.bank, hd.empty_obs, remapped ? wrapped : hd.services, SourcePhysicsContactImage::TitleUpdate15};
            sd.load(base);
            {
                halo2::native_frame_root_point::Scope<Harness> sc(hd.owner(), hd.services, hd);
                const Word obs = remapped ? 0xf1cc2u : 0xf2be2u;
                require(halo2::native_frame_root_point::transfer_live(sd, 0xf2be2u, obs, 0xf2be7u, handle, dst),
                        "root_point direct refused");
            }

            Harness hr; setup(hr);
            State sr{hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15};
            sr.load(base);
            sr.push(0xf2be2u, 0xf2be7u);
            auto fallback = [](State &st) { run_ref_bbe00(st); };
            auto no_ref = [](State &) { require(false, "root_point reference fallback unexpectedly hit"); };
            require(halo2::native_root_point_detail::bridge(sr, no_ref, fallback), "root_point ref bridge failed");

            assert_equal("root_point", sd.save(), sr.save(), hd.pc, hr.pc,
                         hd.bank.checkpoint(), hr.bank.checkpoint());
        }
    }
    std::printf("PASS root_point (80/80/80 direct + remapped VehicleState cases)\n");
}

void test_light_shape_source() {
    std::mt19937 rng(0xc3a20u);
    const std::uint16_t kinds[] = {0, 1, 2, 3};
    for (int own_i = 0; own_i < 2; ++own_i) {
        for (int ki = 0; ki < 4; ++ki) {
            for (int iter = 0; iter < 30; ++iter) {
                const bool own = own_i != 0;
                const std::uint16_t kind_v = kinds[ki];
                const Word lights = 0x10400000u, ldata = 0x10410000u, inst = 0x10420000u;
                const Word def = 0x10430000u, struc = 0x10440000u, entries = 0x10450000u;
                const Word rec = stack + 0x100u;
                const Word sp = stack + 0x600u;
                const Word handle = (Word(rng()) & 0xffff0000u) | 2u;
                const Word tag = (Word(rng()) & 0xffff0000u) | 3u;
                const Word marker = own ? 1u : ((iter & 1) ? 0xffffffffu : 1u);
                const Word scale_val = (iter & 1) ? 0x3f800000u : 0x40000000u; // 1.0f or 2.0f
                const Word base_scale = 0x3f000000u; // 0.5f
                std::array<Word, 8> rand_words{};
                for (auto &v : rand_words) v = Word(rng());
                Abi base = make_abi(rng, sp);
                base.gp[0] = handle;
                base.gp[7] = rec;

                auto setup = [&](Harness &h) {
                    h.init_services();
                    h.mount_page(stack); h.mount_page(0x4ec000u); h.mount_page(0x4f0000u); h.mount_page(0x46a000u);
                    h.mount_page(lights); h.mount_page(ldata); h.mount_page(inst);
                    h.mount_page(def); h.mount_page(struc); h.mount_page(entries);
                    h.put32(0x4ecbdcu, lights);
                    h.put32(lights + 0x44u, ldata);
                    h.put32(ldata + 2u * 0x110u + 4u, tag);
                    h.put32(ldata + 2u * 0x110u + 8u, marker);
                    h.put32(0x4f0414u, inst);
                    h.put32(inst + 3u * 16u + 8u, def);
                    h.put32(0x4ecc20u, struc);
                    h.put32(struc + 0xecu, entries);
                    const Word entry = entries + 1u * 0x6cu;
                    h.put8(entry + 0x3eu, own ? 1u : 0u);
                    h.put16(def + 4u, kind_v);
                    h.put32(def + 0x18u, base_scale);
                    h.put32(def + 0x1cu, scale_val);
                    for (unsigned w = 0; w < 5u; ++w) h.put32(def + 0x20u + 4u * w, rand_words[w]);
                    h.put16(entry + 0x3cu, kind_v);
                    for (unsigned w = 0; w < 5u; ++w) h.put32(entry + 0x58u + 4u * w, rand_words[w]);
                    h.put32(0x46a0e8u, 0x3f800000u); // 1.0f neutral
                    for (unsigned w = 0; w < 31u; ++w) h.put32(rec + 4u * w, 0xaaaaaaaau);
                };

                Harness hd; setup(hd);
                State sd{hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15};
                sd.load(base);
                {
                    halo2::native_frame_light_shape_source::Scope<Harness> sc(hd.owner(), hd.services, hd);
                    struct FakePort {
                        State &s;
                        std::array<Word, 8> &gp;
                        decltype(sd.flags) &flags;
                        Word *cursor;
                        void *trace{nullptr};
                    } port{sd, sd.gp, sd.flags, &hd.pc};
                    require(halo2::native_frame_light_shape_source::transfer_port(port, 0xc389bu, 0xc38a0u, handle, rec),
                            "light_shape_source direct refused");
                }

                Harness hr; setup(hr);
                State sr{hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15};
                sr.load(base);
                sr.push(0xc389bu, 0xc38a0u);
                auto no_ref = [](State &) { require(false, "unexpected ref"); };
                auto steps = [&](State &st, Word tgt, Word) {
                    if (tgt == 0xc3960u) {
                        require(halo2::native_shape_copy_detail::bridge(st, no_ref), "shape_copy ref failed");
                    } else if (tgt == 0xc39b0u) {
                        require(halo2::native_entry_shape_copy_detail::bridge(st, no_ref), "entry_shape_copy ref failed");
                    } else {
                        require(false, "unexpected child");
                    }
                };
                require(halo2::native_light_shape_source_detail::bridge(sr, no_ref, steps),
                        "light_shape_source ref failed");

                assert_equal("light_shape_source", sd.save(), sr.save(), hd.pc, hr.pc,
                             hd.bank.checkpoint(), hr.bank.checkpoint());
            }
        }
    }
    std::printf("PASS light_shape_source (240 def/entry x 4 kinds cases)\n");
}

void test_hostility_relation() {
    std::mt19937 rng(0x25bc70u);
    for (int method_i = 0; method_i < 2; ++method_i) {
        const Word method = method_i == 0 ? 0x25bc70u : 0x198680u;
        for (int i = 0; i < 150; ++i) {
            const Word sp = stack + 0x400u + (Word(rng() % 32u) * 4u);
            const Word a1 = (i % 4 == 0) ? 0x00010002u : (Word(rng()) & 0x00ff000fu);
            const Word a2 = (i % 4 == 0) ? 0x00020002u : (Word(rng()) & 0x00ff000fu);
            const std::uint16_t mask = (i % 3 == 0) ? 0u : std::uint16_t(rng());
            Abi base = make_abi(rng, sp);

            auto setup = [&](Harness &h) {
                h.init_services();
                h.mount_page(stack); h.mount_page(0x51d000u); h.mount_page(0x10500000u);
                h.put32(sp, 0x160a99u);
                h.put32(sp + 4u, a1);
                h.put32(sp + 8u, a2);
                h.put32(0x51df9cu, 0x10500000u);
                h.put16(0x10500002u, mask);
            };

            Harness hd; setup(hd);
            State sd{hd.bank, hd.empty_obs, hd.services, SourcePhysicsContactImage::TitleUpdate15};
            sd.load(base);
            {
                halo2::native_frame_hostility_relation::Scope<Harness> sc(hd.owner(), hd.services, hd);
                struct FakePort {
                    State &s;
                    std::array<Word, 8> &gp;
                    decltype(sd.flags) &flags;
                    Word *cursor;
                    void *trace{nullptr};
                } port{sd, sd.gp, sd.flags, &hd.pc};
                require(halo2::native_frame_hostility_relation::transfer_tail(port, method),
                        "hostility_relation direct refused");
            }

            Harness hr; setup(hr);
            State sr{hr.bank, hr.empty_obs, hr.services, SourcePhysicsContactImage::TitleUpdate15};
            sr.load(base);
            if (method == 0x25bc70u)
                halo2::native_hostility_children::default_relationship<true>(sr);
            else
                halo2::native_hostility_children::juggernaut_relationship<true>(sr);

            assert_equal("hostility_relation", sd.save(), sr.save(), hd.pc, hr.pc,
                         hd.bank.checkpoint(), hr.bank.checkpoint());
        }
    }
    std::printf("PASS hostility_relation (300 default + juggernaut cases)\n");
}
} // namespace

int main() try {
    test_resource_resident();
    test_object_position();
    test_root_point();
    test_light_shape_source();
    test_hostility_relation();
    std::printf("ALL WAVE 2 DIRECT TRANSFER TESTS PASSED\n");
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "FAILED: %s\n", e.what());
    return 1;
}
