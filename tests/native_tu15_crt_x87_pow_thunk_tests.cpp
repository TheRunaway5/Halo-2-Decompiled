// Validate native TU1.5 CRT x87 pow thunk (37CDE8).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_crt_x87_pow_thunk.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_crt_x87_pow_thunk_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

std::uint64_t native_double_spill(long double x, std::uint16_t &status) {
    return owner::double_spill(x, status);
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != 0x37ce0cu) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    const std::uint32_t b0 = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t b1 = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t e0 = r(s.memory, s.gp[4] + 12u, 4);
    const std::uint32_t e1 = r(s.memory, s.gp[4] + 16u, 4);
    std::mt19937_64 random(hash);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ b0 ^ b1 ^ e0 ^ e1 ^ s.gp[0] ^ std::uint32_t(hash));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
[[maybe_unused]] static void run_37ce0c(WorldState &s) { dispatch_stub(s, 0x37ce0cu, 0x37cdfau, false); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x37ce10u);
    m.put(kScratch, std::uint32_t(rng()));

    random_abi(rng, c, stack);

    const double vals[] = {0.0, 1.0, -2.5, 3.141592653589793, 1e-10, 1e20, -0.0, 0.5};
    const double base = (n % 3u == 0u) ? vals[pick(8u)] : (double(int(rng() % 2000) - 1000) * 0.03125);
    const double expv = (n % 3u == 1u) ? vals[pick(8u)] : (double(int(rng() % 2000) - 1000) * 0.03125);
    c.abi.x87_depth = 2u;
    c.abi.x87[0] = static_cast<long double>(expv);
    c.abi.x87[1] = static_cast<long double>(base);
    c.abi.x87_status = std::uint16_t((6u << 11) | (c.abi.x87_status & 0x4700u));
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_37cde8(v); }, route);
}
void reference(WorldState &s) { original::run_37cde8(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CRT_X87_POW_THUNK");
    std::mt19937 rng(0x37cde8u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x200103f8u};
    for (unsigned f = 0; f < sizeof(fault_addrs) / sizeof(fault_addrs[0]); ++f) {
        auto fc = author(rng, cases + f);
        fc.memory.drop(fault_addrs[f]);
        if (!compare(cases + f, fc, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
