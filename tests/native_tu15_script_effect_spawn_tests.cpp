// Validate native TU1.5 script effect spawn for object (2AA360) against its
// source body in source_script_effect_tu15_generated.cpp.
#include "campaign/scripting/native_tu15_script_effect_spawn.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_script_effect_spawn_detail;

namespace {
constexpr std::uint32_t scratch = 0x10000000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0xbad60u || site != 0x2aa380u) {
        throw std::runtime_error("Unexpected 2aa360 dispatch");
    }
    auto hash = mix(entry_hash(s, target), site);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 12u, 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    std::uint32_t ret_val = std::uint32_t(random());
    if (policy == 1u) ret_val &= 0xffff0000u; // ax == 0 -> marker_not_found
    else ret_val = (ret_val & 0xffff0000u) | 1u;
    s.gp[0] = ret_val;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // ret 12
}

void spawn_child(WorldState &s) {
    auto hash = entry_hash(s, 0x179700u);
    for (std::uint32_t off = 4u; off <= 20u; off += 4u) {
        hash = mix(hash, r(s.memory, s.gp[4] + off, 4));
    }
    log_call(hash);
    w(s.memory, s.observe, 0x179700u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 24u; // ret 20
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_179700(WorldState &s) { spawn_child(s); }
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
    const unsigned shape = n % 8u;
    const auto stack = 0x20010100u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0xc0u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(float(int(pick(100u)) - 50) * 0.25f));

    std::uint32_t effect_tag = 0x12340000u | pick(0x1000u);
    std::uint32_t object_datum = 0x56780000u | pick(0x1000u);
    std::uint32_t custom_policy = 0u;

    if (shape == 0u) effect_tag = 0xffffffffu;
    else if (shape == 1u) object_datum = 0xffffffffu;
    else if (shape == 2u) custom_policy = 1u;
    else if (shape == 7u) m.drop(0x46a0d0u);

    m.put(stack + 0x0u, 0x2aa300u + pick(0x100u));
    m.put(stack + 0x4u, effect_tag);
    random_abi(rng, c, stack);
    c.abi.gp[7] = object_datum; // EDI
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2aa360(v); },
        dispatch_child, spawn_child);
}
void reference(WorldState &s) { original::run_2aa360(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SCRIPT_EFFECT_SPAWN");
    std::mt19937 rng(0x2aa360u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
