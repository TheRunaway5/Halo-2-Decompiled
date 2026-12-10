// Validate native TU1.5 teleporter entrance proximity mark (1A6930).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/world/native_tu15_teleporter_entrance_mark.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_teleporter_entrance_mark_detail;

namespace {
constexpr std::uint32_t kPlayersBase = 0x20030000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0x1a8f10u && (site == 0x1a697eu || site == 0x1a6a28u)) {
        if (policy == 5u) throw std::runtime_error("iter fault");
        const std::uint32_t iter = s.gp[6];
        const std::uint32_t cur = r(s.memory, iter + 8u, 4);
        const std::uint32_t next = (cur == 0xffffffffu) ? 0u : (cur + 1u);
        const std::uint32_t limit = (policy == 0u) ? 0u : (policy == 1u ? 2u : 3u);
        if (next < limit) {
            w(s.memory, s.observe, target, iter + 0u, 4, kPlayersBase + next * 0x40u);
            w(s.memory, s.observe, target, iter + 8u, 4, next);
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
    if (target == 0xbbe00u && site == 0x1a69bdu) {
        if (policy == 6u) throw std::runtime_error("center fault");
        const std::uint32_t out = s.gp[6];
        const std::uint32_t slot = s.gp[0] & 0xffffu;
        const float dx = (policy == 2u && slot == 3u) ? 0.1f : 5.0f;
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
    throw std::runtime_error("unexpected dispatch");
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
    const unsigned shape = n % 11u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t pair = 0x20020000u;
    constexpr std::uint32_t scen = 0x20021000u;
    constexpr std::uint32_t flags = 0x20022000u;
    constexpr std::uint32_t otbl = 0x20023000u;
    constexpr std::uint32_t odata = 0x20024000u;
    const auto fidx = pick(5u) | 1u;

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1a6897u);

    m.put(pair + 0x0u, fidx);
    m.put(pair + 0x8u, (shape == 0u) ? (1u + pick(10u)) : 0u);
    m.put(0x4ecc20u, scen);
    m.put(scen + 0x11cu, flags);
    m.put(flags + (fidx << 5u) + 0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(flags + (fidx << 5u) + 4u, std::bit_cast<std::uint32_t>(2.0f));
    m.put(flags + (fidx << 5u) + 8u, std::bit_cast<std::uint32_t>(3.0f));
    m.put(0x4f54f4u, 0x20025000u);
    m.put(0x46a130u, std::bit_cast<std::uint32_t>(1.0f));

    m.put(0x4ecbd0u, otbl);
    m.put(otbl + 0x44u, odata);
    for (unsigned i = 0; i < 3u; ++i) {
        const std::uint32_t p = kPlayersBase + i * 0x40u;
        const std::uint32_t slot = 1u + i * 2u; // 1, 3, 5 (odd slots!)
        const std::uint32_t obj = 0x20031000u + i * 0x100u;
        m.put(p + 0x2u, std::uint8_t(pick(256u) & ~0x80u), 1);
        m.put(p + 0x2cu, (pick(0xffffu) << 16u) | slot);
        m.put(odata + slot * 12u + 8u, obj);
        m.put(obj + 0x14u, (i == 0u) ? 0x12345678u : 0xffffffffu); // i=0 mounted, i=1,2 unmounted
    }

    if (shape == 8u) m.drop(pair);
    else if (shape == 9u) m.drop(0x4ecc20u);
    else if (shape == 10u) m.drop(0x4ecbd0u);

    random_abi(rng, c, stack);
    c.abi.gp[0] = pair;
    if (shape == 1u) c.policy = 0u; // no players
    else if (shape == 2u) c.policy = 1u; // none marked
    else if (shape == 6u) c.policy = 5u; // iter fault
    else if (shape == 7u) c.policy = 6u; // center fault
    else c.policy = 2u; // slot 3 marked!
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1a6930(v); }, route);
}
void reference(WorldState &s) { original::run_1a6930(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TELEPORTER_ENTRANCE_MARK");
    std::mt19937 rng(0x1a6930u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
