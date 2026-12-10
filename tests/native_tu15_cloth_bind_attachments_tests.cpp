// Validate native TU1.5 cloth attachment marker sorter and binder (119880).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_cloth_bind_attachments.hpp"
#include <cmath>

using namespace frame_misc_harness;
namespace owner = halo2::native_cloth_bind_attachments_detail;

namespace {
void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0xbad60u && site == 0x119902u) {
        if (policy == 5u) throw std::runtime_error("get markers fault");
        const std::uint32_t out = s.gp[3];
        const unsigned cnt = (policy == 0u) ? 0u : (policy == 1u ? 1u : (policy == 2u ? 2u : 4u));
        const float coords[4]{4.0f, 1.0f, 3.0f, 2.0f};
        for (unsigned i = 0; i < cnt; ++i) {
            const std::uint32_t base = out + i * 0x70u;
            for (std::uint32_t k = 0; k < 0x70u; k += 4u)
                w(s.memory, s.observe, target, base + k, 4, (i << 16u) | k);
            // Sort key sits at +0x60 (X) or +0x68 (Z).
            w(s.memory, s.observe, target, base + 0x60u, 4, std::bit_cast<std::uint32_t>(coords[i]));
            w(s.memory, s.observe, target, base + 0x68u, 4, std::bit_cast<std::uint32_t>(coords[3u - i]));
        }
        std::mt19937_64 random(hash);
        s.gp[0] = (std::uint32_t(random()) & ~0xffffu) | cnt;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u; // ret 12
        return;
    }
    if (target == 0x32b0c6u && site == 0x119a71u) {
        if (policy == 6u) throw std::runtime_error("round fault");
        const std::uint32_t lo = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t hi = r(s.memory, s.gp[4] + 8u, 4);
        const double d = std::bit_cast<double>((std::uint64_t(hi) << 32u) | lo);
        s.fp.push(static_cast<long double>(std::floor(d)));
        s.fp.status &= ~0x200u;
        s.gp[4] += 4u; // cdecl
        return;
    }
    if (target == 0x32cc0cu && site == 0x119a85u) {
        const long double v = s.fp.st(0);
        s.fp.pop();
        s.gp[0] = std::uint32_t(std::int32_t(v));
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint64_t native_double_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::double_spill(x, status);
}
static long double native_integer_multiply(long double x, std::int32_t integer, std::uint16_t &status) {
    return halo2::native_tu15_x87::integer_multiply(x, integer, status);
}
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
    const auto stack = 0x20012000u + pick(32u) * 4u;
    constexpr std::uint32_t ctbl = 0x20020000u;
    constexpr std::uint32_t cdata = 0x20030000u;
    constexpr std::uint32_t tags = 0x20021000u;
    constexpr std::uint32_t cdef = 0x20022000u;
    const auto cslot = pick(3u) | 1u;
    const auto tslot = pick(7u) | 1u;
    const std::uint32_t inst = cdata + cslot * 0x1258u;

    // Generous stack window below and above for alignment + DF=1 rep movsd safety!
    for (std::uint32_t at = stack - 0x480u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x119b00u);

    m.put(0x4ecc08u, ctbl);
    m.put(ctbl + 0x44u, cdata);
    m.put(0x4f0414u, tags);
    m.put(tags + (tslot << 4u) + 8u, cdef);
    m.put(inst + 0x4u, (pick(0xffffu) << 16u) | tslot);
    m.put(inst + 0x8u, (pick(0xffffu) << 16u) | 5u);
    for (std::uint32_t off = 0x1230u; off < 0x1258u; off += 4u) m.put(inst + off, 0u);

    m.put(cdef + 0x0u, (n & 1u) ? 2u : 0u, 1); // toggles X vs Z sort axis
    m.put(cdef + 0x4u, std::uint32_t(rng()));
    m.put(cdef + 0x10u, 4u + pick(4u), 2); // grid_w
    m.put(cdef + 0x12u, 6u + pick(6u), 2); // grid_h

    if (shape == 8u) m.drop(0x4ecc08u);
    else if (shape == 9u) m.drop(0x4f0414u);
    else if (shape == 10u) m.drop(cdef);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (pick(0xffffu) << 16u) | cslot;
    // Keep x87 depth <= 4 so push during round never overflows.
    if (c.abi.x87_depth > 4u) c.abi.x87_depth = 4u;
    if (shape == 0u) c.policy = 0u; // 0 markers
    else if (shape == 1u) c.policy = 1u; // 1 marker
    else if (shape == 2u) c.policy = 2u; // 2 markers
    else if (shape == 6u) c.policy = 5u; // markers fault
    else if (shape == 7u) c.policy = 6u; // round fault
    else c.policy = 3u; // 4 markers (interior!)
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_119880(v); }, route);
}
void reference(WorldState &s) { original::run_119880(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CLOTH_BIND_ATTACHMENTS");
    std::mt19937 rng(0x119880u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
