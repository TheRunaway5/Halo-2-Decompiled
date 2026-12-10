// Validate native TU1.5 MCPX APU hardware reset sequence (38EC0E) against its
// source body in source_sound_reset_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_apu_hardware_reset.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_apu_hardware_reset_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;

void stub_stdcall4(WorldState &s, std::uint32_t target) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
}
void stub_tail(WorldState &s) {
    const auto hash = entry_hash(s, 0x38f3d4u);
    log_call(hash);
    w(s.memory, s.observe, 0x38f3d4u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
void c_eb16(WorldState &s) { stub_stdcall4(s, 0x38eb16u); }
void c_e53d(WorldState &s) { stub_stdcall4(s, 0x38e53du); }
void c_e574(WorldState &s) { stub_stdcall4(s, 0x38e574u); }
void c_e5ab(WorldState &s) { stub_stdcall4(s, 0x38e5abu); }
void c_e606(WorldState &s) { stub_stdcall4(s, 0x38e606u); }
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_38eb16(WorldState &s) { c_eb16(s); }
static void run_38e53d(WorldState &s) { c_e53d(s); }
static void run_38e574(WorldState &s) { c_e574(s); }
static void run_38e5ab(WorldState &s) { c_e5ab(s); }
static void run_38e606(WorldState &s) { c_e606(s); }
static void run_38f3d4(WorldState &s) { stub_tail(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x38ed00u);
    m.put(scratch, 0u);

    const std::uint32_t mmios[]{
        0xfe802054u, 0xfe802058u, 0xfe80205cu, 0xfe802060u, 0xfe802064u,
        0xfe802068u, 0xfe80206cu, 0xfe802070u, 0xfe802074u, 0xfe83fffcu, 0xfe85fffcu,
    };
    for (std::uint32_t a : mmios) m.put(a, std::uint32_t(rng()));

    if (shape == 4u) {
        m.drop(mmios[pick(11u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = 0x10010000u + pick(16u) * 4u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38ec0e(v); },
        c_eb16, c_e53d, c_e574, c_e5ab, c_e606, stub_tail);
}
void reference(WorldState &s) { original::run_38ec0e(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_APU_HARDWARE_RESET");
    std::mt19937 rng(0x38ec0eu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
