// Validate native TU1.5 CRT x87 pow core (37CE0C).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_crt_x87_pow_core.hpp"
#include <array>
#include <bit>
#include <cmath>
#include <cstring>

using namespace frame_misc_harness;
namespace owner = halo2::native_crt_x87_pow_core_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

std::uint16_t native_control_word() { return owner::read_control_word(); }
std::uint64_t native_double_spill(long double x, std::uint16_t &status) { return owner::double_spill(x, status); }
[[maybe_unused]] std::uint64_t native_double_spill(long double x) {
    std::uint16_t ignored{};
    return owner::double_spill(x, ignored);
}
long double native_fyl2x(long double y, long double x, std::uint16_t &status) { return owner::fyl2x_hw(y, x, status); }
std::uint64_t native_read64(const halo2::SourcePhysicsContactMemory &mem, std::uint32_t addr) {
    std::array<std::byte, 8> bytes{};
    mem.read(addr, bytes);
    std::uint64_t out = 0;
    for (unsigned i = 0; i < 8u; ++i) out |= std::uint64_t(std::to_integer<unsigned>(bytes[i])) << (i * 8u);
    return out;
}
long double native_extended_load(const halo2::SourcePhysicsContactMemory &mem, std::uint32_t addr) {
    std::array<std::byte, 10> bytes{};
    mem.read(addr, bytes);
    long double value;
    asm volatile("fldt %1" : "=t"(value) : "m"(bytes));
    return value;
}

void put_u64(Memory &m, std::uint32_t addr, std::uint64_t bits) {
    m.put(addr, std::uint32_t(bits));
    m.put(addr + 4u, std::uint32_t(bits >> 32u));
}
void put_f80(Memory &m, std::uint32_t addr, long double v) {
    std::array<std::byte, 10> bytes{};
    std::memcpy(bytes.data(), &v, 10);
    for (unsigned i = 0; i < 10u; ++i) m.put(addr + i, std::to_integer<unsigned>(bytes[i]), 1);
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool tail) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));

    if (target == 0x332099u) {
        s.gp[4] += 4u;
    } else if (target == 0x3320c9u) {
        // Load double from [EDX] onto x87 stack; set ZF=1 if exp==0x7ff else ZF=0, EAX=hiword
        const std::uint32_t ptr = s.gp[2];
        const std::uint32_t lo = r(s.memory, ptr, 4);
        const std::uint32_t hi = r(s.memory, ptr + 4u, 4);
        const std::uint64_t bits = std::uint64_t(lo) | (std::uint64_t(hi) << 32u);
        s.fp.push(static_cast<long double>(std::bit_cast<double>(bits)));
        s.fp.status &= ~0x200u;
        s.gp[0] = hi;
        s.flags.minus(hi & 0x7ff00000u, 0x7ff00000u, 4);
        s.gp[4] += 4u;
    } else if (target == 0x332084u) {
        // exp2(st(0)) -> replace st(0)
        const double x = double(s.fp.st(0));
        s.fp.st(0) = static_cast<long double>(std::exp2(std::clamp(x, -20.0, 20.0)));
        s.fp.status &= ~0x200u;
        s.gp[4] += 4u;
    } else if (target == 0x37cfd1u) {
        // classify integer exponent in st(0), pops st(0), sets CL = 0 (non-int), 1 (odd), 2 (even)
        const double x = double(s.fp.st(0));
        s.fp.pop();
        std::uint8_t cls = 0u;
        if (std::isfinite(x) && std::floor(x) == x) {
            const long long iv = static_cast<long long>(x);
            cls = (iv & 1LL) ? 1u : 2u;
        }
        s.gp[1] = (s.gp[1] & 0xffffff00u) | cls;
        s.gp[4] += 4u;
    } else if (target == 0x332030u) {
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 4u;
    } else if (target == 0x332122u || target == 0x33216du) {
        // Tail jump targets: pop saved_cw + ret address
        if (!tail) throw std::runtime_error("expected tail call");
        s.gp[2] = r(s.memory, s.gp[4], 4);
        s.gp[4] += 8u;
    } else {
        throw std::runtime_error("unexpected dispatch target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
[[maybe_unused]] static void run_332099(WorldState &s) { dispatch_stub(s, 0x332099u, 0x37ce1bu, false); }
[[maybe_unused]] static void run_3320c9(WorldState &s) { dispatch_stub(s, 0x3320c9u, 0x37ce36u, false); }
[[maybe_unused]] static void run_332084(WorldState &s) { dispatch_stub(s, 0x332084u, 0x37ce5bu, false); }
[[maybe_unused]] static void run_37cfd1(WorldState &s) { dispatch_stub(s, 0x37cfd1u, 0x37cf66u, false); }
[[maybe_unused]] static void run_332030(WorldState &s) { dispatch_stub(s, 0x332030u, 0x37ce9cu, false); }
[[maybe_unused]] static void run_332122(WorldState &s) { dispatch_stub(s, 0x332122u, 0x37ce6eu, true); }
[[maybe_unused]] static void run_33216d(WorldState &s) { dispatch_stub(s, 0x33216du, 0x37ce7fu, true); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010600u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x100u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    put_f80(m, 0x4733ecu, std::numeric_limits<long double>::infinity());
    put_f80(m, 0x46ec98u, -std::numeric_limits<long double>::quiet_NaN());

    const unsigned scen = n % 11u;
    std::uint64_t base_bits = std::bit_cast<std::uint64_t>(2.0);
    std::uint64_t exp_bits = std::bit_cast<std::uint64_t>(3.0);
    std::uint32_t err_flag = 0u;

    if (scen == 0u) { // finite_positive_range_check
        base_bits = std::bit_cast<std::uint64_t>(1.5 + double(pick(10u)) * 0.25);
        exp_bits = std::bit_cast<std::uint64_t>(0.5 + double(pick(5u)) * 0.5);
        err_flag = 0u;
    } else if (scen == 1u) { // finite_positive_fast_restore
        base_bits = std::bit_cast<std::uint64_t>(2.5);
        exp_bits = std::bit_cast<std::uint64_t>(1.25);
        err_flag = 1u;
    } else if (scen == 2u) { // finite_negative_odd_int
        base_bits = std::bit_cast<std::uint64_t>(-2.0);
        exp_bits = std::bit_cast<std::uint64_t>(3.0);
        err_flag = (n & 16u) ? 1u : 0u;
    } else if (scen == 3u) { // finite_negative_even_int
        base_bits = std::bit_cast<std::uint64_t>(-2.5);
        exp_bits = std::bit_cast<std::uint64_t>(4.0);
        err_flag = 0u;
    } else if (scen == 4u) { // finite_negative_non_int
        base_bits = std::bit_cast<std::uint64_t>(-2.0);
        exp_bits = std::bit_cast<std::uint64_t>(1.5);
        err_flag = (n & 16u) ? 1u : 0u;
    } else if (scen == 5u) { // zero_base_zero_exp
        base_bits = (n & 16u) ? 0x8000000000000000ULL : 0ULL;
        exp_bits = (n & 32u) ? 0x8000000000000000ULL : 0ULL;
    } else if (scen == 6u) { // zero_base_pos_exp
        base_bits = (n & 16u) ? 0x8000000000000000ULL : 0ULL;
        exp_bits = std::bit_cast<std::uint64_t>((n & 32u) ? 3.0 : 2.0);
    } else if (scen == 7u) { // zero_base_neg_exp_singularity
        base_bits = (n & 16u) ? 0x8000000000000000ULL : 0ULL;
        exp_bits = std::bit_cast<std::uint64_t>((n & 32u) ? -3.0 : -2.0);
        err_flag = (n & 64u) ? 1u : 0u;
    } else if (scen == 8u) { // nonfinite_nan_signaling (QNaN bit 51 set -> L37ceb6 domain error)
        if (n & 16u) {
            exp_bits = 0x7ff8000000000001ULL;
            base_bits = std::bit_cast<std::uint64_t>(2.0);
        } else {
            base_bits = 0x7ff8000000000001ULL;
            exp_bits = std::bit_cast<std::uint64_t>(2.0);
        }
        err_flag = (n & 32u) ? 1u : 0u;
    } else if (scen == 9u) { // nonfinite_nan_quiet (SNaN bit 51 clear -> L37cec6)
        if (n & 16u) {
            exp_bits = 0x7ff0000000000001ULL;
            base_bits = std::bit_cast<std::uint64_t>(2.0);
        } else {
            base_bits = 0x7ff0000000000001ULL;
            exp_bits = std::bit_cast<std::uint64_t>(2.0);
        }
        err_flag = (n & 32u) ? 1u : 0u;
    } else { // subnormal non-zero base (exp==0, mantissa!=0 -> L37ce4c!)
        base_bits = 0x0000000000000100ULL;
        exp_bits = std::bit_cast<std::uint64_t>(2.0);
        err_flag = 0u;
    }

    m.put(0x48d4f4u, err_flag);
    m.put(stack, 0x37cdffu);
    put_u64(m, stack + 4u, base_bits);
    put_u64(m, stack + 0xcu, exp_bits);

    random_abi(rng, c, stack);
    c.abi.gp[0] = std::uint32_t(exp_bits >> 32u);
    c.abi.x87_depth = 1u;
    c.abi.x87[0] = static_cast<long double>(std::bit_cast<double>(exp_bits));
    c.abi.x87_status = std::uint16_t((7u << 11) | (c.abi.x87_status & 0x4700u));
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(v, t, p, tail); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_37ce0c(v); }, route);
}
void reference(WorldState &s) { original::run_37ce0c(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CRT_X87_POW_CORE");
    std::mt19937 rng(0x37ce0cu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    // Also verify FNSAVE unowned fault path matches translated body identically!
    {
        auto fc = author(rng, 0u);
        const std::uint64_t inf_bits = 0x7ff0000000000000ULL;
        const std::uint32_t st = fc.abi.gp[4];
        put_u64(fc.memory, st + 0xcu, inf_bits);
        fc.abi.gp[0] = std::uint32_t(inf_bits >> 32u);
        fc.abi.x87[0] = std::numeric_limits<long double>::infinity();
        if (!compare(cases, fc, native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x48d4f4u};
    for (unsigned f = 0; f < sizeof(fault_addrs) / sizeof(fault_addrs[0]); ++f) {
        auto fc = author(rng, 0u);
        fc.memory.drop(fault_addrs[f]);
        if (!compare(cases + 1u + f, fc, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
