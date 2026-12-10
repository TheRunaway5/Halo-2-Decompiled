// Validate native TU1.5 full player departure teardown (155920).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_player_departure_teardown.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_player_departure_teardown_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kActor0 = 0x20028000u;
constexpr std::uint32_t kActor1 = 0x20028400u;
constexpr std::uint32_t kActorCounter = 0x10050020u;

void stub_6a9a0(WorldState &s) {
    const auto hash = entry_hash(s, 0x6a9a0u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("clear session fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x6a9a0u, kScratch, 4, acc ^ s.gp[0] ^ s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void stub_15a860(WorldState &s) {
    const auto hash = entry_hash(s, 0x15a860u);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("left notify fault");
    const std::uint32_t acc = r(s.memory, kScratch + 4u, 4);
    w(s.memory, s.observe, 0x15a860u, kScratch + 4u, 4, acc ^ s.gp[6] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0xb9390u && site == 0x155973u) {
        const std::uint32_t acc = r(s.memory, kScratch + 8u, 4);
        w(s.memory, s.observe, target, kScratch + 8u, 4, acc ^ s.gp[1] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0xbcee0u && (site == 0x1559a8u || site == 0x1559c8u)) {
        const std::uint32_t cur = r(s.memory, kActorCounter, 4);
        w(s.memory, s.observe, target, kActorCounter, 4, cur + 1u);
        s.gp[0] = (cur == 0u) ? kActor0 : ((cur == 1u) ? kActor1 : 0u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // stdcall ret 4 + return addr
        return;
    }
    if (target == 0x14f620u && site == 0x1559d6u) {
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // stdcall ret 4 + return addr
        return;
    }
    if (target == 0x18a0c0u && site == 0x155a2du) {
        const std::uint32_t acc = r(s.memory, kScratch + 12u, 4);
        w(s.memory, s.observe, target, kScratch + 12u, 4, acc ^ s.gp[0] ^ s.gp[1] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x16b16au && site == 0x155a3au) {
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u; // stdcall ret 8 + return addr
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_6a9a0(WorldState &s) { stub_6a9a0(s); }
static void run_15a860(WorldState &s) { stub_15a860(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t ptbl = 0x20020000u;
    constexpr std::uint32_t pdata = 0x20021000u;
    constexpr std::uint32_t otbl = 0x20024000u;
    constexpr std::uint32_t odata = 0x20025000u;
    constexpr std::uint32_t unit_obj = 0x20026000u;
    constexpr std::uint32_t gm = 0x20027000u;
    constexpr std::uint32_t pmap = 0x20029000u;
    constexpr std::uint32_t gtime = 0x2002a000u;

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x155ac0u);

    const std::uint32_t pidx = pick(8u);
    const std::uint32_t handle = (0x8600u << 16u) | pidx;
    m.put(stack + 4u, handle);

    const bool has_unit = (shape == 1u || shape == 3u || shape == 4u);
    const bool is_sp = (shape == 1u || shape == 3u || shape == 4u);
    const bool has_net = (shape == 2u || shape == 3u || shape == 5u);
    const bool has_local = (shape == 2u || shape == 3u || shape == 6u);

    m.put(0x4f54f4u, ptbl);
    m.put(ptbl + 0x44u, pdata);
    const std::uint32_t p = pdata + pidx * 0x21cu;
    m.put(p + 0x2u, std::uint32_t((rng() & 0xffffu) | 1u), 2);
    m.put(p + 0x10u, 0u);
    m.put(p + 0x14u, std::uint32_t(rng()));
    m.put(p + 0x18u, std::uint32_t(rng() & 0xffffu), 2);
    m.put(p + 0x1au, 2u, 2);
    m.put(p + 0x1cu, 3u, 2);
    m.put(p + 0x20u, 4u);
    const std::uint32_t ctrl_idx = has_local ? pick(4u) : 0xffffffffu;
    const std::uint16_t user_idx = has_local ? std::uint16_t(pick(4u)) : 0xffffu;
    m.put(p + 0x24u, ctrl_idx);
    m.put(p + 0x28u, user_idx, 2);
    const std::uint32_t uidx = 5u;
    m.put(p + 0x2cu, has_unit ? ((0x9200u << 16u) | uidx) : 0xffffffffu);
    m.put(p + 0x30u, 0x12345678u);

    m.put(0x4ecbd0u, otbl);
    m.put(otbl + 0x44u, odata);
    m.put(odata + uidx * 12u + 8u, unit_obj);
    m.put(unit_obj + 0x10bu, std::uint32_t(rng() & 0xfbu), 1);

    m.put(0x4f3218u, gm);
    m.put(gm + 0xcu, is_sp ? 4u : 2u, 1);
    m.put(kActor0 + 0x2a8u, handle);
    m.put(kActor1 + 0x2a8u, handle ^ 1u);
    m.put(kActorCounter, (shape == 4u) ? 2u : 0u);

    m.put(0x4dc040u, has_net ? 1u : 0u, 1);
    m.put(0x4dc04bu, 0u, 1);
    m.put(0x4dc04cu, 0x2002b000u);

    m.put(0x4f54f0u, pmap);
    m.put(pmap + 0x0u, 4u);
    m.put(pmap + 0x8u, 2u, 2);
    m.put(pmap + 0xau, 2u, 2);
    for (std::uint32_t i = 0u; i < 4u; ++i) {
        m.put(pmap + 0xcu + i * 4u, handle);
        m.put(pmap + 0x1cu + i * 4u, handle);
    }

    m.put(0x51df54u, gtime);
    m.put(gtime + 0x8u, 0x1234u + pick(1000u));

    for (std::uint32_t off = 0u; off < 16u; off += 4u) m.put(kScratch + off, std::uint32_t(rng()));

    if (shape == 7u) m.drop(otbl);
    else if (shape == 8u) m.drop(pmap);

    random_abi(rng, c, stack);
    if (shape == 5u) c.policy = 2u;
    else if (shape == 6u) c.policy = 3u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_155920(v); }, route,
        [](auto &v) { stub_6a9a0(v); },
        [](auto &v) { stub_15a860(v); });
}
void reference(WorldState &s) { original::run_155920(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PLAYER_DEPARTURE_TEARDOWN");
    std::mt19937 rng(0x155920u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
