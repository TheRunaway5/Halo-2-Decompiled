// Validate native TU1.5 vehicle ground-effect / dust emitter (F85C0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_vehicle_ground_effect_emit.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_vehicle_ground_effect_emit_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0xbad60u && (site == 0xf8627u || site == 0xf8652u)) {
        if (policy == 5u) throw std::runtime_error("markers fault");
        const unsigned cnt = (policy == 0u) ? 0u : (site == 0xf8627u ? 2u : 1u);
        const std::uint32_t out = s.gp[3];
        for (unsigned i = 0; i < cnt; ++i) {
            const std::uint32_t base = out + i * 0x70u;
            for (std::uint32_t k = 0; k < 0x70u; k += 4u)
                w(s.memory, s.observe, target, base + k, 4, std::bit_cast<std::uint32_t>(0.5f + float(i)));
        }
        std::mt19937_64 random(hash);
        s.gp[0] = (std::uint32_t(random()) & ~0xffffu) | cnt;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u; // ret 12
        return;
    }
    if (target == 0x148e20u && site == 0xf86a9u) {
        const std::uint32_t out = s.gp[0];
        w(s.memory, s.observe, target, out + 0u, 4, std::bit_cast<std::uint32_t>(0.0f));
        w(s.memory, s.observe, target, out + 4u, 4, std::bit_cast<std::uint32_t>(0.0f));
        w(s.memory, s.observe, target, out + 8u, 4, std::bit_cast<std::uint32_t>(-1.0f));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u; // ret 8
        return;
    }
    if (target == 0x16c620u && site == 0xf872fu) {
        if (policy == 6u) throw std::runtime_error("raycast fault");
        const std::uint32_t hit_out = r(s.memory, s.gp[4] + 24u, 4);
        w(s.memory, s.observe, target, hit_out + 4u, 4, std::bit_cast<std::uint32_t>(0.25f));
        std::mt19937_64 random(hash);
        s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ((policy == 1u) ? 0u : 1u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 28u; // ret 24
        return;
    }
    if (target == 0x122b60u && site == 0xf875eu) {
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
    if (target == 0x179230u && site == 0xf877du) {
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ s.gp[1] ^ s.gp[2] ^ r(s.memory, s.gp[4] + 4u, 4) ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
        return;
    }
    if (target == 0x178e30u && site == 0xf8827u) {
        if (policy == 7u) throw std::runtime_error("spawn fault");
        const std::uint32_t pkt = r(s.memory, s.gp[4] + 4u, 4);
        std::uint32_t acc = r(s.memory, kScratch, 4);
        for (std::uint32_t off = 0u; off < 0x60u; off += 4u)
            acc ^= r(s.memory, pkt + off, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ std::uint32_t(hash));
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
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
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
    const auto stack = 0x20012000u + pick(32u) * 4u;
    constexpr std::uint32_t otbl = 0x20020000u;
    constexpr std::uint32_t odata = 0x20021000u;
    constexpr std::uint32_t obj = 0x20022000u;
    constexpr std::uint32_t tags = 0x20023000u;
    constexpr std::uint32_t vdef = 0x20024000u;
    const auto oslot = pick(7u) | 1u;
    const auto tslot = pick(7u) | 1u;

    // Generous stack window below and above to cover alignment + DF=1 rep stosd!
    for (std::uint32_t at = stack - 0xa00u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0xf8900u);
    m.put(stack + 4u, (pick(0xffffu) << 16u) | oslot);

    m.put(0x4ecbd0u, otbl);
    m.put(otbl + 0x44u, odata);
    m.put(odata + oslot * 12u + 8u, obj);
    m.put(0x4f0414u, tags);
    m.put(tags + (tslot << 4u) + 8u, vdef);
    m.put(0x4f3cd8u, 0x20025000u);
    m.put(0x46a10cu, std::bit_cast<std::uint32_t>(1.5f));
    m.put(0x46a11cu, std::bit_cast<std::uint32_t>(0.5f));
    m.put(0x474d1cu, 0x20026000u);
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));

    m.put(obj + 0x0u, (pick(0xffffu) << 16u) | tslot);
    m.put(obj + 0x370u, std::bit_cast<std::uint32_t>(1.25f));
    m.put(obj + 0x374u, std::bit_cast<std::uint32_t>(0.75f));
    m.put(vdef + 0x2a0u, (shape == 0u) ? 0xffffffffu : (pick(0xffffu) << 16u) | 1u);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 9u) m.drop(0x4ecbd0u);
    else if (shape == 10u) m.drop(0x4f0414u);
    else if (shape == 11u) m.drop(vdef + 0x2a0u);

    random_abi(rng, c, stack);
    if (shape == 1u) c.policy = 0u; // no markers
    else if (shape == 2u) c.policy = 1u; // markers missed ground
    else if (shape == 6u) c.policy = 5u; // markers fault
    else if (shape == 7u) c.policy = 6u; // raycast fault
    else if (shape == 8u) c.policy = 7u; // spawn fault
    else c.policy = 2u; // spawned effects!
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_f85c0(v); }, route);
}
void reference(WorldState &s) { original::run_f85c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VEHICLE_GROUND_EFFECT_EMIT");
    std::mt19937 rng(0xf85c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
