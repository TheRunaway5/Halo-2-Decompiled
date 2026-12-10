// Validate native TU1.5 teleporter blocked HUD message dispatch (1A6530).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/world/native_tu15_teleporter_blocked_hud_message.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_teleporter_blocked_hud_message_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0x32a8edu && site == 0x1a6565u) {
        if (policy == 1u) throw std::runtime_error("format fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ r(s.memory, s.gp[4] + 4u, 4) ^ r(s.memory, s.gp[4] + 8u, 4) ^ r(s.memory, s.gp[4] + 12u, 4) ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u; // cdecl: caller adds 0xc
        return;
    }
    if (target == 0x1a9d90u && site == 0x1a65ccu) {
        if (policy == 2u) throw std::runtime_error("string lookup fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ s.gp[7] ^ r(s.memory, s.gp[4] + 4u, 4) ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
        return;
    }
    if (target == 0x25aaf1u && site == 0x1a65dbu) {
        if (policy == 3u) throw std::runtime_error("hud send fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ r(s.memory, s.gp[4] + 4u, 4) ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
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
    const unsigned shape = n % 12u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t ptbl = 0x20020000u;
    constexpr std::uint32_t pdata = 0x20021000u;
    constexpr std::uint32_t gglob = 0x20022000u;
    constexpr std::uint32_t tags = 0x20023000u;
    constexpr std::uint32_t matg = 0x20024000u;
    constexpr std::uint32_t mp_info = 0x20025000u;
    constexpr std::uint32_t mp_rt = 0x20026000u;
    constexpr std::uint32_t hud_g = 0x20027000u;
    const auto pslot = pick(7u) | 1u;
    const auto tslot = pick(7u) | 1u;

    for (std::uint32_t at = stack - 0x240u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1a6d17u);

    m.put(0x4f54f4u, ptbl);
    m.put(ptbl + 0x44u, pdata);
    m.put(pdata + pslot * 0x21cu + 0x28u, static_cast<std::uint16_t>(int(pick(4u)) - 1), 2);
    m.put(0x4ecc1cu, gglob);
    m.put(gglob + 0x16cu, (pick(0xffffu) << 16u) | tslot);
    m.put(0x4f0414u, tags);
    m.put(tags + (tslot << 4u) + 8u, matg);
    m.put(matg + 0x8u, (shape == 0u) ? 0u : 1u);
    m.put(matg + 0xcu, mp_info);
    m.put(mp_info + 0x534u, mp_rt);
    m.put(mp_rt + 0xf8u, std::uint32_t(rng()));
    m.put(0x51df94u, (shape == 1u) ? 0u : hud_g);
    m.put(hud_g + 0x3fcu, (shape == 2u) ? 0xffffffffu : (pick(0xffffu) << 16u) | 1u);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 9u) m.drop(0x4f54f4u);
    else if (shape == 10u) m.drop(0x4ecc1cu);
    else if (shape == 11u) m.drop(hud_g + 0x3fcu);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (pick(0xffffu) << 16u) | pslot;
    if (shape == 6u) c.policy = 1u;
    else if (shape == 7u) c.policy = 2u;
    else if (shape == 8u) c.policy = 3u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1a6530(v); }, route);
}
void reference(WorldState &s) { original::run_1a6530(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TELEPORTER_BLOCKED_HUD_MESSAGE");
    std::mt19937 rng(0x1a6530u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
