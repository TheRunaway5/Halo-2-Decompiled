// Validate native TU1.5 AI condition evaluator (29AFD0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_condition_evaluate.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_condition_evaluate_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kIterCount = 0x10050004u;
constexpr std::uint32_t kIterSquad0 = 0x10050100u;
constexpr std::uint32_t kIterSquad1 = 0x10050200u;

void direct_child_stub(WorldState &s, std::uint32_t target) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | (std::uint32_t(random()) & 1u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    if (target == 0x29ac70u || target == 0x22cb90u) {
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x211750u || target == 0x1494f0u) {
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ a0 ^ std::uint32_t(hash));
        s.gp[0] = (target == 0x1494f0u) ? (std::uint32_t(random()) & 0x1ffu) : std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
        return;
    }
    if (target == 0x29b380u) {
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ a0 ^ a1 ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
        return;
    }
    if (target == 0x20d070u) {
        w(s.memory, s.observe, target, s.gp[1], 4, 0u);
        w(s.memory, s.observe, target, s.gp[1] + 8u, 4, 0x10000001u);
        w(s.memory, s.observe, target, kIterCount, 4, 0u);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x20d0d0u) {
        const std::uint32_t k = r(s.memory, kIterCount, 4);
        w(s.memory, s.observe, target, kIterCount, 4, k + 1u);
        s.gp[0] = (k == 0u) ? kIterSquad0 : ((k == 1u) ? kIterSquad1 : 0u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t canonical_branch(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_20b500(WorldState &s) { direct_child_stub(s, 0x20b500u); }
static void run_20b570(WorldState &s) { direct_child_stub(s, 0x20b570u); }
static void run_2802f0(WorldState &s) { direct_child_stub(s, 0x2802f0u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 28u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t cond = 0x10010000u;
    constexpr std::uint32_t out_err = 0x10011000u;
    constexpr std::uint32_t groups_tbl = 0x10012000u;
    constexpr std::uint32_t groups_data = 0x10014000u;
    constexpr std::uint32_t time_g = 0x10016000u;
    constexpr std::uint32_t scen_g = 0x10018000u;
    constexpr std::uint32_t zones = 0x1001a000u;
    constexpr std::uint32_t ai_g = 0x1001c000u;

    // Populate authentic TU1.5 jump tables in memory.
    m.put(0x29b304u, 0x29b035u);
    m.put(0x29b308u, 0x29b047u);
    for (std::uint32_t k = 0; k <= 0x12u; ++k) {
        const std::uint8_t idx = (k == 8u || k == 9u) ? 1u : 0u;
        m.put(0x29b30cu + k, idx, 1);
    }
    static constexpr std::uint32_t kCases[21]{
        0x29b057u, 0x29b067u, 0x29b077u, 0x29b08du, 0x29b0a3u,
        0x29b0abu, 0x29b0c7u, 0x29b105u, 0x29b149u, 0x29b170u,
        0x29b197u, 0x29b1afu, 0x29b1c7u, 0x29b203u, 0x29b23au,
        0x29b279u, 0x29b28au, 0x29b29bu, 0x29b2b3u, 0x29b2e2u,
        0x29b2edu,
    };
    for (std::uint32_t k = 0; k < 21u; ++k) {
        m.put(0x29b320u + k * 4u, kCases[k]);
    }

    const std::uint16_t grp_slot = std::uint16_t(pick(8u));
    const std::uint32_t grp_handle = (std::uint32_t(rng()) << 16u) | grp_slot;
    const std::uint32_t grp_ptr = groups_data + std::uint32_t(grp_slot) * 0x38u;

    m.put(stack, 0x29b301u);
    m.put(stack + 4u, cond);
    m.put(stack + 8u, grp_handle);
    m.put(stack + 0xcu, out_err);

    m.put(0x52be80u, groups_tbl);
    m.put(groups_tbl + 0x44u, groups_data);
    m.put(0x51df54u, time_g);
    m.put(time_g + 0x8u, 1000u);
    m.put(0x4ecc20u, scen_g);
    m.put(scen_g + 0x1bcu, zones);
    m.put(0x50ef04u, std::uint32_t(rng()));
    m.put(0x5020a8u, ai_g);
    m.put(ai_g + 0x36cu, (n & 1u) ? 0xffffffffu : 700u);

    m.put(out_err, std::uint8_t(rng() & 0xffu), 1);
    m.put(kScratch, std::uint32_t(rng()));
    m.put(kIterCount, 0u);
    m.put(kIterSquad0 + 0x2u, std::uint8_t(0u), 1);
    m.put(kIterSquad1 + 0x2u, std::uint8_t((n & 1u) ? 8u : 0u), 1);

    for (std::uint32_t z = 0; z < 4u; ++z)
        m.put(zones + z * 40u + 0x24u, 0x70000000u | z);

    m.put(grp_ptr + 0x18u, 800u);
    m.put(grp_ptr + 0x23u, (shape == 1u) ? std::uint8_t(0u) : std::uint8_t(1u), 1);
    m.put(grp_ptr + 0x24u, std::uint16_t(pick(10u)), 2);
    m.put(grp_ptr + 0x28u, std::uint8_t(n & 1u), 1);
    m.put(grp_ptr + 0x2cu, std::uint16_t(pick(10u)), 2);
    m.put(grp_ptr + 0x30u, std::bit_cast<std::uint32_t>(float(pick(10u)) * 0.1f));
    m.put(grp_ptr + 0x34u, std::uint16_t(pick(10u)), 2);

    const std::uint16_t kind = (shape < 2u) ? 0u : ((shape <= 22u) ? std::uint16_t(shape - 2u) : 25u);
    m.put(cond + 0x0u, kind, 2);
    m.put(cond + 0x2u, (shape == 0u) ? std::uint16_t(3u) : std::uint16_t(0xffffu), 2);
    m.put(cond + 0x4u, (n & 2u) ? std::uint16_t(0xffffu) : grp_slot, 2);
    m.put(cond + 0x6u, std::uint16_t(pick(10u)), 2);
    m.put(cond + 0x8u, std::bit_cast<std::uint32_t>(float(pick(10u)) * 0.1f));
    m.put(cond + 0xcu, (n & 1u) ? std::uint16_t(0xffffu) : std::uint16_t(pick(4u)), 2);
    m.put(cond + 0x30u, (n & 1u) ? std::uint16_t(0xffffu) : std::uint16_t(pick(4u)), 2);
    m.put(cond + 0x34u, std::uint8_t(n & 1u), 1);

    if (shape >= 24u) {
        const std::uint32_t drops[]{cond, 0x52be80u, 0x29b320u, 0x5020a8u};
        m.drop(drops[shape - 24u]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_29afd0(v); },
        route,
        [](auto &v) { direct_child_stub(v, 0x20b500u); },
        [](auto &v) { direct_child_stub(v, 0x20b570u); },
        [](auto &v) { direct_child_stub(v, 0x2802f0u); });
}
void reference(WorldState &s) { original::run_29afd0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_CONDITION_EVALUATE");
    std::mt19937 rng(0x29afd0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
