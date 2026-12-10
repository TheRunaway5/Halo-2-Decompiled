// Validate native TU1.5 teleporter pair tick and teleport execution (1A6A40).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/world/native_tu15_teleporter_pair_tick.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_teleporter_pair_tick_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kPlayersData = 0x20030000u;

void exit_probe_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x1a66b0u);
    log_call(hash);
    if (policy == 10u) throw std::runtime_error("exit probe fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x1a66b0u, kScratch, 4, acc ^ s.gp[2] ^ r(s.memory, s.gp[4] + 4u, 4) ^ std::uint32_t(hash));
    const bool blocked = (policy >= 5u && policy <= 7u);
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | (blocked ? 1u : 0u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}

void flag_pose_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x11ef30u);
    log_call(hash);
    const std::uint32_t out_pos = s.gp[1];
    const std::uint32_t out_fac = s.gp[2];
    w(s.memory, s.observe, 0x11ef30u, out_pos + 0u, 4, std::bit_cast<std::uint32_t>(10.0f));
    w(s.memory, s.observe, 0x11ef30u, out_pos + 4u, 4, std::bit_cast<std::uint32_t>(20.0f));
    w(s.memory, s.observe, 0x11ef30u, out_pos + 8u, 4, std::bit_cast<std::uint32_t>(30.0f));
    w(s.memory, s.observe, 0x11ef30u, out_fac, 4, std::bit_cast<std::uint32_t>(1.5f));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void blocked_hud_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x1a6530u);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x1a6530u, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void blocked_notify_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0xb2cd0u);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0xb2cd0u, kScratch, 4, acc ^ s.gp[1] ^ std::uint32_t(hash));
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
    if (target == 0x1a8f10u && (site == 0x1a6ab1u || site == 0x1a6b4eu)) {
        if (policy == 11u) throw std::runtime_error("iter fault");
        const std::uint32_t iter = s.gp[6];
        const std::uint32_t cur = r(s.memory, iter + 0xcu, 4);
        const std::uint32_t next = (cur == 0xffffffffu) ? 0u : (cur + 1u);
        const std::uint32_t limit = (policy == 0u) ? 0u : 2u;
        if (next < limit) {
            const std::uint32_t pslot = 1u + next * 2u; // slots 1, 3
            w(s.memory, s.observe, target, iter + 0u, 4, kPlayersData + pslot * 0x21cu);
            w(s.memory, s.observe, target, iter + 8u, 4, 0x00010000u | pslot);
            w(s.memory, s.observe, target, iter + 0xcu, 4, next);
            s.gp[0] = (s.gp[0] & ~0xffu) | 1u;
        } else {
            s.gp[0] = s.gp[0] & ~0xffu;
        }
        std::mt19937_64 random(hash);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0xbbe00u && site == 0x1a6addu) {
        const std::uint32_t out = s.gp[6];
        const std::uint32_t slot = s.gp[0] & 0xffffu;
        const float dx = (policy == 1u) ? 50.0f : (slot == 3u ? 0.1f : 0.4f);
        w(s.memory, s.observe, target, out + 0u, 4, std::bit_cast<std::uint32_t>(1.0f + dx));
        w(s.memory, s.observe, target, out + 4u, 4, std::bit_cast<std::uint32_t>(2.0f));
        w(s.memory, s.observe, target, out + 8u, 4, std::bit_cast<std::uint32_t>(3.0f));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if ((target == 0x1a87a0u && site == 0x1a6c0bu) ||
        (target == 0x30bd0u && site == 0x1a6c3du) ||
        (target == 0xbba80u && site == 0x1a6c45u) ||
        (target == 0x18a2a0u && site == 0x1a6c75u)) {
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ s.gp[1] ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0xb95d0u && site == 0x1a6c60u) {
        if (policy == 12u) throw std::runtime_error("teleport fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ s.gp[1] ^ s.gp[2] ^ r(s.memory, s.gp[4] + 4u, 4) ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u; // ret 12
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::single_spill(x, status);
}
static long double native_fpatan(long double y, long double x) {
    return halo2::native_tu15_x87::fpatan(y, x);
}
static long double native_fcos(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::fcos(x, status);
}
static long double native_fsin(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::fsin(x, status);
}
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_1a66b0(WorldState &s) { exit_probe_stub(s); }
static void run_11ef30(WorldState &s) { flag_pose_stub(s); }
static void run_1a6530(WorldState &s) { blocked_hud_stub(s); }
static void run_b2cd0(WorldState &s) { blocked_notify_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 15u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t pair = 0x20020000u;
    constexpr std::uint32_t scen = 0x20021000u;
    constexpr std::uint32_t flags = 0x20022000u;
    constexpr std::uint32_t ptbl = 0x20023000u;
    constexpr std::uint32_t otbl = 0x20024000u;
    constexpr std::uint32_t odata = 0x20025000u;
    constexpr std::uint32_t gglob = 0x20026000u;
    constexpr std::uint32_t tags = 0x20027000u;
    constexpr std::uint32_t matg = 0x20028000u;
    constexpr std::uint32_t mp_info = 0x20029000u;
    constexpr std::uint32_t mp_rt = 0x2002a000u;
    constexpr std::uint32_t gt = 0x2002b000u;
    const auto ent_idx = pick(5u) | 1u;
    const auto ex_idx = (pick(5u) + 1u) | 1u;
    const auto tslot = pick(7u) | 1u;

    for (std::uint32_t at = stack - 0x80u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1a690du);
    m.put(stack + 4u, pair);

    m.put(pair + 0x0u, ent_idx);
    m.put(pair + 0x4u, ex_idx);
    m.put(pair + 0x8u, (shape == 0u) ? (1u + pick(8u)) : 0u);
    m.put(pair + 0xcu, (shape == 6u) ? (1u + pick(8u)) : 0u);

    m.put(0x4ecc20u, scen);
    m.put(scen + 0x11cu, flags);
    m.put(flags + (ent_idx << 5u) + 0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(flags + (ent_idx << 5u) + 4u, std::bit_cast<std::uint32_t>(2.0f));
    m.put(flags + (ent_idx << 5u) + 8u, std::bit_cast<std::uint32_t>(3.0f));
    m.put(flags + (ent_idx << 5u) + 0xcu, std::bit_cast<std::uint32_t>(0.5f));
    m.put(0x46a130u, std::bit_cast<std::uint32_t>(1.0f));

    m.put(0x4f54f4u, ptbl);
    m.put(ptbl + 0x44u, kPlayersData);
    m.put(0x4ecbd0u, otbl);
    m.put(otbl + 0x44u, odata);
    for (unsigned i = 0; i < 2u; ++i) {
        const std::uint32_t pslot = 1u + i * 2u; // 1, 3
        const std::uint32_t p = kPlayersData + pslot * 0x21cu;
        const std::uint32_t obj = 0x20040000u + i * 0x100u;
        const std::uint8_t f3 = (shape == 3u) ? 1u : 0u;
        const std::int16_t uidx = (shape == 4u || shape == 7u) ? -1 : 0;
        m.put(p + 0x3u, f3, 1);
        m.put(p + 0x28u, static_cast<std::uint16_t>(uidx), 2);
        m.put(p + 0x2cu, (pick(0xffffu) << 16u) | pslot);
        m.put(odata + pslot * 12u + 8u, obj);
        m.put(obj + 0x14u, 0xffffffffu);
        m.put(obj + 0x70u, std::bit_cast<std::uint32_t>(0.8f));
        m.put(obj + 0x74u, std::bit_cast<std::uint32_t>(0.6f));
        m.put(obj + 0x78u, std::bit_cast<std::uint32_t>(0.0f));
    }

    m.put(0x474d10u, 0x20045000u);
    m.put(0x4ecc1cu, gglob);
    m.put(gglob + 0x16cu, (pick(0xffffu) << 16u) | tslot);
    m.put(0x4f0414u, tags);
    m.put(tags + (tslot << 4u) + 8u, matg);
    m.put(matg + 0xcu, mp_info);
    m.put(mp_info + 0x534u, mp_rt);
    m.put(mp_rt + 0x4u, std::bit_cast<std::uint32_t>(0.5f));
    m.put(0x51df54u, gt);
    m.put(gt + 0x2u, 30u, 2);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 12u) m.drop(pair);
    else if (shape == 13u) m.drop(0x4ecc20u);
    else if (shape == 14u) m.drop(0x4ecbd0u);

    random_abi(rng, c, stack);
    if (shape == 1u) c.policy = 0u; // no players
    else if (shape == 2u) c.policy = 1u; // out of range
    else if (shape == 6u) c.policy = 5u; // blocked timer dec
    else if (shape == 7u) c.policy = 6u; // blocked no hud
    else if (shape == 8u) c.policy = 7u; // blocked with hud
    else if (shape == 9u) c.policy = 10u; // exit probe fault
    else if (shape == 10u) c.policy = 11u; // iter fault
    else if (shape == 11u) c.policy = 12u; // teleport fault
    else c.policy = 2u; // exit clear!
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1a6a40(v); },
        route,
        [](auto &v) { exit_probe_stub(v); },
        [](auto &v) { flag_pose_stub(v); },
        [](auto &v) { blocked_hud_stub(v); },
        [](auto &v) { blocked_notify_stub(v); });
}
void reference(WorldState &s) { original::run_1a6a40(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TELEPORTER_PAIR_TICK");
    std::mt19937 rng(0x1a6a40u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
