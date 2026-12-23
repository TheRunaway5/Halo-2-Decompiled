// Differential + refusal + sanitizer test suite for Wave 15 native frame direct transfers:
//   1. native_frame_return_twenty           (0x0adb50, RET 0)
//   2. native_frame_lens_resource           (0x13a030, RET 0, all branches + MCC guards 0xd5506/0x1185f3)
//   3. native_frame_page_stride             (0x1f3460, RET 0, all 6 switch cases + out-of-range refusal)
//   4. native_frame_vector3_length          (0x024570, RET 0, x87 sqrt(x^2+y^2+z^2) + deep x87 refusal)
//   5. native_frame_relative_transform      (0x2e4550, RET 8, transpose(R_a)*(R_b, t_b-t_a) + aliasing)
//   6. native_frame_unit_action_bitmask_fast(0x0e8d80, RET 4, empty/null-cb fast paths + non-null cb refusal)
#include "physics/runtime/native_tu15_frame_direct_dispatch.hpp"
#include "physics/runtime/native_tu15_frame_return_twenty_scope.hpp"
#include "physics/runtime/native_tu15_frame_lens_resource_scope.hpp"
#include "physics/runtime/native_tu15_frame_page_stride_scope.hpp"
#include "physics/runtime/native_tu15_frame_vector3_length_scope.hpp"
#include "physics/runtime/native_tu15_frame_relative_transform_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_action_bitmask_fast_scope.hpp"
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
using WState = halo2::physics_world_runtime_detail::WorldState;

Word sign_extend(Word v, unsigned bytes) {
    if (bytes == 1u) return static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int8_t>(v & 0xffu)));
    if (bytes == 2u) return static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(v & 0xffffu)));
    return v;
}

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
    WState &s;
    std::array<Word, 8> gp;
    decltype(WState::flags) flags;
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
    for (unsigned i = 0; i < ref.x87_depth; ++i) {
        if (std::memcmp(&ref.x87[i], &dir.x87[i], sizeof(ref.x87[i])) != 0) {
            std::fprintf(stderr, "FAIL %s: x87[%u] mismatch\n", tag, i);
            std::exit(1);
        }
    }
    if (ref_pc != dir_pc) {
        std::fprintf(stderr, "FAIL %s: cursor mismatch ref=0x%x dir=0x%x\n", tag, ref_pc, dir_pc);
        std::exit(1);
    }
    if (ref_mem != dir_mem) {
        std::fprintf(stderr, "FAIL %s: memory mismatch (size %zu)\n", tag, ref_mem.size());
        for (std::size_t i = 0; i < ref_mem.size(); ++i) {
            if (ref_mem[i] != dir_mem[i]) {
                std::fprintf(stderr, "  first diff at offset 0x%zx: ref=0x%02x dir=0x%02x\n",
                             i, unsigned(ref_mem[i]), unsigned(dir_mem[i]));
                break;
            }
        }
        std::exit(1);
    }
}

std::vector<std::byte> dump_pages(SourceRuntimeMemory &bank, const std::vector<std::pair<Word, std::size_t>> &ranges) {
    std::vector<std::byte> out;
    for (auto [base, sz] : ranges) {
        std::vector<std::byte> buf(sz);
        bank.read(base, buf);
        out.insert(out.end(), buf.begin(), buf.end());
    }
    return out;
}

float rand_f32(std::mt19937 &rng) {
    std::uniform_int_distribution<int> kind(0, 11);
    switch (kind(rng)) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return 1.0f;
    case 3: return -1.0f;
    case 4: return 1e-6f;
    case 5: return 1e6f;
    default: {
        std::uniform_real_distribution<float> dist(-50.0f, 50.0f);
        return dist(rng);
    }
    }
}

// =========================================================================
// Reference implementations matching generated TU1.5 code verbatim
// =========================================================================

// 1. 0x0adb50 (run_a47b0 in physics_world_runtime_generated.cpp)
void ref_adb50(WState &s) {
    if (s.services.instruction) s.services.instruction(0xadb50u);
    s.set(0, 0x14u, 4, 0);
    if (s.services.instruction) s.services.instruction(0xadb55u);
    s.pop();
    s.gp[4] += 0u;
}

// 2. 0x13a030 (run_13a030 in source_lens_draw_tu15_generated.cpp)
void ref_13a030(WState &s) {
    if (s.services.instruction) s.services.instruction(0x13a030u);
    s.set(2, r(s.memory, 0x4f0414u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x13a036u);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x13a03bu);
    s.set(0, s.flags.shift(s.reg(0, 4, 0), 4u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x13a03eu);
    s.set(2, r(s.memory, 0x8u + s.gp[0] + s.gp[2], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x13a042u);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) ^ s.reg(0, 4, 0), 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x13a044u);
    s.flags.logic(s.reg(2, 4, 0) & s.reg(2, 4, 0), 4);
    if (s.services.instruction) s.services.instruction(0x13a046u);
    if (s.flags.zf) goto L13a063;
    if (s.services.instruction) s.services.instruction(0x13a048u);
    s.flags.logic(s.reg(1, 2, 0) & s.reg(1, 2, 0), 2);
    if (s.services.instruction) s.services.instruction(0x13a04bu);
    if (s.flags.sf != s.flags.of) goto L13a063;
    if (s.services.instruction) s.services.instruction(0x13a04du);
    s.push(0x13a04du, s.reg(6, 4, 0));
    if (s.services.instruction) s.services.instruction(0x13a04eu);
    s.set(6, r(s.memory, 0x44u + s.gp[2], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x13a051u);
    s.set(1, sign_extend(s.reg(1, 2, 0), 2), 4, 0);
    if (s.services.instruction) s.services.instruction(0x13a054u);
    s.flags.minus(s.reg(1, 4, 0), s.reg(6, 4, 0), 4);
    if (s.services.instruction) s.services.instruction(0x13a056u);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x13a057u);
    if (s.flags.sf == s.flags.of) goto L13a063;
    if (s.services.instruction) s.services.instruction(0x13a059u);
    s.set(0, r(s.memory, 0x48u + s.gp[2], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x13a05cu);
    s.set(1, s.flags.product(s.reg(1, 4, 0), 0x74u), 4, 0);
    if (s.services.instruction) s.services.instruction(0x13a05fu);
    s.set(1, s.flags.plus(s.reg(1, 4, 0), s.reg(0, 4, 0), 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x13a061u);
    s.set(0, s.reg(1, 4, 0), 4, 0);
L13a063:
    if (s.services.instruction) s.services.instruction(0x13a063u);
    s.pop();
    s.gp[4] += 0u;
}

// 3. 0x1f3460 (run_1f3460 in physics_phantom_world_tu15_generated.cpp)
void ref_1f3460(WState &s) {
    if (s.services.instruction) s.services.instruction(0x1f3460u);
    s.set(2, sign_extend(r(s.memory, s.gp[2], 2), 2), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1f3463u);
    switch (r(s.memory, 0x1f34b4u + s.gp[2] * 4u, 4)) {
    case 0x1f346au:
        if (s.services.instruction) s.services.instruction(0x1f346au);
        s.set(0, s.flags.plus(s.reg(0, 4, 0), 0xb0u, 4), 4, 0);
        if (s.services.instruction) s.services.instruction(0x1f346fu);
        w(s.memory, s.observe, 0x1f346fu, s.gp[1], 4, 0x78u);
        if (s.services.instruction) s.services.instruction(0x1f3475u);
        s.pop(); return;
    case 0x1f3476u:
        if (s.services.instruction) s.services.instruction(0x1f3476u);
        s.set(0, s.flags.plus(s.reg(0, 4, 0), 0xe8u, 4), 4, 0);
        if (s.services.instruction) s.services.instruction(0x1f347bu);
        w(s.memory, s.observe, 0x1f347bu, s.gp[1], 4, 0x84u);
        if (s.services.instruction) s.services.instruction(0x1f3481u);
        s.pop(); return;
    case 0x1f3482u:
        if (s.services.instruction) s.services.instruction(0x1f3482u);
        s.set(0, s.flags.plus(s.reg(0, 4, 0), 0xb8u, 4), 4, 0);
        if (s.services.instruction) s.services.instruction(0x1f3487u);
        w(s.memory, s.observe, 0x1f3487u, s.gp[1], 4, 0x94u);
        if (s.services.instruction) s.services.instruction(0x1f348du);
        s.pop(); return;
    case 0x1f348eu:
        if (s.services.instruction) s.services.instruction(0x1f348eu);
        s.set(0, s.flags.plus(s.reg(0, 4, 0), 0xf8u, 4), 4, 0);
        if (s.services.instruction) s.services.instruction(0x1f3493u);
        w(s.memory, s.observe, 0x1f3493u, s.gp[1], 4, 0x7cu);
        if (s.services.instruction) s.services.instruction(0x1f3499u);
        s.pop(); return;
    case 0x1f349au:
        if (s.services.instruction) s.services.instruction(0x1f349au);
        s.set(0, s.flags.plus(s.reg(0, 4, 0), 0xf0u, 4), 4, 0);
        if (s.services.instruction) s.services.instruction(0x1f349fu);
        w(s.memory, s.observe, 0x1f349fu, s.gp[1], 4, 0x78u);
        if (s.services.instruction) s.services.instruction(0x1f34a5u);
        s.pop(); return;
    case 0x1f34a6u:
        if (s.services.instruction) s.services.instruction(0x1f34a6u);
        s.set(0, s.flags.plus(s.reg(0, 4, 0), 0x100u, 4), 4, 0);
        if (s.services.instruction) s.services.instruction(0x1f34abu);
        w(s.memory, s.observe, 0x1f34abu, s.gp[1], 4, 0x84u);
        if (s.services.instruction) s.services.instruction(0x1f34b1u);
        s.pop(); return;
    default:
        std::fprintf(stderr, "ref_1f3460: unexpected switch case\n");
        std::exit(1);
    }
}

// 4. 0x024570 (run_24570 in source_model_render_tu15_generated.cpp)
void ref_24570(WState &s) {
    if (s.services.instruction) s.services.instruction(0x24570u);
    s.fp.push(ext(f(r(s.memory, 0x8u + s.gp[0], 4)))); s.fp.status &= ~0x200u;
    if (s.services.instruction) s.services.instruction(0x24573u);
    s.fp.push(ext(f(r(s.memory, 0x4u + s.gp[0], 4)))); s.fp.status &= ~0x200u;
    if (s.services.instruction) s.services.instruction(0x24576u);
    s.fp.push(ext(f(r(s.memory, 0x0u + s.gp[0], 4)))); s.fp.status &= ~0x200u;
    if (s.services.instruction) s.services.instruction(0x24578u);
    s.fp.push(s.fp.st(0)); s.fp.status &= ~0x200u;
    if (s.services.instruction) s.services.instruction(0x2457au);
    s.fp.st(0) = mul(s.fp.st(0), s.fp.st(1));
    if (s.services.instruction) s.services.instruction(0x2457cu);
    s.fp.push(s.fp.st(2)); s.fp.status &= ~0x200u;
    if (s.services.instruction) s.services.instruction(0x2457eu);
    s.fp.st(0) = mul(s.fp.st(0), s.fp.st(3));
    if (s.services.instruction) s.services.instruction(0x24580u);
    s.fp.st(1) = add(s.fp.st(1), s.fp.st(0)); s.fp.pop();
    if (s.services.instruction) s.services.instruction(0x24582u);
    s.fp.push(s.fp.st(3)); s.fp.status &= ~0x200u;
    if (s.services.instruction) s.services.instruction(0x24584u);
    s.fp.st(0) = mul(s.fp.st(0), s.fp.st(4));
    if (s.services.instruction) s.services.instruction(0x24586u);
    s.fp.st(1) = add(s.fp.st(1), s.fp.st(0)); s.fp.pop();
    if (s.services.instruction) s.services.instruction(0x24588u);
    s.fp.st(0) = root(s.fp.st(0));
    if (s.services.instruction) s.services.instruction(0x2458au);
    s.fp.st(3) = s.fp.st(0); s.fp.status &= ~0x200u; s.fp.pop();
    if (s.services.instruction) s.services.instruction(0x2458cu);
    s.fp.st(0) = s.fp.st(0); s.fp.status &= ~0x200u; s.fp.pop();
    if (s.services.instruction) s.services.instruction(0x2458eu);
    s.fp.st(0) = s.fp.st(0); s.fp.status &= ~0x200u; s.fp.pop();
    if (s.services.instruction) s.services.instruction(0x24590u);
    s.pop();
    s.gp[4] += 0u;
}

// 5. 0x2e4550 (kernel_2e4550 in native_tu15_world_leaves.hpp)
void ref_2e4550(WState &s) {
    namespace wld = halo2::native_world_leaves_detail;
    wld::Publication pub{s.immutable_cursor.cursor->position};
    wld::Port<WState> port(s, pub, nullptr);
    wld::kernel_2e4550(port);
}

// 6. 0x0e8d80 (run_e7e60 in physics_vehicle_update_generated.cpp with TU1.5 addresses)
void ref_e8d80(WState &s) {
    if (s.services.instruction) s.services.instruction(0xe8d80u);
    s.push(0xe8d80u, s.reg(1, 4, 0));
    if (s.services.instruction) s.services.instruction(0xe8d81u);
    s.set(0, r(s.memory, 0x8u + s.gp[4], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8d85u);
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8d8bu);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8d8eu);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8d93u);
    s.push(0xe8d93u, s.reg(3, 4, 0));
    if (s.services.instruction) s.services.instruction(0xe8d94u);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8d97u);
    s.set(0, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8d9bu);
    s.set(3, sign_extend(r(s.memory, 0x346u + s.gp[0], 2), 2), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8da2u);
    s.push(0xe8da2u, s.reg(5, 4, 0));
    if (s.services.instruction) s.services.instruction(0xe8da3u);
    s.push(0xe8da3u, s.reg(6, 4, 0));
    if (s.services.instruction) s.services.instruction(0xe8da4u);
    s.set(3, s.flags.plus(s.reg(3, 4, 0), s.reg(0, 4, 0), 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8da6u);
    s.push(0xe8da6u, s.reg(7, 4, 0));
    if (s.services.instruction) s.services.instruction(0xe8da7u);
    w(s.memory, s.observe, 0xe8da7u, 0x13u + s.gp[4], 1, 0x0u);
    if (s.services.instruction) s.services.instruction(0xe8dacu);
    s.set(5, s.flags.logic(s.reg(5, 4, 0) ^ s.reg(5, 4, 0), 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8daeu);
    s.set(7, s.reg(7, 4, 0), 4, 0);
Le7e90:
    if (s.services.instruction) s.services.instruction(0xe8db0u);
    s.set(1, s.reg(5, 4, 0), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8db2u);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0x1fu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8db5u);
    s.set(6, s.reg(5, 4, 0), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8db7u);
    s.set(7, 0x1u, 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8dbcu);
    s.set(6, s.flags.right(s.reg(6, 4, 0), 0x5u, 4, true), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8dbfu);
    s.set(7, s.flags.shift(s.reg(7, 4, 0), s.reg(1, 1, 0), 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8dc1u);
    s.set(6, s.flags.shift(s.reg(6, 4, 0), 0x2u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8dc4u);
    s.flags.logic(r(s.memory, 0x4u + s.gp[6] + s.gp[3], 4) & s.reg(7, 4, 0), 4);
    if (s.services.instruction) s.services.instruction(0xe8dc8u);
    if (s.flags.zf) goto Le7ed7;
    if (s.services.instruction) s.services.instruction(0xe8dcau);
    s.set(0, r(s.memory, 0x473d28u + s.gp[5] * 4u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8dd1u);
    s.set(0, r(s.memory, 0x4u + s.gp[0], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8dd4u);
    s.flags.logic(s.reg(0, 4, 0) & s.reg(0, 4, 0), 4);
    if (s.services.instruction) s.services.instruction(0xe8dd6u);
    if (s.flags.zf) goto Le7ed7;
    std::fprintf(stderr, "ref_e8d80: unexpected non-null callback in fast-path test\n");
    std::exit(1);
Le7ed7:
    if (s.services.instruction) s.services.instruction(0xe8df7u);
    s.set(5, s.flags.increment(s.reg(5, 4, 0), 4, false), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8df8u);
    s.flags.minus(s.reg(5, 4, 0), 0x3cu, 4);
    if (s.services.instruction) s.services.instruction(0xe8dfbu);
    if (s.flags.sf != s.flags.of) goto Le7e90;
    if (s.services.instruction) s.services.instruction(0xe8dfdu);
    s.set(0, r(s.memory, 0x13u + s.gp[4], 1), 1, 0);
    if (s.services.instruction) s.services.instruction(0xe8e01u);
    s.set(7, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8e02u);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8e03u);
    s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8e04u);
    s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8e05u);
    s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8e06u);
    s.pop();
    s.gp[4] += 4u;
}

} // namespace

int main() {
    std::mt19937 rng(0x20261222u);
    int diff_count = 0;
    int refusal_count = 0;

    // ---------------------------------------------------------------------
    // 1. native_frame_return_twenty (0x0adb50)
    // ---------------------------------------------------------------------
    for (int t = 0; t < 250; ++t) {
        Harness href, hdir;
        href.init_services(); hdir.init_services();
        href.mount_page(stack); hdir.mount_page(stack);
        const Word sp = stack + 0x400u + (Word(rng()) & 0x1fcu);
        const Word site = 0x123450u + Word(t);
        const Word resume = 0x123455u + Word(t);
        Abi abi = make_abi(rng, sp);
        href.execution_depth = hdir.execution_depth = (t % 2) + 1;
        href.pc = hdir.pc = site;

        Abi ref_abi = abi, dir_abi = abi;
        {
            WState s(href.bank, href.empty_obs, href.services, Image::TitleUpdate15);
            s.load(ref_abi);
            s.push(site, resume);
            ref_adb50(s);
            ref_abi = s.save();
        }
        {
            halo2::native_frame_return_twenty::Scope<Harness> scope(hdir.owner(), hdir.services, hdir);
            WState s(hdir.bank, hdir.empty_obs, hdir.services, Image::TitleUpdate15);
            s.load(dir_abi);
            MockPort port{s, s.gp, s.flags, &hdir.pc, nullptr};
            if (!halo2::native_frame_direct_dispatch::try_port(port, site, resume, 0xadb50u)) {
                std::fprintf(stderr, "FAIL 0x0adb50 trial %d: declined\n", t);
                return 1;
            }
            dir_abi = s.save();
        }
        assert_equal_abi("0x0adb50", ref_abi, dir_abi, href.pc, hdir.pc,
                         dump_pages(href.bank, {{stack, 0x1000u}}),
                         dump_pages(hdir.bank, {{stack, 0x1000u}}));
        ++diff_count;
    }

    // ---------------------------------------------------------------------
    // 2. native_frame_lens_resource (0x13a030)
    // ---------------------------------------------------------------------
    constexpr Word kTagGlobalPage = 0x4f0000u;
    constexpr Word kTagTableBase = 0x300000u;
    constexpr Word kDefBase = 0x310000u;
    for (int t = 0; t < 250; ++t) {
        Harness href, hdir;
        href.init_services(); hdir.init_services();
        for (auto *h : {&href, &hdir}) {
            h->mount_page(stack);
            h->mount_page(kTagGlobalPage);
            h->mount_page(kTagTableBase, 0x4000u);
            h->mount_page(kDefBase, 0x1000u);
            h->put32(0x4f0414u, kTagTableBase);
        }
        const Word tag_idx = Word(rng()) & 0x1ffu;
        const int mode = t % 5;
        const Word def_ptr = (mode == 0) ? 0u : (kDefBase + (Word(rng()) & 0x300u));
        const std::int32_t count = (mode == 2) ? 0 : int(1 + (rng() % 16));
        const Word arr_ptr = 0x55000000u + (Word(rng()) & 0xfff0u);
        std::int16_t slot{};
        if (mode == 1) slot = static_cast<std::int16_t>(-1 - int(rng() % 20));
        else if (mode == 2) slot = 0;
        else if (mode == 3) slot = static_cast<std::int16_t>(count + int(rng() % 5));
        else slot = static_cast<std::int16_t>(rng() % static_cast<unsigned>(count));

        for (auto *h : {&href, &hdir}) {
            h->put32(kTagTableBase + (tag_idx << 4u) + 8u, def_ptr);
            if (def_ptr != 0u) {
                h->put32(def_ptr + 0x44u, std::bit_cast<Word>(count));
                h->put32(def_ptr + 0x48u, arr_ptr);
            }
        }
        const Word sp = stack + 0x400u + (Word(rng()) & 0x1fcu);
        const Word site = 0x200000u + Word(t);
        const Word resume = site + 5u;
        Abi abi = make_abi(rng, sp);
        abi.gp[0] = (Word(rng()) & 0xffff0000u) | tag_idx;
        abi.gp[1] = (Word(rng()) & 0xffff0000u) | static_cast<std::uint16_t>(slot);
        href.execution_depth = hdir.execution_depth = (t % 2) + 1;
        href.pc = hdir.pc = site;

        Abi ref_abi = abi, dir_abi = abi;
        {
            WState s(href.bank, href.empty_obs, href.services, Image::TitleUpdate15);
            s.load(ref_abi);
            s.push(site, resume);
            ref_13a030(s);
            ref_abi = s.save();
        }
        {
            halo2::native_frame_lens_resource::Scope<Harness> scope(hdir.owner(), hdir.services, hdir);
            WState s(hdir.bank, hdir.empty_obs, hdir.services, Image::TitleUpdate15);
            s.load(dir_abi);
            MockPort port{s, s.gp, s.flags, &hdir.pc, nullptr};
            if (!halo2::native_frame_direct_dispatch::try_port(port, site, resume, 0x13a030u)) {
                std::fprintf(stderr, "FAIL 0x13a030 trial %d: declined\n", t);
                return 1;
            }
            dir_abi = s.save();
        }
        assert_equal_abi("0x13a030", ref_abi, dir_abi, href.pc, hdir.pc,
                         dump_pages(href.bank, {{stack, 0x1000u}}),
                         dump_pages(hdir.bank, {{stack, 0x1000u}}));
        ++diff_count;
    }

    // ---------------------------------------------------------------------
    // 3. native_frame_page_stride (0x1f3460)
    // ---------------------------------------------------------------------
    constexpr Word kJumpPage = 0x1f3000u;
    constexpr Word kKindPage = 0x320000u;
    constexpr Word kOutPage = 0x330000u;
    constexpr Word kCases[6] = {0x1f346au, 0x1f3476u, 0x1f3482u, 0x1f348eu, 0x1f349au, 0x1f34a6u};
    for (int t = 0; t < 250; ++t) {
        Harness href, hdir;
        href.init_services(); hdir.init_services();
        for (auto *h : {&href, &hdir}) {
            h->mount_page(stack);
            h->mount_page(kJumpPage);
            h->mount_page(kKindPage);
            h->mount_page(kOutPage);
            for (Word k = 0; k < 6u; ++k) h->put32(0x1f34b4u + k * 4u, kCases[k]);
        }
        const std::int16_t kind = static_cast<std::int16_t>(t % 6);
        const Word kind_ptr = kKindPage + (Word(rng()) & 0x3fcu);
        const Word out_ptr = kOutPage + (Word(rng()) & 0x3fcu);
        for (auto *h : {&href, &hdir}) {
            h->put16(kind_ptr, static_cast<std::uint16_t>(kind));
            h->put32(out_ptr, Word(rng()));
        }
        const Word sp = stack + 0x400u + (Word(rng()) & 0x1fcu);
        const Word site = 0x210000u + Word(t);
        const Word resume = site + 5u;
        Abi abi = make_abi(rng, sp);
        abi.gp[1] = out_ptr;
        abi.gp[2] = kind_ptr;
        href.execution_depth = hdir.execution_depth = (t % 2) + 1;
        href.pc = hdir.pc = site;

        Abi ref_abi = abi, dir_abi = abi;
        {
            WState s(href.bank, href.empty_obs, href.services, Image::TitleUpdate15);
            s.load(ref_abi);
            s.push(site, resume);
            ref_1f3460(s);
            ref_abi = s.save();
        }
        {
            halo2::native_frame_page_stride::Scope<Harness> scope(hdir.owner(), hdir.services, hdir);
            WState s(hdir.bank, hdir.empty_obs, hdir.services, Image::TitleUpdate15);
            s.load(dir_abi);
            MockPort port{s, s.gp, s.flags, &hdir.pc, nullptr};
            if (!halo2::native_frame_direct_dispatch::try_port(port, site, resume, 0x1f3460u)) {
                std::fprintf(stderr, "FAIL 0x1f3460 trial %d: declined\n", t);
                return 1;
            }
            dir_abi = s.save();
        }
        assert_equal_abi("0x1f3460", ref_abi, dir_abi, href.pc, hdir.pc,
                         dump_pages(href.bank, {{stack, 0x1000u}, {kOutPage, 0x1000u}}),
                         dump_pages(hdir.bank, {{stack, 0x1000u}, {kOutPage, 0x1000u}}));
        ++diff_count;
    }

    // ---------------------------------------------------------------------
    // 4. native_frame_vector3_length (0x024570)
    // ---------------------------------------------------------------------
    constexpr Word kVecPage = 0x340000u;
    for (int t = 0; t < 250; ++t) {
        Harness href, hdir;
        href.init_services(); hdir.init_services();
        for (auto *h : {&href, &hdir}) {
            h->mount_page(stack);
            h->mount_page(kVecPage);
        }
        const Word vptr = kVecPage + (Word(rng()) & 0x3f0u);
        const float vx = rand_f32(rng), vy = rand_f32(rng), vz = rand_f32(rng);
        for (auto *h : {&href, &hdir}) {
            h->putf(vptr + 0u, vx);
            h->putf(vptr + 4u, vy);
            h->putf(vptr + 8u, vz);
        }
        const Word sp = stack + 0x400u + (Word(rng()) & 0x1fcu);
        const Word site = 0x220000u + Word(t);
        const Word resume = site + 5u;
        Abi abi = make_abi(rng, sp);
        abi.gp[0] = vptr;
        // Also test pre-existing x87 stack depth 0..3
        const unsigned init_depth = static_cast<unsigned>(t % 4);
        abi.x87_depth = init_depth;
        for (unsigned k = 0; k < init_depth; ++k) {
            abi.x87[k] = static_cast<long double>(rand_f32(rng));
        }
        abi.x87_status = static_cast<std::uint16_t>(((8u - init_depth) & 7u) << 11u) | (t % 2 ? 0x200u : 0u);
        href.execution_depth = hdir.execution_depth = (t % 2) + 1;
        href.pc = hdir.pc = site;

        Abi ref_abi = abi, dir_abi = abi;
        {
            WState s(href.bank, href.empty_obs, href.services, Image::TitleUpdate15);
            s.load(ref_abi);
            s.push(site, resume);
            ref_24570(s);
            ref_abi = s.save();
        }
        {
            halo2::native_frame_vector3_length::Scope<Harness> scope(hdir.owner(), hdir.services, hdir);
            WState s(hdir.bank, hdir.empty_obs, hdir.services, Image::TitleUpdate15);
            s.load(dir_abi);
            MockPort port{s, s.gp, s.flags, &hdir.pc, nullptr};
            if (!halo2::native_frame_direct_dispatch::try_port(port, site, resume, 0x24570u)) {
                std::fprintf(stderr, "FAIL 0x024570 trial %d: declined\n", t);
                return 1;
            }
            dir_abi = s.save();
        }
        assert_equal_abi("0x024570", ref_abi, dir_abi, href.pc, hdir.pc,
                         dump_pages(href.bank, {{stack, 0x1000u}}),
                         dump_pages(hdir.bank, {{stack, 0x1000u}}));
        ++diff_count;
    }

    // ---------------------------------------------------------------------
    // 5. native_frame_relative_transform (0x2e4550)
    // ---------------------------------------------------------------------
    constexpr Word kMatPage = 0x350000u;
    for (int t = 0; t < 250; ++t) {
        Harness href, hdir;
        href.init_services(); hdir.init_services();
        for (auto *h : {&href, &hdir}) {
            h->mount_page(stack);
            h->mount_page(kMatPage, 0x2000u);
        }
        const Word a_ptr = kMatPage + 0x100u + (Word(rng()) & 0x1f0u);
        const Word b_ptr = (t % 7 == 0) ? a_ptr : (kMatPage + 0x400u + (Word(rng()) & 0x1f0u));
        Word out_ptr{};
        if (t % 9 == 0) out_ptr = a_ptr;       // alias out == a
        else if (t % 9 == 1) out_ptr = b_ptr;  // alias out == b
        else out_ptr = kMatPage + 0x800u + (Word(rng()) & 0x1f0u);

        for (unsigned i = 0; i < 16u; ++i) {
            const float fa = rand_f32(rng), fb = rand_f32(rng);
            for (auto *h : {&href, &hdir}) {
                h->putf(a_ptr + i * 4u, fa);
                if (b_ptr != a_ptr) h->putf(b_ptr + i * 4u, fb);
            }
        }
        const Word sp = stack + 0x400u + (Word(rng()) & 0x1fcu);
        const Word site = 0x230000u + Word(t);
        const Word resume = site + 5u;
        for (auto *h : {&href, &hdir}) {
            h->put32(sp + 0u, a_ptr);
            h->put32(sp + 4u, b_ptr);
        }
        Abi abi = make_abi(rng, sp);
        abi.gp[1] = out_ptr;
        href.execution_depth = hdir.execution_depth = (t % 2) + 1;
        href.pc = hdir.pc = site;

        Abi ref_abi = abi, dir_abi = abi;
        {
            WState s(href.bank, href.empty_obs, href.services, Image::TitleUpdate15);
            s.load(ref_abi);
            s.push(site, resume);
            ref_2e4550(s);
            ref_abi = s.save();
        }
        {
            halo2::native_frame_relative_transform::Scope<Harness> scope(hdir.owner(), hdir.services, hdir);
            WState s(hdir.bank, hdir.empty_obs, hdir.services, Image::TitleUpdate15);
            s.load(dir_abi);
            MockPort port{s, s.gp, s.flags, &hdir.pc, nullptr};
            if (!halo2::native_frame_direct_dispatch::try_port(port, site, resume, 0x2e4550u)) {
                std::fprintf(stderr, "FAIL 0x2e4550 trial %d: declined\n", t);
                return 1;
            }
            dir_abi = s.save();
        }
        assert_equal_abi("0x2e4550", ref_abi, dir_abi, href.pc, hdir.pc,
                         dump_pages(href.bank, {{stack, 0x1000u}, {kMatPage, 0x2000u}}),
                         dump_pages(hdir.bank, {{stack, 0x1000u}, {kMatPage, 0x2000u}}));
        ++diff_count;
    }

    // ---------------------------------------------------------------------
    // 6. native_frame_unit_action_bitmask_fast (0x0e8d80)
    // ---------------------------------------------------------------------
    constexpr Word kObjGlobalPage = 0x4ec000u;
    constexpr Word kTblGlobalPage = 0x473000u;
    constexpr Word kPoolPage = 0x360000u;
    constexpr Word kHeadersPage = 0x370000u;
    constexpr Word kObjPage = 0x380000u;
    constexpr Word kDescPage = 0x390000u;
    for (int t = 0; t < 250; ++t) {
        Harness href, hdir;
        href.init_services(); hdir.init_services();
        for (auto *h : {&href, &hdir}) {
            h->mount_page(stack);
            h->mount_page(kObjGlobalPage);
            h->mount_page(kTblGlobalPage);
            h->mount_page(kPoolPage);
            h->mount_page(kHeadersPage, 0x2000u);
            h->mount_page(kObjPage, 0x2000u);
            h->mount_page(kDescPage, 0x1000u);
            h->put32(0x4ecbd0u, kPoolPage + 0x80u);
            h->put32(kPoolPage + 0x80u + 0x44u, kHeadersPage);
            for (Word bit = 0; bit < 0x3cu; ++bit) {
                const Word desc = kDescPage + bit * 16u;
                h->put32(0x473d28u + bit * 4u, desc);
                h->put32(desc + 4u, 0u); // null callback -> fast path
            }
        }
        const Word idx = Word(rng()) & 0xffu;
        const Word handle = (Word(rng()) & 0xffff0000u) | idx;
        const Word obj_ptr = kObjPage + 0x200u + (Word(rng()) & 0x3fcu);
        const std::int16_t block_off = static_cast<std::int16_t>((t % 3 == 0) ? -0x40 : 0x400);
        const Word block = obj_ptr + static_cast<Word>(static_cast<std::int32_t>(block_off));
        Word f0 = 0u, f1 = 0u;
        if (t % 3 == 0) {
            f0 = 0u;
            f1 = Word(rng()) & 0xf0000000u; // only ignored upper 4 bits (60..63) set!
        } else {
            f0 = Word(rng());
            f1 = Word(rng());
        }
        for (auto *h : {&href, &hdir}) {
            h->put32(kHeadersPage + idx * 12u + 8u, obj_ptr);
            h->put16(obj_ptr + 0x346u, static_cast<std::uint16_t>(block_off));
            h->put32(block + 4u, f0);
            h->put32(block + 8u, f1);
        }
        const Word sp = stack + 0x400u + (Word(rng()) & 0x1fcu);
        const Word site = 0x240000u + Word(t);
        const Word resume = site + 5u;
        for (auto *h : {&href, &hdir}) h->put32(sp, handle);
        Abi abi = make_abi(rng, sp);
        href.execution_depth = hdir.execution_depth = (t % 2) + 1;
        href.pc = hdir.pc = site;

        Abi ref_abi = abi, dir_abi = abi;
        {
            WState s(href.bank, href.empty_obs, href.services, Image::TitleUpdate15);
            s.load(ref_abi);
            s.push(site, resume);
            ref_e8d80(s);
            ref_abi = s.save();
        }
        {
            halo2::native_frame_unit_action_bitmask_fast::Scope<Harness> scope(hdir.owner(), hdir.services, hdir);
            WState s(hdir.bank, hdir.empty_obs, hdir.services, Image::TitleUpdate15);
            s.load(dir_abi);
            MockPort port{s, s.gp, s.flags, &hdir.pc, nullptr};
            if (!halo2::native_frame_direct_dispatch::try_port(port, site, resume, 0xe8d80u)) {
                std::fprintf(stderr, "FAIL 0x0e8d80 trial %d: declined\n", t);
                return 1;
            }
            dir_abi = s.save();
        }
        assert_equal_abi("0x0e8d80", ref_abi, dir_abi, href.pc, hdir.pc,
                         dump_pages(href.bank, {{stack, 0x1000u}, {kObjPage, 0x2000u}}),
                         dump_pages(hdir.bank, {{stack, 0x1000u}, {kObjPage, 0x2000u}}));
        ++diff_count;
    }

    // ---------------------------------------------------------------------
    // Refusal tests (verify zero mutation on declined calls)
    // ---------------------------------------------------------------------
    // R1 & R2: MCC intercepts for 0x13a030 at 0xd5506u and 0x1185f3u
    for (Word blocked_site : {0xd5506u, 0x1185f3u}) {
        Harness h; h.init_services();
        h.mount_page(stack); h.mount_page(kTagGlobalPage); h.mount_page(kTagTableBase, 0x4000u);
        h.put32(0x4f0414u, kTagTableBase);
        Abi abi = make_abi(rng, stack + 0x500u);
        abi.gp[0] = 0u;
        h.pc = blocked_site;
        const auto before_mem = dump_pages(h.bank, {{stack, 0x1000u}});
        halo2::native_frame_lens_resource::Scope<Harness> scope(h.owner(), h.services, h);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15);
        s.load(abi);
        MockPort port{s, s.gp, s.flags, &h.pc, nullptr};
        if (halo2::native_frame_direct_dispatch::try_port(port, blocked_site, blocked_site + 5u, 0x13a030u)) {
            std::fprintf(stderr, "FAIL refusal: 0x13a030 admitted MCC site 0x%x\n", blocked_site);
            return 1;
        }
        const Abi after = s.save();
        assert_equal_abi("refusal_13a030_mcc", abi, after, blocked_site, h.pc,
                         before_mem, dump_pages(h.bank, {{stack, 0x1000u}}));
        ++refusal_count;
    }

    // R3: 0x1f3460 out-of-range kind (e.g. kind == 6 or -1)
    for (std::int16_t bad_kind : {std::int16_t(-1), std::int16_t(6)}) {
        Harness h; h.init_services();
        h.mount_page(stack); h.mount_page(kKindPage); h.mount_page(kOutPage);
        h.put16(kKindPage, static_cast<std::uint16_t>(bad_kind));
        Abi abi = make_abi(rng, stack + 0x500u);
        abi.gp[1] = kOutPage; abi.gp[2] = kKindPage;
        h.pc = 0x250000u;
        const auto before_mem = dump_pages(h.bank, {{stack, 0x1000u}, {kOutPage, 0x1000u}});
        halo2::native_frame_page_stride::Scope<Harness> scope(h.owner(), h.services, h);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15);
        s.load(abi);
        MockPort port{s, s.gp, s.flags, &h.pc, nullptr};
        if (halo2::native_frame_direct_dispatch::try_port(port, 0x250000u, 0x250005u, 0x1f3460u)) {
            std::fprintf(stderr, "FAIL refusal: 0x1f3460 admitted bad kind %d\n", int(bad_kind));
            return 1;
        }
        const Abi after = s.save();
        assert_equal_abi("refusal_1f3460_kind", abi, after, 0x250000u, h.pc,
                         before_mem, dump_pages(h.bank, {{stack, 0x1000u}, {kOutPage, 0x1000u}}));
        ++refusal_count;
    }

    // R4: 0x024570 deep x87 stack (depth >= 4 -> cannot push 4 more without overflow)
    {
        Harness h; h.init_services();
        h.mount_page(stack); h.mount_page(kVecPage);
        Abi abi = make_abi(rng, stack + 0x500u);
        abi.gp[0] = kVecPage;
        abi.x87_depth = 4;
        abi.x87_status = static_cast<std::uint16_t>((4u << 11u));
        h.pc = 0x260000u;
        const auto before_mem = dump_pages(h.bank, {{stack, 0x1000u}});
        halo2::native_frame_vector3_length::Scope<Harness> scope(h.owner(), h.services, h);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15);
        s.load(abi);
        MockPort port{s, s.gp, s.flags, &h.pc, nullptr};
        if (halo2::native_frame_direct_dispatch::try_port(port, 0x260000u, 0x260005u, 0x24570u)) {
            std::fprintf(stderr, "FAIL refusal: 0x024570 admitted x87_depth=4\n");
            return 1;
        }
        const Abi after = s.save();
        assert_equal_abi("refusal_24570_x87", abi, after, 0x260000u, h.pc,
                         before_mem, dump_pages(h.bank, {{stack, 0x1000u}}));
        ++refusal_count;
    }

    // R5: 0x0e8d80 non-null callback (must decline with zero mutation)
    {
        Harness h; h.init_services();
        h.mount_page(stack); h.mount_page(kObjGlobalPage); h.mount_page(kTblGlobalPage);
        h.mount_page(kPoolPage); h.mount_page(kHeadersPage, 0x2000u);
        h.mount_page(kObjPage, 0x2000u); h.mount_page(kDescPage, 0x1000u);
        h.put32(0x4ecbd0u, kPoolPage + 0x80u);
        h.put32(kPoolPage + 0x80u + 0x44u, kHeadersPage);
        h.put32(kHeadersPage + 5u * 12u + 8u, kObjPage + 0x100u);
        h.put16(kObjPage + 0x100u + 0x346u, 0x200u);
        h.put32(kObjPage + 0x300u + 4u, 0u);
        h.put32(kObjPage + 0x300u + 8u, 1u << 5u); // bit 37 set
        h.put32(0x473d28u + 37u * 4u, kDescPage + 0x100u);
        h.put32(kDescPage + 0x100u + 4u, 0x0e9123u); // non-null callback!
        h.put32(stack + 0x500u, 0x00010005u);
        Abi abi = make_abi(rng, stack + 0x500u);
        h.pc = 0x270000u;
        const auto before_mem = dump_pages(h.bank, {{stack, 0x1000u}, {kObjPage, 0x2000u}});
        halo2::native_frame_unit_action_bitmask_fast::Scope<Harness> scope(h.owner(), h.services, h);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15);
        s.load(abi);
        MockPort port{s, s.gp, s.flags, &h.pc, nullptr};
        if (halo2::native_frame_direct_dispatch::try_port(port, 0x270000u, 0x270005u, 0xe8d80u)) {
            std::fprintf(stderr, "FAIL refusal: 0x0e8d80 admitted non-null callback\n");
            return 1;
        }
        const Abi after = s.save();
        assert_equal_abi("refusal_e8d80_busy", abi, after, 0x270000u, h.pc,
                         before_mem, dump_pages(h.bank, {{stack, 0x1000u}, {kObjPage, 0x2000u}}));
        ++refusal_count;
    }

    // R6: watching == true refuses all Wave 15 scopes
    {
        Harness h; h.init_services();
        h.mount_page(stack);
        h.watching = true;
        Abi abi = make_abi(rng, stack + 0x500u);
        h.pc = 0x280000u;
        const auto before_mem = dump_pages(h.bank, {{stack, 0x1000u}});
        halo2::native_frame_return_twenty::Scope<Harness> scope(h.owner(), h.services, h);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15);
        s.load(abi);
        MockPort port{s, s.gp, s.flags, &h.pc, nullptr};
        if (halo2::native_frame_direct_dispatch::try_port(port, 0x280000u, 0x280005u, 0xadb50u)) {
            std::fprintf(stderr, "FAIL refusal: admitted while watching==true\n");
            return 1;
        }
        const Abi after = s.save();
        assert_equal_abi("refusal_watching", abi, after, 0x280000u, h.pc,
                         before_mem, dump_pages(h.bank, {{stack, 0x1000u}}));
        ++refusal_count;
    }

    // R7: trace == true refuses direct dispatch
    {
        Harness h; h.init_services();
        h.mount_page(stack);
        Abi abi = make_abi(rng, stack + 0x500u);
        h.pc = 0x290000u;
        const auto before_mem = dump_pages(h.bank, {{stack, 0x1000u}});
        halo2::native_frame_return_twenty::Scope<Harness> scope(h.owner(), h.services, h);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15);
        s.load(abi);
        int dummy_trace{};
        MockPort port{s, s.gp, s.flags, &h.pc, &dummy_trace};
        if (halo2::native_frame_direct_dispatch::try_port(port, 0x290000u, 0x290005u, 0xadb50u)) {
            std::fprintf(stderr, "FAIL refusal: admitted while trace==true\n");
            return 1;
        }
        const Abi after = s.save();
        assert_equal_abi("refusal_trace", abi, after, 0x290000u, h.pc,
                         before_mem, dump_pages(h.bank, {{stack, 0x1000u}}));
        ++refusal_count;
    }

    std::printf("PASS wave15: %d differential, %d refusal\n", diff_count, refusal_count);
    return 0;
}
