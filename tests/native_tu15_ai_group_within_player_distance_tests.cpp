// Validate native TU1.5 AI group within-player-distance check (2802F0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_group_within_player_distance.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_group_within_player_distance_detail;

namespace {
constexpr std::uint32_t kActorList = 0x10050000u;
constexpr std::uint32_t kActorIdx = 0x10050010u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0x27caa0u) {
        w(s.memory, s.observe, target, s.gp[6], 4, 0u);
        w(s.memory, s.observe, target, kActorIdx, 4, 0u);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x27cb30u) {
        const std::uint32_t idx = r(s.memory, kActorIdx, 4);
        const std::uint32_t actor = r(s.memory, kActorList + idx * 4u, 4);
        w(s.memory, s.observe, target, kActorIdx, 4, idx + 1u);
        s.gp[0] = actor;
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
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x2803f3u);

    constexpr std::uint32_t players_tbl = 0x10010000u;
    constexpr std::uint32_t players_data = 0x10012000u;
    constexpr std::uint32_t bitset = 0x10014000u;
    constexpr std::uint32_t obj_tbl = 0x10016000u;
    constexpr std::uint32_t obj_data = 0x10018000u;
    constexpr std::uint32_t obj0 = 0x1001a000u;
    constexpr std::uint32_t obj1 = 0x1001b000u;
    constexpr std::uint32_t actor0 = 0x10020000u;
    constexpr std::uint32_t actor1 = 0x10021000u;
    constexpr std::uint32_t pstride = 0x100u;

    m.put(0x4f54f4u, players_tbl);
    m.put(players_tbl + 0x24u, pstride);
    m.put(players_tbl + 0x38u, (shape == 1u) ? 0u : 4u);
    m.put(players_tbl + 0x44u, players_data);
    m.put(players_tbl + 0x48u, bitset);
    m.put(bitset, (shape == 1u) ? 0u : 0xau); // players 1 and 3 active

    m.put(players_data + 1u * pstride + 0x2cu, 0xffffffffu); // no unit
    m.put(players_data + 3u * pstride + 0x2cu, 0x10000003u); // odd slot 3 (exercises bit 0 of handle_index_mask)

    m.put(0x4ecbd0u, obj_tbl);
    m.put(obj_tbl + 0x44u, obj_data);
    m.put(obj_data + 2u * 12u + 8u, obj0);
    m.put(obj_data + 3u * 12u + 8u, (shape == 3u) ? obj1 : obj0);

    // obj0 is far (100, 0, 0); obj1 is close (1, 1, 1)
    m.put(obj0 + 0x30u, std::bit_cast<std::uint32_t>(100.0f));
    m.put(obj0 + 0x34u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(obj0 + 0x38u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(obj1 + 0x30u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(obj1 + 0x34u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(obj1 + 0x38u, std::bit_cast<std::uint32_t>(1.0f));

    m.put(actor0 + 0x238u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(actor0 + 0x23cu, std::bit_cast<std::uint32_t>(0.0f));
    m.put(actor0 + 0x240u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(actor1 + 0x238u, std::bit_cast<std::uint32_t>(50.0f));
    m.put(actor1 + 0x23cu, std::bit_cast<std::uint32_t>(50.0f));
    m.put(actor1 + 0x240u, std::bit_cast<std::uint32_t>(50.0f));

    m.put(kActorIdx, 0u);
    if (shape == 0u) {
        m.put(kActorList + 0u, 0u);
    } else {
        m.put(kActorList + 0u, actor0);
        m.put(kActorList + 4u, actor1);
        m.put(kActorList + 8u, 0u);
    }

    if (shape >= 4u) {
        const std::uint32_t drops[]{0x4f54f4u, bitset, 0x4ecbd0u, obj0};
        m.drop(drops[shape - 4u]);
    }

    random_abi(rng, c, stack);
    c.abi.xmm[3][0] = std::bit_cast<std::uint32_t>(10.0f);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2802f0(v); }, route);
}
void reference(WorldState &s) { original::run_2802f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_GROUP_WITHIN_PLAYER_DISTANCE");
    std::mt19937 rng(0x2802f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
