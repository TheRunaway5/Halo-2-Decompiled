// Validate native TU1.5 AI squad vocalization dialogue gate (203B60).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_squad_dialogue_gate.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_squad_dialogue_gate_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kGateRet = 0x10050004u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    if (target == 0xc1e90u) {
        const std::uint32_t arg = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ arg ^ s.gp[2] ^ std::uint32_t(hash));
        s.gp[0] = (std::uint32_t(random()) & ~0xffu) | (r(s.memory, kGateRet, 4) & 0xffu);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
        return;
    }
    if (target == 0x160a60u) {
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ a0 ^ a1 ^ std::uint32_t(hash));
        s.gp[0] = (std::uint32_t(random()) & ~0xffu) | (r(s.memory, kGateRet, 4) & 0xffu);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
        return;
    }
    if (target == 0x213d30u) {
        std::uint32_t x = acc ^ std::uint32_t(hash);
        for (std::uint32_t off = 4u; off <= 24u; off += 4u) x ^= r(s.memory, s.gp[4] + off, 4);
        w(s.memory, s.observe, target, kScratch, 4, x);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 28u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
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
    const unsigned shape = n % 12u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x203bfeu);

    constexpr std::uint32_t squads_tbl = 0x10010000u;
    constexpr std::uint32_t squads_data = 0x10012000u;
    constexpr std::uint32_t game_g = 0x10016000u;
    constexpr std::uint32_t dlg_g = 0x10018000u;

    const std::uint16_t slot = std::uint16_t(pick(16u));
    const std::uint32_t squad_handle = (std::uint32_t(rng()) << 16u) | slot;
    m.put(0x52be7cu, squads_tbl);
    m.put(squads_tbl + 0x44u, squads_data);
    m.put(0x4f3218u, game_g);
    m.put(0x5020c4u, dlg_g);
    m.put(kScratch, std::uint32_t(rng()));

    std::int8_t team = 1;
    std::uint32_t mode = 1u;
    std::uint32_t gate_ret = 0u;
    if (shape == 1u) { team = -1; }
    else if (shape == 2u) { team = (n & 1u) ? -2 : 16; mode = 1u; }
    else if (shape == 3u) { team = std::int8_t(pick(16u)); mode = 1u; gate_ret = 0u; } // inverted -> suppressed
    else if (shape == 4u) { team = std::int8_t(pick(16u)); mode = 1u; gate_ret = 1u; } // inverted -> dispatched
    else if (shape == 5u) { team = std::int8_t(pick(16u)); mode = 2u; gate_ret = 1u; } // mp suppressed
    else if (shape == 6u) { team = std::int8_t(pick(16u)); mode = 2u; gate_ret = 0u; } // mp dispatched
    else if (shape == 7u) { team = 2; mode = 3u; } // other mode suppressed (team != 1)
    else if (shape == 8u) { team = 1; mode = 3u; } // other mode dispatched (team == 1)

    m.put(squads_data + std::uint32_t(slot) * 0x98u + 0x76u, std::uint8_t(team), 1);
    m.put(game_g + 0x8u, mode);
    m.put(kGateRet, gate_ret);

    if (shape >= 9u) {
        const std::uint32_t drops[]{0x52be7cu, squads_data, 0x4f3218u};
        m.drop(drops[shape - 9u]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = squad_handle;
    const std::uint16_t voc = (shape == 0u) ? std::uint16_t(0x10u + pick(64u))
        : ((n & 1u) ? std::uint16_t(0x77u) : std::uint16_t(0x78u));
    c.abi.gp[7] = (c.abi.gp[7] & ~0xffffu) | voc;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_203b60(v); }, route);
}
void reference(WorldState &s) { original::run_203b60(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_SQUAD_DIALOGUE_GATE");
    std::mt19937 rng(0x203b60u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
