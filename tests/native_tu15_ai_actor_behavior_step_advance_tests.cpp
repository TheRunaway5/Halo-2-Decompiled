// Validate native TU1.5 AI actor behavior step advance (1FB3C0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_actor_behavior_step_advance.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_actor_behavior_step_advance_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    if (target == 0x1fb2a0u && site == 0x1fb40eu) {
        if (policy == 1u) throw std::runtime_error("step start fault");
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x200a40u && site == 0x1fb422u) {
        if (policy == 2u) throw std::runtime_error("complete fault");
        const auto arg = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ arg ^ std::uint32_t(hash));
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
    const unsigned shape = n % 20u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t table = 0x20020000u;
    constexpr std::uint32_t data = 0x20030000u;
    const auto idx = pick(4u);
    const auto actor = data + idx * 0x888u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1fb3c011u);
    m.put(0x5020c8u, table);
    m.put(table + 0x44u, data);
    m.put(kScratch, std::uint32_t(rng()));

    std::uint16_t state = 1u;
    std::uint8_t gate = 1u;
    std::int8_t cur_step = 0;
    std::int8_t step_count = 3;
    std::uint8_t cb_flag = 0u;
    if (shape < 3u) { state = static_cast<std::uint16_t>(pick(4u) + 2u); }
    else if (shape < 6u) { gate = 0u; }
    else if (shape < 10u) { cur_step = static_cast<std::int8_t>(pick(3u)); step_count = 4; }
    else if (shape < 13u) { cur_step = 2; step_count = 3; cb_flag = 1u; }
    else { cur_step = 3; step_count = 3; cb_flag = 0u; }

    m.put(actor + 0x504u, state, 2);
    m.put(actor + 0x50cu, gate, 1);
    m.put(actor + 0x538u, cb_flag, 1);
    m.put(actor + 0x539u, static_cast<std::uint8_t>(step_count), 1);
    m.put(actor + 0x53au, static_cast<std::uint8_t>(cur_step), 1);
    m.put(actor + 0x5d0u, static_cast<std::uint8_t>(rng()), 1);

    if (shape == 18u) m.drop(actor + 0x504u);
    else if (shape == 19u) m.drop(actor + 0x5d0u);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (pick(0xffffu) << 16u) | idx;
    if (shape == 16u) c.policy = 1u;
    else if (shape == 17u) c.policy = 2u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1fb3c0(v); },
        route);
}
void reference(WorldState &s) { original::run_1fb3c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_ACTOR_BEHAVIOR_STEP_ADVANCE");
    std::mt19937 rng(0x1fb3c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
