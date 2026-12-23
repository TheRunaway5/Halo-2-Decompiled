// Differential + refusal + sanitizer test suite for Wave 14 native frame direct transfers:
//   1. native_frame_noop_ret0              (0x31d400, RET 0)
//   2. native_frame_dirty_islands_fast     (0x282c10, RET 0, pending==0 / running!=0 fast path + busy refusal)
//   3. native_frame_memory_pressure_fast   (0x1496f0, RET 0, draining!=0 & pressure<2 fast paths + pressure>=2 refusal)
//   4. native_frame_unit_weapon_ready      (0x106040 + 0x105950, RET 0, all barrel & def_field branches + refusal)
//   5. native_frame_player_is_active_alive (0x15b470 + 0x160570, RET 0, all flag/team/unit/lives branches + refusal)
//   6. native_frame_object_function_value  (0x11e490 + 0x1db800, RET 16, comp==-1 / all 3 symbols / unknown + refusal)
//   7. native_frame_camera_command_validate(0x175380 + 0x175300, RET 0, inactive & valid fast paths + invalid refusal)
//   8. native_frame_rotate_inverse_vector  (0x2e47b0, RET 8, 3x3 transpose vector rotation + refusal)
#include "physics/runtime/native_tu15_frame_direct_dispatch.hpp"
#include "physics/runtime/native_tu15_frame_noop_ret0_scope.hpp"
#include "physics/runtime/native_tu15_frame_dirty_islands_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_memory_pressure_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_weapon_ready_scope.hpp"
#include "physics/runtime/native_tu15_frame_player_is_active_alive_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_function_value_scope.hpp"
#include "physics/runtime/native_tu15_frame_camera_command_validate_scope.hpp"
#include "physics/runtime/native_tu15_frame_rotate_inverse_vector_scope.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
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
using Image = halo2::SourcePhysicsContactImage;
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

void assert_equal_abi(const char *tag, const Abi &ref, const Abi &dir, Word ref_pc, Word dir_pc,
                      const std::vector<std::byte> &ref_mem, const std::vector<std::byte> &dir_mem) {
    if (ref.gp != dir.gp) {
        std::fprintf(stderr, "FAIL %s: GP mismatch\n", tag);
        for (unsigned i = 0; i < 8; ++i)
            if (ref.gp[i] != dir.gp[i])
                std::fprintf(stderr, "  gp[%u]: ref=0x%08x dir=0x%08x\n", i, ref.gp[i], dir.gp[i]);
        std::exit(1);
    }
    if ((ref.eflags & 0x8d5u) != (dir.eflags & 0x8d5u)) {
        std::fprintf(stderr, "FAIL %s: EFLAGS mismatch ref=0x%x dir=0x%x\n", tag, ref.eflags, dir.eflags);
        std::exit(1);
    }
    if (ref.xmm != dir.xmm) {
        std::fprintf(stderr, "FAIL %s: XMM mismatch\n", tag);
        for (unsigned i = 0; i < 8; ++i)
            if (ref.xmm[i] != dir.xmm[i])
                std::fprintf(stderr, "  xmm[%u] differs\n", i);
        std::exit(1);
    }
    if (ref.x87_depth != dir.x87_depth || ref.x87_status != dir.x87_status) {
        std::fprintf(stderr, "FAIL %s: x87 mismatch depth %u/%u status 0x%x/0x%x\n",
                     tag, ref.x87_depth, dir.x87_depth, ref.x87_status, dir.x87_status);
        std::exit(1);
    }
    if (ref_pc != dir_pc) {
        std::fprintf(stderr, "FAIL %s: cursor mismatch ref=0x%x dir=0x%x\n", tag, ref_pc, dir_pc);
        std::exit(1);
    }
    if (ref_mem != dir_mem) {
        std::fprintf(stderr, "FAIL %s: memory mismatch\n", tag);
        std::exit(1);
    }
}

std::vector<std::byte> snap(const SourceRuntimeMemory &bank, Word addr, std::size_t n) {
    std::vector<std::byte> out(n);
    bank.read(addr, out);
    return out;
}

template<class ScopeT, class RefFn>
void run_diff(const char *tag, Word target, Word site, Word resume, Harness &h, const Abi &in,
              Word watch_base, std::size_t watch_len, RefFn ref_fn) {
    const auto init_stack = snap(h.bank, stack, 0x1000u);
    const auto init_watch = watch_len ? snap(h.bank, watch_base, watch_len) : std::vector<std::byte>{};

    h.pc = 0xdeadbeefu;
    State s_ref(h.bank, h.empty_obs, h.services, Image::TitleUpdate15);
    s_ref.load(in);
    s_ref.push(site, resume);
    ref_fn(s_ref);
    const Abi out_ref = s_ref.save();
    const Word pc_ref = h.pc;
    auto mem_ref = snap(h.bank, stack, 0x1000u);
    if (watch_len) {
        auto w_ref = snap(h.bank, watch_base, watch_len);
        mem_ref.insert(mem_ref.end(), w_ref.begin(), w_ref.end());
    }

    h.bank.write(stack, init_stack);
    if (watch_len) h.bank.write(watch_base, init_watch);

    h.pc = 0xdeadbeefu;
    State s_dir(h.bank, h.empty_obs, h.services, Image::TitleUpdate15);
    s_dir.load(in);
    MockPort port{s_dir, s_dir.gp, s_dir.flags, &h.pc, nullptr};
    ScopeT scope(h.owner(), h.services, h);
    if (!halo2::native_frame_direct_dispatch::try_port(port, site, resume, target)) {
        std::fprintf(stderr, "FAIL %s: expected direct transfer admission for 0x%x\n", tag, target);
        std::exit(1);
    }
    s_dir.gp = port.gp;
    s_dir.flags = port.flags;
    const Abi out_dir = s_dir.save();
    const Word pc_dir = h.pc;
    auto mem_dir = snap(h.bank, stack, 0x1000u);
    if (watch_len) {
        auto w_dir = snap(h.bank, watch_base, watch_len);
        mem_dir.insert(mem_dir.end(), w_dir.begin(), w_dir.end());
    }

    assert_equal_abi(tag, out_ref, out_dir, pc_ref, pc_dir, mem_ref, mem_dir);

    h.bank.write(stack, init_stack);
    if (watch_len) h.bank.write(watch_base, init_watch);
}

template<class ScopeT>
void assert_refusal(const char *tag, Word target, Word site, Word resume, Harness &h, const Abi &in,
                    Word watch_base, std::size_t watch_len) {
    const auto init_stack = snap(h.bank, stack, 0x1000u);
    const auto init_watch = watch_len ? snap(h.bank, watch_base, watch_len) : std::vector<std::byte>{};
    h.pc = 0x11223344u;
    State s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15);
    s.load(in);
    const Abi before = s.save();
    MockPort port{s, s.gp, s.flags, &h.pc, nullptr};
    ScopeT scope(h.owner(), h.services, h);
    if (halo2::native_frame_direct_dispatch::try_port(port, site, resume, target)) {
        std::fprintf(stderr, "FAIL %s: expected refusal for 0x%x\n", tag, target);
        std::exit(1);
    }
    const Abi after = s.save();
    auto after_stack = snap(h.bank, stack, 0x1000u);
    auto after_watch = watch_len ? snap(h.bank, watch_base, watch_len) : std::vector<std::byte>{};
    if (before.gp != after.gp || before.eflags != after.eflags || before.xmm != after.xmm ||
        before.x87_depth != after.x87_depth || h.pc != 0x11223344u ||
        init_stack != after_stack || init_watch != after_watch) {
        std::fprintf(stderr, "FAIL %s: refusal mutated state!\n", tag);
        std::exit(1);
    }
}

// Reference TU1.5 bodies
void ref_31d400(State &s) {
    if (s.services.instruction) s.services.instruction(0x31d400u);
    s.pop();
    s.gp[4] += 0u;
}

void ref_282c10_fast(State &s) {
    if (s.services.instruction) s.services.instruction(0x282c10u);
    s.set(0, r(s.memory, 0x56dfccu, 1), 1, 0);
    s.gp[4] = s.flags.minus(s.gp[4], 0x424u, 4);
    s.flags.logic(s.reg(0, 1, 0), 1);
    if (!s.flags.zf) {
        if (s.services.instruction) s.services.instruction(0x282c23u);
        s.set(0, r(s.memory, 0x48b873u, 1), 1, 0);
        s.flags.logic(s.reg(0, 1, 0), 1);
    }
    s.gp[4] = s.flags.plus(s.gp[4], 0x424u, 4);
    if (s.services.instruction) s.services.instruction(0x282fc9u);
    s.pop();
}

void ref_2335b0(State &s) {
    if (s.services.instruction) s.services.instruction(0x2335b0u);
    s.push(0x2335b0u, s.gp[6]);
    s.gp[1] = s.flags.logic(0u, 4);
    s.gp[0] = s.flags.plus(s.gp[0], 0xf0384u, 4);
    s.gp[2] = 0x10u;
    do {
        s.gp[6] = r(s.memory, s.gp[0], 4);
        s.gp[6] = s.flags.minus(s.gp[6], r(s.memory, s.gp[0] + 0x44u, 4), 4);
        s.gp[6] = s.flags.product(s.gp[6], r(s.memory, s.gp[0] + 0xfff0fd24u, 4));
        s.gp[1] = s.flags.plus(s.gp[1], s.gp[6], 4);
        s.gp[0] = s.flags.minus(s.gp[0], 4u, 4);
        s.gp[2] = s.flags.increment(s.gp[2], 4, true);
    } while (!s.flags.zf);
    s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], si(s.gp[1]));
    s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a134u, 4))));
    s.gp[6] = s.pop();
    if (s.services.instruction) s.services.instruction(0x2335e1u);
    s.pop();
}

void ref_149ad0(State &s) {
    if (s.services.instruction) s.services.instruction(0x149ad0u);
    s.gp[0] = r(s.memory, 0x486074u, 4);
    s.push(0x149ad5u, s.gp[3]);
    s.push(0x149ad6u, s.gp[7]);
    s.gp[7] = s.flags.logic(0u, 4);
    s.flags.logic(s.gp[0], 4);
    if (!s.flags.zf) {
        s.gp[1] = r(s.memory, s.gp[0] + 0x20u, 4);
        s.flags.logic(s.gp[1], 4);
        if (!s.flags.zf && (s.flags.sf == s.flags.of)) s.gp[7] = 3u;
    }
    s.gp[0] = r(s.memory, 0x486070u, 4);
    s.gp[3] = s.flags.logic(0u, 4);
    s.flags.logic(s.gp[0], 4);
    if (!s.flags.zf) {
        s.gp[1] = r(s.memory, s.gp[0] + 0x20u, 4);
        s.flags.logic(s.gp[1], 4);
        if (!s.flags.zf && (s.flags.sf == s.flags.of)) s.gp[3] = 3u;
    }
    s.gp[0] = r(s.memory, 0x48606cu, 4);
    s.flags.logic(s.gp[0], 4);
    if (s.flags.zf) {
        s.gp[0] = s.flags.logic(0u, 4);
    } else {
        s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], si(r(s.memory, s.gp[0] + 0xf0340u, 4)));
        s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a144u, 4))));
        s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x456910u, 4)));
        s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
        s.push(0x149b24u, s.gp[6]);
        s.gp[6] = 3u;
        if (!s.flags.cf && !s.flags.zf) {
            s.push(0x149b2cu, 0x149b31u);
            ref_2335b0(s);
            s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x46a140u, 4)));
            s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
            if (!s.flags.cf && !s.flags.zf) {
                s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x46a13cu, 4)));
                s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                s.gp[6] = 2u;
                if (!s.flags.cf && !s.flags.zf) {
                    s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x46a138u, 4)));
                    s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                    s.gp[6] = 1u;
                    if (!s.flags.cf && !s.flags.zf) s.gp[6] = s.flags.logic(0u, 4);
                }
            }
        }
        s.gp[0] = s.gp[6];
        s.gp[6] = s.pop();
    }
    s.flags.minus(s.gp[0], s.gp[7], 4);
    s.gp[1] = s.gp[0];
    if (s.flags.zf || (s.flags.sf != s.flags.of)) s.gp[1] = s.gp[7];
    s.flags.minus(s.gp[3], s.gp[1], 4);
    if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
        s.gp[7] = s.pop();
        s.gp[0] = s.gp[3];
        s.gp[3] = s.pop();
        s.pop();
        return;
    }
    s.flags.minus(s.gp[0], s.gp[7], 4);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) s.gp[0] = s.gp[7];
    s.gp[7] = s.pop();
    s.gp[3] = s.pop();
    s.pop();
}

void ref_1496f0_fast(State &s) {
    if (s.services.instruction) s.services.instruction(0x1496f0u);
    s.set(0, r(s.memory, 0x48b873u, 1), 1, 0);
    s.gp[4] = s.flags.minus(s.gp[4], 0x18u, 4);
    s.flags.logic(s.reg(0, 1, 0), 1);
    if (s.flags.zf) {
        s.push(0x149700u, s.gp[3]);
        s.push(0x149701u, s.gp[5]);
        s.push(0x149702u, s.gp[6]);
        s.push(0x149703u, s.gp[7]);
        s.push(0x149704u, 0x149709u);
        ref_149ad0(s);
        s.gp[6] = r(s.memory, 0x486058u, 4);
        s.gp[7] = s.gp[0];
        w(s.memory, s.observe, 0x149711u, 0x48b873u, 1, 1u);
        w(s.memory, s.observe, 0x149718u, s.gp[4] + 0x18u, 4, 0u);
        s.flags.minus(s.gp[7], 2u, 4);
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        w(s.memory, s.observe, 0x14988cu, 0x48b873u, 1, 0u);
        s.gp[3] = s.pop();
    }
    s.gp[4] = s.flags.plus(s.gp[4], 0x18u, 4);
    if (s.services.instruction) s.services.instruction(0x149897u);
    s.pop();
}

void ref_105950(State &s) {
    s.gp[1] = r(s.memory, 0x4ecbd0u, 4);
    s.gp[2] = r(s.memory, s.gp[1] + 0x44u, 4);
    s.gp[1] = r(s.memory, 0x4f0414u, 4);
    s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
    s.gp[0] = s.gp[0] + s.gp[0] * 2u;
    s.push(0x105967u, s.gp[6]);
    s.gp[6] = r(s.memory, s.gp[2] + s.gp[0] * 4u + 8u, 4);
    s.gp[0] = r(s.memory, s.gp[6], 4);
    s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
    s.gp[0] = s.flags.shift(s.gp[0], 4u, 4);
    s.gp[2] = r(s.memory, s.gp[0] + s.gp[1] + 8u, 4);
    s.push(0x10597au, s.gp[7]);
    s.gp[7] = r(s.memory, s.gp[2] + 0x2c0u, 4);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.gp[1] = s.flags.logic(0u, 4);
    s.flags.logic(s.gp[7], 4);
    if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
        for (;;) {
            s.flags.minus(s.gp[3], 0xffffffffu, 4);
            bool ok = s.flags.zf;
            if (!ok) {
                s.flags.minus(s.gp[3], s.gp[1], 4);
                ok = s.flags.zf;
            }
            if (ok) {
                s.gp[2] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(s.gp[1])));
                s.gp[2] = s.flags.shift(s.gp[2], 4u, 4);
                s.gp[2] = static_cast<Word>(static_cast<std::int32_t>(
                    static_cast<std::int16_t>(r(s.memory, 0x224u + s.gp[2] + s.gp[6], 2))));
                s.flags.logic(s.gp[2], 4);
                if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
                    s.flags.minus(s.gp[2], 6u, 4);
                    if (s.flags.zf || (s.flags.sf != s.flags.of)) {
                        s.set(0, 1u, 1, 0);
                        break;
                    }
                }
            }
            s.gp[1] = s.flags.increment(s.gp[1], 4, false);
            s.flags.minus(s.gp[1], s.gp[7], 4);
            if (s.flags.sf == s.flags.of) break;
        }
    }
    s.gp[7] = s.pop();
    s.gp[6] = s.pop();
    s.pop();
}

void ref_106040(State &s) {
    s.gp[2] = r(s.memory, 0x4ecbd0u, 4);
    s.gp[2] = r(s.memory, s.gp[2] + 0x44u, 4);
    s.gp[1] = s.flags.logic(s.gp[0] & 0xffffu, 4);
    s.gp[1] = s.gp[1] + s.gp[1] * 2u;
    s.gp[1] = r(s.memory, s.gp[2] + s.gp[1] * 4u + 8u, 4);
    s.gp[2] = r(s.memory, s.gp[1], 4);
    s.gp[1] = r(s.memory, 0x4f0414u, 4);
    s.push(0x106060u, s.gp[3]);
    s.push(0x106061u, s.gp[6]);
    s.gp[2] = s.flags.logic(s.gp[2] & 0xffffu, 4);
    s.gp[2] = s.flags.shift(s.gp[2], 4u, 4);
    s.push(0x10606bu, s.gp[7]);
    s.gp[7] = r(s.memory, s.gp[2] + s.gp[1] + 8u, 4);
    s.gp[3] = s.flags.logic(s.gp[3] | 0xffffffffu, 4);
    s.gp[6] = s.flags.logic(s.gp[6] | 0xffffffffu, 4);
    s.push(0x106076u, 0x10607bu);
    ref_105950(s);
    s.flags.logic(s.reg(0, 1, 0), 1);
    if (s.flags.zf) {
        s.gp[2] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(r(s.memory, s.gp[7] + 0x1feu, 2))));
        s.gp[2] = s.flags.increment(s.gp[2], 4, true);
        s.gp[0] = s.flags.logic(0u, 4);
        s.flags.minus(s.gp[2], 0xffffffffu, 4);
        s.set(0, !s.flags.zf ? 1u : 0u, 1, 0);
        s.gp[0] = s.flags.increment(s.gp[0], 4, true);
        s.gp[6] = s.gp[0];
    }
    s.gp[0] = s.flags.logic(0u, 4);
    s.gp[7] = s.pop();
    s.flags.minus(s.reg(6, 2, 0), 0xffffffffu, 2);
    s.gp[6] = s.pop();
    s.set(0, !s.flags.zf ? 1u : 0u, 1, 0);
    s.gp[3] = s.pop();
    if (s.services.instruction) s.services.instruction(0x10609eu);
    s.pop();
}

void ref_160570(State &s) {
    s.gp[2] = r(s.memory, 0x4f3218u, 4);
    s.push(0x160576u, s.gp[6]);
    s.gp[6] = r(s.memory, s.gp[2] + 0x1b8u, 4);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.flags.logic(s.gp[6], 4);
    if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
        s.gp[2] = r(s.memory, 0x4f54f4u, 4);
        s.gp[6] = r(s.memory, s.gp[2] + 0x44u, 4);
        s.gp[1] = s.flags.logic(s.gp[1] & 0xffffu, 4);
        s.gp[1] = s.flags.product(s.gp[1], 0x21cu);
        s.gp[2] = r(s.memory, s.gp[1] + s.gp[6] + 0x2cu, 4);
        s.gp[1] = s.flags.plus(s.gp[1], s.gp[6], 4);
        s.flags.minus(s.gp[2], 0xffffffffu, 4);
        if (s.flags.zf) {
            s.flags.minus(r(s.memory, s.gp[1] + 0x1acu, 2), 0u, 2);
            if (s.flags.zf) s.set(0, 1u, 1, 0);
        }
    }
    s.gp[6] = s.pop();
    s.pop();
}

void ref_15b470(State &s) {
    s.gp[1] = r(s.memory, 0x4f54f4u, 4);
    s.gp[2] = r(s.memory, s.gp[1] + 0x44u, 4);
    s.gp[0] = s.flags.logic(s.gp[6] & 0xffffu, 4);
    s.gp[0] = s.flags.product(s.gp[0], 0x21cu);
    s.gp[0] = s.flags.plus(s.gp[0], s.gp[2], 4);
    s.set(2, r(s.memory, s.gp[0] + 2u, 2), 2, 0);
    s.push(0x15b48cu, s.gp[3]);
    s.set(3, s.flags.logic(0u, 1), 1, 0);
    s.flags.logic(s.reg(2, 1, 0) & 1u, 1);
    if (s.flags.zf) goto L15b4bf;
    s.flags.logic(s.reg(2, 1, 0) & 2u, 1);
    if (!s.flags.zf) goto L15b4bf;
    s.gp[1] = s.flags.logic(s.gp[1] | 0xffffffffu, 4);
    s.flags.minus(r(s.memory, s.gp[0] + 0xc0u, 1), s.reg(1, 1, 0), 1);
    if (s.flags.zf) goto L15b4bf;
    s.flags.minus(r(s.memory, s.gp[0] + 0x2cu, 4), s.gp[1], 4);
    if (s.flags.zf) goto L15b4ad;
    s.set(0, 1u, 1, 0);
    s.gp[3] = s.pop();
    if (s.services.instruction) s.services.instruction(0x15b4acu);
    s.pop();
    return;
L15b4ad:
    s.flags.logic(s.reg(2, 1, 8) & 0x40u, 1);
    if (!s.flags.zf) goto L15b4bf;
    s.gp[1] = s.gp[6];
    s.push(0x15b4b4u, 0x15b4b9u);
    ref_160570(s);
    s.flags.logic(s.reg(0, 1, 0), 1);
    s.set(0, 1u, 1, 0);
    if (s.flags.zf) goto L15b4c1;
L15b4bf:
    s.set(0, s.reg(3, 1, 0), 1, 0);
L15b4c1:
    s.gp[3] = s.pop();
    if (s.services.instruction) s.services.instruction(0x15b4c2u);
    s.pop();
}

void ref_11e490(State &s) {
    if (!halo2::native_map_world_property_owner_detail::bridge_caller<false>(
            s, [](auto &child) { halo2::native_map_world_property_owner_detail::bridge_query<false>(child); }))
        std::abort();
    if (s.services.instruction) s.services.instruction(0x11e4e9u);
}

void ref_2e47b0(State &s) {
    halo2::native_world_leaves_detail::Publication pub{s.immutable_cursor.cursor->position};
    halo2::native_world_leaves_detail::Port<State> port(s, pub, nullptr);
    halo2::native_world_leaves_detail::kernel_2e47b0(port);
}

void ref_175380_valid(State &s) {
    s.push(0x175380u, s.gp[3]);
    s.gp[3] = s.gp[0];
    s.push(0x175383u, 0x175388u);
    s.flags.logic(s.gp[3], 4);
    s.flags.logic(r(s.memory, s.gp[3], 1) & 1u, 1);
    if (!s.flags.zf) {
        s.push(0x175309u, s.gp[6]);
        s.push(0x17530au, s.gp[7]);
        s.gp[7] = s.gp[3] + 0x38u;
        s.gp[6] = s.gp[3] + 0x2cu;
        s.push(0x175311u, 0x175316u);
        // b1720
        {
            s.gp[4] = s.flags.minus(s.gp[4], 8u, 4);
            s.xmm[2] = _mm_set_ss(f(r(s.memory, s.gp[6] + 4u, 4)));
            s.xmm[1] = _mm_set_ss(f(r(s.memory, s.gp[6] + 8u, 4)));
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[6], 4)));
            s.xmm[3] = _mm_mul_ss(s.xmm[2], s.xmm[2]);
            s.xmm[0] = _mm_mul_ss(s.xmm[0], s.xmm[0]);
            s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[3]);
            s.xmm[2] = _mm_mul_ss(s.xmm[1], s.xmm[1]);
            s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[2]);
            s.xmm[0] = _mm_sub_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4))));
            w(s.memory, s.observe, 0xb1753u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.gp[0] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
            s.flags.minus(s.gp[0], 0x7f800000u, 4);
            w(s.memory, s.observe, 0xb1765u, s.gp[4] + 4u, 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.fp.push(ext(f(r(s.memory, s.gp[4] + 4u, 4)))); s.fp.status &= ~0x200u;
            s.fp.st(0) = std::fabs(s.fp.st(0)); s.fp.status &= ~0x200u;
            s.fp.push(ext(f(r(s.memory, 0x46a180u, 4)))); s.fp.status &= ~0x200u;
            s.compare_and_pop(s.fp.st(1)); s.fp.status &= ~0x200u; s.fp.pop();
            s.gp[0] = s.gp[7];
            s.push(0xb1781u, 0xb1786u);
            // aa200
            {
                s.gp[4] = s.flags.minus(s.gp[4], 8u, 4);
                s.xmm[2] = _mm_set_ss(f(r(s.memory, s.gp[0] + 4u, 4)));
                s.xmm[1] = _mm_set_ss(f(r(s.memory, s.gp[0] + 8u, 4)));
                s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0], 4)));
                s.xmm[3] = _mm_mul_ss(s.xmm[2], s.xmm[2]);
                s.xmm[0] = _mm_mul_ss(s.xmm[0], s.xmm[0]);
                s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[3]);
                s.xmm[2] = _mm_mul_ss(s.xmm[1], s.xmm[1]);
                s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[2]);
                s.xmm[0] = _mm_sub_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4))));
                w(s.memory, s.observe, 0xaa233u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
                s.gp[0] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
                s.flags.minus(s.gp[0], 0x7f800000u, 4);
                w(s.memory, s.observe, 0xaa245u, s.gp[4] + 4u, 4, u(_mm_cvtss_f32(s.xmm[0])));
                s.fp.push(ext(f(r(s.memory, s.gp[4] + 4u, 4)))); s.fp.status &= ~0x200u;
                s.fp.st(0) = std::fabs(s.fp.st(0)); s.fp.status &= ~0x200u;
                s.fp.push(ext(f(r(s.memory, 0x46a180u, 4)))); s.fp.status &= ~0x200u;
                s.compare_and_pop(s.fp.st(1)); s.fp.status &= ~0x200u; s.fp.pop();
                s.gp[0] = 1u;
                s.gp[4] = s.flags.plus(s.gp[4], 8u, 4);
                s.pop();
            }
            s.flags.logic(s.reg(0, 1, 0), 1);
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[7] + 8u, 4)));
            s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, s.gp[6] + 8u, 4))));
            s.xmm[1] = _mm_set_ss(f(r(s.memory, s.gp[7] + 4u, 4)));
            s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, s.gp[6] + 4u, 4))));
            s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[1]);
            s.xmm[1] = _mm_set_ss(f(r(s.memory, s.gp[6], 4)));
            s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, s.gp[7], 4))));
            s.push(0xb17aau, 0u);
            s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[1]);
            s.push(0xb17b0u, 0xb17b5u);
            // aa270
            {
                s.push(0xaa270u, s.gp[1]);
                s.xmm[0] = _mm_sub_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, s.gp[4] + 8u, 4))));
                w(s.memory, s.observe, 0xaa277u, s.gp[4] + 8u, 4, u(_mm_cvtss_f32(s.xmm[0])));
                s.gp[0] = s.flags.logic(r(s.memory, s.gp[4] + 8u, 4) & 0x7f800000u, 4);
                s.flags.minus(s.gp[0], 0x7f800000u, 4);
                w(s.memory, s.observe, 0xaa28bu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
                s.fp.push(ext(f(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
                s.fp.st(0) = std::fabs(s.fp.st(0)); s.fp.status &= ~0x200u;
                s.fp.push(ext(f(r(s.memory, 0x46a180u, 4)))); s.fp.status &= ~0x200u;
                s.compare_and_pop(s.fp.st(1)); s.fp.status &= ~0x200u; s.fp.pop();
                s.gp[0] = 1u;
                s.gp[1] = s.pop();
                s.pop();
                s.gp[4] += 4u;
            }
            s.flags.logic(s.reg(0, 1, 0), 1);
            s.gp[0] = 1u;
            s.gp[4] = s.flags.plus(s.gp[4], 8u, 4);
            s.pop();
        }
        s.flags.logic(s.reg(0, 1, 0), 1);
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        auto check_pos = [&](Word off, Word ret_pc) {
            s.gp[0] = s.gp[3] + off;
            s.push(ret_pc - 5u, ret_pc);
            s.push(0x1751b0u, s.gp[1]);
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0], 4)));
            w(s.memory, s.observe, 0x1751b5u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.gp[1] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
            s.flags.minus(s.gp[1], 0x7f800000u, 4);
            s.xmm[2] = _mm_set_ss(f(r(s.memory, 0x44ea9cu, 4)));
            s.flags.scalar_compare(s.xmm[0], s.xmm[2], false);
            s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x44eaa0u, 4)));
            s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0] + 4u, 4)));
            w(s.memory, s.observe, 0x1751eau, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.gp[2] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
            s.flags.minus(s.gp[2], 0x7f800000u, 4);
            s.flags.scalar_compare(s.xmm[0], s.xmm[2], false);
            s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0] + 8u, 4)));
            w(s.memory, s.observe, 0x17520fu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.gp[0] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
            s.flags.minus(s.gp[0], 0x7f800000u, 4);
            s.flags.scalar_compare(s.xmm[0], s.xmm[2], false);
            s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
            s.set(0, 1u, 1, 0);
            s.gp[1] = s.pop();
            s.pop();
            s.flags.logic(s.reg(0, 1, 0), 1);
        };
        check_pos(4u, 0x175324u);
        check_pos(0x10u, 0x175330u);
        s.gp[0] = s.gp[3] + 0x44u;
        s.push(0x175337u, 0x17533cu);
        {
            s.push(0xb16c0u, s.gp[1]);
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0], 4)));
            w(s.memory, s.observe, 0xb16c5u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.gp[1] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
            s.flags.minus(s.gp[1], 0x7f800000u, 4);
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0] + 4u, 4)));
            w(s.memory, s.observe, 0xb16e0u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.gp[2] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
            s.flags.minus(s.gp[2], 0x7f800000u, 4);
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0] + 8u, 4)));
            w(s.memory, s.observe, 0xb16fbu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.gp[0] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
            s.flags.minus(s.gp[0], 0x7f800000u, 4);
            s.gp[0] = 1u;
            s.gp[1] = s.pop();
            s.pop();
        }
        s.flags.logic(s.reg(0, 1, 0), 1);
        auto check_s = [&](Word off, Word ret_pc, Word sw, Word lo, Word hi) {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[3] + off, 4)));
            s.push(ret_pc - 5u, ret_pc);
            s.push(sw - 1u, s.gp[1]);
            w(s.memory, s.observe, sw, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.gp[0] = s.flags.logic(r(s.memory, s.gp[4], 4) & 0x7f800000u, 4);
            s.flags.minus(s.gp[0], 0x7f800000u, 4);
            s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, lo, 4))), false);
            s.xmm[1] = _mm_set_ss(f(r(s.memory, hi, 4)));
            s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
            s.set(0, 1u, 1, 0);
            s.gp[1] = s.pop();
            s.pop();
            s.flags.logic(s.reg(0, 1, 0), 1);
        };
        check_s(0x24u, 0x17534au, 0x175281u, 0x46a0e8u, 0x55d6f0u);
        check_s(0x28u, 0x175358u, 0x175241u, 0x55d6e8u, 0x55d6ecu);
        check_s(0x88u, 0x175369u, 0x1752c1u, 0x46a0e8u, 0x44eaacu);
    }
    s.set(0, 1u, 1, 0);
    s.pop();
    s.flags.logic(s.reg(0, 1, 0), 1);
    s.gp[3] = s.pop();
    if (s.services.instruction) s.services.instruction(0x175526u);
    s.pop();
}

} // namespace

int main() {
    std::mt19937 rng(0x20261223u);
    Harness h;
    h.mount_page(stack, 0x1000u);
    h.mount_page(0x44e000u, 0x1000u);
    h.mount_page(0x456000u, 0x1000u);
    h.mount_page(0x46a000u, 0x1000u);
    h.mount_page(0x486000u, 0x1000u);
    h.mount_page(0x48b000u, 0x1000u);
    h.mount_page(0x4ec000u, 0x1000u);
    h.mount_page(0x4f0000u, 0x1000u);
    h.mount_page(0x4f3000u, 0x1000u);
    h.mount_page(0x4f5000u, 0x1000u);
    h.mount_page(0x52b000u, 0x1000u);
    h.mount_page(0x55d000u, 0x1000u);
    h.mount_page(0x56d000u, 0x1000u);
    constexpr Word kHeap = 0x580000u;
    h.mount_page(kHeap, 0x10000u);
    constexpr Word kPoolC = 0x600000u;
    h.mount_page(kPoolC, 0x1000u);
    h.mount_page(kPoolC + 0xf0000u, 0x1000u);
    h.init_services();

    // Constants
    h.putf(0x46a0c4u, 1.0f / 255.0f);
    h.putf(0x46a0d0u, 1.0f);
    h.putf(0x46a0e8u, 0.0f);
    h.putf(0x46a180u, 0.001f);
    h.putf(0x44ea9cu, -50000.0f);
    h.putf(0x44eaa0u, 50000.0f);
    h.putf(0x44eaacu, 100.0f);
    h.putf(0x55d6e8u, 0.01f);
    h.putf(0x55d6ecu, 3.14f);
    h.putf(0x55d6f0u, 50.0f);
    h.putf(0x46a144u, 0.0001f);
    h.putf(0x456910u, 0.9f);
    h.putf(0x46a134u, 0.0001f);
    h.putf(0x46a140u, 0.85f);
    h.putf(0x46a13cu, 0.75f);
    h.putf(0x46a138u, 0.50f);

    // Object / tag / player / component tables
    constexpr Word kObjHdr  = kHeap + 0x0000u;
    constexpr Word kObjData = kHeap + 0x0100u;
    constexpr Word kObjPool = kHeap + 0x1000u;
    constexpr Word kTags    = kHeap + 0x4000u;
    constexpr Word kDefs    = kHeap + 0x5000u;
    constexpr Word kPlrHdr  = kHeap + 0x8000u;
    constexpr Word kPlrData = kHeap + 0x8100u;
    constexpr Word kGameOpt = kHeap + 0x9000u;
    constexpr Word kCmpHdr  = kHeap + 0xa000u;
    constexpr Word kCmpData = kHeap + 0xa100u;
    constexpr Word kWork    = kHeap + 0xd000u;
    h.put32(0x4ecbd0u, kObjHdr);
    h.put32(kObjHdr + 0x44u, kObjData);
    h.put32(0x4f0414u, kTags);
    h.put32(0x4f54f4u, kPlrHdr);
    h.put32(kPlrHdr + 0x44u, kPlrData);
    h.put32(0x4f3218u, kGameOpt);
    h.put32(0x52be5cu, kCmpHdr);
    h.put32(kCmpHdr + 0x44u, kCmpData);
    for (Word i = 0; i < 8u; ++i) {
        h.put32(kObjData + i * 12u + 8u, kObjPool + i * 0x400u);
        h.put32(kTags + i * 16u + 8u, kDefs + i * 0x400u);
    }

    int diff_count = 0, ref_count = 0;

    // 1. native_frame_noop_ret0 (0x31d400)
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        Abi in = make_abi(rng, stack + 0x400u);
        run_diff<halo2::native_frame_noop_ret0::Scope<Harness>>(
            "noop_ret0", 0x31d400u, 0x15ed2cu, 0x15ed2fu, h, in, 0, 0, ref_31d400);
        ++diff_count;
    }

    // 2. native_frame_dirty_islands_fast (0x282c10)
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        const bool pending = (i % 2 != 0);
        h.put8(0x56dfccu, pending ? 1u : 0u);
        h.put8(0x48b873u, pending ? 1u : 0u);
        Abi in = make_abi(rng, stack + 0x400u);
        run_diff<halo2::native_frame_dirty_islands_fast::Scope<Harness>>(
            "dirty_islands_fast", 0x282c10u, 0xba7c8u, 0xba7cdu, h, in, 0, 0, ref_282c10_fast);
        ++diff_count;
    }

    // 3. native_frame_memory_pressure_fast (0x1496f0)
    constexpr Word kPA = kWork + 0x100u;
    constexpr Word kPB = kWork + 0x200u;
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        const int mode = i % 5;
        h.put8(0x48b873u, mode == 0 ? 1u : 0u);
        h.put32(0x486058u, rng());
        h.put32(0x486074u, mode == 1 ? 0u : kPA);
        h.put32(kPA + 0x20u, 0u);
        h.put32(0x486070u, mode == 2 ? 0u : kPB);
        h.put32(kPB + 0x20u, 0u);
        if (mode == 3) {
            h.put32(0x48606cu, 0u);
        } else {
            h.put32(0x48606cu, kPoolC);
            h.put32(kPoolC + 0xf0340u, rng() % 1000u);
            for (Word k = 0; k < 16u; ++k) {
                const Word cur = kPoolC + 0xf0384u - k * 4u;
                h.put32(cur, 100u + (rng() % 20u));
                h.put32(cur + 0x44u, 90u + (rng() % 10u));
                h.put32(cur + 0xfff0fd24u, (mode == 4) ? 20u : 2u);
            }
        }
        Abi in = make_abi(rng, stack + 0x600u);
        run_diff<halo2::native_frame_memory_pressure_fast::Scope<Harness>>(
            "memory_pressure_fast", 0x1496f0u, 0xba7bcu, 0xba7c1u, h, in, 0x48b873u, 1u, ref_1496f0_fast);
        ++diff_count;
    }

    // 4. native_frame_unit_weapon_ready (0x106040)
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        const Word idx = rng() % 8u;
        const Word tidx = rng() % 8u;
        const Word obj = kObjPool + idx * 0x400u;
        const Word def = kDefs + tidx * 0x400u;
        h.put32(obj, (rng() & 0xffff0000u) | tidx);
        const std::int32_t barrels = (i % 6 == 0) ? 0 : (1 + int(rng() % 4u));
        h.put32(def + 0x2c0u, Word(barrels));
        for (int b = 0; b < barrels; ++b) {
            const std::int16_t st = (rng() % 4u == 0u) ? std::int16_t(1 + (rng() % 6u)) : std::int16_t(0);
            h.put16(obj + 0x224u + Word(b) * 16u, std::uint16_t(st));
        }
        const std::int16_t df = (i % 3 == 0) ? -1 : ((i % 3 == 1) ? 0 : 2);
        h.put16(def + 0x1feu, std::uint16_t(df));
        Abi in = make_abi(rng, stack + 0x400u);
        in.gp[0] = (rng() & 0xffff0000u) | idx;
        run_diff<halo2::native_frame_unit_weapon_ready::Scope<Harness>>(
            "unit_weapon_ready", 0x106040u, 0x245100u, 0x245105u, h, in, 0, 0, ref_106040);
        ++diff_count;
    }

    // 5. native_frame_player_is_active_alive (0x15b470)
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        const Word pidx = rng() % 4u;
        const Word ptr = kPlrData + pidx * 0x21cu;
        const int mode = i % 8;
        std::uint16_t fl = 1u;
        if (mode == 0) fl = 0u;
        else if (mode == 1) fl = 3u;
        else if (mode == 4) fl = 0x4001u;
        h.put16(ptr + 2u, fl);
        h.put8(ptr + 0xc0u, mode == 2 ? 0xffu : 1u);
        h.put32(ptr + 0x2cu, mode == 3 ? 0x12345678u : 0xffffffffu);
        h.put32(kGameOpt + 0x1b8u, mode == 5 ? 0u : 3u);
        h.put16(ptr + 0x1acu, mode == 6 ? 0u : 2u);
        Abi in = make_abi(rng, stack + 0x400u);
        in.gp[6] = (rng() & 0xffff0000u) | pidx;
        run_diff<halo2::native_frame_player_is_active_alive::Scope<Harness>>(
            "player_is_active_alive", 0x15b470u, 0x15eb00u, 0x15eb05u, h, in, 0, 0, ref_15b470);
        ++diff_count;
    }

    // 6. native_frame_object_function_value (0x11e490)
    constexpr Word kOutF = kWork + 0x300u;
    constexpr Word kOutB = kWork + 0x308u;
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        const Word idx = rng() % 8u;
        const Word obj = kObjPool + idx * 0x400u;
        const Word cidx = rng() % 4u;
        h.put32(obj + 0xb4u, (i % 5 == 0) ? 0xffffffffu : ((rng() & 0xffff0000u) | cidx));
        const Word cptr = kCmpData + ((cidx * 5u) << 5u);
        h.put32(cptr + 4u, rng());
        h.put8(cptr + 0x1au, std::uint8_t(rng()));
        h.put8(cptr + 0x1bu, std::uint8_t(rng()));
        static constexpr Word kSyms[]{0xa000693u, 0xd000691u, 0xd000692u, 0x12345678u};
        const Word sp = stack + 0x400u;
        h.put32(sp, (rng() & 0xffff0000u) | idx);
        h.put32(sp + 4u, kSyms[i % 4]);
        h.put32(sp + 8u, kOutF);
        h.put32(sp + 12u, kOutB);
        Abi in = make_abi(rng, sp);
        run_diff<halo2::native_frame_object_function_value::Scope<Harness>>(
            "object_function_value", 0x11e490u, 0x200100u, 0x200105u, h, in, kOutF, 12u, ref_11e490);
        ++diff_count;
    }

    // 7. native_frame_camera_command_validate (0x175380)
    constexpr Word kCmd = kWork + 0x400u;
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        h.put8(kCmd, (i % 4 == 0) ? 0u : 1u);
        std::uniform_real_distribution<float> ang(0.0f, 6.283185f);
        const float th = ang(rng);
        h.putf(kCmd + 0x2cu, std::cos(th)); h.putf(kCmd + 0x30u, std::sin(th)); h.putf(kCmd + 0x34u, 0.0f);
        h.putf(kCmd + 0x38u, 0.0f); h.putf(kCmd + 0x3cu, 0.0f); h.putf(kCmd + 0x40u, 1.0f);
        std::uniform_real_distribution<float> pos(-1000.0f, 1000.0f);
        for (Word off : {4u, 8u, 12u, 0x10u, 0x14u, 0x18u, 0x44u, 0x48u, 0x4cu})
            h.putf(kCmd + off, pos(rng));
        h.putf(kCmd + 0x24u, 5.0f);
        h.putf(kCmd + 0x28u, 1.2f);
        h.putf(kCmd + 0x88u, 0.5f);
        Abi in = make_abi(rng, stack + 0x400u);
        in.gp[0] = kCmd;
        run_diff<halo2::native_frame_camera_command_validate::Scope<Harness>>(
            "camera_command_validate", 0x175380u, 0x2453a8u, 0x2453adu, h, in, kCmd, 0x90u, ref_175380_valid);
        ++diff_count;
    }

    // 8. native_frame_rotate_inverse_vector (0x2e47b0)
    constexpr Word kRot = kWork + 0x600u;
    constexpr Word kVec = kWork + 0x640u;
    constexpr Word kOut = kWork + 0x660u;
    for (int i = 0; i < 250; ++i) {
        h.execution_depth = (i % 2 == 0) ? 1u : 2u;
        std::uniform_real_distribution<float> dist(-10.0f, 10.0f);
        for (Word k = 0; k < 12u; ++k) h.putf(kRot + k * 4u, dist(rng));
        for (Word k = 0; k < 4u; ++k) h.putf(kVec + k * 4u, dist(rng));
        const Word sp = stack + 0x400u;
        h.put32(sp, kRot);
        h.put32(sp + 4u, kVec);
        Abi in = make_abi(rng, sp);
        in.gp[1] = kOut;
        run_diff<halo2::native_frame_rotate_inverse_vector::Scope<Harness>>(
            "rotate_inverse_vector", 0x2e47b0u, 0x313fdfu, 0x313fe4u, h, in, kOut, 16u, ref_2e47b0);
        ++diff_count;
    }

    // Refusal tests (zero state/memory mutation on every decline)
    h.execution_depth = 1u;
    {
        Abi in = make_abi(rng, stack + 0x600u);

        // 0x282c10 busy (pending != 0 && running == 0)
        h.put8(0x56dfccu, 1u); h.put8(0x48b873u, 0u);
        assert_refusal<halo2::native_frame_dirty_islands_fast::Scope<Harness>>(
            "refusal_dirty_busy", 0x282c10u, 0xba7c8u, 0xba7cdu, h, in, 0x48b873u, 1u);
        ++ref_count;

        // 0x1496f0 high pressure (p_a->+0x20 > 0 -> level 3)
        h.put8(0x48b873u, 0u); h.put32(0x486074u, kPA); h.put32(kPA + 0x20u, 5u);
        assert_refusal<halo2::native_frame_memory_pressure_fast::Scope<Harness>>(
            "refusal_pressure_high", 0x1496f0u, 0xba7bcu, 0xba7c1u, h, in, 0x48b873u, 1u);
        ++ref_count;
        h.put32(kPA + 0x20u, 0u);

        // 0x175380 invalid camera command (NaN forward)
        h.put8(kCmd, 1u); h.putf(kCmd + 0x2cu, std::numeric_limits<float>::quiet_NaN());
        in.gp[0] = kCmd;
        assert_refusal<halo2::native_frame_camera_command_validate::Scope<Harness>>(
            "refusal_camera_invalid", 0x175380u, 0x2453a8u, 0x2453adu, h, in, kCmd, 0x90u);
        ++ref_count;

        // 0x175380 null cmd
        in.gp[0] = 0u;
        assert_refusal<halo2::native_frame_camera_command_validate::Scope<Harness>>(
            "refusal_camera_null", 0x175380u, 0x2453a8u, 0x2453adu, h, in, 0, 0);
        ++ref_count;

        // 0x175380 non-empty x87 stack
        Abi x87_in = make_abi(rng, stack + 0x400u);
        h.put8(kCmd, 0u);
        x87_in.gp[0] = kCmd; x87_in.x87_depth = 1; x87_in.x87[0] = 1.0L;
        assert_refusal<halo2::native_frame_camera_command_validate::Scope<Harness>>(
            "refusal_camera_x87", 0x175380u, 0x2453a8u, 0x2453adu, h, x87_in, kCmd, 0x90u);
        ++ref_count;

        // Depth 3 refusal
        h.execution_depth = 3u;
        assert_refusal<halo2::native_frame_noop_ret0::Scope<Harness>>(
            "refusal_depth3", 0x31d400u, 0x15ed2cu, 0x15ed2fu, h, in, 0, 0);
        ++ref_count;
        h.execution_depth = 1u;

        // Unmapped object in 0x106040
        in.gp[0] = 0xfffu;
        assert_refusal<halo2::native_frame_unit_weapon_ready::Scope<Harness>>(
            "refusal_unmapped_106040", 0x106040u, 0x245100u, 0x245105u, h, in, 0, 0);
        ++ref_count;

        // Unmapped player in 0x15b470
        in.gp[6] = 0xfffu;
        assert_refusal<halo2::native_frame_player_is_active_alive::Scope<Harness>>(
            "refusal_unmapped_15b470", 0x15b470u, 0x15eb00u, 0x15eb05u, h, in, 0, 0);
        ++ref_count;

        // Unmapped out pointer in 0x11e490
        h.put32(kObjPool + 0xb4u, 0u);
        h.put32(stack + 0x400u, 0u);
        h.put32(stack + 0x404u, 0xa000693u);
        h.put32(stack + 0x408u, 0x900000u);
        h.put32(stack + 0x40cu, kOutB);
        in.gp[4] = stack + 0x400u;
        assert_refusal<halo2::native_frame_object_function_value::Scope<Harness>>(
            "refusal_unmapped_11e490", 0x11e490u, 0x200100u, 0x200105u, h, in, 0, 0);
        ++ref_count;

        // Unmapped out vector in 0x2e47b0
        in.gp[1] = 0x900000u;
        assert_refusal<halo2::native_frame_rotate_inverse_vector::Scope<Harness>>(
            "refusal_unmapped_2e47b0", 0x2e47b0u, 0x313fdfu, 0x313fe4u, h, in, 0, 0);
        ++ref_count;
    }

    std::printf("PASS wave14 hot transfers (%d differential, %d refusal)\n", diff_count, ref_count);
    return 0;
}
