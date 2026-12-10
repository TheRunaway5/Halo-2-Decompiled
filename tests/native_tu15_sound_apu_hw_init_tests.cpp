// Validate native TU1.5 sound APU hardware register initialization (38E8C9)
// against its source body in source_sound_configuration_tu15_generated.cpp.
#include "audio/native_tu15_sound_apu_hw_init.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_apu_hw_init_detail;

namespace {
constexpr std::uint32_t scratch = 0x10020000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x38e574u && target != 0x38e5abu && target != 0x38e606u) {
        s.required(site, target, tail);
        return;
    }
    auto hash = entry_hash(s, target ^ (site << 1u) ^ (tail ? 1u : 0u));
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}

void fifo_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x38e75bu);
    log_call(hash);
    w(s.memory, s.observe, 0x38e75bu, scratch + 4u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_38e75b(WorldState &s) { fifo_child(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    const std::uint32_t regs[]{
        0xfe801004u, 0xfe801100u, 0xfe802000u, 0xfe801500u, 0xfe801504u, 0xfe801508u, 0xfe80150cu,
        0xfe801104u, 0xfe801108u, 0xfe80111cu, 0xfe801124u, 0xfe801138u, 0xfe801158u,
        0xfe80112cu, 0xfe801130u, 0xfe801140u, 0xfe801144u, 0xfe801150u, 0xfe801154u,
    };
    for (std::uint32_t raddr : regs) m.put(raddr, 0u);
    m.put(scratch, 0u);
    m.put(scratch + 4u, 0u);
    m.put(stack, 0x380000u);

    if ((n % 8u) == 7u) {
        m.denied_write = regs[pick(19u)];
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38e8c9(v); },
                         dispatch_child, fifo_child);
}
void reference(WorldState &s) { original::run_38e8c9(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_APU_HW_INIT");
    std::mt19937 rng(0x38e8c9u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
