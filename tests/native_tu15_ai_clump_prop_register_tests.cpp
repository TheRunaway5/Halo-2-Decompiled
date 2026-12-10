// Validate native TU1.5 AI clump prop register (274450).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_clump_prop_register.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_clump_prop_register_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void alloc_init_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x274490u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("alloc init fault");
    const std::uint32_t arg = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x274490u, kScratch, 4, acc ^ s.gp[3] ^ arg ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0x273b70u && site == 0x274473u) {
        if (policy == 1u) throw std::runtime_error("fill fault");
        const auto arg_obj = r(s.memory, s.gp[4] + 4u, 4);
        const auto arg_clump = r(s.memory, s.gp[4] + 8u, 4);
        const auto arg_neg1 = r(s.memory, s.gp[4] + 12u, 4);
        const auto arg_desc = r(s.memory, s.gp[4] + 16u, 4);
        const auto arg_one = r(s.memory, s.gp[4] + 20u, 4);
        w(s.memory, s.observe, target, arg_desc + 0u, 4, arg_obj ^ arg_one);
        w(s.memory, s.observe, target, arg_desc + 4u, 4, arg_clump ^ arg_neg1);
        w(s.memory, s.observe, target, arg_desc + 8u, 4, std::uint32_t(hash & 0xffffu));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 24u;
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_274490(WorldState &s) { alloc_init_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 14u;
    const auto stack = 0x20010400u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x27445011u);
    m.put(0x4eabc8u, std::uint32_t(rng()));
    m.put(0x4eabccu, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 2u) m.drop(0x4eabccu);
    else if (shape == 3u) m.drop(0x4eabc8u);

    random_abi(rng, c, stack);
    if (shape == 0u) c.policy = 1u;
    else if (shape == 1u) c.policy = 2u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_274450(v); },
        route,
        [](auto &v) { alloc_init_stub(v); });
}
void reference(WorldState &s) { original::run_274450(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_CLUMP_PROP_REGISTER");
    std::mt19937 rng(0x274450u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
