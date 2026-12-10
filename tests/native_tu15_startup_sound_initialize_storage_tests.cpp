// Validate native TU1.5 startup sound storage initializer (127EE0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_startup_sound_initialize_storage.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_startup_sound_initialize_storage_detail;

namespace {
constexpr std::uint32_t kArena = 0x20020000u;
constexpr std::uint32_t kVoiceTable = 0x20030000u;

void stub_void_child(WorldState &s, std::uint32_t id, std::uint32_t ret_pop, std::uint32_t fault_pol) {
    const auto hash = entry_hash(s, id);
    log_call(hash);
    if (fault_pol && policy == fault_pol) throw std::runtime_error("child fault");
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += ret_pop;
}

void stub_21efe0(WorldState &s) { stub_void_child(s, 0x21efe0u, 4u, 2u); }

void stub_11f5e0(WorldState &s) {
    const auto hash = entry_hash(s, 0x11f5e0u);
    log_call(hash);
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 4u) ? 0u : kVoiceTable;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // stdcall ret 8
}

void stub_bool_child(WorldState &s, std::uint32_t id, std::uint32_t ret_pop, std::uint32_t fail_pol, std::uint32_t fault_pol) {
    const auto hash = entry_hash(s, id);
    log_call(hash);
    if (fault_pol && policy == fault_pol) throw std::runtime_error("subinit fault");
    std::mt19937_64 random(hash);
    const std::uint32_t hi = std::uint32_t(random()) & ~0xffu;
    s.gp[0] = hi | ((policy == fail_pol) ? 0u : 1u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += ret_pop;
}

void stub_220550(WorldState &s) { stub_bool_child(s, 0x220550u, 4u, 5u, 3u); }
void stub_220ad0(WorldState &s) { stub_bool_child(s, 0x220ad0u, 4u, 6u, 0u); }
void stub_223ea0(WorldState &s) { stub_bool_child(s, 0x223ea0u, 4u, 7u, 0u); }
void stub_2247b0(WorldState &s) { stub_bool_child(s, 0x2247b0u, 4u, 8u, 0u); }
void stub_12dad0(WorldState &s) { stub_void_child(s, 0x12dad0u, 4u, 9u); }

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0x224ec0u) {
        stub_bool_child(s, target, 8u, 10u, 0u); // stdcall ret 4
        return;
    }
    stub_void_child(s, target, (target == 0x166a80u) ? 8u : 4u, 0u);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_21efe0(WorldState &s) { stub_21efe0(s); }
static void run_11f5e0(WorldState &s) { stub_11f5e0(s); }
static void run_220550(WorldState &s) { stub_220550(s); }
static void run_220ad0(WorldState &s) { stub_220ad0(s); }
static void run_223ea0(WorldState &s) { stub_223ea0(s); }
static void run_2247b0(WorldState &s) { stub_2247b0(s); }
static void run_12dad0(WorldState &s) { stub_12dad0(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t pc, bool b) {
    stub_dispatch(s, target, pc, b);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 13u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x128140u);

    m.put(0x4f2c44u, (shape == 0u) ? (1u + pick(5u)) : 0u);
    m.put(0x4f2c48u, 0u);
    m.put(0x4f2c4cu, 0u);
    m.put(0x4f2c50u, 0u);
    m.put(0x51db00u, kArena + pick(4u));
    m.put(0x51db04u, 0x1400u + pick(64u)); // leave space below for DF=1 reverse fill
    m.put(0x44923cu, 0x3f800000u); // 1.0f

    for (std::uint32_t at = kArena; at < kArena + 0x3000u; at += 4u) m.put(at, 0xaaaaaaaau);
    for (std::uint32_t at = kVoiceTable; at < kVoiceTable + 0x40u; at += 4u) m.put(at, 0u);

    // 3 group counts (uint16_t at 0x455b26, +2, +4): mix of positive and zero counts
    const std::uint16_t g0 = (shape == 1u) ? 0u : 2u;
    const std::uint16_t g1 = 0u;
    const std::uint16_t g2 = 3u;
    m.put(0x455b24u, std::uint32_t(g0) << 16u);
    m.put(0x455b28u, std::uint32_t(g1) | (std::uint32_t(g2) << 16u));

    if (shape == 11u) m.drop(0x4f2c44u);
    random_abi(rng, c, stack);
    if (shape == 2u) c.policy = 2u;       // cache init fault
    else if (shape == 3u) c.policy = 4u;  // voice table null -> alloc_or_subinit_failed
    else if (shape == 4u) c.policy = 5u;  // channel init false
    else if (shape == 5u) c.policy = 6u;  // looping init false
    else if (shape == 6u) c.policy = 7u;  // tracker init false
    else if (shape == 7u) c.policy = 8u;  // platform init false
    else if (shape == 8u) c.policy = 10u; // hardware init false
    else if (shape == 9u) c.policy = 3u;  // channel init fault
    else if (shape == 10u) c.policy = 9u; // fill bitmap fault
    else c.policy = 0u;
    if (shape == 1u) c.abi.eflags |= 0x400u; // DF=1
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_127ee0(v); },
        [](auto &v) { stub_21efe0(v); },
        [](auto &v) { stub_11f5e0(v); },
        [](auto &v) { stub_220550(v); },
        [](auto &v) { stub_220ad0(v); },
        [](auto &v) { stub_223ea0(v); },
        [](auto &v) { stub_2247b0(v); },
        [](auto &v) { stub_12dad0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_dispatch(v, target, pc, false); });
}
void reference(WorldState &s) { original::run_127ee0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_STARTUP_SOUND_INITIALIZE_STORAGE");
    std::mt19937 rng(0x127ee0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
