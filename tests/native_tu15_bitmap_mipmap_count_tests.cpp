// Validate native TU1.5 bitmap mipmap count calculator (359D0) against its
// source body in source_renderer_debug_storage_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_bitmap_mipmap_count.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_bitmap_mipmap_count_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;

void mock_140e80(WorldState &s) {
    const auto hash = entry_hash(s, 0x140e80u);
    log_call(hash);
    w(s.memory, s.observe, 0x140e80u, scratch, 4, std::uint32_t(hash));
    s.pop();
    std::uint32_t v = s.gp[1];
    std::uint32_t r = 0u;
    while (v > 1u) { v >>= 1u; ++r; }
    s.gp[0] = r;
    s.gp[1] = 1u;
    s.flags.load(std::uint32_t(hash) & 0x8d5u);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
static void run_140e80(WorldState &s) { mock_140e80(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x35b00u);
    m.put(scratch, 0u);

    const std::uint16_t pows[]{1u, 4u, 16u, 64u, 256u, 512u};
    std::uint16_t width = pows[pick(6u)];
    std::uint16_t height = pows[pick(6u)];
    std::uint16_t depth = pows[pick(4u)];
    std::uint16_t format = 0x0bu; // uncompressed
    std::uint8_t linear = 0u;
    std::uint16_t max_mips = 12u;

    switch (shape) {
    case 0: // non_pow2_width
        width = static_cast<std::uint16_t>(3u + pick(10u) * 2u);
        break;
    case 1: // non_pow2_height
        height = static_cast<std::uint16_t>(3u + pick(10u) * 2u);
        break;
    case 2: // non_pow2_depth
        depth = static_cast<std::uint16_t>(3u + pick(10u) * 2u);
        break;
    case 3: // linear_no_mips
        linear = 1u;
        break;
    case 4: // dxt_compressed_mips (formats 14, 15, 16)
        format = static_cast<std::uint16_t>(0x0eu + pick(3u));
        break;
    case 5: // uncompressed_mips (formats < 14 or > 16)
        format = (pick(2u) == 0u) ? static_cast<std::uint16_t>(pick(14u)) : static_cast<std::uint16_t>(0x11u + pick(8u));
        break;
    case 6: // clamped_to_max_mips
        format = (pick(2u) == 0u) ? 0x0eu : 0x0bu;
        width = 256u; height = 128u; depth = 1u;
        max_mips = static_cast<std::uint16_t>(1u + pick(3u));
        break;
    default: // negative / edge values + fault injection
        if (pick(2u) == 0u) {
            format = 0x0fu;
            width = 0x8000u; height = 0x8000u; depth = 1u;
        } else {
            m.drop(stack + 4u + pick(4u) * 4u);
        }
        break;
    }

    m.put(stack + 0x04u, static_cast<std::uint32_t>(height));
    m.put(stack + 0x08u, static_cast<std::uint32_t>(format));
    m.put(stack + 0x0cu, static_cast<std::uint32_t>(linear));
    m.put(stack + 0x10u, static_cast<std::uint32_t>(max_mips));

    random_abi(rng, c, stack);
    c.abi.gp[0] = (c.abi.gp[0] & ~0xffffu) | depth;
    c.abi.gp[1] = (c.abi.gp[1] & ~0xffffu) | width;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_359d0(v); }, mock_140e80);
}
void reference(WorldState &s) { original::run_359d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_BITMAP_MIPMAP_COUNT");
    std::mt19937 rng(0x359d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
