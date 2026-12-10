// Validate native TU1.5 teleporter exit probe and blocking-player mark (1A66B0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/world/native_tu15_teleporter_exit_probe.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_teleporter_exit_probe_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void shape_query_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x24f200u);
    log_call(hash);
    if (policy == 6u) throw std::runtime_error("shape query fault");
    const std::uint32_t shapes = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t pt = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t out = r(s.memory, s.gp[4] + 12u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x24f200u, kScratch, 4, acc ^ shapes ^ r(s.memory, pt, 4) ^ r(s.memory, pt + 4u, 4) ^ r(s.memory, pt + 8u, 4) ^ std::uint32_t(hash));
    // Write blocking object handle into out (esp_after_ret + 0x34u = out + 0).
    if (policy == 2u) w(s.memory, s.observe, 0x24f200u, out, 4, 0xffffffffu);
    else if (policy == 3u) w(s.memory, s.observe, 0x24f200u, out, 4, 0x00010003u); // slot 3 (non-unit type)
    else if (policy == 4u) w(s.memory, s.observe, 0x24f200u, out, 4, 0x00020005u); // slot 5 (biped, no player)
    else w(s.memory, s.observe, 0x24f200u, out, 4, 0x00030007u); // slot 7 (biped, valid player)
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ((policy == 1u) ? 0u : 1u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // ret 12
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0x32a660u && site == 0x1a66b5u) {
        // _chkstk allocates eax bytes on the stack and pops return addr.
        s.gp[4] = s.gp[4] + 4u - s.gp[0];
        return;
    }
    if (target == 0xe1b40u && site == 0x1a670cu) {
        if (policy == 5u) throw std::runtime_error("dims fault");
        const std::uint32_t p_rad = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t p_h = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t p_ext = s.gp[1];
        w(s.memory, s.observe, target, p_rad, 4, std::bit_cast<std::uint32_t>(0.35f));
        w(s.memory, s.observe, target, p_h, 4, std::bit_cast<std::uint32_t>(0.9f));
        w(s.memory, s.observe, target, p_ext, 4, 0x12345678u);
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u; // ret 8
        return;
    }
    if (target == 0x16d2a0u && site == 0x1a676bu) {
        std::uint32_t acc = r(s.memory, kScratch, 4);
        for (std::uint32_t off = 4u; off <= 32u; off += 4u)
            acc ^= r(s.memory, s.gp[4] + off, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ((policy == 0u) ? 0u : 1u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 36u; // ret 32
        return;
    }
    if (target == 0xb1a40u && site == 0x1a680du) {
        if (policy == 7u) throw std::runtime_error("notify fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ r(s.memory, s.gp[4] + 4u, 4) ^ r(s.memory, s.gp[4] + 8u, 4) ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u; // ret 8
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_24f200(WorldState &s) { shape_query_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20020000u + pick(32u) * 4u;
    const auto low_esp = stack - 0xb85cu;
    constexpr std::uint32_t ptbl = 0x20030000u;
    constexpr std::uint32_t pdata = 0x20031000u;
    constexpr std::uint32_t scen = 0x20032000u;
    constexpr std::uint32_t flags = 0x20033000u;
    constexpr std::uint32_t pair = 0x20034000u;
    constexpr std::uint32_t otbl = 0x20035000u;
    constexpr std::uint32_t odata = 0x20036000u;
    constexpr std::uint32_t obj3 = 0x20037000u;
    constexpr std::uint32_t obj5 = 0x20038000u;
    constexpr std::uint32_t obj7 = 0x20039000u;
    const auto pslot = pick(5u) | 1u;
    const auto bslot = (pick(3u) + 1u) | 1u;
    const auto flag_idx = pick(5u) | 1u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = low_esp - 0x80u; at < low_esp + 0xc0u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1a6b8eu);
    m.put(stack + 4u, (pick(0xffffu) << 16u) | pslot);

    m.put(0x4f54f4u, ptbl);
    m.put(ptbl + 0x44u, pdata);
    m.put(pdata + pslot * 0x21cu + 0x2cu, (pick(0xffffu) << 16u) | 1u);
    m.put(pdata + bslot * 0x21cu + 0x2u, std::uint8_t(pick(256u) & ~4u), 1);

    m.put(0x4ecc20u, scen);
    m.put(scen + 0x11cu, flags);
    m.put(pair + 0x4u, flag_idx);
    m.put(flags + (flag_idx << 5u) + 0u, std::bit_cast<std::uint32_t>(1.5f));
    m.put(flags + (flag_idx << 5u) + 4u, std::bit_cast<std::uint32_t>(-2.25f));
    m.put(flags + (flag_idx << 5u) + 8u, std::bit_cast<std::uint32_t>(3.0f));
    m.put(0x46a0ccu, std::bit_cast<std::uint32_t>(0.5f));

    m.put(0x4ecbd0u, otbl);
    m.put(otbl + 0x44u, odata);
    m.put(odata + 3u * 12u + 8u, obj3);
    m.put(odata + 5u * 12u + 8u, obj5);
    m.put(odata + 7u * 12u + 8u, obj7);
    m.put(obj3 + 0xaau, 4u, 1); // bit (1<<4) & 3 == 0 (non-unit)
    m.put(obj5 + 0xaau, 0u, 1); // biped
    m.put(obj5 + 0x13cu, 0xffffffffu);
    m.put(obj7 + 0xaau, (n & 1u) ? 0u : 1u, 1); // biped or vehicle
    m.put(obj7 + 0x13cu, (pick(0xffffu) << 16u) | bslot);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 9u) m.drop(0x4f54f4u);
    else if (shape == 10u) m.drop(0x4ecc20u);
    else if (shape == 11u) m.drop(0x4ecbd0u);

    random_abi(rng, c, stack);
    c.abi.gp[2] = pair;
    if (shape <= 5u) c.policy = shape;
    else if (shape == 6u) c.policy = 5u;
    else if (shape == 7u) c.policy = 6u;
    else if (shape == 8u) c.policy = 7u;
    else c.policy = 4u;
    if (shape == 5u) c.policy = 8u; // blocked_player_marked!
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1a66b0(v); },
        route,
        [](auto &v) { shape_query_stub(v); });
}
void reference(WorldState &s) { original::run_1a66b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TELEPORTER_EXIT_PROBE");
    std::mt19937 rng(0x1a66b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
