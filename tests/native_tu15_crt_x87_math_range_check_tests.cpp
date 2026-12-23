// Validate native TU1.5 CRT x87 math result range check (33216D).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_crt_x87_math_range_check.hpp"
#include <bit>
#include <cmath>
#include <limits>

using namespace frame_misc_harness;
namespace owner = halo2::native_crt_x87_math_range_check_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

std::uint64_t native_double_spill(long double x, std::uint16_t &status) {
    return owner::double_spill(x, status);
}
long double native_fscale(long double x, long double exponent, std::uint16_t &status) {
    return owner::fscale_hw(x, exponent, status);
}
void native_load_control_word(std::uint16_t word) {
    owner::load_control_word(word);
}
std::uint64_t native_read64(const halo2::SourcePhysicsContactMemory &mem, std::uint32_t addr) {
    std::array<std::byte, 8> bytes{};
    mem.read(addr, bytes);
    std::uint64_t out = 0;
    for (unsigned i = 0; i < 8u; ++i) out |= std::uint64_t(std::to_integer<unsigned>(bytes[i])) << (i * 8u);
    return out;
}
void put_f64(Memory &m, std::uint32_t addr, double v) {
    const auto bits = std::bit_cast<std::uint64_t>(v);
    m.put(addr, std::uint32_t(bits));
    m.put(addr + 4u, std::uint32_t(bits >> 32u));
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != 0x332030u && target != 0x332047u) throw std::runtime_error("unexpected dispatch target");
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ s.gp[0] ^ s.gp[2] ^ std::uint32_t(hash));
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
[[maybe_unused]] static void run_332030(WorldState &s) { dispatch_stub(s, 0x332030u, 0x3321b2u, false); }
[[maybe_unused]] static void run_332047(WorldState &s) { dispatch_stub(s, 0x332047u, 0x3321abu, false); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010400u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    // MSVC CRT range check constants
    put_f64(m, 0x4202e0u, 1536.0);    // underflow scale
    put_f64(m, 0x4202d0u, 1e-100);    // underflow threshold
    put_f64(m, 0x4202f0u, 0.5);       // underflow adjust
    put_f64(m, 0x4202d8u, -1536.0);   // overflow scale
    put_f64(m, 0x4202c8u, 1e100);     // overflow threshold
    put_f64(m, 0x4202e8u, 2.0);       // overflow adjust

    random_abi(rng, c, stack);
    c.abi.x87_depth = 1u;
    c.abi.x87_status = std::uint16_t((7u << 11) | (c.abi.x87_status & 0x4700u));

    const unsigned scen = n % 8u;
    std::uint16_t saved_cw = 0x027fu;
    std::uint32_t opcode = (n & 8u) ? 0x1du : 0x10u;

    if (scen == 0u) { // normal_default_cw
        c.abi.x87[0] = 3.25L;
        saved_cw = 0x027fu;
    } else if (scen == 1u) { // normal_restore_cw
        c.abi.x87[0] = -7.5L;
        saved_cw = (n & 16u) ? 0x037fu : 0x035fu; // either bit5=1 or bit5=0 with fp.status bit5=0
        c.abi.x87_status &= ~0x20u;
    } else if (scen == 2u) { // normal_inexact_1arg
        c.abi.x87[0] = 2.5L;
        saved_cw = 0x035fu; // bit5=0 (unmasked inexact)
        c.abi.x87_status |= 0x20u;
        opcode = 0x11u;
    } else if (scen == 3u) { // normal_inexact_2arg
        c.abi.x87[0] = 4.5L;
        saved_cw = 0x035fu;
        c.abi.x87_status |= 0x20u;
        opcode = 0x1du;
    } else if (scen == 4u) { // underflow_scaled (|x * 2^1536| >= threshold)
        c.abi.x87[0] = std::ldexp(1.5L, -1100);
    } else if (scen == 5u) { // underflow_adjusted (|x * 2^1536| < threshold)
        c.abi.x87[0] = std::ldexp(1.5L, -2500);
    } else if (scen == 6u) { // overflow_scaled (|x * 2^-1536| <= threshold)
        c.abi.x87[0] = std::ldexp(1.5L, 1100);
    } else { // overflow_adjusted (|x * 2^-1536| > threshold)
        c.abi.x87[0] = std::ldexp(1.5L, 2500);
    }

    m.put(stack, saved_cw, 2);
    m.put(stack + 4u, 0x332220u);
    c.abi.gp[2] = opcode;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_33216d(v); }, route);
}
void reference(WorldState &s) { original::run_33216d(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CRT_X87_MATH_RANGE_CHECK");
    std::mt19937 rng(0x33216du + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x4202e0u};
    for (unsigned f = 0; f < sizeof(fault_addrs) / sizeof(fault_addrs[0]); ++f) {
        auto fc = author(rng, 4u);
        fc.memory.drop(fault_addrs[f]);
        if (!compare(cases + f, fc, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
