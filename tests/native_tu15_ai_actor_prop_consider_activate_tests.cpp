// Validate native TU1.5 AI actor prop consider activate (265620).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_actor_prop_consider_activate.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_actor_prop_consider_activate_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kCharDef = 0x20025000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    if (target == 0x213d30u && site == 0x26568au) {
        if (policy == 2u) throw std::runtime_error("vocalize fault");
        std::uint32_t mixv = acc ^ std::uint32_t(hash);
        for (std::uint32_t i = 1u; i <= 6u; ++i) mixv ^= r(s.memory, s.gp[4] + i * 4u, 4);
        w(s.memory, s.observe, target, kScratch, 4, mixv);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 28u;
        return;
    }
    if (target == 0x1ecd00u && site == 0x2656b3u) {
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
        s.gp[0] = kCharDef;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x25980u && site == 0x2656c0u) {
        if (policy == 3u) throw std::runtime_error("random fault");
        const float roll = (policy == 1u) ? 0.25f : 0.75f;
        s.fp.push(static_cast<long double>(roll));
        w(s.memory, s.observe, target, kScratch, 4, acc ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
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
    const unsigned shape = n % 24u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t actors_table = 0x20020000u;
    constexpr std::uint32_t actors_data = 0x20030000u;
    constexpr std::uint32_t refs_table = 0x20021000u;
    constexpr std::uint32_t refs_data = 0x20022000u;

    const auto actor_idx = pick(4u);
    const auto ref_idx = pick(4u);
    const auto actor_handle = (pick(0xffffu) << 16u) | actor_idx;
    const auto ref_handle = (pick(0xffffu) << 16u) | ref_idx;
    const auto actor = actors_data + actor_idx * 0x888u;
    const auto prop_ref = refs_data + ref_idx * 0x3cu;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x26562011u);
    m.put(kScratch, std::uint32_t(rng()));

    m.put(0x5020c8u, actors_table);
    m.put(actors_table + 0x44u, actors_data);
    m.put(0x50eef0u, refs_table);
    m.put(refs_table + 0x44u, refs_data);
    m.put(0x4f3cd8u, 0x20026000u);

    m.put(prop_ref + 0x20u, std::uint32_t(rng()));
    m.put(actor + 0x54u, std::uint32_t(rng()));
    m.put(actor + 0x35cu, static_cast<std::uint8_t>(rng()), 1);

    m.put(actor + 0x368u, (shape < 3u) ? (ref_handle ^ 1u) : ref_handle);
    m.put(actor + 0x35eu, (shape >= 3u && shape < 9u) ? 1u : 0u, 1);
    m.put(actor + 0x18u, (shape >= 3u && shape < 6u) ? 0xffffffffu : (0x00010000u | pick(8u)));
    m.put(actor + 0x35au, (shape == 9u) ? 1u : 0u, 2);
    m.put(actor + 0x358u, (shape == 10u) ? 1u : (shape == 11u ? 4u : 2u), 2);

    const float threshold = (shape >= 12u && shape < 16u) ? 0.75f
                          : ((shape >= 16u && shape < 20u) ? 0.25f : 0.5f);
    m.put(kCharDef + 0x0cu, std::bit_cast<std::uint32_t>(threshold));

    if (shape == 22u) m.drop(actor + 0x368u);
    else if (shape == 23u) m.drop(kCharDef + 0x0cu);

    random_abi(rng, c, stack);
    c.abi.gp[0] = actor_handle;
    c.abi.gp[1] = ref_handle;
    if (shape == 20u) c.policy = 2u;
    else if (shape == 21u) c.policy = 3u;
    else if (shape >= 12u && shape < 16u) c.policy = 1u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_265620(v); },
        route);
}
void reference(WorldState &s) { original::run_265620(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_ACTOR_PROP_CONSIDER_ACTIVATE");
    std::mt19937 rng(0x265620u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
