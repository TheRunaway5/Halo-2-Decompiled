// Validate native TU1.5 AI prop allocate and initialize (274490).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_prop_allocate_and_initialize.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_prop_allocate_and_initialize_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    if (target == 0x274200u && site == 0x27449eu) {
        if (policy == 2u) throw std::runtime_error("alloc fault");
        const auto clump = r(s.memory, s.gp[4] + 4u, 4);
        const auto ptype = r(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ clump ^ ptype ^ std::uint32_t(hash));
        s.gp[0] = (policy == 1u) ? 0xffffffffu : (((clump ^ ptype) << 16u) | std::uint32_t(hash & 0xfu));
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
        return;
    }
    if (target == 0x274020u && site == 0x2744d3u) {
        if (policy == 3u) throw std::runtime_error("populate fault");
        const auto ptype = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[7] ^ ptype ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 16u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    const auto desc = 0x20020000u + pick(16u) * 0x20u;
    constexpr std::uint32_t prop_table = 0x20030000u;
    constexpr std::uint32_t prop_data = 0x20040000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x27449011u);
    m.put(stack + 4u, std::uint32_t(rng()));
    m.put(desc + 0u, std::uint32_t(rng()));
    m.put(desc + 4u, std::uint32_t(rng()));
    m.put(desc + 8u, std::uint32_t(rng()));
    m.put(0x50eef4u, prop_table);
    m.put(prop_table + 0x44u, prop_data);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 13u) m.drop(desc + 8u);
    else if (shape == 14u) m.drop(0x50eef4u);
    else if (shape == 15u) m.drop(desc + 0u);

    random_abi(rng, c, stack);
    c.abi.gp[3] = desc;
    if (shape == 0u) c.policy = 2u;
    else if (shape < 5u) c.policy = 1u;
    else if (shape == 12u) c.policy = 3u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_274490(v); },
        route);
}
void reference(WorldState &s) { original::run_274490(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_PROP_ALLOCATE_AND_INITIALIZE");
    std::mt19937 rng(0x274490u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
