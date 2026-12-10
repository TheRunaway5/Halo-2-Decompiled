// Validate native TU1.5 game-state aligned allocator (127210).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/scripting/native_tu15_game_state_alloc_aligned.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_game_state_alloc_aligned_detail;

namespace {
void crc_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x166a80u);
    log_call(hash);
    const std::uint32_t crc_ptr = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t data_ptr = s.gp[0];
    const std::uint32_t len = s.gp[7];
    const std::uint32_t val = r(s.memory, data_ptr, 4);
    const std::uint32_t prev = r(s.memory, crc_ptr, 4);
    w(s.memory, s.observe, 0x166a80u, crc_ptr, 4, (prev ^ val) + len);
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall RET 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_166a80(WorldState &s) { crc_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x12724eu);
    m.put(stack + 4u, (n % 7u == 0u) ? 0u : (std::uint32_t(rng()) & 0xffffu));

    m.put(0x4f2950u, 0x20000000u + (std::uint32_t(rng()) & 0xfff0u));
    m.put(0x4f2954u, std::uint32_t(rng()) & 0xffffcu);
    m.put(0x4f295cu, std::uint32_t(rng()));
    if (n % 6u == 5u) {
        m.drop(0x4f2950u);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_127210(v); }, crc_child);
}
void reference(WorldState &s) { original::run_127210(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_GAME_STATE_ALLOC_ALIGNED");
    std::mt19937 rng(0x127210u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
