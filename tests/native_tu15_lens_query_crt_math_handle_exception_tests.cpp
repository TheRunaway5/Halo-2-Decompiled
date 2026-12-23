// Validate native TU1.5 lens query crt_math_handle_exception (32EAE8).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_lens_query_crt_math_handle_exception.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_lens_query_crt_math_handle_exception_detail;
namespace logic = halo2::native_lens_query_crt_math_handle_exception;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }

static std::uint64_t native_read64(const SourcePhysicsContactMemory &memory, std::uint32_t address) {
    std::array<std::byte, 8> bytes; memory.read(address, bytes); std::uint64_t result = 0;
    for (unsigned i = 0; i < 8; ++i) result |= std::uint64_t(std::to_integer<unsigned>(bytes[i])) << (i * 8u);
    return result;
}
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::single_spill(x, status);
}
static std::uint64_t native_double_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::double_spill(x, status);
}
static long double native_fcos(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::fcos(x, status);
}
static long double native_fsin(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::fsin(x, status);
}
static long double native_fpatan(long double y, long double x) {
    std::uint16_t dummy = 0;
    return halo2::native_tu15_x87::fpatan(y, x, dummy);
}

static void run_32ece9(WorldState &s) {
    log_call(entry_hash(s, 0x32ece9u));
    s.pop();
    s.gp[0] = 0u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x32ece9u) { run_32ece9(s); return; }
    log_call(mix(entry_hash(s, target), site));
    if (policy == 7u && target == 0x32e511u) throw std::runtime_error("Exc fault");
    s.pop();
    switch (target) {
    case 0x32e7b5u: s.gp[0] = (policy & 1u) ? 0u : 1u; break;
    case 0x32e9cau: s.gp[0] = (policy & 2u) ? 2u : 0u; break;
    case 0x32e9f7u: s.fp.push(2.5L); break;
    default: s.gp[0] = 0u; break;
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void put64(Memory &m, std::uint32_t addr, std::uint64_t v) {
    m.put(addr, std::uint32_t(v & 0xffffffffu));
    m.put(addr + 4u, std::uint32_t(v >> 32u));
}
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}
std::uint32_t rand_f32(std::mt19937 &rng, bool allow_special) {
    if (allow_special) {
        std::mt19937_64 f(rng());
        return special_float(f);
    }
    const float v = float(int(rng() % 401) - 200) * 0.05f;
    return std::bit_cast<std::uint32_t>(v);
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0xe0u, 0x60u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    c.abi.x87_depth = std::uint32_t(rng() % 3u);
    m.put(logic::kMathErrModeGlobalAddr, (n % 2u));
    c.policy = (n % 29u == 28u) ? 7u : ((n / 2u) % 4u);
    m.put(stack + 4u, std::uint32_t(rng() & 0xffu));
    m.put(stack + 8u, 0x20026000u);
    put64(m, stack + 12u, std::bit_cast<std::uint64_t>(double(int(rng() % 100) - 50) * 0.5));
    put64(m, stack + 20u, std::bit_cast<std::uint64_t>(double(int(rng() % 100) - 50) * 0.25));
    m.put(stack + 28u, std::uint32_t(rng()));
    if (n % 23u == 22u) m.drop(logic::kMathErrModeGlobalAddr);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_32eae8(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_32eae8(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LENS_QUERY_CRT_MATH_HANDLE_EXCEPTION");
    std::mt19937 rng(0x32eae8u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
